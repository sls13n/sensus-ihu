/*
 * Minimal DiPO.exe replacement for Windows CE 7 / ARM.
 *
 * This version intentionally uses the OEM framework instead of manually
 * writing NStandardLib/NEventBaseLib shared-memory tables.  Binary Ninja MCP
 * analysis showed that the original DiPO.exe satisfies the process watchdog
 * by entering NEventHandler::EventWaitLoop(), which registers process sanity
 * and dispatches NProcSanityEvent.  NProcSanityEvent::DoAction() replies via
 * NEventBaseProxy::ReplyProcSanity().
 *
 * Confirmed call chain:
 *   DiPO.exe:0x1257c -> NEventHandler::EventWaitLoop
 *   NEventBaseLib.dll:0x41e1482c -> RegisterProcSanityCheck(interval)
 *   NEventBaseLib.dll:0x41e1bdd8 -> NProcSanityEvent::DoAction
 *   NEventBaseLib.dll:0x41e12d64 -> ReplyProcSanity()
 *
 * The only local object we recreate outside the framework is the original
 * singleton NProcSyncObject("DiPO"), using NStandardLib's own implementation.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#ifndef NULL
#define NULL 0
#endif

typedef void  (*NAppInstance_SetHandleFn)(HINSTANCE);

typedef void *(*NProcSyncObject_CtorFn)(void *self);
typedef int   (*NProcSyncObject_CreateFn)(void *self, const WCHAR *name);
typedef int   (*NProcSyncObject_SynchronizeStartFn)(void *self, DWORD timeout_ms);
typedef void  (*NProcSyncObject_SynchronizeEndFn)(void *self);
typedef void  (*NProcSyncObject_DtorFn)(void *self);

typedef void *(*NEventHandler_CtorFn)(void *self, int mode);
typedef void  (*NEventHandler_InitializeFn)(void *self);
typedef void  (*NEventHandler_EventWaitLoopFn)(void *self);
typedef void  (*NEventHandler_DtorFn)(void *self);

typedef void *(*NThreadSystem_CtorFn)(void *self);
typedef void  (*NThreadSystem_StartSanityCheckFn)(void *self, int mode);
typedef void  (*NThreadSystem_StopSanityCheckFn)(void *self);
typedef void  (*NThreadSystem_StartThreadPerformanceCheckFn)(void *self);
typedef void  (*NThreadSystem_StopThreadPerformanceCheckFn)(void *self);
typedef void  (*NThreadSystem_DtorFn)(void *self);

enum {
    NPROC_SYNC_OBJECT_SIZE = 0x20,
    NEVENT_HANDLER_SIZE = 0x240,
    NTHREAD_SYSTEM_SIZE = 0x20,

    /* Observed in NEventHandler constructor/Initialize/EventWaitLoop. */
    NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET = 0x15c,
    DIPO_PROC_SANITY_INTERVAL = 0x1e
};

static BYTE g_sync_object[NPROC_SYNC_OBJECT_SIZE];
static BYTE g_event_handler[NEVENT_HANDLER_SIZE];
static BYTE g_thread_system[NTHREAD_SYSTEM_SIZE];

static HMODULE g_nstandard;
static HMODULE g_neventbase;

static NProcSyncObject_DtorFn g_sync_dtor;
static NProcSyncObject_SynchronizeEndFn g_sync_end;
static NEventHandler_DtorFn g_event_handler_dtor;
static NThreadSystem_StopSanityCheckFn g_thread_stop_sanity;
static NThreadSystem_StopThreadPerformanceCheckFn g_thread_stop_performance;
static NThreadSystem_DtorFn g_thread_dtor;

static void debug(const WCHAR *message)
{
    OutputDebugStringW(message);
}

static FARPROC resolve_required(HMODULE module, const WCHAR *symbol, const WCHAR *label)
{
    FARPROC proc;

    if (module == NULL) {
        return NULL;
    }

    proc = GetProcAddressW(module, symbol);
    if (proc == NULL) {
        debug(L"[dipo-emulator] missing required export: ");
        debug(label);
        debug(L"\r\n");
    }

    return proc;
}

static DWORD read_u32(const BYTE *base, DWORD offset)
{
    const BYTE *p = base + offset;
    return ((DWORD)p[0]) |
           ((DWORD)p[1] << 8) |
           ((DWORD)p[2] << 16) |
           ((DWORD)p[3] << 24);
}

static void write_u32(BYTE *base, DWORD offset, DWORD value)
{
    BYTE *p = base + offset;
    p[0] = (BYTE)(value & 0xff);
    p[1] = (BYTE)((value >> 8) & 0xff);
    p[2] = (BYTE)((value >> 16) & 0xff);
    p[3] = (BYTE)((value >> 24) & 0xff);
}

