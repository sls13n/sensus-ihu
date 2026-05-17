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

#define DIPO_EMULATOR_BUILD 2026051709UL
#define DIPO_LOG_MAX_RUN 9999UL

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

typedef int   (*IPI_BT_RequestGetBluetoothInfoFn)(void);
typedef int   (*IPI_HMIManager_NotifyIniFinFn)(long app_id);
typedef void *(*IPI_ExternalInterface_CtorFn)(void *self, int rx_size, int tx_size);
typedef void  (*IPI_ExternalInterface_InitializeFn)(void *self);
typedef void  (*IPI_ExternalInterface_NotifyEventHandlerFn)(void *self, void *event_handler);
typedef void  (*IPI_ExternalInterface_StartMsgWaitFn)(void *self, const WCHAR *name);
typedef void  (*IPI_ExternalInterface_QuitWaitFn)(void *self);
typedef void  (*IPI_ExternalInterface_DtorFn)(void *self);
typedef void *(*IPI_UnknownExtIF_CtorFn)(void *self);
typedef void *(*IPI_DiPOExtIF_CtorFn)(void *self);
typedef void *(*IPI_UnknownRequestEventReceiver_CtorFn)(void *self);
typedef void  (*IPI_UnknownRequestEventReceiver_DtorFn)(void *self);
typedef void  (*IPI_UnknownExtIF_NotifyAppActivateFinEventFn)(
    DWORD process_id,
    WORD object_id,
    int result);

typedef void *(*NDeviceLibInitializer_CtorFn)(void *self);
typedef void  (*NDeviceLibInitializer_InitializeFn)(void *self);
typedef void  (*NDeviceLibInitializer_DtorFn)(void *self);

#ifndef DIPO_ENABLE_EARLY_HMI_NOTIFY
#define DIPO_ENABLE_EARLY_HMI_NOTIFY 0
#endif

#ifndef DIPO_ENABLE_BT_INFO_REQUEST
#define DIPO_ENABLE_BT_INFO_REQUEST 0
#endif

#ifndef DIPO_ENABLE_HMI_NOTIFY_INI_FIN
#define DIPO_ENABLE_HMI_NOTIFY_INI_FIN 1
#endif

#ifndef DIPO_ENABLE_IPI_EXTERNAL_INTERFACE
#define DIPO_ENABLE_IPI_EXTERNAL_INTERFACE 1
#endif

#ifndef DIPO_ENABLE_IPI_MSG_WAIT
#define DIPO_ENABLE_IPI_MSG_WAIT 1
#endif

#ifndef DIPO_EMU_ENABLE_IPI_EXTIF
#define DIPO_EMU_ENABLE_IPI_EXTIF DIPO_ENABLE_IPI_EXTERNAL_INTERFACE
#endif

#ifndef DIPO_EMU_ENABLE_VERBOSE_IPI_LOGS
#define DIPO_EMU_ENABLE_VERBOSE_IPI_LOGS 1
#endif

#ifndef DIPO_EMU_ENABLE_HMI_AVAILABILITY_RESPONSES
#define DIPO_EMU_ENABLE_HMI_AVAILABILITY_RESPONSES 1
#endif

#ifndef DIPO_EMU_ENABLE_BT_REQUEST_STUB
#define DIPO_EMU_ENABLE_BT_REQUEST_STUB DIPO_ENABLE_BT_INFO_REQUEST
#endif

#ifndef DIPO_EMU_ENABLE_HEARTBEAT
#define DIPO_EMU_ENABLE_HEARTBEAT 0
#endif

enum {
    NPROC_SYNC_OBJECT_SIZE = 0x20,
    NDEVICE_LIB_INITIALIZER_SIZE = 0x10,
    NEVENT_HANDLER_SIZE = 0x240,
    NTHREAD_SYSTEM_SIZE = 0x20,
    IPI_EXTERNAL_INTERFACE_SIZE = 0x29c,
    IPI_UNKNOWN_EXTIF_OFFSET = 0x270,
    IPI_DIPO_EXTIF_OFFSET = 0x288,
    IPI_UNKNOWN_REQUEST_EVENT_RECEIVER_SIZE = 0x04,
    IPI_UNKNOWN_REQUEST_VTABLE_ENTRIES = 40,
    IPI_UNKNOWN_REQUEST_APP_ACTIVATE_SLOT = 0x74 / 4,
    IPI_REQUEST_APP_ACTIVATE_PROCESS_ID_OFFSET = 0x14,
    IPI_REQUEST_APP_ACTIVATE_OBJECT_ID_OFFSET = 0x18,

    /* Observed in NEventHandler constructor/Initialize/EventWaitLoop. */
    NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET = 0x15c,
    DIPO_PROC_SANITY_INTERVAL = 0x1e
};

static BYTE g_sync_object[NPROC_SYNC_OBJECT_SIZE];
static BYTE g_device_initializer[NDEVICE_LIB_INITIALIZER_SIZE];
static BYTE g_event_handler[NEVENT_HANDLER_SIZE];
static BYTE g_thread_system[NTHREAD_SYSTEM_SIZE];
static BYTE g_ipi_external_interface[IPI_EXTERNAL_INTERFACE_SIZE];
static BYTE g_ipi_unknown_request_receiver[IPI_UNKNOWN_REQUEST_EVENT_RECEIVER_SIZE];
static DWORD g_ipi_unknown_request_vtable[IPI_UNKNOWN_REQUEST_VTABLE_ENTRIES];

static HMODULE g_nstandard;
static HMODULE g_ndevice;
static HMODULE g_neventbase;
static HMODULE g_ipilib;

static NProcSyncObject_DtorFn g_sync_dtor;
static NProcSyncObject_SynchronizeEndFn g_sync_end;
static NDeviceLibInitializer_DtorFn g_device_initializer_dtor;
static IPI_ExternalInterface_QuitWaitFn g_ipi_external_quit_wait;
static IPI_ExternalInterface_DtorFn g_ipi_external_dtor;
static IPI_UnknownRequestEventReceiver_DtorFn g_ipi_unknown_request_receiver_dtor;
static IPI_UnknownExtIF_NotifyAppActivateFinEventFn g_notify_app_activate_fin_event;
static NEventHandler_DtorFn g_event_handler_dtor;
static NThreadSystem_StopSanityCheckFn g_thread_stop_sanity;
static NThreadSystem_StopThreadPerformanceCheckFn g_thread_stop_performance;
static NThreadSystem_DtorFn g_thread_dtor;

