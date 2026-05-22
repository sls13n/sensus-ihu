#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

#include "hardware_h264_graph.h"
#include "nvideo_plane_control.h"

#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

#ifndef DIPO_PROXY_MAX_FRAME_BYTES
#define DIPO_PROXY_MAX_FRAME_BYTES (2UL * 1024UL * 1024UL)
#endif

#ifndef DIPO_PROXY_CARPLAY_WIDTH
#define DIPO_PROXY_CARPLAY_WIDTH 758UL
#endif

#ifndef DIPO_PROXY_CARPLAY_HEIGHT
#define DIPO_PROXY_CARPLAY_HEIGHT 828UL
#endif

#ifndef DIPO_PROXY_CARPLAY_PHYSICAL_WIDTH
#define DIPO_PROXY_CARPLAY_PHYSICAL_WIDTH 379UL
#endif

#ifndef DIPO_PROXY_CARPLAY_PHYSICAL_HEIGHT
#define DIPO_PROXY_CARPLAY_PHYSICAL_HEIGHT 414UL
#endif

#ifndef DIPO_PROXY_PLAYER_X
#define DIPO_PROXY_PLAYER_X 2UL
#endif

#ifndef DIPO_PROXY_PLAYER_Y
#define DIPO_PROXY_PLAYER_Y 80UL
#endif

#ifndef DIPO_PROXY_PLAYER_WIDTH
#define DIPO_PROXY_PLAYER_WIDTH 758UL
#endif

#ifndef DIPO_PROXY_PLAYER_HEIGHT
#define DIPO_PROXY_PLAYER_HEIGHT 828UL
#endif

#ifndef DIPO_PROXY_FORWARD_NATIVE_H264
#define DIPO_PROXY_FORWARD_NATIVE_H264 0
#endif

#ifndef DIPO_PROXY_ACTIVATE_NVIDEO_PLANE
#define DIPO_PROXY_ACTIVATE_NVIDEO_PLANE 1
#endif

#ifndef DIPO_PROXY_STICKY_NVIDEO_PLANE
#define DIPO_PROXY_STICKY_NVIDEO_PLANE 1
#endif

#ifndef DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES
#define DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES 60
#endif

#ifndef DIPO_PROXY_PLAYER_TIMEOUT_MS
#define DIPO_PROXY_PLAYER_TIMEOUT_MS 18000UL
#endif

#ifndef DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK
#define DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK 1
#endif

#ifndef DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS
#define DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS 500UL
#endif

#ifndef DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK
#define DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK 1
#endif

#ifndef DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS
#define DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS 1200UL
#endif

#ifndef DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START
#define DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START 0
#endif

#ifndef DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES
#define DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES 1
#endif

#ifndef DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS
#define DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS 2500UL
#endif

#ifndef DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN
#define DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN 0
#endif

#ifndef DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS
#define DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS 5000UL
#endif

#ifndef DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND
#define DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND 1
#endif

#ifndef DIPO_PROXY_OWNED_SESSION_SHIM
#define DIPO_PROXY_OWNED_SESSION_SHIM 1
#endif

#ifndef DIPO_PROXY_DIPO_IMAGE_BASE
#define DIPO_PROXY_DIPO_IMAGE_BASE 0x10000UL
#endif

#ifndef DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA
#define DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA 0x1f51cUL
#endif

typedef unsigned char u8;
typedef unsigned long u32;

typedef int (*RealInitializeFn)(void *platform,
                                void *callbacks,
                                void *context,
                                void **out_handle,
                                u32 log_level);
typedef int (*RealTerminateFn)(void **handle);
typedef int (*RealStream3Fn)(void *handle, void *context, u32 state);
typedef int (*RealStream5Fn)(void *handle, void *context, u32 state,
                             void *arg3, void *arg4);
typedef int (*RealVidEventFn)(void *event_data);
typedef int (*DipoHmiNotifyFn)(void *handle, u32 event);
typedef int (*DipoForceKeyframeFn)(void *handle);
typedef int (*DipoRequestUiFn)(void *handle, const char *url);
typedef int (*DipoH264Callback)(void *handle,
                                void *context,
                                const u8 *data,
                                u32 length,
                                u32 pts_low,
                                u32 pts_high);
typedef void (*DipoNotifyVideoSetupFinFn)(void);

typedef struct DipoClientHandlePatchView {
    u8 reserved_00[0x40];
    void *callbacks_copy;
} DipoClientHandlePatchView;

typedef struct DipoCallbackTablePatchView {
    u8 reserved_00[0x10];
    DipoH264Callback h264_cb;
} DipoCallbackTablePatchView;

typedef struct FrameStats {
    u32 nal_count;
    u32 first_nal_type;
    u32 last_nal_type;
    u32 have_sps;
    u32 have_pps;
    u32 have_idr;
    u32 have_slice;
    u32 zero_count;
    u32 ff_count;
    u32 transitions;
    u32 min_byte;
    u32 max_byte;
    u32 valid_avcc;
} FrameStats;

static HINSTANCE g_instance;
static CRITICAL_SECTION g_lock;
static int g_lock_ready;
static HANDLE g_log = INVALID_HANDLE_VALUE;

static HMODULE g_real_adapter;
static HMODULE g_dipo_client;
static RealInitializeFn g_real_initialize;
static RealTerminateFn g_real_terminate;
static RealStream3Fn g_real_ui_stream;
static RealStream5Fn g_real_audio_input;
static RealStream5Fn g_real_audio_output;
static RealVidEventFn g_real_vid_status;
static RealVidEventFn g_real_vid_error;
static DipoHmiNotifyFn g_dipo_hmi_notify;
static DipoForceKeyframeFn g_dipo_force_keyframe;
static DipoRequestUiFn g_dipo_request_ui;
static DipoNotifyVideoSetupFinFn g_dipo_notify_video_setup_fin;
static int g_dipo_notify_video_setup_fin_resolved;
static ULONG_PTR g_dipo_module_base;

static void *g_dipo_handle;
static DipoH264Callback g_original_h264_cb;
static HardwareH264Graph *g_graph;
static volatile LONG g_h264_callbacks;
static volatile LONG g_h264_push_failures;
static volatile LONG g_graph_timeout_generation;
static volatile LONG g_keyframe_generation;
static volatile LONG g_request_ui_kick_pending;
static volatile LONG g_request_ui_kick_count;
static volatile LONG g_auth_video_start_pending;
static volatile LONG g_auth_video_start_count;
static volatile LONG g_hmi_notify_watchdog_pending;
static volatile LONG g_hmi_notify_start_count;
static u32 g_stream_width = DIPO_PROXY_CARPLAY_WIDTH;
static u32 g_stream_height = DIPO_PROXY_CARPLAY_HEIGHT;
static u32 g_stream_physical_width = DIPO_PROXY_CARPLAY_PHYSICAL_WIDTH;
static u32 g_stream_physical_height = DIPO_PROXY_CARPLAY_PHYSICAL_HEIGHT;
static int g_nvideo_plane_active;
static const WCHAR g_manual_arm_flag_path[] = L"\\Temp\\dipo_manual_start.flag";

static void close_graph_locked_force(int force);
static int open_graph_locked(void);
static void schedule_request_ui_kick(const char *reason);
static void schedule_auth_video_start(const char *reason);
static void schedule_hmi_notify_if_no_frames(void *handle, const char *reason);
static void force_auth_video_start(const char *reason);

