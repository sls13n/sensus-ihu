#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "carplay_backend.h"
#include "carplay_player_app.h"

typedef struct ScpRuntime {
    ScpLogger *logger;
    unsigned long events;
    unsigned long h264_events;
    unsigned long hardware_events;
    unsigned long last_h264_size;
} ScpRuntime;

static const char *status_name(CarPlayStatus status)
{
    switch (status) {
    case CARPLAY_STATUS_IDLE: return "idle";
    case CARPLAY_STATUS_STARTING: return "starting";
    case CARPLAY_STATUS_WAITING_FOR_PHONE: return "waiting_for_phone";
    case CARPLAY_STATUS_RUNNING: return "running";
    case CARPLAY_STATUS_STOPPING: return "stopping";
    case CARPLAY_STATUS_STOPPED: return "stopped";
    case CARPLAY_STATUS_ERROR: return "error";
    default: return "unknown";
    }
}

static void event_callback(void *user, const CarPlayEvent *event)
{
    ScpRuntime *runtime;

    runtime = (ScpRuntime*)user;
    if (!runtime || !event) {
        return;
    }
    runtime->events++;
    if (event->type == CARPLAY_EVENT_H264_FRAME) {
        runtime->h264_events++;
        runtime->last_h264_size = event->value;
    } else if (event->type == CARPLAY_EVENT_HARDWARE_VIDEO) {
        runtime->hardware_events++;
    }

    if (event->type == CARPLAY_EVENT_LOG) {
        scp_log(runtime->logger, "SCP_BACKEND_LOG %s",
                event->message ? event->message : "");
    } else {
        scp_log(runtime->logger,
                "SCP_EVENT index=%lu type=%d code=%d value=%lu message=%s",
                runtime->events,
                event->type,
                event->code,
                event->value,
                event->message ? event->message : "");
    }
}

static void apply_backend_config(CarPlayConfig *backend,
                                 const ScpAppConfig *app,
                                 ScpRuntime *runtime)
{
    carplay_config_init_defaults(backend);
    backend->display_width = app->carplay_width;
    backend->display_height = app->carplay_height;
    backend->display_physical_width = app->carplay_physical_width;
    backend->display_physical_height = app->carplay_physical_height;
    backend->player_x = app->player_x;
    backend->player_y = app->player_y;
    backend->player_width = app->player_width;
    backend->player_height = app->player_height;
    backend->log_path = app->log_path;
    backend->capture_path = app->capture_path;
    backend->use_native_video = 1;
    backend->enable_capture_only_ui_stream = app->capture_only_ui_stream;
    backend->enable_h264_capture = app->capture_h264 ||
                                   app->capture_only_ui_stream ||
                                   app->hardware_presenter;
    backend->enable_hardware_h264_presenter = app->hardware_presenter;
    backend->enable_ipi_endpoint = app->ipi_endpoint;
    backend->enable_hmi_startup = app->hmi_startup;
    backend->enable_ipi_setup = app->ipi_setup;
    backend->timeout_ms = app->timeout_ms;
    backend->target_capture_frames = app->target_frames;
    backend->event_callback = event_callback;
    backend->event_user = runtime;
}

int scp_player_run(const ScpAppConfig *app_config, ScpLogger *logger)
{
    CarPlayConfig backend_config;
    CarPlaySession *session;
    ScpRuntime runtime;
    DWORD start;
    DWORD last_report;
    int result;

    if (!app_config) {
        return 2;
    }

    ZeroMemory(&runtime, sizeof(runtime));
    runtime.logger = logger;
    apply_backend_config(&backend_config, app_config, &runtime);

    scp_log(logger,
            "SCP_CONFIG carplay=%lux%lu physical=%lux%lu player_rect=%lu,%lu,%lux%lu timeout_ms=%lu capture=%d capture_only=%d hardware=%d",
            backend_config.display_width,
            backend_config.display_height,
            backend_config.display_physical_width,
            backend_config.display_physical_height,
            backend_config.player_x,
            backend_config.player_y,
            backend_config.player_width,
            backend_config.player_height,
            backend_config.timeout_ms,
            backend_config.enable_h264_capture,
            backend_config.enable_capture_only_ui_stream,
            backend_config.enable_hardware_h264_presenter);

    session = carplay_session_create(&backend_config);
    if (!session) {
        scp_log(logger, "SCP_ERROR reason=carplay_session_create_failed");
        return 3;
    }
    if (!carplay_session_start(session)) {
        scp_log(logger, "SCP_ERROR reason=carplay_session_start_failed");
        carplay_session_destroy(session);
        return 4;
    }

    result = 0;
    start = GetTickCount();
    last_report = start;
    while (GetTickCount() - start < app_config->timeout_ms) {
        CarPlayStatus status;
        DWORD now;

        status = carplay_session_get_status(session);
        now = GetTickCount();
        if (now - last_report >= 5000UL) {
            scp_log(logger,
                    "SCP_STATUS elapsed_ms=%lu status=%s h264_callbacks=%lu saved=%lu events=%lu hardware_events=%lu last_h264_size=%lu",
                    now - start,
                    status_name(status),
                    carplay_session_get_h264_callbacks(session),
                    carplay_session_get_saved_frames(session),
                    runtime.events,
                    runtime.hardware_events,
                    runtime.last_h264_size);
            last_report = now;
        }
        if (status == CARPLAY_STATUS_ERROR) {
            result = 5;
            break;
        }
        if (status == CARPLAY_STATUS_STOPPED) {
            break;
        }
        if (app_config->target_frames != 0 &&
            carplay_session_get_saved_frames(session) >= app_config->target_frames) {
            break;
        }
        Sleep(250);
    }

    scp_log(logger,
            "SCP_RESULT status=%s last_error=%d h264_callbacks=%lu saved=%lu events=%lu h264_events=%lu hardware_events=%lu result=%d",
            status_name(carplay_session_get_status(session)),
            carplay_session_get_last_error(session),
            carplay_session_get_h264_callbacks(session),
            carplay_session_get_saved_frames(session),
            runtime.events,
            runtime.h264_events,
            runtime.hardware_events,
            result);
    carplay_session_destroy(session);
    scp_log(logger, "SCP_SESSION_DESTROYED");
    return result;
}