static int g_sync_constructed;
static int g_sync_acquired;
static int g_device_initializer_constructed;
static int g_ipi_external_constructed;
static int g_ipi_external_initialized;
static int g_ipi_msg_wait_started;
static int g_ipi_unknown_extif_constructed;
static int g_ipi_dipo_extif_constructed;
static int g_ipi_unknown_request_receiver_constructed;
static int g_event_handler_constructed;
static int g_thread_constructed;
static int g_thread_sanity_started;
static int g_thread_performance_started;

static HANDLE g_log_file = INVALID_HANDLE_VALUE;
static WCHAR g_log_path[96];
static DWORD g_log_run_id;

static DWORD cstr_len(const char *text)
{
    DWORD len = 0;

    if (text == NULL) {
        return 0;
    }

    while (text[len] != '\0') {
        len++;
    }

    return len;
}

static void log_emit(const char *text, DWORD len, int flush)
{
    DWORD written;

    if (g_log_file == INVALID_HANDLE_VALUE || text == NULL) {
        return;
    }

    WriteFile(g_log_file, text, len, &written, NULL);
    if (flush) {
        FlushFileBuffers(g_log_file);
    }
}

static void log_raw(const char *text, int flush)
{
    log_emit(text, cstr_len(text), flush);
}

static void log_append_char(char *buffer, DWORD cap, DWORD *pos, char ch)
{
    if (*pos + 1 < cap) {
        buffer[*pos] = ch;
        (*pos)++;
        buffer[*pos] = '\0';
    }
}

static void log_append_str(char *buffer, DWORD cap, DWORD *pos, const char *text)
{
    if (text == NULL) {
        return;
    }

    while (*text != '\0') {
        log_append_char(buffer, cap, pos, *text);
        text++;
    }
}

static void log_append_wide_ascii(char *buffer, DWORD cap, DWORD *pos, const WCHAR *text)
{
    char ch;

    if (text == NULL) {
        return;
    }

    while (*text != L'\0') {
        ch = (char)(*text & 0x7f);
        if (ch == '\0') {
            ch = '?';
        }
        log_append_char(buffer, cap, pos, ch);
        text++;
    }
}

static void log_append_u32_dec(char *buffer, DWORD cap, DWORD *pos, DWORD value)
{
    DWORD divisor = 1000000000UL;
    int started = 0;

    while (divisor > 0) {
        DWORD digit = value / divisor;
        if (digit != 0 || started || divisor == 1) {
            log_append_char(buffer, cap, pos, (char)('0' + digit));
            started = 1;
        }
        value %= divisor;
        divisor /= 10;
    }
}

static void log_append_u32_hex(char *buffer, DWORD cap, DWORD *pos, DWORD value)
{
    int i;

    log_append_str(buffer, cap, pos, "0x");
    for (i = 0; i < 8; i++) {
        DWORD nibble = (value >> (28 - (i * 4))) & 0xf;
        log_append_char(buffer,
                        cap,
                        pos,
                        (char)(nibble < 10 ? ('0' + nibble) : ('A' + nibble - 10)));
    }
}

static void log_append_prefix(char *buffer, DWORD cap, DWORD *pos)
{
    log_append_str(buffer, cap, pos, "[tick ");
    log_append_u32_dec(buffer, cap, pos, GetTickCount());
    log_append_str(buffer, cap, pos, "] ");
}

static void log_line_flush(const char *message, int flush)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, flush);
}

static void log_line(const char *message)
{
    log_line_flush(message, 0);
}

static void log_checkpoint(const char *message)
{
    log_line_flush(message, 1);
}

static void log_line_error(const char *message, DWORD error_code)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_str(buffer, sizeof(buffer), &pos, " GetLastError=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, error_code);
    log_append_char(buffer, sizeof(buffer), &pos, ' ');
    log_append_u32_hex(buffer, sizeof(buffer), &pos, error_code);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 1);
}

static void log_line_result(const char *message, int result)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_str(buffer, sizeof(buffer), &pos, " result=");
    if (result < 0) {
        log_append_char(buffer, sizeof(buffer), &pos, '-');
        log_append_u32_dec(buffer, sizeof(buffer), &pos, (DWORD)(0 - result));
    } else {
        log_append_u32_dec(buffer, sizeof(buffer), &pos, (DWORD)result);
    }
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 0);
}

static void log_line_hex(const char *message, DWORD value)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_char(buffer, sizeof(buffer), &pos, ' ');
    log_append_u32_hex(buffer, sizeof(buffer), &pos, value);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 0);
}

