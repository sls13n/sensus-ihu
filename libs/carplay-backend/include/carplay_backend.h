#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define CARPLAY_BACKEND_VERSION 1

#if defined(_MSC_VER)
typedef unsigned short CarPlayWideChar;
#else
#include <stddef.h>
typedef wchar_t CarPlayWideChar;
#endif

typedef enum CarPlayStatus {
    CARPLAY_STATUS_IDLE = 0,
    CARPLAY_STATUS_STARTING = 1,
    CARPLAY_STATUS_WAITING_FOR_PHONE = 2,
    CARPLAY_STATUS_RUNNING = 3,
    CARPLAY_STATUS_STOPPING = 4,
    CARPLAY_STATUS_STOPPED = 5,
    CARPLAY_STATUS_ERROR = 6
} CarPlayStatus;

typedef enum CarPlayEventType {
    CARPLAY_EVENT_STATUS = 1,
    CARPLAY_EVENT_LOG = 2,
    CARPLAY_EVENT_ERROR = 3,
    CARPLAY_EVENT_UI_STREAM = 4,
    CARPLAY_EVENT_H264_FRAME = 5,
    CARPLAY_EVENT_CONNECT_TIMEOUT = 6,
    CARPLAY_EVENT_HARDWARE_VIDEO = 7
} CarPlayEventType;

typedef struct CarPlayEvent {
    CarPlayEventType type;
    int code;
    unsigned long value;
    const char *message;
} CarPlayEvent;

typedef void (*CarPlayEventCallback)(void *user, const CarPlayEvent *event);
typedef void (*CarPlayH264FrameCallback)(void *user,
                                         const unsigned char *data,
                                         unsigned long length,
                                         unsigned long pts_low,
                                         unsigned long pts_high,
                                         int plausible);

typedef struct CarPlayConfig {
    unsigned long display_width;
    unsigned long display_height;
    unsigned long display_physical_width;
    unsigned long display_physical_height;
    unsigned long player_x;
    unsigned long player_y;
    unsigned long player_width;
    unsigned long player_height;
    const char *device_id;
    const char *device_name;
    const char *device_model;
    const char *manufacturer;
    const char *os_info;
    const char *mac_address;
    const char *firmware;
    const char *hardware;
    const CarPlayWideChar *log_path;
    const CarPlayWideChar *capture_path;
    int use_native_video;
    int enable_capture_only_ui_stream;
    int enable_h264_capture;
    int enable_hardware_h264_presenter;
    int enable_ipi_endpoint;
    int enable_hmi_startup;
    int enable_ipi_setup;
    unsigned long timeout_ms;
    unsigned long target_capture_frames;
    CarPlayEventCallback event_callback;
    void *event_user;
    CarPlayH264FrameCallback h264_frame_callback;
    void *h264_frame_user;
} CarPlayConfig;

typedef struct CarPlaySession CarPlaySession;

void carplay_config_init_defaults(CarPlayConfig *config);

CarPlaySession *carplay_session_create(const CarPlayConfig *config);
int carplay_session_start(CarPlaySession *session);
void carplay_session_stop(CarPlaySession *session);
void carplay_session_destroy(CarPlaySession *session);

CarPlayStatus carplay_session_get_status(const CarPlaySession *session);
int carplay_session_get_last_error(const CarPlaySession *session);
unsigned long carplay_session_get_h264_callbacks(const CarPlaySession *session);
unsigned long carplay_session_get_saved_frames(const CarPlaySession *session);
int carplay_session_request_keyframe(CarPlaySession *session);

#ifdef __cplusplus
}
#endif