static int manual_arm_is_set(void);
static void manual_arm_clear(const char *reason);

static void proxy_log_open(void)
{
    if (g_log != INVALID_HANDLE_VALUE) {
        return;
    }
    g_log = CreateFileW(L"\\Temp\\dipo-adapter-proxy.log",
                        GENERIC_WRITE,
                        FILE_SHARE_READ,
                        NULL,
                        CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL,
                        NULL);
}

static void proxy_log(const char *fmt, ...)
{
    char buffer[768];
    DWORD written;
    int n;
    va_list ap;

    proxy_log_open();
    if (g_log == INVALID_HANDLE_VALUE) {
        return;
    }

    va_start(ap, fmt);
    n = _vsnprintf(buffer, sizeof(buffer) - 3, fmt, ap);
    va_end(ap);
    if (n < 0 || (unsigned)n > sizeof(buffer) - 3) {
        n = sizeof(buffer) - 3;
    }
    buffer[n++] = '\r';
    buffer[n++] = '\n';
    buffer[n] = '\0';
    WriteFile(g_log, buffer, (DWORD)n, &written, NULL);
    FlushFileBuffers(g_log);
}

static int manual_arm_is_set(void)
{
    DWORD attrs = GetFileAttributesW(g_manual_arm_flag_path);
    return attrs != INVALID_FILE_ATTRIBUTES &&
           (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static void manual_arm_clear(const char *reason)
{
    if (DeleteFileW(g_manual_arm_flag_path)) {
        proxy_log("manual arm cleared reason=%s path=%S",
                  reason ? reason : "",
                  g_manual_arm_flag_path);
    } else {
        DWORD gle = GetLastError();
        if (gle == ERROR_FILE_NOT_FOUND || gle == ERROR_PATH_NOT_FOUND) {
            proxy_log("manual arm already absent reason=%s path=%S",
                      reason ? reason : "",
                      g_manual_arm_flag_path);
        } else {
            proxy_log("WARN manual arm clear failed reason=%s path=%S gle=%lu",
                      reason ? reason : "",
                      g_manual_arm_flag_path,
                      gle);
        }
    }
}

static void copy_wide_bounded(WCHAR *dst, const WCHAR *src, DWORD cap)
{
    DWORD i = 0;

    if (dst == NULL || cap == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = L'\0';
        return;
    }
    while (i + 1 < cap && src[i] != L'\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = L'\0';
}

static void append_path_component(WCHAR *path, DWORD cap, const WCHAR *name)
{
    DWORD len;

    if (path == NULL || name == NULL || cap == 0) {
        return;
    }

    len = lstrlenW(path);
    while (len > 0 && path[len - 1] != L'\\' && path[len - 1] != L'/') {
        path[len - 1] = L'\0';
        len--;
    }
    if (len == 0 || len >= cap) {
        copy_wide_bounded(path, name, cap);
        return;
    }
    copy_wide_bounded(path + len, name, cap - len);
}

static FARPROC resolve_real_export(const WCHAR *name)
{
    FARPROC proc;

    if (g_real_adapter == NULL || name == NULL) {
        return NULL;
    }
    proc = GetProcAddressW(g_real_adapter, name);
    proxy_log("resolve real export %S -> %p gle=%lu", name, proc, GetLastError());
    return proc;
}

static int load_real_adapter(void)
{
    WCHAR path[MAX_PATH];

    if (g_real_adapter != NULL) {
        return 1;
    }

    proxy_log_open();
    proxy_log("DIPO_PROXY_START build=20260522-owned-session-shim owned_session_shim=%d forward_native=%d sticky_nvideo=%d refresh_frames=%lu player_timeout_ms=%lu manual_arm=%d auth_done_ui_kick=%d ui_delay_ms=%lu auth_done_graph_fallback=%d graph_delay_ms=%lu hmi_notify_start=%d hmi_notify_if_no_frames=%d hmi_notify_delay_ms=%lu keyframe_on_open=%d keyframe_interval_ms=%lu",
              DIPO_PROXY_OWNED_SESSION_SHIM,
              DIPO_PROXY_FORWARD_NATIVE_H264,
              DIPO_PROXY_STICKY_NVIDEO_PLANE,
              (u32)DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES,
              (u32)DIPO_PROXY_PLAYER_TIMEOUT_MS,
              manual_arm_is_set(),
              DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK,
              (u32)DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS,
              DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK,
              (u32)DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS,
              DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START,
              DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES,
              (u32)DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS,
              DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN,
              (u32)DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS);

    path[0] = L'\0';
    if (GetModuleFileNameW(g_instance, path, ARRAYSIZE(path)) != 0) {
        append_path_component(path, ARRAYSIZE(path), L"DiPOAdapter_real.dll");
        g_real_adapter = LoadLibraryW(path);
        proxy_log("LoadLibrary real adapter path=%S module=%p gle=%lu",
                  path, g_real_adapter, GetLastError());
    }

    if (g_real_adapter == NULL) {
        g_real_adapter = LoadLibraryW(L"\\SD2\\APL\\DiPOAdapter_real.dll");
        proxy_log("LoadLibrary fallback \\SD2\\APL\\DiPOAdapter_real.dll module=%p gle=%lu",
                  g_real_adapter, GetLastError());
    }

    if (g_real_adapter == NULL) {
        g_real_adapter = LoadLibraryW(L"DiPOAdapter_real.dll");
        proxy_log("LoadLibrary fallback DiPOAdapter_real.dll module=%p gle=%lu",
                  g_real_adapter, GetLastError());
    }

    if (g_real_adapter == NULL) {
        return 0;
    }

    g_real_initialize =
        (RealInitializeFn)resolve_real_export(L"DiPOAdapterInitialize");
    g_real_terminate =
        (RealTerminateFn)resolve_real_export(L"DiPOAdapterTerminate");
    g_real_ui_stream =
        (RealStream3Fn)resolve_real_export(L"DiPOAdapterUIStream");
    g_real_audio_input =
        (RealStream5Fn)resolve_real_export(L"DiPOAdapterAudioInputStream");
    g_real_audio_output =
        (RealStream5Fn)resolve_real_export(L"DiPOAdapterAudioOutputStream");
    g_real_vid_status =
        (RealVidEventFn)resolve_real_export(L"DiPOVidPlayStatusEvent");
    g_real_vid_error =
        (RealVidEventFn)resolve_real_export(L"DiPOVidPlayErrorEvent");

    return g_real_initialize != NULL &&
           g_real_terminate != NULL &&
           g_real_audio_input != NULL &&
           g_real_audio_output != NULL;
}

static void resolve_dipo_client_exports(void)
{
    if (g_dipo_hmi_notify != NULL &&
        g_dipo_force_keyframe != NULL &&
        g_dipo_request_ui != NULL) {
        return;
    }
    g_dipo_client = GetModuleHandleW(L"DipoClient.dll");
    if (g_dipo_client == NULL) {
        g_dipo_client = LoadLibraryW(L"DipoClient.dll");
    }
    if (g_dipo_client != NULL) {
        g_dipo_hmi_notify =
            (DipoHmiNotifyFn)GetProcAddressW(g_dipo_client,
                                             L"dipo_hmi_notify");
        g_dipo_force_keyframe =
            (DipoForceKeyframeFn)GetProcAddressW(g_dipo_client,
                                                 L"dipo_command_force_keyframe");
        g_dipo_request_ui =
            (DipoRequestUiFn)GetProcAddressW(g_dipo_client,
                                             L"dipo_command_request_ui");
    }
    proxy_log("resolve DipoClient module=%p hmi_notify=%p force_keyframe=%p request_ui=%p gle=%lu",
              g_dipo_client,
              g_dipo_hmi_notify,
              g_dipo_force_keyframe,
              g_dipo_request_ui,
              GetLastError());
}

static ULONG_PTR normalize_module_base_from_handle(HMODULE module)
{
    ULONG_PTR raw = (ULONG_PTR)module;

    if (raw == 0) {
        return 0;
    }

    /*
     * On the target WinCE build GetModuleHandleW(NULL) was observed returning
     * a value with low tag/offset bits set, e.g. 0x0f06007a for DiPO.exe.
     * PE images are 64K aligned here, so this is only a fallback when Toolhelp
     * cannot give us MODULEENTRY32::modBaseAddr.
     */
    return raw & 0xffff0000UL;
}

static ULONG_PTR find_dipo_exe_base_by_toolhelp(void)
{
    HANDLE snapshot;
    MODULEENTRY32 module_entry;
    BOOL ok;
    DWORD gle;

    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE) {
        proxy_log("WARN Toolhelp module snapshot failed gle=%lu", GetLastError());
        return 0;
    }

    ZeroMemory(&module_entry, sizeof(module_entry));
    module_entry.dwSize = sizeof(module_entry);
    ok = Module32First(snapshot, &module_entry);
    while (ok) {
        if (lstrcmpi(module_entry.szModule, L"DiPO.exe") == 0) {
            ULONG_PTR base = (ULONG_PTR)module_entry.modBaseAddr;
            proxy_log("Toolhelp DiPO.exe module base=%p size=0x%08lx hModule=%p",
                      module_entry.modBaseAddr,
                      module_entry.modBaseSize,
                      module_entry.hModule);
            CloseToolhelp32Snapshot(snapshot);
            return base;
        }
        module_entry.dwSize = sizeof(module_entry);
        ok = Module32Next(snapshot, &module_entry);
    }

    gle = GetLastError();
    proxy_log("WARN Toolhelp DiPO.exe module not found gle=%lu", gle);
    CloseToolhelp32Snapshot(snapshot);
    return 0;
}

static void resolve_dipo_notify_video_setup_fin(void)
{
#if DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND
    HMODULE dipo_module_null;
    HMODULE dipo_module_named;
    ULONG_PTR dipo_module_null_base;
    ULONG_PTR dipo_module_named_base;
    ULONG_PTR dipo_module_base;
    ULONG_PTR rva;

    if (g_dipo_notify_video_setup_fin_resolved) {
        return;
    }
    g_dipo_notify_video_setup_fin_resolved = 1;

    dipo_module_null = GetModuleHandleW(NULL);
    dipo_module_named = GetModuleHandleW(L"DiPO.exe");
    dipo_module_null_base = normalize_module_base_from_handle(dipo_module_null);
    dipo_module_named_base = normalize_module_base_from_handle(dipo_module_named);
    dipo_module_base = find_dipo_exe_base_by_toolhelp();
    if (dipo_module_base == 0) {
        dipo_module_base = dipo_module_named_base;
    }
    if (dipo_module_base == 0) {
        dipo_module_base = dipo_module_null_base;
    }
    g_dipo_module_base = dipo_module_base;

    rva = DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA -
          DIPO_PROXY_DIPO_IMAGE_BASE;
    /*
     * Keep the base-derived pointer as a fallback only. On this WinCE target
     * GetModuleHandleW(NULL) does not reliably return the mapped EXE image
     * base, while the DiPO.exe code itself is commonly reachable at its linked
     * VA. notify_video_setup_fin_workaround() tries both safely.
     */
    if (dipo_module_base != 0 && rva != 0) {
        g_dipo_notify_video_setup_fin =
            (DipoNotifyVideoSetupFinFn)((u8 *)dipo_module_base + rva);
    }
    proxy_log("notifyVideoSetupFin workaround resolve module_null=%p base_null=0x%08lx module_named=%p base_named=0x%08lx base=0x%08lx va=0x%08lx image_base=0x%08lx rva=0x%08lx base_fn=%p raw_va_fn=%p",
              dipo_module_null,
              (u32)dipo_module_null_base,
              dipo_module_named,
              (u32)dipo_module_named_base,
              (u32)g_dipo_module_base,
              (u32)DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA,
              (u32)DIPO_PROXY_DIPO_IMAGE_BASE,
              (u32)rva,
              g_dipo_notify_video_setup_fin,
              (void *)DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA);
#endif
}

static int notify_video_setup_fin_candidate(const char *reason,
                                            DipoNotifyVideoSetupFinFn fn,
                                            const char *label)
{
    if (fn == NULL) {
        return 0;
    }
    proxy_log("notifyVideoSetupFin workaround call reason=%s source=%s fn=%p",
              reason ? reason : "",
              label ? label : "",
              fn);
    __try {
        fn();
        proxy_log("notifyVideoSetupFin workaround returned source=%s",
                  label ? label : "");
        g_dipo_notify_video_setup_fin = fn;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        proxy_log("ERROR notifyVideoSetupFin workaround exception source=%s code=0x%08lx",
                  label ? label : "",
                  GetExceptionCode());
    }
    return 0;
}

static void notify_video_setup_fin_workaround(const char *reason)
{
#if DIPO_PROXY_NOTIFY_VIDEO_SETUP_FIN_WORKAROUND
    DipoNotifyVideoSetupFinFn raw_va_fn;

    resolve_dipo_notify_video_setup_fin();

    raw_va_fn =
        (DipoNotifyVideoSetupFinFn)DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA;
    if (notify_video_setup_fin_candidate(reason, raw_va_fn, "raw-va")) {
        return;
    }
    if (notify_video_setup_fin_candidate(reason,
                                         g_dipo_notify_video_setup_fin,
                                         "module-base-rva")) {
        return;
    }
    if (g_dipo_module_base != 0) {
        DipoNotifyVideoSetupFinFn base_plus_va =
            (DipoNotifyVideoSetupFinFn)((u8 *)g_dipo_module_base +
                                        DIPO_PROXY_DIPO_NOTIFY_VIDEO_SETUP_FIN_VA);
        if (notify_video_setup_fin_candidate(reason,
                                             base_plus_va,
                                             "module-base-plus-va")) {
            return;
        }
    }
    {
        proxy_log("WARN notifyVideoSetupFin workaround unavailable reason=%s",
                  reason ? reason : "");
    }
#else
    (void)reason;
#endif
}

static void configure_platform_size(void *platform)
{
    u32 *words = (u32 *)platform;
    u32 original_width = 0;
    u32 original_height = 0;
    u32 original_physical_width = 0;
    u32 original_physical_height = 0;

    g_stream_width = DIPO_PROXY_CARPLAY_WIDTH;
    g_stream_height = DIPO_PROXY_CARPLAY_HEIGHT;
    g_stream_physical_width = DIPO_PROXY_CARPLAY_PHYSICAL_WIDTH;
    g_stream_physical_height = DIPO_PROXY_CARPLAY_PHYSICAL_HEIGHT;
    if (words != NULL) {
        original_width = words[0x13];
        original_height = words[0x14];
        original_physical_width = words[0x15];
        original_physical_height = words[0x16];
        words[0x13] = g_stream_width;
        words[0x14] = g_stream_height;
        words[0x15] = g_stream_physical_width;
        words[0x16] = g_stream_physical_height;
    }
    proxy_log("platform carplay params original=%lux%lu physical=%lux%lu override=%lux%lu physical=%lux%lu player_rect=%lu,%lu,%lux%lu",
              original_width,
              original_height,
              original_physical_width,
              original_physical_height,
              g_stream_width,
              g_stream_height,
              g_stream_physical_width,
              g_stream_physical_height,
              DIPO_PROXY_PLAYER_X,
              DIPO_PROXY_PLAYER_Y,
              DIPO_PROXY_PLAYER_WIDTH,
              DIPO_PROXY_PLAYER_HEIGHT);
}

static u32 read_be32(const u8 *p)
{
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) |
           ((u32)p[2] << 8) | (u32)p[3];
}

static void analyze_frame(const u8 *data, u32 length, FrameStats *stats)
{
    u32 off = 0;
    u32 i;
    u8 prev = 0;

    ZeroMemory(stats, sizeof(*stats));
    stats->first_nal_type = 0xff;
    stats->last_nal_type = 0xff;
    stats->min_byte = 0xff;

    if (data == NULL) {
        return;
    }

    for (i = 0; i < length; i++) {
        u8 b = data[i];
        if (b == 0) stats->zero_count++;
        if (b == 0xff) stats->ff_count++;
        if (i != 0 && b != prev) stats->transitions++;
        if (b < stats->min_byte) stats->min_byte = b;
        if (b > stats->max_byte) stats->max_byte = b;
        prev = b;
    }

    while (off + 4 <= length) {
        u32 nal_len = read_be32(data + off);
        u8 nal_type;
        off += 4;
        if (nal_len == 0 || nal_len > length - off) {
            stats->valid_avcc = 0;
            return;
        }
        nal_type = data[off] & 0x1f;
        if (stats->nal_count == 0) {
            stats->first_nal_type = nal_type;
        }
        stats->last_nal_type = nal_type;
        stats->nal_count++;
        if (nal_type == 7) stats->have_sps = 1;
        if (nal_type == 8) stats->have_pps = 1;
        if (nal_type == 5) stats->have_idr = 1;
        if (nal_type == 1 || nal_type == 5) stats->have_slice = 1;
        off += nal_len;
    }

    stats->valid_avcc = (off == length && stats->nal_count != 0);
}

static int frame_is_plausible(const u8 *data, u32 length, const FrameStats *s)
{
    if (data == NULL || s == NULL) return 0;
    if (length < 16 || length > DIPO_PROXY_MAX_FRAME_BYTES) return 0;
    if (!s->valid_avcc || s->nal_count == 0 || !s->have_slice) return 0;
    if (s->min_byte == s->max_byte) return 0;
    if (s->transitions < length / 32) return 0;
    if (s->zero_count > (length * 98UL) / 100UL) return 0;
    if (s->ff_count > (length * 98UL) / 100UL) return 0;
    return 1;
}

static DWORD WINAPI request_ui_kick_thread(LPVOID param)
{
    const char *reason = (const char *)param;
    void *handle = NULL;
    int result = -1;
    LONG kick_index;

    Sleep(DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS);

    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    handle = g_dipo_handle;
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    if (handle == NULL) {
        proxy_log("request-ui kick skipped reason=%s handle=null",
                  reason ? reason : "");
        InterlockedExchange(&g_request_ui_kick_pending, 0);
        return 0;
    }

    resolve_dipo_client_exports();
    if (g_dipo_request_ui == NULL) {
        proxy_log("request-ui kick unavailable reason=%s request_ui=null",
                  reason ? reason : "");
        InterlockedExchange(&g_request_ui_kick_pending, 0);
        return 0;
    }

    kick_index = InterlockedIncrement(&g_request_ui_kick_count);
    proxy_log("request-ui kick call index=%ld reason=%s handle=%p url=CarPlay",
              kick_index,
              reason ? reason : "",
              handle);
    __try {
        result = g_dipo_request_ui(handle, "CarPlay");
        proxy_log("request-ui kick returned index=%ld result=%d",
                  kick_index,
                  result);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        proxy_log("ERROR request-ui kick exception index=%ld code=0x%08lx",
                  kick_index,
                  GetExceptionCode());
    }
    InterlockedExchange(&g_request_ui_kick_pending, 0);
    return 0;
}

static void schedule_request_ui_kick(const char *reason)
{
#if DIPO_PROXY_AUTH_DONE_REQUEST_UI_KICK
    HANDLE thread;
    DWORD thread_id;

    if (!manual_arm_is_set()) {
        proxy_log("request-ui kick skipped reason=%s manual_arm=0",
                  reason ? reason : "");
        return;
    }
    if (InterlockedCompareExchange(&g_request_ui_kick_pending, 1, 0) != 0) {
        proxy_log("request-ui kick already pending reason=%s",
                  reason ? reason : "");
        return;
    }
    thread = CreateThread(NULL,
                          0,
                          request_ui_kick_thread,
                          (LPVOID)reason,
                          0,
                          &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        proxy_log("request-ui kick scheduled reason=%s delay_ms=%lu",
                  reason ? reason : "",
                  (u32)DIPO_PROXY_AUTH_DONE_REQUEST_UI_DELAY_MS);
    } else {
        proxy_log("WARN request-ui kick thread create failed reason=%s gle=%lu",
                  reason ? reason : "",
                  GetLastError());
        InterlockedExchange(&g_request_ui_kick_pending, 0);
    }
#else
    (void)reason;
#endif
}

static DWORD WINAPI auth_video_start_thread(LPVOID param)
{
    const char *reason = (const char *)param;
    LONG start_index;
    int graph_already_open = 0;

    Sleep(DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS);

    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    graph_already_open = (g_graph != NULL);
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    start_index = InterlockedIncrement(&g_auth_video_start_count);
    if (graph_already_open) {
        proxy_log("auth video start fallback skipped index=%ld reason=%s graph=already-open",
                  start_index,
                  reason ? reason : "");
        InterlockedExchange(&g_auth_video_start_pending, 0);
        return 0;
    }

    proxy_log("auth video start fallback firing index=%ld reason=%s delay_ms=%lu",
              start_index,
              reason ? reason : "",
              (u32)DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS);
    force_auth_video_start(reason);
    InterlockedExchange(&g_auth_video_start_pending, 0);
    return 0;
}

static void schedule_auth_video_start(const char *reason)
{
#if DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_FALLBACK
    HANDLE thread;
    DWORD thread_id;

    if (!manual_arm_is_set()) {
        proxy_log("auth video start fallback skipped reason=%s manual_arm=0",
                  reason ? reason : "");
        return;
    }
    if (InterlockedCompareExchange(&g_auth_video_start_pending, 1, 0) != 0) {
        proxy_log("auth video start fallback already pending reason=%s",
                  reason ? reason : "");
        return;
    }
    thread = CreateThread(NULL,
                          0,
                          auth_video_start_thread,
                          (LPVOID)reason,
                          0,
                          &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        proxy_log("auth video start fallback scheduled reason=%s delay_ms=%lu",
                  reason ? reason : "",
                  (u32)DIPO_PROXY_AUTH_DONE_OPEN_GRAPH_DELAY_MS);
    } else {
        proxy_log("WARN auth video start fallback thread create failed reason=%s gle=%lu",
                  reason ? reason : "",
                  GetLastError());
        InterlockedExchange(&g_auth_video_start_pending, 0);
    }
#else
    (void)reason;
#endif
}

static DWORD WINAPI graph_timeout_thread(LPVOID param)
{
    LONG generation = (LONG)(DWORD)param;

    Sleep(DIPO_PROXY_PLAYER_TIMEOUT_MS);
    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    if (generation == g_graph_timeout_generation && g_graph != NULL) {
        proxy_log("player timeout reached elapsed_ms=%lu generation=%ld action=close_graph",
                  (u32)DIPO_PROXY_PLAYER_TIMEOUT_MS,
                  generation);
        close_graph_locked_force(1);
    } else {
        proxy_log("player timeout skipped generation=%ld current=%ld graph=%p",
                  generation,
                  g_graph_timeout_generation,
                  g_graph);
    }
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }
    return 0;
}