static void log_emu_features(void)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, "DIPO_EMU_FEATURES ipi=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMU_ENABLE_IPI_EXTIF);
    log_append_str(buffer, sizeof(buffer), &pos, " verbose_ipi=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMU_ENABLE_VERBOSE_IPI_LOGS);
    log_append_str(buffer, sizeof(buffer), &pos, " responses=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMU_ENABLE_HMI_AVAILABILITY_RESPONSES);
    log_append_str(buffer, sizeof(buffer), &pos, " bt=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMU_ENABLE_BT_REQUEST_STUB);
    log_append_str(buffer, sizeof(buffer), &pos, " heartbeat=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMU_ENABLE_HEARTBEAT);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 1);
}

static DWORD g_last_exception_code;

static int catch_startup_probe_exception(DWORD code)
{
    g_last_exception_code = code;
    return EXCEPTION_EXECUTE_HANDLER;
}

static WORD read_u16(const void *base, DWORD offset)
{
    const BYTE *bytes = (const BYTE *)base + offset;
    return (WORD)(bytes[0] | (bytes[1] << 8));
}

static void log_app_activate_response(DWORD process_id, WORD object_id, int result)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, "IPI_RESPONSE msg=RequestAppActivateEvent processId=");
    log_append_u32_hex(buffer, sizeof(buffer), &pos, process_id);
    log_append_str(buffer, sizeof(buffer), &pos, " objectId=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, object_id);
    log_append_str(buffer, sizeof(buffer), &pos, " status=");
    log_append_u32_dec(buffer, sizeof(buffer), &pos, (DWORD)result);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 1);
}

static void on_ipi_request_app_activate_event(void *self, const void *event_data)
{
    const BYTE *event_bytes;
    DWORD process_id;
    WORD object_id;
    int result = 1;

    (void)self;

    if (event_data == NULL) {
        log_line("IPI_RX_HANDLER=RequestAppActivateEvent event_data=NULL action=ignored");
        return;
    }

    event_bytes = (const BYTE *)event_data;
    process_id = event_bytes[IPI_REQUEST_APP_ACTIVATE_PROCESS_ID_OFFSET] |
                 (event_bytes[IPI_REQUEST_APP_ACTIVATE_PROCESS_ID_OFFSET + 1] << 8) |
                 (event_bytes[IPI_REQUEST_APP_ACTIVATE_PROCESS_ID_OFFSET + 2] << 16) |
                 (event_bytes[IPI_REQUEST_APP_ACTIVATE_PROCESS_ID_OFFSET + 3] << 24);
    object_id = read_u16(event_data, IPI_REQUEST_APP_ACTIVATE_OBJECT_ID_OFFSET);

    log_line_hex("HMI_AVAILABILITY_REQUEST_RECEIVED processId=", process_id);
    log_line_hex("HMI_AVAILABILITY_REQUEST_OBJECT_ID=", object_id);

    if (g_notify_app_activate_fin_event == NULL) {
        log_line("IPI_RX_ACTION=RequestAppActivateEvent missing NotifyAppActivateFinEvent");
        return;
    }

    __try {
        g_notify_app_activate_fin_event(process_id, object_id, result);
        log_app_activate_response(process_id, object_id, result);
        log_line("HMI_AVAILABILITY_RESPONSE_SENT available=0 reason=stub_ack_native_result_1");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_UnknownExtIF::NotifyAppActivateFinEvent raised exception",
                     g_last_exception_code);
    }
}

static void log_line_wide(const char *message, const WCHAR *wide)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_wide_ascii(buffer, sizeof(buffer), &pos, wide);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 1);
}

static void log_line_wide_hex(const char *message, const WCHAR *wide, DWORD value)
{
    char buffer[256];
    DWORD pos = 0;

    buffer[0] = '\0';
    log_append_prefix(buffer, sizeof(buffer), &pos);
    log_append_str(buffer, sizeof(buffer), &pos, message);
    log_append_wide_ascii(buffer, sizeof(buffer), &pos, wide);
    log_append_char(buffer, sizeof(buffer), &pos, ' ');
    log_append_u32_hex(buffer, sizeof(buffer), &pos, value);
    log_append_str(buffer, sizeof(buffer), &pos, "\r\n");
    log_emit(buffer, pos, 0);
}

static void append_wide(WCHAR *buffer, DWORD cap, DWORD *pos, const WCHAR *text)
{
    while (*text != L'\0' && *pos + 1 < cap) {
        buffer[*pos] = *text;
        (*pos)++;
        text++;
    }
    buffer[*pos] = L'\0';
}

static void append_wide_dec(WCHAR *buffer, DWORD cap, DWORD *pos, DWORD value, DWORD width)
{
    WCHAR digits[10];
    DWORD digit_count = 0;
    DWORD i;

    do {
        digits[digit_count++] = (WCHAR)(L'0' + (value % 10));
        value /= 10;
    } while (value != 0 && digit_count < 10);

    while (digit_count < width && digit_count < 10) {
        digits[digit_count++] = L'0';
    }

    for (i = 0; i < digit_count; i++) {
        if (*pos + 1 >= cap) {
            break;
        }
        buffer[*pos] = digits[digit_count - 1 - i];
        (*pos)++;
    }
    buffer[*pos] = L'\0';
}

static void make_log_path(WCHAR *buffer, DWORD cap, DWORD run_id)
{
    DWORD pos = 0;

    append_wide(buffer, cap, &pos, L"\\HDD8\\dipo-emulator-b");
    append_wide_dec(buffer, cap, &pos, DIPO_EMULATOR_BUILD, 0);
    append_wide(buffer, cap, &pos, L"-r");
    append_wide_dec(buffer, cap, &pos, run_id, 4);
    append_wide(buffer, cap, &pos, L".log");
}

static void open_log(void)
{
    DWORD run_id;

    for (run_id = 1; run_id <= DIPO_LOG_MAX_RUN; run_id++) {
        make_log_path(g_log_path, sizeof(g_log_path) / sizeof(g_log_path[0]), run_id);
        g_log_file = CreateFileW(g_log_path,
                                 GENERIC_WRITE,
                                 FILE_SHARE_READ,
                                 NULL,
                                 CREATE_NEW,
                                 FILE_ATTRIBUTE_NORMAL,
                                 NULL);
        if (g_log_file != INVALID_HANDLE_VALUE) {
            g_log_run_id = run_id;
            break;
        }
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) {
            break;
        }
    }

    if (g_log_file == INVALID_HANDLE_VALUE) {
        OutputDebugStringW(L"[dipo-emulator] failed to create log in \\HDD8\r\n");
        return;
    }

    {
        char buffer[256];
        DWORD pos = 0;

        buffer[0] = '\0';
        log_append_str(buffer, sizeof(buffer), &pos, "dipo-emulator startup log\r\nbuild=");
        log_append_u32_dec(buffer, sizeof(buffer), &pos, DIPO_EMULATOR_BUILD);
        log_append_str(buffer, sizeof(buffer), &pos, "\r\nrun=");
        log_append_u32_dec(buffer, sizeof(buffer), &pos, g_log_run_id);
        log_append_str(buffer, sizeof(buffer), &pos, "\r\npath=");
        log_append_wide_ascii(buffer, sizeof(buffer), &pos, g_log_path);
        log_append_str(buffer, sizeof(buffer), &pos, "\r\n\r\n");
        log_emit(buffer, pos, 1);
    }
}

