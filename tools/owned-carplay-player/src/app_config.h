#ifndef SENSUS_CARPLAY_PLAYER_APP_CONFIG_H
#define SENSUS_CARPLAY_PLAYER_APP_CONFIG_H

#include <windows.h>

#define SCP_DEFAULT_LOG_PATH L"\\Temp\\owned_carplay_player.log"
#define SCP_DEFAULT_CAPTURE_PATH L"\\Temp\\owned_carplay_player.annexb.h264"
#define SCP_DEFAULT_TIMEOUT_MS 18000UL

typedef struct ScpAppConfig {
    unsigned long carplay_width;
    unsigned long carplay_height;
    unsigned long carplay_physical_width;
    unsigned long carplay_physical_height;
    unsigned long player_x;
    unsigned long player_y;
    unsigned long player_width;
    unsigned long player_height;
    unsigned long timeout_ms;
    unsigned long target_frames;
    int capture_h264;
    int capture_only_ui_stream;
    int hardware_presenter;
    int ipi_endpoint;
    int hmi_startup;
    int ipi_setup;
    wchar_t log_path[MAX_PATH];
    wchar_t capture_path[MAX_PATH];
} ScpAppConfig;

void scp_config_init(ScpAppConfig *config);
void scp_config_parse_command_line(ScpAppConfig *config);
int scp_command_has_flag(const wchar_t *flag);

#endif