static void start_graph_timeout_locked(const char *reason)
{
#if DIPO_PROXY_PLAYER_TIMEOUT_MS != 0
    HANDLE thread;
    DWORD thread_id;
    LONG generation;

    generation = InterlockedIncrement(&g_graph_timeout_generation);
    thread = CreateThread(NULL,
                          0,
                          graph_timeout_thread,
                          (LPVOID)(DWORD)generation,
                          0,
                          &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        proxy_log("player timeout armed reason=%s timeout_ms=%lu generation=%ld",
                  reason ? reason : "",
                  (u32)DIPO_PROXY_PLAYER_TIMEOUT_MS,
                  generation);
    } else {
        proxy_log("WARN player timeout thread create failed reason=%s gle=%lu",
                  reason ? reason : "",
                  GetLastError());
    }
#else
    (void)reason;
#endif
}

static int call_force_keyframe(void *handle, const char *reason)
{
#if DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN
    int result = -1;

    if (handle == NULL) {
        proxy_log("force_keyframe skipped reason=%s handle=null",
                  reason ? reason : "");
        return 0;
    }
    resolve_dipo_client_exports();
    if (g_dipo_force_keyframe == NULL) {
        proxy_log("force_keyframe unavailable reason=%s",
                  reason ? reason : "");
        return 0;
    }
    __try {
        result = g_dipo_force_keyframe(handle);
        proxy_log("force_keyframe reason=%s result=%d",
                  reason ? reason : "",
                  result);
        return result == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        proxy_log("ERROR force_keyframe exception reason=%s code=0x%08lx",
                  reason ? reason : "",
                  GetExceptionCode());
    }
#else
    (void)handle;
    (void)reason;
#endif
    return 0;
}

