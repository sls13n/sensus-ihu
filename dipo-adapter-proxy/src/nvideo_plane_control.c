#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>

#include "nvideo_plane_control.h"

#ifndef SPA_ENABLE_VIDEO_DISPLAY_PARITY
#define SPA_ENABLE_VIDEO_DISPLAY_PARITY 1
#endif

#ifndef SPA_ENABLE_VIDEO_GEOMETRY_CONTROL
#define SPA_ENABLE_VIDEO_GEOMETRY_CONTROL 1
#endif

#ifndef SPA_ENABLE_VIDEO_DEBUG_LOGS
#define SPA_ENABLE_VIDEO_DEBUG_LOGS 1
#endif

#ifndef SPA_ENABLE_VIDEO_SURFACE_REQUEST_DISP
#define SPA_ENABLE_VIDEO_SURFACE_REQUEST_DISP 1
#endif

#ifndef SPA_ENABLE_VIDEO_MONITOR_MODE_CONTROL
#define SPA_ENABLE_VIDEO_MONITOR_MODE_CONTROL 1
#endif

typedef void (*NVideoCtorFn)(void *self, unsigned long channel);
typedef void (*NVideoDtorFn)(void *self);
typedef unsigned long (*NVideoLoadFileStreamFn)(void *self, int device_type, void *params);
typedef unsigned long (*NVideoLoadFilePathFn)(void *self,
                                             const wchar_t *path,
                                             int unknown1,
                                             int device_type,
                                             int unknown2,
                                             unsigned long file_format,
                                             unsigned long unknown3);
typedef unsigned long (*NVideoPlayFn)(void *self, unsigned long mode);
typedef unsigned long (*NVideoStopFn)(void *self);
typedef unsigned long (*NVideoSetWindowSizeFn)(void *self, unsigned long width, unsigned long height);
typedef unsigned long (*NVideoSetClipAreaFn)(void *self,
                                             unsigned long left,
                                             unsigned long top,
                                             unsigned long right,
                                             unsigned long bottom);
typedef unsigned long (*NVideoUpdateDisplaySizeFn)(void *self);
typedef unsigned long (*NVideoUpdateVideoFn)(void *self);
typedef unsigned long (*NVideoHideVideoWindowFn)(void *self, int hide, int unknown);

typedef void (*NVideoSurfaceCtorFn)(void *self);
typedef void (*NVideoSurfaceDtorFn)(void *self);
typedef void (*NVideoSurfaceShowFn)(void *self,
                                    int x,
                                    int y,
                                    int width,
                                    int height,
                                    int src_x,
                                    int src_y,
                                    int src_width,
                                    int src_height);
typedef void (*NVideoSurfaceHideFn)(void *self, int unknown);
typedef void (*NVideoSurfaceRequestDispFn)(void *self, int request);
typedef void (*NPrimarySurfaceCtorFn)(void *self, int surface_id, int unknown);
typedef void (*NPrimarySurfaceDtorFn)(void *self);
typedef void (*NPrimarySurfaceShowFn)(void *self);
typedef void (*NPrimarySurfaceHideFn)(void *self);
typedef void (*NPrimarySurfaceFlipFn)(void *self, int x, int y);

typedef void (*NMonitorCtorFn)(void *self);
typedef void (*NMonitorDtorFn)(void *self);
typedef int (*NMonitorGetMonitorModeFn)(void *self);
typedef int (*NMonitorSetMonitorModeFn)(void *self, int mode);
typedef int (*NMonitorSetVideoPlaneMuteModeFn)(void *self, const void *mute_info);

typedef struct NVideoApi {
    HMODULE dll;
    NVideoCtorFn ctor;
    NVideoDtorFn dtor;
    NVideoLoadFileStreamFn load_file_stream;
    NVideoLoadFilePathFn load_file_path;
    NVideoPlayFn play;
    NVideoStopFn stop;
    NVideoSetWindowSizeFn set_window_size;
    NVideoSetClipAreaFn set_clip_area;
    NVideoUpdateDisplaySizeFn update_display_size;
    NVideoUpdateVideoFn update_video;
    NVideoHideVideoWindowFn hide_video_window;
    int loaded;
} NVideoApi;

typedef struct NVideoSurfaceApi {
    HMODULE dll;
    NVideoSurfaceCtorFn ctor;
    NVideoSurfaceDtorFn dtor;
    NVideoSurfaceShowFn show;
    NVideoSurfaceHideFn hide;
    NVideoSurfaceRequestDispFn request_disp;
    NPrimarySurfaceCtorFn primary_ctor;
    NPrimarySurfaceDtorFn primary_dtor;
    NPrimarySurfaceShowFn primary_show;
    NPrimarySurfaceHideFn primary_hide;
    NPrimarySurfaceFlipFn primary_flip;
    int loaded;
} NVideoSurfaceApi;

typedef struct NMonitorApi {
    NMonitorCtorFn ctor;
    NMonitorDtorFn dtor;
    NMonitorGetMonitorModeFn get_monitor_mode;
    NMonitorSetMonitorModeFn set_monitor_mode;
    NMonitorSetVideoPlaneMuteModeFn set_video_plane_mute_mode;
} NMonitorApi;

typedef struct NMonitorVideoPlaneMuteInfoLocal {
    int first;
    int second;
} NMonitorVideoPlaneMuteInfoLocal;

typedef struct NVideoStreamParams {
    unsigned long width;
    unsigned long height;
    unsigned long mode;
    unsigned long reserved[11];
} NVideoStreamParams;

typedef void (*UIFunctionDBClientCtorFn)(void *self, const wchar_t **server_names);
typedef void (*UIFunctionDBClientDtorFn)(void *self);
typedef void (*UIFunctionDBClientInitializeFn)(void *self);
typedef void (*UIFunctionDBClientConnectFn)(void *self, int server_id, int notify);
typedef void (*UIFunctionDBClientPushFuncIDFn)(void *self, int func_id);
typedef void (*UIFunctionDBClientPushArgIntFn)(void *self, int value);
typedef int (*UIFunctionDBClientExecFn)(void *self);
typedef void (*UIFunctionDBClientPopResultIntFn)(void *self, int *value);
typedef void (*UIFunctionDBClientExecuteEventFn)(void *self, const void *event_name);
typedef void (*UIFunctionDBClientExecuteEventIntFn)(void *self, const void *event_name, int value);
typedef void (*UIFunctionDBServerCallbackFn)(void *queue);
typedef void (*UserInterfaceCommonCtorFn)(void *self,
                                          UIFunctionDBServerCallbackFn *callbacks,
                                          const wchar_t **client_server_names,
                                          const wchar_t **service_names,
                                          const int *server_panel_ids);
typedef void (*UserInterfaceCommonDtorFn)(void *self);
typedef void (*UserInterfaceCommonInitializeFn)(void *self);
typedef void (*NStringCtorWideFn)(void *self, const wchar_t *text);
typedef void (*NStringDtorFn)(void *self);
typedef int (*IpiCamEvRecvNotifyCameraActivationEventFn)(int active);
typedef int (*IpiVfRequestCameraViewChangeToVFuncFn)(unsigned char active);
typedef void (*NAppInstanceSetHandleFn)(HINSTANCE instance);
typedef void (*IpiProcSharedMemoryCtorFn)(void *self);
typedef void (*IpiProcSharedMemoryDtorFn)(void *self);
typedef int (*IpiProcSharedMemoryOpenFn)(void *self, const wchar_t *name);
typedef int (*IpiProcSharedMemoryOpenSizedFn)(void *self, const wchar_t *name, long size);
typedef int (*IpiProcSharedMemoryCloseFn)(void *self, const wchar_t *name);
typedef void *(*IpiProcSharedMemoryGetAddressFn)(void *self);
typedef int (*IpiProcSharedMemoryLockFn)(void *self, unsigned long timeout_ms);
typedef void (*IpiProcSharedMemoryUnlockFn)(void *self);

typedef struct HmiFunctionDBApi {
    HMODULE dll;
    UserInterfaceCommonCtorFn ui_ctor;
    UserInterfaceCommonDtorFn ui_dtor;
    UserInterfaceCommonInitializeFn ui_initialize;
    UIFunctionDBClientCtorFn ctor;
    UIFunctionDBClientDtorFn dtor;
    UIFunctionDBClientInitializeFn initialize;
    UIFunctionDBClientConnectFn connect_to_server;
    UIFunctionDBClientPushFuncIDFn push_func_id;
    UIFunctionDBClientPushArgIntFn push_arg_int;
    UIFunctionDBClientExecFn exec_function_call;
    UIFunctionDBClientPopResultIntFn pop_result_int;
    UIFunctionDBClientExecuteEventFn execute_event;
    UIFunctionDBClientExecuteEventIntFn execute_event_int;
    void **client_ui_static;
    HMODULE nstandard_dll;
    NStringCtorWideFn nstring_ctor_wide;
    NStringDtorFn nstring_dtor;
    int loaded;
} HmiFunctionDBApi;