static void close_log(void)
{
    if (g_log_file != INVALID_HANDLE_VALUE) {
        log_line("closing log");
        CloseHandle(g_log_file);
        g_log_file = INVALID_HANDLE_VALUE;
    }
}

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
        log_line_wide("missing required export: ", label);
    } else {
        log_line_wide_hex("resolved required export: ", label, (DWORD)proc);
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
    log_line("loading OEM framework DLLs");

    g_nstandard = LoadLibraryW(L"NStandardLib.dll");
    if (g_nstandard == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(NStandardLib.dll) failed\r\n");
        log_line_error("LoadLibraryW(NStandardLib.dll) failed", GetLastError());
        return 0;
    }
    log_line_hex("LoadLibraryW(NStandardLib.dll) succeeded handle=", (DWORD)g_nstandard);

    g_ndevice = LoadLibraryW(L"NDeviceLib.dll");
    if (g_ndevice == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(NDeviceLib.dll) failed\r\n");
        log_line_error("LoadLibraryW(NDeviceLib.dll) failed", GetLastError());
        return 0;
    }
    log_line_hex("LoadLibraryW(NDeviceLib.dll) succeeded handle=", (DWORD)g_ndevice);

    g_neventbase = LoadLibraryW(L"NEventBaseLib.dll");
    if (g_neventbase == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(NEventBaseLib.dll) failed\r\n");
        log_line_error("LoadLibraryW(NEventBaseLib.dll) failed", GetLastError());
        return 0;
    }
    log_line_hex("LoadLibraryW(NEventBaseLib.dll) succeeded handle=", (DWORD)g_neventbase);

    g_ipilib = LoadLibraryW(L"IPILib.dll");
    if (g_ipilib == NULL) {
        debug(L"[dipo-emulator] LoadLibraryW(IPILib.dll) failed; HMI init notification disabled\r\n");
        log_line_error("LoadLibraryW(IPILib.dll) failed; HMI init notification disabled", GetLastError());
    } else {
        log_line_hex("LoadLibraryW(IPILib.dll) succeeded handle=", (DWORD)g_ipilib);
    }

    return 1;
}

static int initialize_device_lib(void)
{
    NDeviceLibInitializer_CtorFn ctor;
    NDeviceLibInitializer_InitializeFn initialize;

    ctor = (NDeviceLibInitializer_CtorFn)resolve_required(
        g_ndevice,
        L"??0NDeviceLibInitializer@@QAA@XZ",
        L"NDeviceLibInitializer::NDeviceLibInitializer");
    initialize = (NDeviceLibInitializer_InitializeFn)resolve_required(
        g_ndevice,
        L"?Initialize@NDeviceLibInitializer@@QAAXXZ",
        L"NDeviceLibInitializer::Initialize");
    g_device_initializer_dtor = (NDeviceLibInitializer_DtorFn)resolve_required(
        g_ndevice,
        L"??1NDeviceLibInitializer@@UAA@XZ",
        L"NDeviceLibInitializer::~NDeviceLibInitializer");

    if (ctor == NULL || initialize == NULL || g_device_initializer_dtor == NULL) {
        return 0;
    }

    log_checkpoint("BEFORE NDeviceLibInitializer constructor");
    ctor(g_device_initializer);
    g_device_initializer_constructed = 1;
    log_checkpoint("AFTER NDeviceLibInitializer constructor");

    /*
     * Original DiPO calls this before constructing its DiPOAppEventHandler.
     * It signals the process StartEvent and waits for the device-lib startup gate.
     */
    log_checkpoint("BEFORE NDeviceLibInitializer::Initialize");
    initialize(g_device_initializer);
    log_checkpoint("AFTER NDeviceLibInitializer::Initialize");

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
        log_line_hex("calling NAppInstance::SetHandle instance=", (DWORD)instance);
        set_handle(instance);
        log_line("NAppInstance::SetHandle returned");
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

    log_checkpoint("BEFORE NProcSyncObject constructor");
    ctor(g_sync_object);
    g_sync_constructed = 1;
    log_checkpoint("AFTER NProcSyncObject constructor");

    log_checkpoint("BEFORE NProcSyncObject::Create(DiPO)");
    if (create(g_sync_object, L"DiPO") != 1) {
        debug(L"[dipo-emulator] NProcSyncObject::Create(DiPO) failed\r\n");
        log_line("NProcSyncObject::Create(DiPO) failed");
        return 0;
    }
    log_checkpoint("AFTER NProcSyncObject::Create(DiPO) succeeded");

    log_checkpoint("BEFORE NProcSyncObject::SynchronizeStart(DiPO, 100ms)");
    if (synchronize_start(g_sync_object, 0x64) != 1) {
        debug(L"[dipo-emulator] NProcSyncObject::SynchronizeStart(DiPO) failed\r\n");
        log_line("NProcSyncObject::SynchronizeStart(DiPO) failed");
        return 0;
    }
    g_sync_acquired = 1;
    log_checkpoint("AFTER NProcSyncObject::SynchronizeStart(DiPO) succeeded");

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
    log_checkpoint("BEFORE NEventHandler constructor mode=0");
    ctor(g_event_handler, 0);
    g_event_handler_constructed = 1;
    log_checkpoint("AFTER NEventHandler constructor mode=0");
    log_checkpoint("BEFORE NEventHandler::Initialize");
    initialize(g_event_handler);
    log_checkpoint("AFTER NEventHandler::Initialize");

    /*
     * Initialize normally fills this from NSystemInfoLib's MainThread(DIPO.EXE)
     * table entry.  If process-name case or table lookup fails, keep the known
     * DiPO interval so EventWaitLoop still calls RegisterProcSanityCheck(0x1e).
     */
    interval = read_u32(g_event_handler, NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET);
    log_line_hex("NEventHandler process sanity interval after Initialize=", interval);
    if (interval == 0) {
        debug(L"[dipo-emulator] process sanity interval fallback: 0x1e\r\n");
        log_line("process sanity interval is zero; applying DiPO fallback 0x1e");
        write_u32(g_event_handler,
                  NEVENT_HANDLER_PROC_SANITY_INTERVAL_OFFSET,
                  DIPO_PROC_SANITY_INTERVAL);
        log_line_hex("NEventHandler process sanity interval after fallback=", DIPO_PROC_SANITY_INTERVAL);
    }

    return 1;
}