static DWORD WINAPI keyframe_thread(LPVOID param)
{
    LONG generation = (LONG)(DWORD)param;
    void *handle;
    int graph_open;

    Sleep(500);
    while (1) {
        if (g_lock_ready) {
            EnterCriticalSection(&g_lock);
        }
        handle = g_dipo_handle;
        graph_open = (generation == g_keyframe_generation && g_graph != NULL);
        if (g_lock_ready) {
            LeaveCriticalSection(&g_lock);
        }

        if (!graph_open) {
            proxy_log("keyframe thread exit generation=%ld current=%ld graph=%p",
                      generation,
                      g_keyframe_generation,
                      g_graph);
            return 0;
        }
        call_force_keyframe(handle, "graph-open-monitor");
        Sleep(DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS);
    }
}

static void start_keyframe_monitor_locked(const char *reason)
{
#if DIPO_PROXY_FORCE_KEYFRAME_ON_GRAPH_OPEN
    HANDLE thread;
    DWORD thread_id;
    LONG generation;

    generation = InterlockedIncrement(&g_keyframe_generation);
    thread = CreateThread(NULL,
                          0,
                          keyframe_thread,
                          (LPVOID)(DWORD)generation,
                          0,
                          &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        proxy_log("keyframe monitor armed reason=%s interval_ms=%lu generation=%ld",
                  reason ? reason : "",
                  (u32)DIPO_PROXY_FORCE_KEYFRAME_INTERVAL_MS,
                  generation);
    } else {
        proxy_log("WARN keyframe monitor thread create failed reason=%s gle=%lu",
                  reason ? reason : "",
                  GetLastError());
    }
#else
    (void)reason;
#endif
}