static NVideoApi g_api;
static NVideoSurfaceApi g_surface_api;
static NMonitorApi g_monitor_api;
static HmiFunctionDBApi g_hmi_fdb_api;
static unsigned char g_player_object[64];
static int g_player_constructed;
static unsigned char g_surface_object[64];
static int g_surface_constructed;
static int g_surface_visible;
static unsigned long g_surface_width;
static unsigned long g_surface_height;
static unsigned char g_camevrecv_hmi_surface[0xd8];
static unsigned char g_camevrecv_docview_surface[0xd8];
static int g_camevrecv_surfaces_constructed;
static unsigned char g_monitor_object[64];
static int g_monitor_constructed;
static int g_monitor_previous_mode = -1;
static int g_monitor_requested_mode = -1;
static int g_monitor_video_plane_mute_applied;
static int g_player_loadfile_path_active;
static unsigned char g_hmi_fdb_ui[0x80];
static void *g_hmi_fdb_client;
static int g_hmi_fdb_constructed;
static int g_hmi_fdb_video_start_active;
static HMODULE g_ipi_dll;
static IpiCamEvRecvNotifyCameraActivationEventFn g_ipi_camevrecv_notify_camera_activation;
static IpiVfRequestCameraViewChangeToVFuncFn g_ipi_vf_request_camera_view_change;
static int g_ipi_camevrecv_active;
static int g_ipi_vf_camera_view_active;
static IpiProcSharedMemoryCtorFn g_ipi_shmem_ctor;
static IpiProcSharedMemoryDtorFn g_ipi_shmem_dtor;
static IpiProcSharedMemoryOpenFn g_ipi_shmem_open;
static IpiProcSharedMemoryOpenSizedFn g_ipi_shmem_open_sized;
static IpiProcSharedMemoryCloseFn g_ipi_shmem_close;
static IpiProcSharedMemoryGetAddressFn g_ipi_shmem_get_address;
static IpiProcSharedMemoryLockFn g_ipi_shmem_lock;
static IpiProcSharedMemoryUnlockFn g_ipi_shmem_unlock;

static int nvideo_has_command_flag(const wchar_t *flag)
{
    const wchar_t *cmd;

    cmd = GetCommandLineW();
    return cmd && flag && wcsstr(cmd, flag) != 0;
}

static void nvideo_log(const char *fmt, ...)
{
#if SPA_ENABLE_VIDEO_DEBUG_LOGS
    HANDLE file;
    char line[512];
    DWORD written;
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = _vsnprintf(line, sizeof(line) - 3, fmt, ap);
    va_end(ap);
    if (len < 0) {
        len = sizeof(line) - 3;
    }
    line[len++] = '\r';
    line[len++] = '\n';
    line[len] = '\0';

    file = CreateFileW(L"\\Temp\\nvideo_plane.log",
                       GENERIC_WRITE,
                       FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL,
                       OPEN_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file == INVALID_HANDLE_VALUE) {
        file = CreateFileW(L"nvideo_plane.log",
                           GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL,
                           OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL,
                           NULL);
    }
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    SetFilePointer(file, 0, NULL, FILE_END);
    WriteFile(file, line, (DWORD)len, &written, NULL);
    CloseHandle(file);
#else
    (void)fmt;
#endif
}

static FARPROC nvideo_get_proc_named(const char *api_name, HMODULE dll, const WCHAR *name)
{
    FARPROC proc = GetProcAddressW(dll, name);
    nvideo_log("%s GetProcAddressW(%S) -> %p gle=%lu",
               api_name, name, proc, GetLastError());
    return proc;
}

static int nvideo_get_requested_monitor_mode(void)
{
    if (nvideo_has_command_flag(L"--monitor-mode-11")) {
        return 11;
    }
    if (nvideo_has_command_flag(L"--monitor-mode-12")) {
        return 12;
    }
    if (nvideo_has_command_flag(L"--monitor-mode-2")) {
        return 2;
    }
    return 12;
}

static int nvideo_should_use_player_loadfile_path(void)
{
    return nvideo_has_command_flag(L"--player-loadfile-path");
}

static int nvideo_should_use_native_loadfile_video(void)
{
    return nvideo_has_command_flag(L"--native-loadfile-video");
}

static int nvideo_should_use_renderer_surface_size(void)
{
    return nvideo_has_command_flag(L"--surface-renderer-output");
}

static int nvideo_should_use_native_player_window(void)
{
    return nvideo_has_command_flag(L"--native-player-window");
}

static int nvideo_should_use_camevrecv_vpu_window(void)
{
    return nvideo_has_command_flag(L"--camevrecv-vpu-window");
}

static int nvideo_should_use_camevrecv_flip_surfaces(void)
{
    return nvideo_has_command_flag(L"--camevrecv-flip-surfaces");
}

static int nvideo_should_write_camevrecv_shared_memory(void)
{
    return nvideo_has_command_flag(L"--camevrecv-write-shmem");
}

static int nvideo_should_request_vf_camera_view(void)
{
    if (nvideo_has_command_flag(L"--vf-camera-view-on")) {
        nvideo_log("VIDEO_IPI_VF_CAMERA_VIEW disabled reason=unsafe_static_IPILib_call_crashes_probe use=--vf-camera-view-on-unsafe");
        return 0;
    }
    return nvideo_has_command_flag(L"--vf-camera-view-on-unsafe");
}

static int nvideo_should_use_hmi_functiondb_video_start(void)
{
    return nvideo_has_command_flag(L"--hmi-funcdb-video-start");
}

static int nvideo_should_use_hmi_functiondb_vpu_display_info(void)
{
    return nvideo_has_command_flag(L"--hmi-funcdb-vpu-display-info");
}

static int nvideo_should_use_camevrecv_camera_activation(void)
{
    /*
     * Binary Ninja showed IPI_CamEvRecv::NotifyCameraActivationEvent is a static
     * wrapper, but probe54/probe55 proved it requires process-owned IPI context:
     * calling it from a standalone probe crashes inside IPILib and reboots CE.
     */
    if (nvideo_has_command_flag(L"--hmi-camevrecv-camera-active")) {
        nvideo_log("VIDEO_HMI_CAMEVRECV_NOTIFY disabled reason=unsafe_static_IPILib_call_crashes_probe use=--hmi-camevrecv-camera-active-unsafe");
        return 0;
    }
    return nvideo_has_command_flag(L"--hmi-camevrecv-camera-active-unsafe");
}

static int nvideo_should_use_hmi_exec_camevrecv_start(void)
{
    return nvideo_has_command_flag(L"--hmi-exec-camevrecv-start");
}

static int nvideo_should_use_hmi_exec_camevrecv_status(void)
{
    return nvideo_has_command_flag(L"--hmi-exec-camevrecv-status");
}

static int nvideo_should_use_hmi_exec_request_draw(void)
{
    return nvideo_has_command_flag(L"--hmi-exec-request-draw");
}

static int nvideo_get_hmi_video_input_type(void)
{
    if (nvideo_has_command_flag(L"--hmi-video-type-4")) {
        return 4;
    }
    if (nvideo_has_command_flag(L"--hmi-video-type-6")) {
        return 6;
    }
    if (nvideo_has_command_flag(L"--hmi-video-type-8")) {
        return 8;
    }
    if (nvideo_has_command_flag(L"--hmi-video-type-9")) {
        return 9;
    }
    return 7;
}