static int create_ipi_unknown_request_receiver(void)
{
#if DIPO_EMU_ENABLE_HMI_AVAILABILITY_RESPONSES
    IPI_UnknownRequestEventReceiver_CtorFn ctor;
    DWORD *native_vtable;
    int i;

    if (g_ipilib == NULL) {
        log_line("skipping IPI_UnknownRequestEventReceiver because IPILib.dll is not loaded");
        return 1;
    }

    log_checkpoint("IPI_UNKNOWN_REQUEST_RECEIVER_INIT_ENTER");
    ctor = (IPI_UnknownRequestEventReceiver_CtorFn)GetProcAddressW(
        g_ipilib,
        L"??0IPI_UnknownRequestEventReceiver@@QAA@XZ");
    g_ipi_unknown_request_receiver_dtor =
        (IPI_UnknownRequestEventReceiver_DtorFn)GetProcAddressW(
            g_ipilib,
            L"??1IPI_UnknownRequestEventReceiver@@UAA@XZ");
    g_notify_app_activate_fin_event =
        (IPI_UnknownExtIF_NotifyAppActivateFinEventFn)GetProcAddressW(
            g_ipilib,
            L"?NotifyAppActivateFinEvent@IPI_UnknownExtIF@@SAXKGW4IPI_APP_ACTIVATE_RESULT@@@Z");

    if (ctor == NULL ||
        g_ipi_unknown_request_receiver_dtor == NULL ||
        g_notify_app_activate_fin_event == NULL) {
        log_line_hex("IPI_UnknownRequestEventReceiver ctor=", (DWORD)ctor);
        log_line_hex("IPI_UnknownRequestEventReceiver dtor=", (DWORD)g_ipi_unknown_request_receiver_dtor);
        log_line_hex("IPI_UnknownExtIF::NotifyAppActivateFinEvent=", (DWORD)g_notify_app_activate_fin_event);
        log_line("IPI_UNKNOWN_REQUEST_RECEIVER_RESULT=fail missing_export");
        return 0;
    }

    log_line_hex("resolved optional IPI_UnknownRequestEventReceiver ctor=", (DWORD)ctor);
    log_line_hex("resolved optional IPI_UnknownExtIF::NotifyAppActivateFinEvent=",
                 (DWORD)g_notify_app_activate_fin_event);

    __try {
        ctor(g_ipi_unknown_request_receiver);
        g_ipi_unknown_request_receiver_constructed = 1;
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_UnknownRequestEventReceiver constructor raised exception",
                     g_last_exception_code);
        log_line("IPI_UNKNOWN_REQUEST_RECEIVER_RESULT=fail ctor_exception");
        return 0;
    }

    native_vtable = *(DWORD **)g_ipi_unknown_request_receiver;
    if (native_vtable == NULL) {
        log_line("IPI_UNKNOWN_REQUEST_RECEIVER_RESULT=fail null_vtable");
        return 0;
    }

    for (i = 0; i < IPI_UNKNOWN_REQUEST_VTABLE_ENTRIES; i++) {
        g_ipi_unknown_request_vtable[i] = native_vtable[i];
    }
    g_ipi_unknown_request_vtable[IPI_UNKNOWN_REQUEST_APP_ACTIVATE_SLOT] =
        (DWORD)on_ipi_request_app_activate_event;
    *(DWORD **)g_ipi_unknown_request_receiver = g_ipi_unknown_request_vtable;

    log_line_hex("IPI_UNKNOWN_REQUEST_RECEIVER_NATIVE_VTABLE=", (DWORD)native_vtable);
    log_line_hex("IPI_UNKNOWN_REQUEST_RECEIVER_SHIM_VTABLE=", (DWORD)g_ipi_unknown_request_vtable);
    log_line_hex("IPI_UNKNOWN_REQUEST_RECEIVER_APP_ACTIVATE_SLOT=",
                 IPI_UNKNOWN_REQUEST_APP_ACTIVATE_SLOT);
    log_line("IPI_UNKNOWN_REQUEST_RECEIVER_RESULT=success");
    return 1;
#else
    log_line("skipping IPI_UnknownRequestEventReceiver; responses feature flag disabled");
    return 1;
#endif
}