static void call_hmi_notify_start(void *handle, const char *reason)
{
#if DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START || DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES
    int result = -1;
    LONG index;

    if (handle == NULL) {
        proxy_log("dipo_hmi_notify START skipped reason=%s handle=null",
                  reason ? reason : "");
        return;
    }
    resolve_dipo_client_exports();
    if (g_dipo_hmi_notify == NULL) {
        proxy_log("dipo_hmi_notify START unavailable reason=%s",
                  reason ? reason : "");
        return;
    }
    index = InterlockedIncrement(&g_hmi_notify_start_count);
    __try {
        result = g_dipo_hmi_notify(handle, 0);
        proxy_log("dipo_hmi_notify START index=%ld reason=%s result=%d",
                  index,
                  reason ? reason : "",
                  result);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        proxy_log("ERROR dipo_hmi_notify START exception index=%ld reason=%s code=0x%08lx",
                  index,
                  reason ? reason : "",
                  GetExceptionCode());
    }
#else
    (void)handle;
    (void)reason;
#endif
}

typedef struct HmiNotifyWatchdogParam {
    void *handle;
    const char *reason;
    LONG graph_generation;
} HmiNotifyWatchdogParam;

static DWORD WINAPI hmi_notify_watchdog_thread(LPVOID param)
{
#if DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES
    HmiNotifyWatchdogParam *watchdog = (HmiNotifyWatchdogParam *)param;
    void *handle = NULL;
    const char *reason = NULL;
    LONG generation = 0;
    LONG callbacks = 0;
    int graph_open = 0;

    if (watchdog != NULL) {
        handle = watchdog->handle;
        reason = watchdog->reason;
        generation = watchdog->graph_generation;
        LocalFree(watchdog);
    }

    Sleep(DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS);

    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    callbacks = g_h264_callbacks;
    graph_open = (g_graph != NULL && generation == g_graph_timeout_generation);
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    if (!graph_open) {
        proxy_log("hmi notify watchdog skipped reason=%s graph_open=%d generation=%ld current=%ld callbacks=%ld",
                  reason ? reason : "",
                  graph_open,
                  generation,
                  g_graph_timeout_generation,
                  callbacks);
        InterlockedExchange(&g_hmi_notify_watchdog_pending, 0);
        return 0;
    }

    if (callbacks != 0) {
        proxy_log("hmi notify watchdog skipped reason=%s callbacks=%ld",
                  reason ? reason : "",
                  callbacks);
        InterlockedExchange(&g_hmi_notify_watchdog_pending, 0);
        return 0;
    }

    proxy_log("hmi notify watchdog firing reason=%s delay_ms=%lu generation=%ld callbacks=%ld handle=%p",
              reason ? reason : "",
              (u32)DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS,
              generation,
              callbacks,
              handle);
    call_hmi_notify_start(handle, "manual-no-h264-callbacks");
    call_force_keyframe(handle, "manual-no-h264-callbacks");
    InterlockedExchange(&g_hmi_notify_watchdog_pending, 0);
#else
    (void)param;
#endif
    return 0;
}