static int nvideo_load_api(void)
{
    if (g_api.loaded) {
        return g_api.dll != NULL;
    }

    ZeroMemory(&g_api, sizeof(g_api));
    g_api.loaded = 1;
    g_api.dll = LoadLibraryW(L"\\Windows\\NDeviceLib.dll");
    nvideo_log("LoadLibrary NDeviceLib -> %p gle=%lu", g_api.dll, GetLastError());
    if (!g_api.dll) {
        return 0;
    }

    g_api.ctor = (NVideoCtorFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"??0NVideoPlayerSystem@@QAA@K@Z");
    g_api.dtor = (NVideoDtorFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"??1NVideoPlayerSystem@@UAA@XZ");
    g_api.load_file_stream = (NVideoLoadFileStreamFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?LoadFile@NVideoPlayerSystem@@QAAKW4NVidDeviceType@@PAX@Z");
    g_api.load_file_path = (NVideoLoadFilePathFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?LoadFile@NVideoPlayerSystem@@QAAKPB_WHW4NVidDeviceType@@HKK@Z");
    g_api.play = (NVideoPlayFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?Play@NVideoPlayerSystem@@QAAKK@Z");
    g_api.stop = (NVideoStopFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?Stop@NVideoPlayerSystem@@QAAKXZ");
    g_api.set_window_size = (NVideoSetWindowSizeFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?SetWindowSize@NVideoPlayerSystem@@QAAKKK@Z");
    g_api.set_clip_area = (NVideoSetClipAreaFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?SetClipArea@NVideoPlayerSystem@@QAAKKKKK@Z");
    g_api.update_display_size = (NVideoUpdateDisplaySizeFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?UpdateDisplaySize@NVideoPlayerSystem@@QAAKXZ");
    g_api.update_video = (NVideoUpdateVideoFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?UpdateVideo@NVideoPlayerSystem@@QAAKXZ");
    g_api.hide_video_window = (NVideoHideVideoWindowFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?HideVideoWindow@NVideoPlayerSystem@@QAAKHH@Z");
    g_monitor_api.ctor = (NMonitorCtorFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"??0NMonitorSystem@@QAA@XZ");
    g_monitor_api.dtor = (NMonitorDtorFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"??1NMonitorSystem@@UAA@XZ");
    g_monitor_api.get_monitor_mode = (NMonitorGetMonitorModeFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?GetMonitorMode@NMonitorSystem@@QAAHXZ");
    g_monitor_api.set_monitor_mode = (NMonitorSetMonitorModeFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?SetMonitorMode@NMonitorSystem@@QAAHH@Z");
    g_monitor_api.set_video_plane_mute_mode = (NMonitorSetVideoPlaneMuteModeFn)nvideo_get_proc_named("NDeviceLib", g_api.dll, L"?SetVideoPlaneMuteMode@NMonitorSystem@@QAAHABVNMonitorVideoPlaneMuteInfo@@@Z");

    if (!g_api.ctor || !g_api.dtor || !g_api.load_file_stream ||
        !g_api.play || !g_api.stop || !g_api.set_window_size ||
        !g_api.set_clip_area || !g_api.update_display_size ||
        !g_api.update_video) {
        nvideo_log("NVideo API incomplete");
        return 0;
    }

    return 1;
}

static int nvideo_monitor_ensure_constructed(void);

static int nvideo_get_requested_video_plane_mute(NMonitorVideoPlaneMuteInfoLocal *info)
{
    if (!info) {
        return 0;
    }
    if (nvideo_has_command_flag(L"--video-plane-unmute-00")) {
        info->first = 0;
        info->second = 0;
        return 1;
    }
    if (nvideo_has_command_flag(L"--video-plane-unmute-01")) {
        info->first = 0;
        info->second = 1;
        return 1;
    }
    if (nvideo_has_command_flag(L"--video-plane-unmute-10")) {
        info->first = 1;
        info->second = 0;
        return 1;
    }
    if (nvideo_has_command_flag(L"--video-plane-mute-11")) {
        info->first = 1;
        info->second = 1;
        return 1;
    }
    return 0;
}

static void nvideo_monitor_request_video_plane_mute_mode(void)
{
    NMonitorVideoPlaneMuteInfoLocal info;
    int ret;

    if (!nvideo_get_requested_video_plane_mute(&info)) {
        nvideo_log("VIDEO_PLANE_MUTE_MODE skipped reason=no-command-flag");
        return;
    }
    if (!nvideo_monitor_ensure_constructed()) {
        nvideo_log("VIDEO_PLANE_MUTE_MODE unavailable reason=NMonitorSystem");
        return;
    }
    if (!g_monitor_api.set_video_plane_mute_mode) {
        nvideo_log("VIDEO_PLANE_MUTE_MODE unavailable reason=SetVideoPlaneMuteMode_missing");
        return;
    }
    ret = g_monitor_api.set_video_plane_mute_mode(g_monitor_object, &info);
    g_monitor_video_plane_mute_applied = 1;
    nvideo_log("VIDEO_PLANE_MUTE_MODE_SET first=%d second=%d ret=%d source=NMonitorSystem_cmd9",
               info.first, info.second, ret);
}

static int nvideo_monitor_ensure_constructed(void)
{
#if SPA_ENABLE_VIDEO_MONITOR_MODE_CONTROL
    if (nvideo_has_command_flag(L"--no-monitor-mode")) {
        nvideo_log("VIDEO_MONITOR_MODE skipped flag=no-monitor-mode");
        return 0;
    }
    if (!nvideo_load_api()) {
        nvideo_log("VIDEO_MONITOR_MODE unavailable reason=NDeviceLib");
        return 0;
    }
    if (!g_monitor_api.ctor || !g_monitor_api.set_monitor_mode) {
        nvideo_log("VIDEO_MONITOR_MODE unavailable reason=NMonitorSystem_API_incomplete");
        return 0;
    }
    if (!g_monitor_constructed) {
        ZeroMemory(g_monitor_object, sizeof(g_monitor_object));
        g_monitor_api.ctor(g_monitor_object);
        g_monitor_constructed = 1;
        nvideo_log("VIDEO_MONITOR_CREATED handle=%p", g_monitor_object);
    }
    return 1;
#else
    nvideo_log("VIDEO_MONITOR_MODE disabled feature=SPA_ENABLE_VIDEO_MONITOR_MODE_CONTROL");
    return 0;
#endif
}

static void nvideo_monitor_request_video_mode(void)
{
    int requested_mode;
    int previous_mode;
    int ret;

    if (!nvideo_monitor_ensure_constructed()) {
        return;
    }

    requested_mode = nvideo_get_requested_monitor_mode();
    previous_mode = -1;
    if (g_monitor_api.get_monitor_mode) {
        previous_mode = g_monitor_api.get_monitor_mode(g_monitor_object);
    }
    if (g_monitor_previous_mode < 0) {
        g_monitor_previous_mode = previous_mode;
    }
    g_monitor_requested_mode = requested_mode;
    nvideo_log("VIDEO_MONITOR_MODE_GET before=%d", previous_mode);
    ret = g_monitor_api.set_monitor_mode(g_monitor_object, requested_mode);
    nvideo_log("VIDEO_MONITOR_MODE_SET value=%d ret=%d source=HMIManager_EventDispatchFin",
               requested_mode, ret);
}

static void nvideo_monitor_restore_previous_mode(void)
{
    NMonitorVideoPlaneMuteInfoLocal mute_info;
    int ret;

    if (!g_monitor_constructed) {
        return;
    }
    if (g_monitor_video_plane_mute_applied && g_monitor_api.set_video_plane_mute_mode) {
        mute_info.first = 1;
        mute_info.second = 1;
        ret = g_monitor_api.set_video_plane_mute_mode(g_monitor_object, &mute_info);
        nvideo_log("VIDEO_PLANE_MUTE_MODE_RESTORE first=1 second=1 ret=%d", ret);
        g_monitor_video_plane_mute_applied = 0;
    }
    if (g_monitor_api.set_monitor_mode && g_monitor_previous_mode >= 0 &&
        g_monitor_previous_mode != g_monitor_requested_mode) {
        ret = g_monitor_api.set_monitor_mode(g_monitor_object, g_monitor_previous_mode);
        nvideo_log("VIDEO_MONITOR_MODE_RESTORE value=%d ret=%d",
                   g_monitor_previous_mode, ret);
    } else {
        nvideo_log("VIDEO_MONITOR_MODE_RESTORE skipped previous=%d requested=%d",
                   g_monitor_previous_mode, g_monitor_requested_mode);
    }
    if (g_monitor_api.dtor) {
        g_monitor_api.dtor(g_monitor_object);
    }
    ZeroMemory(g_monitor_object, sizeof(g_monitor_object));
    g_monitor_constructed = 0;
    g_monitor_previous_mode = -1;
    g_monitor_requested_mode = -1;
    g_monitor_video_plane_mute_applied = 0;
}

static int nvideo_load_surface_api(void)
{
    if (g_surface_api.loaded) {
        return g_surface_api.dll != NULL;
    }

    ZeroMemory(&g_surface_api, sizeof(g_surface_api));
    g_surface_api.loaded = 1;
    g_surface_api.dll = LoadLibraryW(L"\\Windows\\GraphicsLib.dll");
    nvideo_log("VIDEO_DISPLAY_STRATEGY=video_plane owner=GraphicsLib.NVideoSurface");
    nvideo_log("LoadLibrary GraphicsLib -> %p gle=%lu", g_surface_api.dll, GetLastError());
    if (!g_surface_api.dll) {
        return 0;
    }

    g_surface_api.ctor = (NVideoSurfaceCtorFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"??0NVideoSurface@@QAA@XZ");
    g_surface_api.dtor = (NVideoSurfaceDtorFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"??1NVideoSurface@@UAA@XZ");
    g_surface_api.show = (NVideoSurfaceShowFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?Show@NVideoSurface@@QAAXHHHHHHHH@Z");
    g_surface_api.hide = (NVideoSurfaceHideFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?Hide@NVideoSurface@@QAAXH@Z");
    g_surface_api.request_disp = (NVideoSurfaceRequestDispFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?RequestDisp@NVideoSurface@@AAAXH@Z");
    g_surface_api.primary_ctor = (NPrimarySurfaceCtorFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"??0NPrimarySurface@@QAA@HH@Z");
    g_surface_api.primary_dtor = (NPrimarySurfaceDtorFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"??1NPrimarySurface@@UAA@XZ");
    g_surface_api.primary_show = (NPrimarySurfaceShowFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?Show@NPrimarySurface@@QAAXXZ");
    g_surface_api.primary_hide = (NPrimarySurfaceHideFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?Hide@NPrimarySurface@@QAAXXZ");
    g_surface_api.primary_flip = (NPrimarySurfaceFlipFn)nvideo_get_proc_named("GraphicsLib", g_surface_api.dll, L"?Flip@NPrimarySurface@@QAAXHH@Z");

    if (!g_surface_api.ctor || !g_surface_api.dtor ||
        !g_surface_api.show || !g_surface_api.hide) {
        nvideo_log("VIDEO_ERROR reason=GraphicsLib NVideoSurface API incomplete");
        return 0;
    }
    if (nvideo_should_use_camevrecv_flip_surfaces() &&
        (!g_surface_api.primary_ctor || !g_surface_api.primary_dtor ||
         !g_surface_api.primary_show || !g_surface_api.primary_hide ||
         !g_surface_api.primary_flip)) {
        nvideo_log("VIDEO_ERROR reason=GraphicsLib NPrimarySurface API incomplete flag=--camevrecv-flip-surfaces");
        return 0;
    }

    return 1;
}

static FARPROC nvideo_get_hmi_proc(const WCHAR *name)
{
    FARPROC proc;

    proc = GetProcAddressW(g_hmi_fdb_api.dll, name);
    nvideo_log("UICommonLib GetProcAddressW(%S) -> %p gle=%lu",
               name, proc, GetLastError());
    return proc;
}

static int nvideo_hmi_fdb_load_api(void)
{
    if (g_hmi_fdb_api.loaded) {
        return g_hmi_fdb_api.dll != NULL;
    }

    ZeroMemory(&g_hmi_fdb_api, sizeof(g_hmi_fdb_api));
    g_hmi_fdb_api.loaded = 1;
    g_hmi_fdb_api.dll = LoadLibraryW(L"\\Windows\\UICommonLib.dll");
    nvideo_log("LoadLibrary UICommonLib -> %p gle=%lu",
               g_hmi_fdb_api.dll, GetLastError());
    if (!g_hmi_fdb_api.dll) {
        return 0;
    }

    g_hmi_fdb_api.ui_ctor = (UserInterfaceCommonCtorFn)nvideo_get_hmi_proc(L"??0UserInterfaceCommon@@QAA@PAP6AXPAVUI_FunctionDBQueue@@@ZPAPB_W2PBH@Z");
    g_hmi_fdb_api.ui_dtor = (UserInterfaceCommonDtorFn)nvideo_get_hmi_proc(L"??1UserInterfaceCommon@@UAA@XZ");
    g_hmi_fdb_api.ui_initialize = (UserInterfaceCommonInitializeFn)nvideo_get_hmi_proc(L"?Initialize@UserInterfaceCommon@@UAAXXZ");
    g_hmi_fdb_api.ctor = (UIFunctionDBClientCtorFn)nvideo_get_hmi_proc(L"??0UI_FunctionDBClient@@QAA@PAPB_W@Z");
    g_hmi_fdb_api.dtor = (UIFunctionDBClientDtorFn)nvideo_get_hmi_proc(L"??1UI_FunctionDBClient@@UAA@XZ");
    g_hmi_fdb_api.initialize = (UIFunctionDBClientInitializeFn)nvideo_get_hmi_proc(L"?Initialize@UI_FunctionDBClient@@QAAXXZ");
    g_hmi_fdb_api.connect_to_server = (UIFunctionDBClientConnectFn)nvideo_get_hmi_proc(L"?ConnectToServer@UI_FunctionDBClient@@IAAXHH@Z");
    g_hmi_fdb_api.push_func_id = (UIFunctionDBClientPushFuncIDFn)nvideo_get_hmi_proc(L"?PushFuncID@UI_FunctionDBClient@@QAAXH@Z");
    g_hmi_fdb_api.push_arg_int = (UIFunctionDBClientPushArgIntFn)nvideo_get_hmi_proc(L"?PushArg@UI_FunctionDBClient@@QAAXH@Z");
    g_hmi_fdb_api.exec_function_call = (UIFunctionDBClientExecFn)nvideo_get_hmi_proc(L"?ExecFunctionCall@UI_FunctionDBClient@@QAAHXZ");
    g_hmi_fdb_api.pop_result_int = (UIFunctionDBClientPopResultIntFn)nvideo_get_hmi_proc(L"?PopResult@UI_FunctionDBClient@@QAAXAAH@Z");
    g_hmi_fdb_api.execute_event = (UIFunctionDBClientExecuteEventFn)nvideo_get_hmi_proc(L"?ExecuteSpecifiedEvent@UI_FunctionDBClient@@IAAXABVNString@@@Z");
    g_hmi_fdb_api.execute_event_int = (UIFunctionDBClientExecuteEventIntFn)nvideo_get_hmi_proc(L"?ExecuteSpecifiedEvent@UI_FunctionDBClient@@IAAXABVNString@@H@Z");
    g_hmi_fdb_api.client_ui_static = (void **)nvideo_get_hmi_proc(L"?m_pUserInterface@UI_FunctionDBClient@@0PAVUserInterfaceCommon@@A");
    g_hmi_fdb_api.nstandard_dll = LoadLibraryW(L"\\Windows\\NStandardLib.dll");
    nvideo_log("LoadLibrary NStandardLib(for NString) -> %p gle=%lu",
               g_hmi_fdb_api.nstandard_dll,
               GetLastError());
    if (g_hmi_fdb_api.nstandard_dll) {
        g_hmi_fdb_api.nstring_ctor_wide = (NStringCtorWideFn)GetProcAddressW(
            g_hmi_fdb_api.nstandard_dll,
            L"??0NString@@QAA@PB_W@Z");
        g_hmi_fdb_api.nstring_dtor = (NStringDtorFn)GetProcAddressW(
            g_hmi_fdb_api.nstandard_dll,
            L"??1NString@@UAA@XZ");
        nvideo_log("NStandardLib NString ctor=%p dtor=%p gle=%lu",
                   g_hmi_fdb_api.nstring_ctor_wide,
                   g_hmi_fdb_api.nstring_dtor,
                   GetLastError());
    }

    if (!g_hmi_fdb_api.ui_ctor || !g_hmi_fdb_api.ui_dtor ||
        !g_hmi_fdb_api.ui_initialize ||
        !g_hmi_fdb_api.ctor || !g_hmi_fdb_api.dtor ||
        !g_hmi_fdb_api.initialize || !g_hmi_fdb_api.connect_to_server ||
        !g_hmi_fdb_api.push_func_id || !g_hmi_fdb_api.push_arg_int ||
        !g_hmi_fdb_api.exec_function_call || !g_hmi_fdb_api.pop_result_int ||
        !g_hmi_fdb_api.client_ui_static) {
        nvideo_log("VIDEO_HMI_FUNCDB_ERROR reason=UICommonLib_API_incomplete");
        return 0;
    }
    return 1;
}

static int nvideo_hmi_fdb_ensure_constructed(void)
{
    static const wchar_t *server_names[] = {
        L"HMIMANAGER",
        NULL
    };
    static const wchar_t *service_names[] = {
        L"HMI_VIDEO_PROBE",
        NULL
    };
    static UIFunctionDBServerCallbackFn callbacks[] = {
        NULL
    };
    static const int panel_ids[] = {
        0
    };
    int i;

    if (!nvideo_hmi_fdb_load_api()) {
        return 0;
    }
    if (g_hmi_fdb_constructed) {
        return 1;
    }

    ZeroMemory(g_hmi_fdb_ui, sizeof(g_hmi_fdb_ui));
    g_hmi_fdb_api.ui_ctor(g_hmi_fdb_ui, callbacks, server_names,
                          service_names, panel_ids);
    g_hmi_fdb_api.ui_initialize(g_hmi_fdb_ui);
    g_hmi_fdb_client = *(void **)(g_hmi_fdb_ui + 0x40);
    if (!g_hmi_fdb_client) {
        nvideo_log("VIDEO_HMI_FUNCDB_ERROR reason=UserInterfaceCommon_client_missing");
        return 0;
    }
    g_hmi_fdb_api.initialize(g_hmi_fdb_client);
    g_hmi_fdb_constructed = 1;
    nvideo_log("VIDEO_HMI_FUNCDB_CLIENT_CREATED ui=%p handle=%p target=HMIMANAGER",
               g_hmi_fdb_ui,
               g_hmi_fdb_client);

    for (i = 0; i < 40; ++i) {
        g_hmi_fdb_api.connect_to_server(g_hmi_fdb_client, i, 0);
    }
    nvideo_log("VIDEO_HMI_FUNCDB_CONNECT_SWEEP ids=0..39 target=HMIMANAGER");
    return 1;
}

static int nvideo_hmi_fdb_call_int(int func_id, int value, const char *name)
{
    int exec_result;
    int call_result;

    if (!nvideo_hmi_fdb_ensure_constructed()) {
        nvideo_log("VIDEO_HMI_FUNCDB_%s skipped reason=client_unavailable", name);
        return 0;
    }

    call_result = 0;
    nvideo_log("VIDEO_HMI_FUNCDB_%s_ENTER func=0x%04x value=%d",
               name, func_id, value);
    g_hmi_fdb_api.push_func_id(g_hmi_fdb_client, func_id);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, value);
    exec_result = g_hmi_fdb_api.exec_function_call(g_hmi_fdb_client);
    if (exec_result) {
        g_hmi_fdb_api.pop_result_int(g_hmi_fdb_client, &call_result);
    }
    nvideo_log("VIDEO_HMI_FUNCDB_%s_RESULT exec=%d result=%d",
               name, exec_result, call_result);
    return exec_result && call_result == 1;
}

static int nvideo_hmi_fdb_call_int5(int func_id,
                                    int a,
                                    int b,
                                    int c,
                                    int d,
                                    int e,
                                    const char *name)
{
    int exec_result;
    int call_result;

    if (!nvideo_hmi_fdb_ensure_constructed()) {
        nvideo_log("VIDEO_HMI_FUNCDB_%s skipped reason=client_unavailable", name);
        return 0;
    }

    call_result = 0;
    nvideo_log("VIDEO_HMI_FUNCDB_%s_ENTER func=0x%04x args=%d,%d,%d,%d,%d",
               name, func_id, a, b, c, d, e);
    g_hmi_fdb_api.push_func_id(g_hmi_fdb_client, func_id);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, a);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, b);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, c);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, d);
    g_hmi_fdb_api.push_arg_int(g_hmi_fdb_client, e);
    exec_result = g_hmi_fdb_api.exec_function_call(g_hmi_fdb_client);
    if (exec_result) {
        g_hmi_fdb_api.pop_result_int(g_hmi_fdb_client, &call_result);
    }
    nvideo_log("VIDEO_HMI_FUNCDB_%s_RESULT exec=%d result=%d",
               name, exec_result, call_result);
    return exec_result && call_result == 1;
}

static int nvideo_hmi_fdb_execute_event_int(const wchar_t *event_name,
                                            int value,
                                            const char *label)
{
    unsigned char nstring_event[64];

    if (!nvideo_hmi_fdb_ensure_constructed()) {
        nvideo_log("VIDEO_HMI_EXEC_EVENT_%s skipped reason=client_unavailable", label);
        return 0;
    }
    if (!g_hmi_fdb_api.execute_event_int ||
        !g_hmi_fdb_api.nstring_ctor_wide ||
        !g_hmi_fdb_api.nstring_dtor) {
        nvideo_log("VIDEO_HMI_EXEC_EVENT_%s skipped reason=API_incomplete exec=%p ctor=%p dtor=%p",
                   label,
                   g_hmi_fdb_api.execute_event_int,
                   g_hmi_fdb_api.nstring_ctor_wide,
                   g_hmi_fdb_api.nstring_dtor);
        return 0;
    }

    ZeroMemory(nstring_event, sizeof(nstring_event));
    g_hmi_fdb_api.nstring_ctor_wide(nstring_event, event_name);
    nvideo_log("VIDEO_HMI_EXEC_EVENT_%s_ENTER event=%S value=%d transport=UICommonLib",
               label,
               event_name,
               value);
    g_hmi_fdb_api.execute_event_int(g_hmi_fdb_client, nstring_event, value);
    g_hmi_fdb_api.nstring_dtor(nstring_event);
    nvideo_log("VIDEO_HMI_EXEC_EVENT_%s_ISSUED event=%S value=%d",
               label,
               event_name,
               value);
    return 1;
}

static int nvideo_hmi_fdb_execute_event(const wchar_t *event_name,
                                        const char *label)
{
    unsigned char nstring_event[64];

    if (!nvideo_hmi_fdb_ensure_constructed()) {
        nvideo_log("VIDEO_HMI_EXEC_EVENT_%s skipped reason=client_unavailable", label);
        return 0;
    }
    if (!g_hmi_fdb_api.execute_event ||
        !g_hmi_fdb_api.nstring_ctor_wide ||
        !g_hmi_fdb_api.nstring_dtor) {
        nvideo_log("VIDEO_HMI_EXEC_EVENT_%s skipped reason=API_incomplete exec=%p ctor=%p dtor=%p",
                   label,
                   g_hmi_fdb_api.execute_event,
                   g_hmi_fdb_api.nstring_ctor_wide,
                   g_hmi_fdb_api.nstring_dtor);
        return 0;
    }

    ZeroMemory(nstring_event, sizeof(nstring_event));
    g_hmi_fdb_api.nstring_ctor_wide(nstring_event, event_name);
    nvideo_log("VIDEO_HMI_EXEC_EVENT_%s_ENTER event=%S transport=UICommonLib",
               label,
               event_name);
    g_hmi_fdb_api.execute_event(g_hmi_fdb_client, nstring_event);
    g_hmi_fdb_api.nstring_dtor(nstring_event);
    nvideo_log("VIDEO_HMI_EXEC_EVENT_%s_ISSUED event=%S",
               label,
               event_name);
    return 1;
}

static void nvideo_hmi_request_script_events(void)
{
    if (nvideo_should_use_hmi_exec_camevrecv_start()) {
        nvideo_hmi_fdb_execute_event_int(L"CamEvRecvRearCameraStart",
                                         1,
                                         "CAMEVRECV_START");
    }
    if (nvideo_should_use_hmi_exec_camevrecv_status()) {
        nvideo_hmi_fdb_execute_event_int(L"CamEvRecvCameraStatus",
                                         1,
                                         "CAMEVRECV_STATUS");
    }
    if (nvideo_should_use_hmi_exec_request_draw()) {
        nvideo_hmi_fdb_execute_event(L"UI_FUNCDB_SERVER_REQUEST_DRAW",
                                     "REQUEST_DRAW");
    }
}

static int nvideo_hmi_fdb_call_vpu_display_info(int x,
                                                int y,
                                                int width,
                                                int height,
                                                int type)
{
    int ok;

    if (!nvideo_should_use_hmi_functiondb_vpu_display_info()) {
        nvideo_log("VIDEO_HMI_FUNCDB_VPU_DISPLAY_INFO skipped flag=--hmi-funcdb-vpu-display-info");
        return 0;
    }

    /*
     * BN evidence: native playback logs UIHMIService::SetVPUDisplayInfo,
     * then EBSF_fHMI__setVPULayout. Probe53 proved 0xba enters the nearby
     * keyboard-layout EBSF region. In HMIManager's fHMI string order,
     * setVPULayout is four slots before that keyboard entry, making 0xb6 the
     * current guarded candidate.
     */
    ok = nvideo_hmi_fdb_call_int5(0xb6,
                                  x,
                                  y,
                                  width,
                                  height,
                                  type,
                                  "VPU_DISPLAY_INFO_SET_VPU_LAYOUT");
    nvideo_log("VIDEO_HMI_FUNCDB_VPU_DISPLAY_INFO funcdb=0xb6 x=%d y=%d w=%d h=%d type=%d accepted=%d source=HMIManager_EBSF_fHMI_setVPULayout_candidate",
               x, y, width, height, type, ok);
    return ok;
}

static int nvideo_hmi_request_video_input_start(void)
{
    int type;
    int ok;

    if (!nvideo_should_use_hmi_functiondb_video_start()) {
        nvideo_log("VIDEO_HMI_FUNCDB_START skipped flag=--hmi-funcdb-video-start");
        return 0;
    }

    type = nvideo_get_hmi_video_input_type();
    ok = nvideo_hmi_fdb_call_int(0x99, type, "REQUEST_VIDEO_INPUT_START");
    g_hmi_fdb_video_start_active = ok;
    nvideo_log("VIDEO_HMI_REQUEST_START funcdb=0x99 type=%d accepted=%d source=HMIManager_requestVideoInputStart",
               type, ok);
    return ok;
}

static void nvideo_hmi_request_video_input_stop(void)
{
    int type;

    if (!g_hmi_fdb_constructed || !nvideo_should_use_hmi_functiondb_video_start()) {
        return;
    }

    type = nvideo_get_hmi_video_input_type();
    nvideo_hmi_fdb_call_int(0x9a, type, "REQUEST_VIDEO_INPUT_STOP");
    g_hmi_fdb_video_start_active = 0;
}

static void nvideo_hmi_fdb_destroy(void)
{
    if (g_hmi_fdb_constructed) {
        /*
         * UICommonLib owns EB helper threads after UserInterfaceCommon::Initialize.
         * The native apps let process shutdown tear those down; calling the
         * destructor from this short-lived probe crashes inside EBLib.
         */
        nvideo_log("VIDEO_HMI_FUNCDB_CLIENT_DESTROY_SKIPPED reason=EBLib_destructor_crashes_probe_process");
        g_hmi_fdb_client = NULL;
        g_hmi_fdb_constructed = 0;
        g_hmi_fdb_video_start_active = 0;
    }
}

static int nvideo_ipi_load_api(void)
{
    HMODULE nstandard;
    NAppInstanceSetHandleFn set_handle;

    if (g_ipi_dll) {
        return g_ipi_camevrecv_notify_camera_activation != NULL;
    }

    nstandard = LoadLibraryW(L"\\Windows\\NStandardLib.dll");
    nvideo_log("LoadLibrary NStandardLib -> %p gle=%lu", nstandard, GetLastError());
    if (nstandard) {
        set_handle = (NAppInstanceSetHandleFn)GetProcAddressW(
            nstandard,
            L"?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z");
        nvideo_log("NStandardLib GetProcAddressW(NAppInstance::SetHandle) -> %p gle=%lu",
                   set_handle,
                   GetLastError());
        if (set_handle) {
            set_handle(GetModuleHandleW(NULL));
            nvideo_log("NAppInstance::SetHandle called source=CamEvRecv_probe");
        }
    }

    g_ipi_dll = LoadLibraryW(L"\\Windows\\IPILib.dll");
    nvideo_log("LoadLibrary IPILib -> %p gle=%lu", g_ipi_dll, GetLastError());
    if (!g_ipi_dll) {
        return 0;
    }
    g_ipi_camevrecv_notify_camera_activation =
        (IpiCamEvRecvNotifyCameraActivationEventFn)GetProcAddressW(
            g_ipi_dll,
            L"?NotifyCameraActivationEvent@IPI_CamEvRecv@@SA?AW4IPI_RESULT@@H@Z");
    nvideo_log("IPILib GetProcAddressW(IPI_CamEvRecv::NotifyCameraActivationEvent) -> %p gle=%lu",
               g_ipi_camevrecv_notify_camera_activation,
               GetLastError());
    return g_ipi_camevrecv_notify_camera_activation != NULL;
}

static void nvideo_ipi_set_app_handle_for_static_calls(void)
{
    HMODULE nstandard;
    NAppInstanceSetHandleFn set_handle;

    nstandard = LoadLibraryW(L"\\Windows\\NStandardLib.dll");
    nvideo_log("LoadLibrary NStandardLib(static_ipi) -> %p gle=%lu",
               nstandard, GetLastError());
    if (!nstandard) {
        return;
    }
    set_handle = (NAppInstanceSetHandleFn)GetProcAddressW(
        nstandard,
        L"?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z");
    nvideo_log("NStandardLib GetProcAddressW(NAppInstance::SetHandle static_ipi) -> %p gle=%lu",
               set_handle,
               GetLastError());
    if (set_handle) {
        set_handle(GetModuleHandleW(NULL));
        nvideo_log("NAppInstance::SetHandle called source=static_ipi");
    }
}

static int nvideo_ipi_load_vf_api(void)
{
    if (!g_ipi_dll) {
        nvideo_ipi_set_app_handle_for_static_calls();
        g_ipi_dll = LoadLibraryW(L"\\Windows\\IPILib.dll");
        nvideo_log("LoadLibrary IPILib(vf) -> %p gle=%lu",
                   g_ipi_dll, GetLastError());
    }
    if (!g_ipi_dll) {
        return 0;
    }
    if (!g_ipi_vf_request_camera_view_change) {
        g_ipi_vf_request_camera_view_change =
            (IpiVfRequestCameraViewChangeToVFuncFn)GetProcAddressW(
                g_ipi_dll,
                L"?RequestCameraViewChangeToVFunc@IPI_VF@@SA?AW4IPI_RESULT@@E@Z");
        nvideo_log("IPILib GetProcAddressW(IPI_VF::RequestCameraViewChangeToVFunc) -> %p gle=%lu",
                   g_ipi_vf_request_camera_view_change,
                   GetLastError());
    }
    return g_ipi_vf_request_camera_view_change != NULL;
}

static int nvideo_ipi_request_vf_camera_view(int active)
{
    int result;

    if (!nvideo_should_request_vf_camera_view()) {
        nvideo_log("VIDEO_IPI_VF_CAMERA_VIEW skipped flag=--vf-camera-view-on active=%d",
                   active);
        return 0;
    }
    if (!nvideo_ipi_load_vf_api()) {
        nvideo_log("VIDEO_IPI_VF_CAMERA_VIEW skipped reason=IPILib_VF_API_unavailable active=%d",
                   active);
        return 0;
    }
    result = g_ipi_vf_request_camera_view_change((unsigned char)(active ? 1 : 0));
    g_ipi_vf_camera_view_active = active ? 1 : 0;
    nvideo_log("VIDEO_IPI_VF_CAMERA_VIEW active=%d result=%d source=IPI_VF_RequestCameraViewChangeToVFunc",
               active, result);
    return result == 0 || result == 1;
}

static int nvideo_ipi_load_shared_memory_api(void)
{
    if (!g_ipi_dll) {
        g_ipi_dll = LoadLibraryW(L"\\Windows\\IPILib.dll");
        nvideo_log("LoadLibrary IPILib(shared_memory) -> %p gle=%lu",
                   g_ipi_dll, GetLastError());
    }
    if (!g_ipi_dll) {
        return 0;
    }

    if (!g_ipi_shmem_ctor) {
        g_ipi_shmem_ctor = (IpiProcSharedMemoryCtorFn)GetProcAddressW(
            g_ipi_dll, L"??0IPI_ProcSharedMemory@@QAA@XZ");
        g_ipi_shmem_dtor = (IpiProcSharedMemoryDtorFn)GetProcAddressW(
            g_ipi_dll, L"??1IPI_ProcSharedMemory@@QAA@XZ");
        g_ipi_shmem_open = (IpiProcSharedMemoryOpenFn)GetProcAddressW(
            g_ipi_dll, L"?Open@IPI_ProcSharedMemory@@QAAHPB_W@Z");
        g_ipi_shmem_open_sized = (IpiProcSharedMemoryOpenSizedFn)GetProcAddressW(
            g_ipi_dll, L"?Open@IPI_ProcSharedMemory@@QAAHPB_WJ@Z");
        g_ipi_shmem_close = (IpiProcSharedMemoryCloseFn)GetProcAddressW(
            g_ipi_dll, L"?Close@IPI_ProcSharedMemory@@QAAHPB_W@Z");
        g_ipi_shmem_get_address = (IpiProcSharedMemoryGetAddressFn)GetProcAddressW(
            g_ipi_dll, L"?GetAddress@IPI_ProcSharedMemory@@QAAPAEXZ");
        g_ipi_shmem_lock = (IpiProcSharedMemoryLockFn)GetProcAddressW(
            g_ipi_dll, L"?Lock@IPI_ProcSharedMemory@@QAAHK@Z");
        g_ipi_shmem_unlock = (IpiProcSharedMemoryUnlockFn)GetProcAddressW(
            g_ipi_dll, L"?Unlock@IPI_ProcSharedMemory@@QAAXXZ");
        nvideo_log("IPILib IPI_ProcSharedMemory ctor=%p dtor=%p open=%p open_sized=%p close=%p addr=%p lock=%p unlock=%p gle=%lu",
                   g_ipi_shmem_ctor,
                   g_ipi_shmem_dtor,
                   g_ipi_shmem_open,
                   g_ipi_shmem_open_sized,
                   g_ipi_shmem_close,
                   g_ipi_shmem_get_address,
                   g_ipi_shmem_lock,
                   g_ipi_shmem_unlock,
                   GetLastError());
    }

    return g_ipi_shmem_ctor && g_ipi_shmem_dtor &&
           g_ipi_shmem_open && g_ipi_shmem_get_address;
}

static int nvideo_write_camevrecv_shared_memory(unsigned long x,
                                                unsigned long y,
                                                unsigned long width,
                                                unsigned long height)
{
    unsigned char shmem[0x140];
    volatile long *values;
    int opened;
    int locked;
    int close_ret;

    if (!nvideo_should_write_camevrecv_shared_memory()) {
        return 0;
    }
    if (!nvideo_ipi_load_shared_memory_api()) {
        nvideo_log("VIDEO_CAMEVRECV_SHMEM skipped reason=IPI_ProcSharedMemory_API_missing");
        return 0;
    }

    ZeroMemory(shmem, sizeof(shmem));
    g_ipi_shmem_ctor(shmem);
    opened = g_ipi_shmem_open(shmem, L"CAMRev_Cmd_Mem");
    if (!opened && g_ipi_shmem_open_sized) {
        opened = g_ipi_shmem_open_sized(shmem, L"CAMRev_Cmd_Mem", 0x14);
        nvideo_log("VIDEO_CAMEVRECV_SHMEM open_sized name=CAMRev_Cmd_Mem size=20 ret=%d",
                   opened);
    } else {
        nvideo_log("VIDEO_CAMEVRECV_SHMEM open name=CAMRev_Cmd_Mem ret=%d",
                   opened);
    }
    if (!opened) {
        g_ipi_shmem_dtor(shmem);
        return 0;
    }

    locked = 0;
    if (g_ipi_shmem_lock) {
        locked = g_ipi_shmem_lock(shmem, 1000);
        nvideo_log("VIDEO_CAMEVRECV_SHMEM lock ret=%d", locked);
    }
    values = (volatile long *)g_ipi_shmem_get_address(shmem);
    if (!values) {
        nvideo_log("VIDEO_CAMEVRECV_SHMEM skipped reason=null_address");
        if (g_ipi_shmem_unlock) {
            g_ipi_shmem_unlock(shmem);
        }
        if (g_ipi_shmem_close) {
            g_ipi_shmem_close(shmem, L"CAMRev_Cmd_Mem");
        }
        g_ipi_shmem_dtor(shmem);
        return 0;
    }

    values[0] = 12;
    values[1] = (long)x;
    values[2] = (long)y;
    values[3] = (long)width;
    values[4] = (long)height;
    nvideo_log("VIDEO_CAMEVRECV_SHMEM write mon=12 x=%lu y=%lu w=%lu h=%lu addr=%p source=CAMRev_Cmd_Mem",
               x, y, width, height, values);

    if (g_ipi_shmem_unlock) {
        g_ipi_shmem_unlock(shmem);
    }
    close_ret = 0;
    if (g_ipi_shmem_close) {
        close_ret = g_ipi_shmem_close(shmem, L"CAMRev_Cmd_Mem");
    }
    nvideo_log("VIDEO_CAMEVRECV_SHMEM close ret=%d", close_ret);
    g_ipi_shmem_dtor(shmem);
    return 1;
}

static int nvideo_ipi_notify_camevrecv_camera_activation(int active)
{
    int result;

    if (!nvideo_should_use_camevrecv_camera_activation()) {
        nvideo_log("VIDEO_HMI_CAMEVRECV_NOTIFY skipped flag=--hmi-camevrecv-camera-active");
        return 0;
    }
    if (!nvideo_ipi_load_api()) {
        nvideo_log("VIDEO_HMI_CAMEVRECV_NOTIFY skipped reason=IPILib_API_unavailable active=%d",
                   active);
        return 0;
    }
    result = g_ipi_camevrecv_notify_camera_activation(active);
    g_ipi_camevrecv_active = active ? 1 : 0;
    nvideo_log("VIDEO_HMI_CAMEVRECV_NOTIFY active=%d result=%d source=IPI_CamEvRecv_NotifyCameraActivationEvent",
               active,
               result);
    return result == 0 || result == 1;
}

static void nvideo_construct(unsigned char *object)
{
    ZeroMemory(object, 64);
    g_api.ctor(object, 0);
}

static void nvideo_destruct(unsigned char *object)
{
    if (g_api.dtor) {
        g_api.dtor(object);
    }
}

static int nvideo_surface_ensure_constructed(void)
{
    if (!nvideo_load_surface_api()) {
        return 0;
    }
    if (!g_surface_constructed) {
        ZeroMemory(g_surface_object, sizeof(g_surface_object));
        g_surface_api.ctor(g_surface_object);
        g_surface_constructed = 1;
        nvideo_log("VIDEO_SURFACE_CREATED handle=%p", g_surface_object);
    }
    return 1;
}

static int nvideo_camevrecv_surfaces_ensure_constructed(void)
{
    if (!nvideo_should_use_camevrecv_flip_surfaces()) {
        return 0;
    }
    if (!nvideo_load_surface_api()) {
        return 0;
    }
    if (!g_surface_api.primary_ctor || !g_surface_api.primary_dtor ||
        !g_surface_api.primary_show || !g_surface_api.primary_hide ||
        !g_surface_api.primary_flip) {
        nvideo_log("VIDEO_CAMEVRECV_SURFACE_FLIP skipped reason=NPrimarySurface_API_missing");
        return 0;
    }
    if (!g_camevrecv_surfaces_constructed) {
        ZeroMemory(g_camevrecv_hmi_surface, sizeof(g_camevrecv_hmi_surface));
        ZeroMemory(g_camevrecv_docview_surface, sizeof(g_camevrecv_docview_surface));
        g_surface_api.primary_ctor(g_camevrecv_hmi_surface, 0, 1);
        g_surface_api.primary_ctor(g_camevrecv_docview_surface, 2, 1);
        g_camevrecv_surfaces_constructed = 1;
        nvideo_log("VIDEO_CAMEVRECV_SURFACE_FLIP primary_created hmi=%p docview=%p source=CamEvRecv_Cmd_ViewMode",
                   g_camevrecv_hmi_surface, g_camevrecv_docview_surface);
    }
    return 1;
}

static void nvideo_camevrecv_flip_surfaces_show(void)
{
    if (!nvideo_camevrecv_surfaces_ensure_constructed()) {
        return;
    }

    g_surface_api.primary_show(g_camevrecv_hmi_surface);
    g_surface_api.primary_flip(g_camevrecv_hmi_surface, 0, 0);
    g_surface_api.primary_hide(g_camevrecv_docview_surface);
    g_surface_api.primary_flip(g_camevrecv_docview_surface, 0, 0);
    nvideo_log("VIDEO_CAMEVRECV_SURFACE_FLIP hmi=show_flip docview=hide_flip source=CamEvRecv_SurfaceShowTimer");
}

static void nvideo_camevrecv_surfaces_destroy(void)
{
    if (!g_camevrecv_surfaces_constructed) {
        return;
    }
    if (g_surface_api.primary_show && g_surface_api.primary_hide &&
        g_surface_api.primary_flip) {
        g_surface_api.primary_show(g_camevrecv_hmi_surface);
        g_surface_api.primary_flip(g_camevrecv_hmi_surface, 0, 0);
        g_surface_api.primary_hide(g_camevrecv_docview_surface);
        g_surface_api.primary_flip(g_camevrecv_docview_surface, 0, 0);
        nvideo_log("VIDEO_CAMEVRECV_SURFACE_FLIP cleanup hmi=show_flip docview=hide_flip");
    }
    if (g_surface_api.primary_dtor) {
        g_surface_api.primary_dtor(g_camevrecv_docview_surface);
        g_surface_api.primary_dtor(g_camevrecv_hmi_surface);
    }
    ZeroMemory(g_camevrecv_hmi_surface, sizeof(g_camevrecv_hmi_surface));
    ZeroMemory(g_camevrecv_docview_surface, sizeof(g_camevrecv_docview_surface));
    g_camevrecv_surfaces_constructed = 0;
    nvideo_log("VIDEO_CAMEVRECV_SURFACE_FLIP destroyed");
}

static int nvideo_surface_show_rect(unsigned long width,
                                    unsigned long height,
                                    unsigned long override_rect,
                                    unsigned long override_x,
                                    unsigned long override_y,
                                    unsigned long override_width,
                                    unsigned long override_height)
{
#if SPA_ENABLE_VIDEO_DISPLAY_PARITY
    unsigned long surface_x;
    unsigned long surface_y;
    unsigned long surface_width;
    unsigned long surface_height;

    if (!nvideo_surface_ensure_constructed()) {
        nvideo_log("VIDEO_ERROR reason=NVideoSurface unavailable");
        return 0;
    }

    surface_x = 0;
    surface_y = 0;
    surface_width = width;
    surface_height = height;
    if (override_rect) {
        surface_x = override_x;
        surface_y = override_y;
        surface_width = override_width;
        surface_height = override_height;
        nvideo_log("VIDEO_SURFACE_MATCH_EXPLICIT_RECT input=%lux%lu surface=%lu,%lu,%lux%lu",
                   width, height, surface_x, surface_y,
                   surface_width, surface_height);
    } else if (nvideo_should_use_camevrecv_vpu_window()) {
        surface_x = 0;
        surface_y = 168;
        surface_width = 768;
        surface_height = 480;
        nvideo_log("VIDEO_SURFACE_MATCH_CAMEVRECV_VPU input=%lux%lu surface=%lu,%lu,%lux%lu source=CamEvRecv_Cmd_ViewMode",
                   width, height, surface_x, surface_y,
                   surface_width, surface_height);
    } else if (nvideo_should_use_native_player_window()) {
        surface_x = 0;
        surface_y = 282;
        surface_width = 768;
        surface_height = 432;
        nvideo_log("VIDEO_SURFACE_MATCH_NATIVE_PLAYER_WINDOW input=%lux%lu surface=%lu,%lu,%lux%lu",
                   width, height, surface_x, surface_y,
                   surface_width, surface_height);
    } else if (nvideo_should_use_renderer_surface_size() &&
        width == 748 && height == 480) {
        surface_width = 768;
        surface_height = 1024;
        nvideo_log("VIDEO_SURFACE_MATCH_RENDERER_OUTPUT input=%lux%lu surface=%lux%lu",
                   width, height, surface_width, surface_height);
    } else {
        nvideo_log("VIDEO_SURFACE_MATCH_HMI_RECT input=%lux%lu surface=%lux%lu",
                   width, height, surface_width, surface_height);
    }

#if SPA_ENABLE_VIDEO_GEOMETRY_CONTROL
    g_surface_width = surface_width;
    g_surface_height = surface_height;
    nvideo_log("VIDEO_RECT_SET x=%lu y=%lu w=%lu h=%lu",
               surface_x, surface_y, surface_width, surface_height);
#endif
    g_surface_api.show(g_surface_object, (int)surface_x, (int)surface_y,
                       (int)surface_width, (int)surface_height,
                       0, 0, 0, 0);
#if SPA_ENABLE_VIDEO_SURFACE_REQUEST_DISP
    if (g_surface_api.request_disp) {
        g_surface_api.request_disp(g_surface_object, 3);
        nvideo_log("VIDEO_SURFACE_REQUEST_DISP value=3");
    } else {
        nvideo_log("VIDEO_SURFACE_REQUEST_DISP unavailable");
    }
#endif
    g_surface_visible = 1;
    nvideo_log("NVideoSurface::Show x=%lu y=%lu w=%lu h=%lu",
               surface_x, surface_y, surface_width, surface_height);
    nvideo_log("VIDEO_VISIBLE_EXPECTED=1");
    return 1;
#else
    (void)width;
    (void)height;
    nvideo_log("NVideoSurface disabled by SPA_ENABLE_VIDEO_DISPLAY_PARITY=0");
    return 0;
#endif
}

static int nvideo_surface_show(unsigned long width, unsigned long height)
{
    return nvideo_surface_show_rect(width, height, 0, 0, 0, width, height);
}

static void nvideo_surface_hide(void)
{
    if (!g_surface_constructed || !g_surface_api.hide) {
        return;
    }

    g_surface_api.hide(g_surface_object, 0);
    g_surface_visible = 0;
    nvideo_log("NVideoSurface::Hide");
    nvideo_log("VIDEO_HMI_REQUEST_HIDE");
}

static void nvideo_surface_destroy(void)
{
    if (g_surface_constructed && g_surface_api.dtor) {
        g_surface_api.dtor(g_surface_object);
        ZeroMemory(g_surface_object, sizeof(g_surface_object));
        g_surface_constructed = 0;
        g_surface_width = 0;
        g_surface_height = 0;
        nvideo_log("NVideoSurface destroyed");
    }
}

static int nvideo_plane_activate_internal(unsigned long width,
                                          unsigned long height,
                                          unsigned long override_rect,
                                          unsigned long override_x,
                                          unsigned long override_y,
                                          unsigned long override_width,
                                          unsigned long override_height)
{
    NVideoStreamParams params;
    int player_loadfile_path;
    int native_loadfile_video;
    unsigned long ret_load;
    unsigned long ret_window;
    unsigned long ret_clip;
    unsigned long ret_display;
    unsigned long ret_video;
    unsigned long ret_play;
    unsigned long ret_hide;
    int surface_ok;
    int vpu_x;
    int vpu_y;
    int vpu_width;
    int vpu_height;

    nvideo_log("VIDEO_INIT_ENTER");
    nvideo_log("VIDEO_BINARIES_ANALYZED=HMIManager.exe,EBLib.dll,UICommonLib.dll,IPILib.dll,Player.exe,CamEvRecv.exe,PhysicalMemory.dll,DiPOAdapter.dll,DecoderFilterH264.dll,DTDVideoRenderer.dll,DTD.dll,NDeviceLib.dll,GraphicsLib.dll");
    nvideo_log("VIDEO_DECODER_START codec=h264 width=%lu height=%lu", width, height);
    nvideo_log("activate request width=%lu height=%lu player_rect=%lu,%lu,%lu,%lu override=%lu",
               width,
               height,
               override_x,
               override_y,
               override_width,
               override_height,
               override_rect);
    player_loadfile_path = nvideo_should_use_player_loadfile_path();
    native_loadfile_video = nvideo_should_use_native_loadfile_video();
    g_player_loadfile_path_active = player_loadfile_path || native_loadfile_video;
    nvideo_log("VIDEO_DISPLAY_PARITY_MODE hmi_request_vpu_window=1 player_loadfile_path=%d native_loadfile_video=%d",
               player_loadfile_path, native_loadfile_video);
    if (nvideo_has_command_flag(L"--no-plane")) {
        nvideo_log("VIDEO_DISPLAY_STRATEGY=direct_renderer_no_local_surface flag=no-plane");
        nvideo_log("VIDEO_VISIBLE_EXPECTED=0 reason=local_video_plane_disabled");
        return 1;
    }
    if (!nvideo_load_api()) {
        nvideo_log("activate failed: api unavailable");
        return 0;
    }

    ZeroMemory(&params, sizeof(params));
    params.width = width;
    params.height = height;
    params.mode = 2;

    if (override_rect) {
        vpu_x = (int)override_x;
        vpu_y = (int)override_y;
        vpu_width = (int)override_width;
        vpu_height = (int)override_height;
    } else if (nvideo_should_use_camevrecv_vpu_window()) {
        vpu_x = 0;
        vpu_y = 168;
        vpu_width = 768;
        vpu_height = 480;
    } else if (nvideo_should_use_native_player_window()) {
        vpu_x = 0;
        vpu_y = 282;
        vpu_width = 768;
        vpu_height = 432;
    } else {
        vpu_x = 0;
        vpu_y = 0;
        vpu_width = (int)width;
        vpu_height = (int)height;
    }
    nvideo_log("VIDEO_HMI_VPU_RECT_SELECTED x=%d y=%d w=%d h=%d type=12 camevrecv=%d native_player=%d",
               vpu_x,
               vpu_y,
               vpu_width,
               vpu_height,
               nvideo_should_use_camevrecv_vpu_window(),
               nvideo_should_use_native_player_window());

    nvideo_hmi_request_video_input_start();
    nvideo_write_camevrecv_shared_memory(vpu_x, vpu_y, vpu_width, vpu_height);
    nvideo_hmi_fdb_call_vpu_display_info(vpu_x, vpu_y, vpu_width, vpu_height, 12);
    nvideo_hmi_request_script_events();
    nvideo_ipi_notify_camevrecv_camera_activation(1);
    nvideo_ipi_request_vf_camera_view(1);
    nvideo_monitor_request_video_mode();
    nvideo_monitor_request_video_plane_mute_mode();

    if (!g_player_constructed) {
        nvideo_construct(g_player_object);
        g_player_constructed = 1;
        nvideo_log("NVideoPlayerSystem persistent object=%p", g_player_object);
    } else {
        nvideo_log("NVideoPlayerSystem persistent object reused=%p", g_player_object);
    }

    ret_load = 0xffffffffUL;
    if (native_loadfile_video) {
        const wchar_t *native_path = L"\\SD2\\APL\\convertedmp4.mp4";
        if (!g_api.load_file_path) {
            nvideo_log("LoadFile(path) skipped reason=missing_path_overload");
        } else {
            ret_load = g_api.load_file_path(g_player_object,
                                            native_path,
                                            1,
                                            1,
                                            8,
                                            8,
                                            1);
            nvideo_log("LoadFile(path=%S unknown1=1 device=1 unknown2=8 format=8 unknown3=1) ret=%lu source=Player.exe_PseudoSyncVidLoadFile",
                       native_path, ret_load);
        }
    } else if (player_loadfile_path) {
        ret_load = g_api.load_file_stream(g_player_object, 4, &params);
        nvideo_log("LoadFile(device=4 width=%lu height=%lu mode=%lu) ret=%lu",
                   params.width, params.height, params.mode, ret_load);
    } else {
        nvideo_log("LoadFile skipped reason=HMIManager_RequestVPUWindowSize_parity");
    }
    ret_window = g_api.set_window_size(g_player_object,
                                       (unsigned long)vpu_width,
                                       (unsigned long)vpu_height);
    nvideo_log("SetWindowSize(%d,%d) ret=%lu source=%s",
               vpu_width,
               vpu_height,
               ret_window,
               override_rect ? "explicit_player_rect" :
               (nvideo_should_use_camevrecv_vpu_window() ? "CamEvRecv_VPU_window" :
                (nvideo_should_use_native_player_window() ? "native_player_window" : "input_size")));
    ret_clip = g_api.set_clip_area(g_player_object,
                                   0,
                                   0,
                                   (unsigned long)vpu_width,
                                   (unsigned long)vpu_height);
    nvideo_log("SetClipArea(0,0,%d,%d) ret=%lu",
               vpu_width, vpu_height, ret_clip);
    ret_display = g_api.update_display_size(g_player_object);
    nvideo_log("UpdateDisplaySize ret=%lu", ret_display);
    surface_ok = nvideo_surface_show_rect(width,
                                          height,
                                          override_rect,
                                          override_x,
                                          override_y,
                                          override_width,
                                          override_height);
    ret_video = 0xffffffffUL;
    if (player_loadfile_path || native_loadfile_video) {
        ret_video = g_api.update_video(g_player_object);
        nvideo_log("UpdateVideo ret=%lu", ret_video);
    } else {
        nvideo_log("UpdateVideo skipped reason=HMIManager_RequestVPUWindowSize_parity");
    }
    if (g_api.hide_video_window) {
        ret_hide = g_api.hide_video_window(g_player_object, 0, 0);
        nvideo_log("HideVideoWindow(0,0) ret=%lu", ret_hide);
        nvideo_log("VIDEO_HMI_REQUEST_SHOW rect=%d,%d,%d,%d source=%s",
                   vpu_x,
                   vpu_y,
                   vpu_width,
                   vpu_height,
                   override_rect ? "explicit_player_rect" :
                   (nvideo_should_use_camevrecv_vpu_window() ? "CamEvRecv_BinaryNinja" :
                    (nvideo_should_use_native_player_window() ? "native_player_log" : "input_size")));
    }
    nvideo_camevrecv_flip_surfaces_show();
    ret_play = 0xffffffffUL;
    if (player_loadfile_path || native_loadfile_video) {
        ret_play = g_api.play(g_player_object, 0);
        nvideo_log("Play(0) ret=%lu", ret_play);
    } else {
        nvideo_log("Play skipped reason=HMIManager_RequestVPUWindowSize_parity");
    }

    return surface_ok || ((player_loadfile_path || native_loadfile_video) && ret_load == 0) ||
           ret_window == 0 || ret_display == 0 ||
           ret_video == 0 || ret_play == 0;
}

int nvideo_plane_activate(unsigned long width, unsigned long height)
{
    return nvideo_plane_activate_internal(width, height, 0, 0, 0, width, height);
}

int nvideo_plane_activate_rect(unsigned long width,
                               unsigned long height,
                               unsigned long x,
                               unsigned long y,
                               unsigned long rect_width,
                               unsigned long rect_height)
{
    if (rect_width == 0) {
        rect_width = width;
    }
    if (rect_height == 0) {
        rect_height = height;
    }
    return nvideo_plane_activate_internal(width,
                                          height,
                                          1,
                                          x,
                                          y,
                                          rect_width,
                                          rect_height);
}

void nvideo_plane_deactivate(void)
{
    unsigned long ret_hide;
    unsigned long ret_stop;

    nvideo_log("deactivate request");
    if (!nvideo_load_api()) {
        nvideo_log("deactivate skipped: api unavailable");
        nvideo_hmi_request_video_input_stop();
        nvideo_hmi_fdb_destroy();
        return;
    }

    if (g_player_constructed && g_api.hide_video_window) {
        ret_hide = g_api.hide_video_window(g_player_object, 1, 0);
        nvideo_log("HideVideoWindow(1,0) ret=%lu", ret_hide);
    }
    nvideo_surface_hide();
    nvideo_camevrecv_surfaces_destroy();
    if (g_ipi_vf_camera_view_active) {
        nvideo_ipi_request_vf_camera_view(0);
        g_ipi_vf_camera_view_active = 0;
    }
    nvideo_monitor_restore_previous_mode();
    if (g_player_constructed && g_player_loadfile_path_active) {
        ret_stop = g_api.stop(g_player_object);
        nvideo_log("Stop ret=%lu", ret_stop);
    } else if (g_player_constructed) {
        nvideo_log("Stop skipped reason=HMIManager_RequestVPUWindowSize_parity");
    }
    if (g_player_constructed) {
        nvideo_destruct(g_player_object);
        ZeroMemory(g_player_object, sizeof(g_player_object));
        g_player_constructed = 0;
        g_player_loadfile_path_active = 0;
    }
    nvideo_surface_destroy();
    if (g_ipi_camevrecv_active) {
        nvideo_ipi_notify_camevrecv_camera_activation(0);
        g_ipi_camevrecv_active = 0;
    }
    nvideo_hmi_request_video_input_stop();
    nvideo_hmi_fdb_destroy();
    nvideo_log("VIDEO_SHUTDOWN");
}