static int create_ipi_external_interface(void)
{
#if DIPO_ENABLE_IPI_EXTERNAL_INTERFACE
    IPI_ExternalInterface_CtorFn ctor;
    IPI_ExternalInterface_InitializeFn initialize;
    IPI_ExternalInterface_NotifyEventHandlerFn notify_event_handler;
    IPI_ExternalInterface_StartMsgWaitFn start_msg_wait;
    IPI_UnknownExtIF_CtorFn unknown_extif_ctor;
    IPI_DiPOExtIF_CtorFn dipo_extif_ctor;

    if (g_ipilib == NULL) {
        log_line("skipping IPI_ExternalInterface setup because IPILib.dll is not loaded");
        return 1;
    }

    log_checkpoint("IPI_EXTIF_INIT_ENTER");
    log_line("IPI_EXTIF_START interface=IPI_DiPOExtIF");
    log_line_hex("DIPO_ENABLE_IPI_EXTERNAL_INTERFACE=", DIPO_ENABLE_IPI_EXTERNAL_INTERFACE);
    log_line_hex("DIPO_ENABLE_IPI_MSG_WAIT=", DIPO_ENABLE_IPI_MSG_WAIT);
    log_line_hex("g_ipi_external_interface size=", IPI_EXTERNAL_INTERFACE_SIZE);

    ctor = (IPI_ExternalInterface_CtorFn)resolve_required(
        g_ipilib,
        L"??0IPI_ExternalInterface@@QAA@HH@Z",
        L"IPI_ExternalInterface::IPI_ExternalInterface");
    initialize = (IPI_ExternalInterface_InitializeFn)resolve_required(
        g_ipilib,
        L"?Initialize@IPI_ExternalInterface@@UAAXXZ",
        L"IPI_ExternalInterface::Initialize");
    notify_event_handler = (IPI_ExternalInterface_NotifyEventHandlerFn)resolve_required(
        g_ipilib,
        L"?NotifyEventHandler@IPI_ExternalInterface@@UAAXPAVNEventHandler@@@Z",
        L"IPI_ExternalInterface::NotifyEventHandler");
    start_msg_wait = (IPI_ExternalInterface_StartMsgWaitFn)resolve_required(
        g_ipilib,
        L"?StartMsgWait@IPI_ExternalInterface@@UAAXPB_W@Z",
        L"IPI_ExternalInterface::StartMsgWait");
    unknown_extif_ctor = (IPI_UnknownExtIF_CtorFn)resolve_required(
        g_ipilib,
        L"??0IPI_UnknownExtIF@@IAA@XZ",
        L"IPI_UnknownExtIF::IPI_UnknownExtIF");
    dipo_extif_ctor = (IPI_DiPOExtIF_CtorFn)resolve_required(
        g_ipilib,
        L"??0IPI_DiPOExtIF@@IAA@XZ",
        L"IPI_DiPOExtIF::IPI_DiPOExtIF");
    g_ipi_external_quit_wait = (IPI_ExternalInterface_QuitWaitFn)resolve_required(
        g_ipilib,
        L"?QuitWait@IPI_ExternalInterface@@UAAXXZ",
        L"IPI_ExternalInterface::QuitWait");
    g_ipi_external_dtor = (IPI_ExternalInterface_DtorFn)resolve_required(
        g_ipilib,
        L"??1IPI_ExternalInterface@@UAA@XZ",
        L"IPI_ExternalInterface::~IPI_ExternalInterface");

    if (ctor == NULL ||
        initialize == NULL ||
        notify_event_handler == NULL ||
        start_msg_wait == NULL ||
        unknown_extif_ctor == NULL ||
        dipo_extif_ctor == NULL ||
        g_ipi_external_quit_wait == NULL ||
        g_ipi_external_dtor == NULL) {
        return 0;
    }

    /*
     * Original DiPO constructs ExternalInterface as:
     *   IPI_ExternalInterface(this, 0x8000, 0x2000)
     * before any IPI_* singleton request.  The base constructor sets
     * IPI_ExternalInterface::m_pInstance, which IPILib statics require.
     */
    log_checkpoint("BEFORE IPI_ExternalInterface constructor rx=0x8000 tx=0x2000");
    __try {
        ctor(g_ipi_external_interface, 0x8000, 0x2000);
        g_ipi_external_constructed = 1;
        log_line("IPI_EXTIF_OBJECT_CREATED=1");
        log_checkpoint("AFTER IPI_ExternalInterface constructor");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_ExternalInterface constructor raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_OBJECT_CREATED=0");
        log_line("IPI_EXTIF_RESULT=fail stage=ctor");
        return 0;
    }

    log_checkpoint("BEFORE IPI_UnknownExtIF constructor offset=0x270");
    __try {
        unknown_extif_ctor(g_ipi_external_interface + IPI_UNKNOWN_EXTIF_OFFSET);
        g_ipi_unknown_extif_constructed = 1;
        log_checkpoint("AFTER IPI_UnknownExtIF constructor");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_UnknownExtIF constructor raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_RESULT=fail stage=unknown_extif_ctor");
        return 0;
    }

    log_checkpoint("BEFORE IPI_DiPOExtIF constructor offset=0x288");
    __try {
        dipo_extif_ctor(g_ipi_external_interface + IPI_DIPO_EXTIF_OFFSET);
        g_ipi_dipo_extif_constructed = 1;
        log_checkpoint("AFTER IPI_DiPOExtIF constructor");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_DiPOExtIF constructor raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_RESULT=fail stage=dipo_extif_ctor");
        return 0;
    }

    log_checkpoint("BEFORE IPI_ExternalInterface::Initialize");
    __try {
        initialize(g_ipi_external_interface);
        g_ipi_external_initialized = 1;
        log_checkpoint("AFTER IPI_ExternalInterface::Initialize");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_ExternalInterface::Initialize raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_RESULT=fail stage=initialize");
        return 0;
    }

    log_checkpoint("BEFORE IPI_ExternalInterface::NotifyEventHandler");
    __try {
        notify_event_handler(g_ipi_external_interface, g_event_handler);
        log_checkpoint("AFTER IPI_ExternalInterface::NotifyEventHandler");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_ExternalInterface::NotifyEventHandler raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_RESULT=fail stage=notify_event_handler");
        return 0;
    }

#if DIPO_ENABLE_IPI_MSG_WAIT
    log_checkpoint("IPI_EXTIF_STARTMSGWAIT_ENTER");
    log_checkpoint("BEFORE IPI_ExternalInterface::StartMsgWait(IPI_DiPOExtIF)");
    __try {
        start_msg_wait(g_ipi_external_interface, L"IPI_DiPOExtIF");
        g_ipi_msg_wait_started = 1;
        log_line("IPI_EXTIF_STARTMSGWAIT_RESULT=success code=0");
        log_line("IPI_EXTIF_THREAD_STARTED=1");
        log_line("IPI_EXTIF_READY=1");
        log_checkpoint("AFTER IPI_ExternalInterface::StartMsgWait(IPI_DiPOExtIF)");
    } __except (catch_startup_probe_exception(GetExceptionCode())) {
        log_line_hex("IPI_ExternalInterface::StartMsgWait raised exception", g_last_exception_code);
        log_line("IPI_EXTIF_STARTMSGWAIT_RESULT=fail exception");
        log_line("IPI_EXTIF_THREAD_STARTED=0");
        log_line("IPI_EXTIF_READY=0");
        log_line("continuing without IPI message wait so DiPO watchdog path remains alive");
    }
#else
    (void)start_msg_wait;
    log_checkpoint("skipping IPI_ExternalInterface::StartMsgWait; DiPO ExtIF subclass not emulated yet");
    log_line("IPI_EXTIF_STARTMSGWAIT_RESULT=disabled");
    log_line("IPI_EXTIF_THREAD_STARTED=0");
    log_line("IPI_EXTIF_READY=0");
#endif

    log_line("IPI_EXTIF_RESULT=success");
    return 1;
#else
    log_line("skipping IPI_ExternalInterface setup; build flag disabled");
    return 1;
#endif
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

    log_checkpoint("BEFORE NThreadSystem constructor");
    ctor(g_thread_system);
    g_thread_constructed = 1;
    log_checkpoint("AFTER NThreadSystem constructor");

    /*
     * Original DiPO does both immediately before entering the event loop:
     *   NThreadSystem::StartSanityCheck(&thread_system, 0)
     *   NThreadSystem::StartThreadPerformanceCheck(&thread_system)
     *
     * NEventWatcher.exe starts NThreadMonitor, so this updater is needed in
     * addition to NEventBase process-sanity replies.
     */
    log_checkpoint("BEFORE NThreadSystem::StartSanityCheck(0)");
    start_sanity(g_thread_system, 0);
    g_thread_sanity_started = 1;
    log_checkpoint("AFTER NThreadSystem::StartSanityCheck(0)");
    log_checkpoint("BEFORE NThreadSystem::StartThreadPerformanceCheck");
    start_performance(g_thread_system);
    g_thread_performance_started = 1;
    log_checkpoint("AFTER NThreadSystem::StartThreadPerformanceCheck");

    return 1;
}