static void schedule_hmi_notify_if_no_frames(void *handle, const char *reason)
{
#if DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_IF_NO_FRAMES
    HANDLE thread;
    DWORD thread_id;
    HmiNotifyWatchdogParam *watchdog;
    LONG generation;

    if (handle == NULL) {
        proxy_log("hmi notify watchdog skipped reason=%s handle=null",
                  reason ? reason : "");
        return;
    }
    if (InterlockedCompareExchange(&g_hmi_notify_watchdog_pending, 1, 0) != 0) {
        proxy_log("hmi notify watchdog already pending reason=%s",
                  reason ? reason : "");
        return;
    }
    watchdog = (HmiNotifyWatchdogParam *)LocalAlloc(LPTR, sizeof(*watchdog));
    if (watchdog == NULL) {
        proxy_log("WARN hmi notify watchdog alloc failed reason=%s",
                  reason ? reason : "");
        InterlockedExchange(&g_hmi_notify_watchdog_pending, 0);
        return;
    }
    watchdog->handle = handle;
    watchdog->reason = reason;
    watchdog->graph_generation = g_graph_timeout_generation;
    generation = watchdog->graph_generation;
    thread = CreateThread(NULL,
                          0,
                          hmi_notify_watchdog_thread,
                          watchdog,
                          0,
                          &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        proxy_log("hmi notify watchdog scheduled reason=%s delay_ms=%lu generation=%ld",
                  reason ? reason : "",
                  (u32)DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_DELAY_MS,
                  generation);
    } else {
        proxy_log("WARN hmi notify watchdog thread create failed reason=%s gle=%lu",
                  reason ? reason : "",
                  GetLastError());
        LocalFree(watchdog);
        InterlockedExchange(&g_hmi_notify_watchdog_pending, 0);
    }
#else
    (void)handle;
    (void)reason;
#endif
}

static int open_graph_locked(void)
{
    if (g_graph != NULL) {
#if DIPO_PROXY_ACTIVATE_NVIDEO_PLANE && DIPO_PROXY_STICKY_NVIDEO_PLANE
        if (nvideo_plane_activate_rect(g_stream_width,
                                       g_stream_height,
                                       DIPO_PROXY_PLAYER_X,
                                       DIPO_PROXY_PLAYER_Y,
                                       DIPO_PROXY_PLAYER_WIDTH,
                                       DIPO_PROXY_PLAYER_HEIGHT)) {
            g_nvideo_plane_active = 1;
            proxy_log("sticky NVideo plane refreshed reason=graph-already-open rect=%lu,%lu,%lux%lu",
                      DIPO_PROXY_PLAYER_X,
                      DIPO_PROXY_PLAYER_Y,
                      DIPO_PROXY_PLAYER_WIDTH,
                      DIPO_PROXY_PLAYER_HEIGHT);
        } else {
            proxy_log("WARN sticky NVideo plane refresh failed reason=graph-already-open");
        }
#endif
        start_graph_timeout_locked("graph-already-open");
        start_keyframe_monitor_locked("graph-already-open");
        return 1;
    }
    InterlockedExchange(&g_h264_callbacks, 0);
    InterlockedExchange(&g_h264_push_failures, 0);
    g_graph = hardware_h264_graph_create();
    if (g_graph == NULL) {
        proxy_log("ERROR hardware_h264_graph_create failed");
        return 0;
    }
    if (!hardware_h264_graph_open(g_graph, g_stream_width, g_stream_height)) {
        proxy_log("ERROR hardware_h264_graph_open failed width=%lu height=%lu",
                  g_stream_width, g_stream_height);
        hardware_h264_graph_destroy(g_graph);
        g_graph = NULL;
        return 0;
    }
#if DIPO_PROXY_ACTIVATE_NVIDEO_PLANE
    if (nvideo_plane_activate_rect(g_stream_width,
                                   g_stream_height,
                                   DIPO_PROXY_PLAYER_X,
                                   DIPO_PROXY_PLAYER_Y,
                                   DIPO_PROXY_PLAYER_WIDTH,
                                   DIPO_PROXY_PLAYER_HEIGHT)) {
        g_nvideo_plane_active = 1;
        proxy_log("NVideo plane activated stream=%lux%lu rect=%lu,%lu,%lux%lu",
                  g_stream_width,
                  g_stream_height,
                  DIPO_PROXY_PLAYER_X,
                  DIPO_PROXY_PLAYER_Y,
                  DIPO_PROXY_PLAYER_WIDTH,
                  DIPO_PROXY_PLAYER_HEIGHT);
    } else {
        proxy_log("WARN NVideo plane activation failed stream=%lux%lu rect=%lu,%lu,%lux%lu",
                  g_stream_width,
                  g_stream_height,
                  DIPO_PROXY_PLAYER_X,
                  DIPO_PROXY_PLAYER_Y,
                  DIPO_PROXY_PLAYER_WIDTH,
                  DIPO_PROXY_PLAYER_HEIGHT);
    }
#endif
    proxy_log("hardware graph opened");
    start_graph_timeout_locked("graph-opened");
    start_keyframe_monitor_locked("graph-opened");
    return 1;
}

static void force_auth_video_start(const char *reason)
{
    int ok;
    void *handle;

    if (!manual_arm_is_set()) {
        proxy_log("auth video start skipped reason=%s manual_arm=0",
                  reason ? reason : "");
        return;
    }
    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    proxy_log("auth video start requested reason=%s handle=%p graph=%p",
              reason ? reason : "",
              g_dipo_handle,
              g_graph);
    ok = open_graph_locked();
    handle = g_dipo_handle;
    proxy_log("auth video start %s reason=%s graph=%p nvideo=%d",
              ok ? "ready" : "failed",
              reason ? reason : "",
              g_graph,
              g_nvideo_plane_active);
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    if (ok) {
#if DIPO_PROXY_AUTH_DONE_HMI_NOTIFY_START
        call_hmi_notify_start(handle, reason);
#endif
        schedule_hmi_notify_if_no_frames(handle, reason);
        call_force_keyframe(handle, "auth-video-start");
    }
}

static void refresh_sticky_nvideo_plane_locked(const char *reason)
{
#if DIPO_PROXY_ACTIVATE_NVIDEO_PLANE && DIPO_PROXY_STICKY_NVIDEO_PLANE
    if (g_graph == NULL) {
        proxy_log("sticky NVideo plane refresh skipped reason=%s graph=null",
                  reason ? reason : "");
        return;
    }
    if (nvideo_plane_activate_rect(g_stream_width,
                                   g_stream_height,
                                   DIPO_PROXY_PLAYER_X,
                                   DIPO_PROXY_PLAYER_Y,
                                   DIPO_PROXY_PLAYER_WIDTH,
                                   DIPO_PROXY_PLAYER_HEIGHT)) {
        g_nvideo_plane_active = 1;
        proxy_log("sticky NVideo plane refreshed reason=%s rect=%lu,%lu,%lux%lu",
                  reason ? reason : "",
                  DIPO_PROXY_PLAYER_X,
                  DIPO_PROXY_PLAYER_Y,
                  DIPO_PROXY_PLAYER_WIDTH,
                  DIPO_PROXY_PLAYER_HEIGHT);
    } else {
        proxy_log("WARN sticky NVideo plane refresh failed reason=%s",
                  reason ? reason : "");
    }
#else
    (void)reason;
#endif
}