static int load_framework(void)
{
    g_nstandard = LoadLibraryW(L"NStandardLib.dll");
    if (g_nstandard == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(NStandardLib.dll) failed\r\n");
        return 0;
    }

    g_neventbase = LoadLibraryW(L"NEventBaseLib.dll");
    if (g_neventbase == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(NEventBaseLib.dll) failed\r\n");
        return 0;
    }

    return 1;
}

static void set_app_instance(HINSTANCE instance)
{
    NAppInstance_SetHandleFn set_handle;

    set_handle = (NAppInstance_SetHandleFn)resolve_required(
        g_nstandard,
        L"?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z",
        L"NAppInstance::SetHandle");

    if (set_handle != NULL) {
        set_handle(instance);
    }
}

static int create_dipo_singleton(void)
{
    NProcSyncObject_CtorFn ctor;
    NProcSyncObject_CreateFn create;
    NProcSyncObject_SynchronizeStartFn synchronize_start;

    ctor = (NProcSyncObject_CtorFn)resolve_required(
        g_nstandard,
        L"??0NProcSyncObject@@QAA@XZ",
        L"NProcSyncObject::NProcSyncObject");
    create = (NProcSyncObject_CreateFn)resolve_required(
        g_nstandard,
        L"?Create@NProcSyncObject@@QAAHPB_W@Z",
        L"NProcSyncObject::Create");
    synchronize_start = (NProcSyncObject_SynchronizeStartFn)resolve_required(
        g_nstandard,
        L"?SynchronizeStart@NProcSyncObject@@QBAHK@Z",
        L"NProcSyncObject::SynchronizeStart");
    g_sync_end = (NProcSyncObject_SynchronizeEndFn)resolve_required(
        g_nstandard,
        L"?SynchronizeEnd@NProcSyncObject@@QBAXXZ",
        L"NProcSyncObject::SynchronizeEnd");
    g_sync_dtor = (NProcSyncObject_DtorFn)resolve_required(
        g_nstandard,
        L"??1NProcSyncObject@@UAA@XZ",
        L"NProcSyncObject::~NProcSyncObject");

    if (ctor == NULL ||
        create == NULL ||
        synchronize_start == NULL ||
        g_sync_end == NULL ||
        g_sync_dtor == NULL) {
        return 0;
    }

    ctor(g_sync_object);

    if (create(g_sync_object, L"DiPO") != 1) {
        debug(L"[dipo-emulator] NProcSyncObject::Create(DiPO) failed\r\n");
        return 0;
    }

    if (synchronize_start(g_sync_object, 0x64) != 1) {
        debug(L"[dipo-emulator] NProcSyncObject::SynchronizeStart(DiPO) failed\r\n");
        return 0;
    }

    return 1;
}

static int create_event_handler(void)
{
    NEventHandler_CtorFn ctor;
    NEventHandler_InitializeFn initialize;
    DWORD interval;

    ctor = (NEventHandler_CtorFn)resolve_required(
        g_neventbase,
        L"??0NEventHandler@@QAA@H@Z",
        L"NEventHandler::NEventHandler");
    initialize = (NEventHandler_InitializeFn)resolve_required(
        g_neventbase,
        L"?Initialize@NEventHandler@@UAAXXZ",
        L"NEventHandler::Initialize");
    g_event_handler_dtor = (NEventHandler_DtorFn)resolve_required(
        g_neventbase,
        L"??1NEventHandler@@UAA@XZ",
        L"NEventHandler::~NEventHandler");

    if (ctor == NULL || initialize == NULL || g_event_handler_dtor == NULL) {
        return 0;
    }

    /*
     * DiPO's RNEventHandler constructor calls NEventHandler::NEventHandler(this, 0).
     * The base constructor registers the current process and starts NEventWatcher.
     */
    ctor(g_event_handler, 0);
    initialize(g_event_handler);

    /*
     * Initialize normally fills this from NSystemInfoLib's MainThread(DIPO.EXE)
     * table entry.  If process-name case or table lookup fails, keep the known
     * DiPO interval so EventWaitLoop still calls RegisterProcSanityCheck(0x1e).
     */
    interval = read_u32(g_event_handler, NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET);
    if (interval == 0) {
        debug(L"[dipo-emulator] process sanity interval fallback: 0x1e\r\n");
        write_u32(g_event_handler,
                  NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET,
                  DIPO_PROC_SANITY_INTERVAL);
    }

    return 1;
}