static void notify_hmi_startup_complete(void)
{
#if DIPO_ENABLE_BT_INFO_REQUEST
    IPI_BT_RequestGetBluetoothInfoFn request_bt_info;
#endif
#if DIPO_ENABLE_HMI_NOTIFY_INI_FIN
    IPI_HMIManager_NotifyIniFinFn notify_ini_fin;
#endif
#if DIPO_ENABLE_BT_INFO_REQUEST || DIPO_ENABLE_HMI_NOTIFY_INI_FIN
    int result;
#endif

    if (g_ipilib == NULL) {
        log_line("skipping HMI startup notifications because IPILib.dll is not loaded");
        return;
    }

    log_line_hex("DIPO_ENABLE_BT_INFO_REQUEST=", DIPO_ENABLE_BT_INFO_REQUEST);
    log_line_hex("DIPO_ENABLE_HMI_NOTIFY_INI_FIN=", DIPO_ENABLE_HMI_NOTIFY_INI_FIN);
    log_line("IPI_BT stays disabled until DiPO BT reply receiver path is emulated; HMI NotifyIniFin may run after IPI_ExternalInterface setup");

#if DIPO_ENABLE_BT_INFO_REQUEST
    log_line("resolving optional IPI_BT::RequestGetBluetoothInfo");
    request_bt_info = (IPI_BT_RequestGetBluetoothInfoFn)GetProcAddressW(
        g_ipilib,
        L"?RequestGetBluetoothInfo@IPI_BT@@SA?AW4IPI_RESULT@@XZ");
    if (request_bt_info != NULL) {
        log_line_hex("resolved optional IPI_BT::RequestGetBluetoothInfo=", (DWORD)request_bt_info);
        log_line("calling IPI_BT::RequestGetBluetoothInfo");
        __try {
            result = request_bt_info();
            log_line_result("IPI_BT::RequestGetBluetoothInfo returned", result);
            if (result != 0) {
                debug(L"[dipo-emulator] IPI_BT::RequestGetBluetoothInfo returned non-zero\r\n");
            }
        } __except (catch_startup_probe_exception(GetExceptionCode())) {
            log_line_hex("IPI_BT::RequestGetBluetoothInfo raised exception", g_last_exception_code);
        }
    } else {
        debug(L"[dipo-emulator] missing optional export: IPI_BT::RequestGetBluetoothInfo\r\n");
        log_line_error("missing optional export: IPI_BT::RequestGetBluetoothInfo", GetLastError());
    }
#else
    log_checkpoint("skipping IPI_BT::RequestGetBluetoothInfo; it data-aborts without DiPO IPI_ExternalInterface");
#endif

#if DIPO_ENABLE_HMI_NOTIFY_INI_FIN
    log_line("resolving optional IPI_HMIManager::NotifyIniFin");
    notify_ini_fin = (IPI_HMIManager_NotifyIniFinFn)GetProcAddressW(
        g_ipilib,
        L"?NotifyIniFin@IPI_HMIManager@@SA?AW4IPI_RESULT@@J@Z");
    if (notify_ini_fin != NULL) {
        log_line_hex("resolved optional IPI_HMIManager::NotifyIniFin=", (DWORD)notify_ini_fin);
        log_line("calling IPI_HMIManager::NotifyIniFin(0x23)");
        __try {
            result = notify_ini_fin(0x23);
            log_line_result("IPI_HMIManager::NotifyIniFin(0x23) returned", result);
            if (result != 0) {
                debug(L"[dipo-emulator] IPI_HMIManager::NotifyIniFin(0x23) returned non-zero\r\n");
            }
        } __except (catch_startup_probe_exception(GetExceptionCode())) {
            log_line_hex("IPI_HMIManager::NotifyIniFin(0x23) raised exception", g_last_exception_code);
        }
    } else {
        debug(L"[dipo-emulator] missing optional export: IPI_HMIManager::NotifyIniFin\r\n");
        log_line_error("missing optional export: IPI_HMIManager::NotifyIniFin", GetLastError());
    }
#else
    log_checkpoint("skipping IPI_HMIManager::NotifyIniFin(0x23); build flag disabled");
#endif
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
    log_checkpoint("DIPO_EMU_MAIN_LOOP_ENTER");
    log_checkpoint("BEFORE NEventHandler::EventWaitLoop");
    event_wait_loop(g_event_handler);
    debug(L"[dipo-emulator] NEventHandler::EventWaitLoop exited\r\n");
    log_checkpoint("AFTER NEventHandler::EventWaitLoop exited");

    return 1;
}