static void close_graph_locked_force(int force)
{
#if DIPO_PROXY_STICKY_NVIDEO_PLANE
    if (!force && g_graph != NULL) {
        proxy_log("sticky NVideo plane ignoring close request frames=%lu callbacks=%ld failures=%ld",
                  hardware_h264_graph_frames(g_graph),
                  g_h264_callbacks,
                  g_h264_push_failures);
        refresh_sticky_nvideo_plane_locked("close-ignored");
        return;
    }
#endif
    if (force && g_graph != NULL) {
        InterlockedIncrement(&g_graph_timeout_generation);
        InterlockedIncrement(&g_keyframe_generation);
    }
#if DIPO_PROXY_ACTIVATE_NVIDEO_PLANE
    if (g_nvideo_plane_active) {
        nvideo_plane_deactivate();
        g_nvideo_plane_active = 0;
        proxy_log("NVideo plane deactivated");
    }
#endif
    if (g_graph != NULL) {
        proxy_log("hardware graph closing frames=%lu callbacks=%ld failures=%ld",
                  hardware_h264_graph_frames(g_graph),
                  g_h264_callbacks,
                  g_h264_push_failures);
        hardware_h264_graph_destroy(g_graph);
        g_graph = NULL;
    }
    if (force) {
        manual_arm_clear("graph-force-close");
    }
}

static void close_graph_locked(void)
{
    close_graph_locked_force(1);
}

static int proxy_h264_callback(void *handle,
                               void *context,
                               const u8 *data,
                               u32 length,
                               u32 pts_low,
                               u32 pts_high)
{
    LONG index;
    int pushed = 0;
    int plausible;
    int graph_open = 0;
    FrameStats stats;

    index = InterlockedIncrement(&g_h264_callbacks);
#if DIPO_PROXY_OWNED_SESSION_SHIM
    if (index <= 5 || (index % 60) == 0) {
        proxy_log("h264 cb=%ld swallowed owned_session_shim=1 len=%lu pts=%08lx%08lx",
                  index,
                  length,
                  pts_high,
                  pts_low);
    }
    (void)handle;
    (void)context;
    (void)data;
    return 0;
#endif
    if (!manual_arm_is_set()) {
        if (index <= 5 || (index % 60) == 0) {
            proxy_log("h264 cb=%ld ignored manual_arm=0 len=%lu pts=%08lx%08lx",
                      index,
                      length,
                      pts_high,
                      pts_low);
        }
#if DIPO_PROXY_FORWARD_NATIVE_H264
        if (g_original_h264_cb != NULL) {
            return g_original_h264_cb(handle, context, data, length, pts_low, pts_high);
        }
#else
        (void)handle;
        (void)context;
#endif
        return 0;
    }
    analyze_frame(data, length, &stats);
    plausible = frame_is_plausible(data, length, &stats);

    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    if (g_graph != NULL) {
        graph_open = 1;
        if (plausible) {
            pushed = hardware_h264_graph_push_avcc(g_graph,
                                                   data,
                                                   length,
                                                   pts_low,
                                                   pts_high);
        }
#if DIPO_PROXY_ACTIVATE_NVIDEO_PLANE && DIPO_PROXY_STICKY_NVIDEO_PLANE
        if (pushed &&
            (index == 1 ||
             stats.have_idr ||
             (DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES != 0 &&
              (index % DIPO_PROXY_STICKY_NVIDEO_REFRESH_FRAMES) == 0))) {
            refresh_sticky_nvideo_plane_locked("h264-frame");
        }
#endif
    }
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    if (graph_open && plausible && !pushed) {
        InterlockedIncrement(&g_h264_push_failures);
    }
    if (index <= 5 || (index % 60) == 0 ||
        (graph_open && plausible && !pushed) || stats.have_idr) {
        proxy_log("h264 cb=%ld len=%lu pts=%08lx%08lx avcc=%lu nals=%lu first=%lu last=%lu sps=%lu pps=%lu idr=%lu slice=%lu plausible=%d pushed=%d graph=%d failures=%ld",
                  index,
                  length,
                  pts_high,
                  pts_low,
                  stats.valid_avcc,
                  stats.nal_count,
                  stats.first_nal_type,
                  stats.last_nal_type,
                  stats.have_sps,
                  stats.have_pps,
                  stats.have_idr,
                  stats.have_slice,
                  plausible,
                  pushed,
                  graph_open,
                  g_h264_push_failures);
    }

#if DIPO_PROXY_FORWARD_NATIVE_H264
    if (g_original_h264_cb != NULL) {
        return g_original_h264_cb(handle, context, data, length, pts_low, pts_high);
    }
#else
    (void)handle;
    (void)context;
#endif
    return 0;
}

static int patch_h264_callback(void *handle)
{
    DipoClientHandlePatchView *h;
    DipoCallbackTablePatchView *callbacks;

    if (handle == NULL) {
        proxy_log("ERROR patch h264: null handle");
        return 0;
    }

    h = (DipoClientHandlePatchView *)handle;
    if (h->callbacks_copy == NULL) {
        proxy_log("ERROR patch h264: callbacks_copy null handle=%p", handle);
        return 0;
    }

    callbacks = (DipoCallbackTablePatchView *)h->callbacks_copy;
    if (callbacks->h264_cb == NULL) {
        proxy_log("ERROR patch h264: h264 callback null callbacks=%p", callbacks);
        return 0;
    }
    if (callbacks->h264_cb == proxy_h264_callback) {
        proxy_log("h264 callback already patched callbacks=%p", callbacks);
        return 1;
    }

    g_original_h264_cb = callbacks->h264_cb;
    callbacks->h264_cb = proxy_h264_callback;
    proxy_log("patched h264 callback handle=%p callbacks=%p old=%p new=%p",
              handle, callbacks, g_original_h264_cb, proxy_h264_callback);
    return 1;
}

static void restore_h264_callback(void)
{
    DipoClientHandlePatchView *h;
    DipoCallbackTablePatchView *callbacks;

    if (g_dipo_handle == NULL || g_original_h264_cb == NULL) {
        return;
    }
    h = (DipoClientHandlePatchView *)g_dipo_handle;
    if (h->callbacks_copy == NULL) {
        return;
    }
    callbacks = (DipoCallbackTablePatchView *)h->callbacks_copy;
    if (callbacks->h264_cb == proxy_h264_callback) {
        callbacks->h264_cb = g_original_h264_cb;
        proxy_log("restored h264 callback callbacks=%p original=%p",
                  callbacks, g_original_h264_cb);
    }
    g_original_h264_cb = NULL;
}