static int start_thread_system(void)
{
    NThreadSystem_CtorFn ctor;
    NThreadSystem_StartSanityCheckFn start_sanity;
    NThreadSystem_StartThreadPerformanceCheckFn start_performance;

    ctor = (NThreadSystem_CtorFn)resolve_required(
        g_nstandard,
        L"??0NThreadSystem@@QAA@XZ",
        L"NThreadSystem::NThreadSystem");
    start_sanity = (NThreadSystem_StartSanityCheckFn)resolve_required(
        g_nstandard,
        L"?StartSanityCheck@NThreadSystem@@QAAXH@Z",
        L"NThreadSystem::StartSanityCheck");
    g_thread_stop_sanity = (NThreadSystem_StopSanityCheckFn)resolve_required(
        g_nstandard,
        L"?StopSanityCheck@NThreadSystem@@QAAXXZ",
        L"NThreadSystem::StopSanityCheck");
    start_performance = (NThreadSystem_StartThreadPerformanceCheckFn)resolve_required(
        g_nstandard,
        L"?StartThreadPerformanceCheck@NThreadSystem@@QAAXXZ",
        L"NThreadSystem::StartThreadPerformanceCheck");
    g_thread_stop_performance = (NThreadSystem_StopThreadPerformanceCheckFn)resolve_required(
        g_nstandard,
        L"?StopThreadPerformanceCheck@NThreadSystem@@QAAXXZ",
        L"NThreadSystem::StopThreadPerformanceCheck");
    g_thread_dtor = (NThreadSystem_DtorFn)resolve_required(
        g_nstandard,
        L"??1NThreadSystem@@UAA@XZ",
        L"NThreadSystem::~NThreadSystem");

    if (ctor == NULL ||
        start_sanity == NULL ||
        g_thread_stop_sanity == NULL ||
        start_performance == NULL ||
        g_thread_stop_performance == NULL ||
        g_thread_dtor == NULL) {
        return 0;
    }

    ctor(g_thread_system);

    /*
     * Original DiPO does both immediately before entering the event loop:
     *   NThreadSystem::StartSanityCheck(&thread_system, 0)
     *   NThreadSystem::StartThreadPerformanceCheck(&thread_system)
     *
     * NEventWatcher.exe starts NThreadMonitor, so this updater is needed in
     * addition to NEventBase process-sanity replies.
     */
    start_sanity(g_thread_system, 0);
    start_performance(g_thread_system);

    return 1;
}

static int run_event_loop(void)
{
    NEventHandler_EventWaitLoopFn event_wait_loop;

    event_wait_loop = (NEventHandler_EventWaitLoopFn)resolve_required(
        g_neventbase,
        L"?EventWaitLoop@NEventHandler@@QAAXXZ",
        L"NEventHandler::EventWaitLoop");

    if (event_wait_loop == NULL) {
        return 0;
    }

    debug(L"[dipo-emulator] entering NEventHandler::EventWaitLoop\r\n");
    event_wait_loop(g_event_handler);
    debug(L"[dipo-emulator] NEventHandler::EventWaitLoop exited\r\n");

    return 1;
}

static void cleanup(void)
{
    if (g_thread_stop_sanity != NULL) {
        g_thread_stop_sanity(g_thread_system);
        g_thread_stop_sanity = NULL;
    }

    if (g_thread_stop_performance != NULL) {
        g_thread_stop_performance(g_thread_system);
        g_thread_stop_performance = NULL;
    }

    if (g_thread_dtor != NULL) {
        g_thread_dtor(g_thread_system);
        g_thread_dtor = NULL;
    }

    if (g_event_handler_dtor != NULL) {
        g_event_handler_dtor(g_event_handler);
        g_event_handler_dtor = NULL;
    }

    if (g_sync_end != NULL) {
        g_sync_end(g_sync_object);
        g_sync_end = NULL;
    }

    if (g_sync_dtor != NULL) {
        g_sync_dtor(g_sync_object);
        g_sync_dtor = NULL;
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPWSTR command_line, int show)
{
    (void)previous;
    (void)command_line;
    (void)show;

    debug(L"[dipo-emulator] starting OEM event-base stub\r\n");

    if (!load_framework()) {
        return 1;
    }

    set_app_instance(instance);

    if (!create_dipo_singleton()) {
        cleanup();
        return 2;
    }

    if (!create_event_handler()) {
        cleanup();
        return 3;
    }

    if (!start_thread_system()) {
        cleanup();
        return 4;
    }

    if (!run_event_loop()) {
        cleanup();
        return 5;
    }

    cleanup();

    /*
     * EventWaitLoop should not return during normal operation.  If it does,
     * stay alive rather than quickly creating a process-death condition.
     */
    for (;;) {
        Sleep(1000);
    }
}