static void cleanup(void)
{
    log_line("cleanup begin");

    if (g_thread_sanity_started && g_thread_stop_sanity != NULL) {
        log_line("calling NThreadSystem::StopSanityCheck");
        g_thread_stop_sanity(g_thread_system);
        g_thread_sanity_started = 0;
        log_line("NThreadSystem::StopSanityCheck returned");
    }
    g_thread_stop_sanity = NULL;

    if (g_thread_performance_started && g_thread_stop_performance != NULL) {
        log_line("calling NThreadSystem::StopThreadPerformanceCheck");
        g_thread_stop_performance(g_thread_system);
        g_thread_performance_started = 0;
        log_line("NThreadSystem::StopThreadPerformanceCheck returned");
    }
    g_thread_stop_performance = NULL;

    if (g_thread_constructed && g_thread_dtor != NULL) {
        log_line("calling NThreadSystem destructor");
        g_thread_dtor(g_thread_system);
        g_thread_constructed = 0;
        log_line("NThreadSystem destructor returned");
    }
    g_thread_dtor = NULL;

    if (g_ipi_msg_wait_started && g_ipi_external_quit_wait != NULL) {
        log_line("calling IPI_ExternalInterface::QuitWait");
        g_ipi_external_quit_wait(g_ipi_external_interface);
        g_ipi_msg_wait_started = 0;
        log_line("IPI_ExternalInterface::QuitWait returned");
    }
    g_ipi_external_quit_wait = NULL;

    if (g_ipi_external_constructed && g_ipi_external_dtor != NULL) {
        log_line("calling IPI_ExternalInterface destructor");
        g_ipi_external_dtor(g_ipi_external_interface);
        g_ipi_external_constructed = 0;
        g_ipi_external_initialized = 0;
        log_line("IPI_ExternalInterface destructor returned");
    }
    g_ipi_external_dtor = NULL;

    if (g_ipi_unknown_request_receiver_constructed &&
        g_ipi_unknown_request_receiver_dtor != NULL) {
        log_line("calling IPI_UnknownRequestEventReceiver destructor");
        g_ipi_unknown_request_receiver_dtor(g_ipi_unknown_request_receiver);
        g_ipi_unknown_request_receiver_constructed = 0;
        log_line("IPI_UnknownRequestEventReceiver destructor returned");
    }
    g_ipi_unknown_request_receiver_dtor = NULL;
    g_notify_app_activate_fin_event = NULL;

    if (g_event_handler_constructed && g_event_handler_dtor != NULL) {
        log_line("calling NEventHandler destructor");
        g_event_handler_dtor(g_event_handler);
        g_event_handler_constructed = 0;
        log_line("NEventHandler destructor returned");
    }
    g_event_handler_dtor = NULL;

    if (g_device_initializer_constructed && g_device_initializer_dtor != NULL) {
        log_line("calling NDeviceLibInitializer destructor");
        g_device_initializer_dtor(g_device_initializer);
        g_device_initializer_constructed = 0;
        log_line("NDeviceLibInitializer destructor returned");
    }
    g_device_initializer_dtor = NULL;

    if (g_sync_acquired && g_sync_end != NULL) {
        log_line("calling NProcSyncObject::SynchronizeEnd");
        g_sync_end(g_sync_object);
        g_sync_acquired = 0;
        log_line("NProcSyncObject::SynchronizeEnd returned");
    }
    g_sync_end = NULL;

    if (g_sync_constructed && g_sync_dtor != NULL) {
        log_line("calling NProcSyncObject destructor");
        g_sync_dtor(g_sync_object);
        g_sync_constructed = 0;
        log_line("NProcSyncObject destructor returned");
    }
    g_sync_dtor = NULL;

    if (g_ipilib != NULL) {
        log_line("FreeLibrary(IPILib.dll)");
        FreeLibrary(g_ipilib);
        g_ipilib = NULL;
    }

    if (g_neventbase != NULL) {
        log_line("FreeLibrary(NEventBaseLib.dll)");
        FreeLibrary(g_neventbase);
        g_neventbase = NULL;
    }

    if (g_ndevice != NULL) {
        log_line("FreeLibrary(NDeviceLib.dll)");
        FreeLibrary(g_ndevice);
        g_ndevice = NULL;
    }

    if (g_nstandard != NULL) {
        log_line("FreeLibrary(NStandardLib.dll)");
        FreeLibrary(g_nstandard);
        g_nstandard = NULL;
    }

    log_line("cleanup end");
    close_log();
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPWSTR command_line, int show)
{
    (void)previous;
    (void)command_line;
    (void)show;

    open_log();
    log_line("DIPO_EMU_START");
    log_line_hex("DIPO_EMU_VERSION=", DIPO_EMULATOR_BUILD);
    log_emu_features();
    log_line("WinMain entered");
    log_line_hex("HINSTANCE=", (DWORD)instance);
    log_line_hex("previous HINSTANCE=", (DWORD)previous);
    log_line_hex("command_line pointer=", (DWORD)command_line);
    log_line_result("show argument", show);
    log_line_hex("g_sync_object size=", NPROC_SYNC_OBJECT_SIZE);
    log_line_hex("g_device_initializer size=", NDEVICE_LIB_INITIALIZER_SIZE);
    log_line_hex("g_event_handler size=", NEVENT_HANDLER_SIZE);
    log_line_hex("g_thread_system size=", NTHREAD_SYSTEM_SIZE);
    log_line_hex("g_ipi_external_interface size=", IPI_EXTERNAL_INTERFACE_SIZE);
    log_line_hex("g_ipi_unknown_request_receiver size=", IPI_UNKNOWN_REQUEST_EVENT_RECEIVER_SIZE);

    debug(L"[dipo-emulator] starting OEM event-base stub\r\n");

    if (!load_framework()) {
        log_line("WinMain returning 1: load_framework failed");
        close_log();
        return 1;
    }

    set_app_instance(instance);

    if (!create_dipo_singleton()) {
        log_line("WinMain returning 2: create_dipo_singleton failed");
        cleanup();
        return 2;
    }

    if (!initialize_device_lib()) {
        log_line("WinMain returning 6: initialize_device_lib failed");
        cleanup();
        return 6;
    }

    if (!create_event_handler()) {
        log_line("WinMain returning 3: create_event_handler failed");
        cleanup();
        return 3;
    }

    if (!create_ipi_unknown_request_receiver()) {
        log_line("WinMain returning 8: create_ipi_unknown_request_receiver failed");
        cleanup();
        return 8;
    }

    if (!create_ipi_external_interface()) {
        log_line("WinMain returning 7: create_ipi_external_interface failed");
        cleanup();
        return 7;
    }

    if (!start_thread_system()) {
        log_line("WinMain returning 4: start_thread_system failed");
        cleanup();
        return 4;
    }

    notify_hmi_startup_complete();

    if (!run_event_loop()) {
        log_line("WinMain returning 5: run_event_loop failed");
        cleanup();
        return 5;
    }

    log_line("EventWaitLoop returned normally; cleanup then enter keepalive Sleep loop");
    cleanup();

    /*
     * EventWaitLoop should not return during normal operation.  If it does,
     * stay alive rather than quickly creating a process-death condition.
     */
    for (;;) {
        Sleep(1000);
    }
}