int DiPOAdapterInitialize(void *platform,
                          void *callbacks,
                          void *context,
                          void **out_handle,
                          u32 log_level)
{
    int result;

    if (!load_real_adapter()) {
        proxy_log("ERROR real adapter unavailable");
        return 2;
    }
    configure_platform_size(platform);

    result = g_real_initialize(platform, callbacks, context, out_handle, log_level);
    proxy_log("real DiPOAdapterInitialize result=%d out_handle=%p handle=%p log_level=%lu",
              result,
              out_handle,
              out_handle ? *out_handle : NULL,
              log_level);
    if (result == 0 && out_handle != NULL && *out_handle != NULL) {
        g_dipo_handle = *out_handle;
        patch_h264_callback(g_dipo_handle);
        resolve_dipo_client_exports();
    }
    return result;
}

int DiPOAdapterTerminate(void **handle)
{
    int result = 0;

    proxy_log("DiPOAdapterTerminate enter handle_ptr=%p handle=%p",
              handle, handle ? *handle : NULL);
    if (g_lock_ready) {
        EnterCriticalSection(&g_lock);
    }
    close_graph_locked();
    restore_h264_callback();
    if (g_lock_ready) {
        LeaveCriticalSection(&g_lock);
    }

    if (load_real_adapter() && g_real_terminate != NULL) {
        result = g_real_terminate(handle);
    }
    g_dipo_handle = NULL;
    proxy_log("DiPOAdapterTerminate result=%d", result);
    return result;
}

int DiPOAdapterUIStream(void *handle, void *context, u32 state)
{
    int ok = 1;

    proxy_log("DiPOAdapterUIStream intercepted handle=%p ctx=%p state=%lu",
              handle, context, state);

    if (state == 0) {
#if DIPO_PROXY_OWNED_SESSION_SHIM
        proxy_log("DiPOAdapterUIStream state=0 acknowledged owned_session_shim=1 action=no_graph");
        notify_video_setup_fin_workaround("ui-state-0-owned-session-shim");
        return 0;
#endif
        if (!manual_arm_is_set()) {
            proxy_log("DiPOAdapterUIStream state=0 suppressed manual_arm=0 action=no_graph");
            notify_video_setup_fin_workaround("ui-state-0-manual-arm-absent");
            return 0;
        }
        if (g_lock_ready) {
            EnterCriticalSection(&g_lock);
        }
        ok = open_graph_locked();
        if (g_lock_ready) {
            LeaveCriticalSection(&g_lock);
        }
        if (ok) {
            notify_video_setup_fin_workaround("ui-state-0");
        }
        return ok ? 0 : 1;
    }

    if (state == 1) {
#if DIPO_PROXY_OWNED_SESSION_SHIM
        proxy_log("DiPOAdapterUIStream state=1 acknowledged owned_session_shim=1 action=no_refresh");
        return 0;
#endif
#if DIPO_PROXY_STICKY_NVIDEO_PLANE
        if (!manual_arm_is_set()) {
            proxy_log("DiPOAdapterUIStream state=1 suppressed manual_arm=0 action=no_refresh");
            return 0;
        }
        if (g_lock_ready) {
            EnterCriticalSection(&g_lock);
        }
        refresh_sticky_nvideo_plane_locked("ui-state-1");
        if (g_lock_ready) {
            LeaveCriticalSection(&g_lock);
        }
#endif
        return 0;
    }

    if (state == 2) {
        if (g_lock_ready) {
            EnterCriticalSection(&g_lock);
        }
        close_graph_locked_force(0);
        if (g_lock_ready) {
            LeaveCriticalSection(&g_lock);
        }
        return 0;
    }

    if (state == 3) {
        resolve_dipo_client_exports();
        if (g_dipo_force_keyframe != NULL) {
            int result = g_dipo_force_keyframe(handle);
            proxy_log("force_keyframe from ui state=3 result=%d", result);
        }
        return 0;
    }

    if (load_real_adapter() && g_real_ui_stream != NULL) {
        int result = g_real_ui_stream(handle, context, state);
        proxy_log("delegated unusual UI stream state=%lu result=%d", state, result);
        return result;
    }
    return 0;
}

int DiPOAdapterAudioInputStream(void *handle,
                                void *context,
                                u32 state,
                                void *arg3,
                                void *arg4)
{
    if (load_real_adapter() && g_real_audio_input != NULL) {
        return g_real_audio_input(handle, context, state, arg3, arg4);
    }
    return 1;
}

int DiPOAdapterAudioOutputStream(void *handle,
                                 void *context,
                                 u32 state,
                                 void *arg3,
                                 void *arg4)
{
    if (load_real_adapter() && g_real_audio_output != NULL) {
        return g_real_audio_output(handle, context, state, arg3, arg4);
    }
    return 1;
}

void EnableNetlog(void)
{
    FARPROC proc;

    if (load_real_adapter()) {
        proc = resolve_real_export(L"EnableNetlog");
        if (proc != NULL) {
            ((void (*)(void))proc)();
        }
    }
}

void DisableNetlog(void)
{
    FARPROC proc;

    if (load_real_adapter()) {
        proc = resolve_real_export(L"DisableNetlog");
        if (proc != NULL) {
            ((void (*)(void))proc)();
        }
    }
}

void DiPOOutputLog(int level,
                   const WCHAR *file,
                   int line,
                   int code,
                   const void *dump,
                   u32 dump_len,
                   const WCHAR *fmt,
                   ...)
{
    (void)dump;
    (void)dump_len;
    proxy_log("DiPOOutputLog level=%d file=%S line=%d code=0x%04x fmt=%S",
              level,
              file ? file : L"",
              line,
              code,
              fmt ? fmt : L"");
    if (fmt != NULL &&
        wcsstr(fmt, L"DiPOAppController::completeCarPlayAuth") != NULL) {
#if DIPO_PROXY_OWNED_SESSION_SHIM
        proxy_log("completeCarPlayAuth observed owned_session_shim=1 action=no_ui_kick_no_graph");
#else
        schedule_request_ui_kick("completeCarPlayAuth");
        schedule_auth_video_start("completeCarPlayAuth");
#endif
    }
}

int DiPOVidPlayStatusEvent(void *event_data)
{
    proxy_log("DiPOVidPlayStatusEvent event=%p", event_data);
    if (load_real_adapter() && g_real_vid_status != NULL) {
        return g_real_vid_status(event_data);
    }
    return 0;
}

int DiPOVidPlayErrorEvent(void *event_data)
{
    proxy_log("DiPOVidPlayErrorEvent event=%p", event_data);
    if (load_real_adapter() && g_real_vid_error != NULL) {
        return g_real_vid_error(event_data);
    }
    return 0;
}

void *DiPOAdapter_GetSingleton(void)
{
    FARPROC proc;

    if (load_real_adapter()) {
        proc = resolve_real_export(L"DiPOAdapter_GetSingleton");
        if (proc != NULL) {
            return ((void *(*)(void))proc)();
        }
    }
    return NULL;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        g_instance = instance;
        InitializeCriticalSection(&g_lock);
        g_lock_ready = 1;
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_lock_ready) {
            EnterCriticalSection(&g_lock);
            close_graph_locked();
            LeaveCriticalSection(&g_lock);
            DeleteCriticalSection(&g_lock);
            g_lock_ready = 0;
        }
        if (g_real_adapter != NULL) {
            FreeLibrary(g_real_adapter);
            g_real_adapter = NULL;
        }
        if (g_log != INVALID_HANDLE_VALUE) {
            CloseHandle(g_log);
            g_log = INVALID_HANDLE_VALUE;
        }
    }
    return TRUE;
}
