#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <stdlib.h>

#include "app_config.h"

static void copy_wide(wchar_t *dst, unsigned long dst_count, const wchar_t *src)
{
    if (!dst || dst_count == 0) {
        return;
    }
    if (!src) {
        dst[0] = 0;
        return;
    }
    wcsncpy(dst, src, dst_count - 1);
    dst[dst_count - 1] = 0;
}

static int read_option_value(const wchar_t *option,
                             wchar_t *out,
                             unsigned long out_count)
{
    const wchar_t *cmd;
    const wchar_t *start;
    const wchar_t *end;
    unsigned long option_len;
    unsigned long len;

    if (!option || !out || out_count == 0) {
        return 0;
    }
    out[0] = 0;
    cmd = GetCommandLineW();
    if (!cmd) {
        return 0;
    }
    start = wcsstr(cmd, option);
    if (!start) {
        return 0;
    }
    option_len = (unsigned long)wcslen(option);
    start += option_len;
    if (*start == L'"') {
        ++start;
        end = wcschr(start, L'"');
    } else {
        end = start;
        while (*end != 0 && *end != L' ' && *end != L'\t') {
            ++end;
        }
    }
    if (!end || end <= start) {
        return 0;
    }
    len = (unsigned long)(end - start);
    if (len >= out_count) {
        len = out_count - 1;
    }
    wcsncpy(out, start, len);
    out[len] = 0;
    return 1;
}

static void read_ulong_option(const wchar_t *option,
                              unsigned long min_value,
                              unsigned long max_value,
                              unsigned long *target)
{
    wchar_t value[MAX_PATH];
    unsigned long parsed;

    if (!target) {
        return;
    }
    if (!read_option_value(option, value, MAX_PATH)) {
        return;
    }
    parsed = wcstoul(value, NULL, 10);
    if (parsed >= min_value && parsed <= max_value) {
        *target = parsed;
    }
}

static void read_path_option(const wchar_t *option,
                             wchar_t *target,
                             unsigned long target_count)
{
    wchar_t value[MAX_PATH];

    if (read_option_value(option, value, MAX_PATH)) {
        copy_wide(target, target_count, value);
    }
}

int scp_command_has_flag(const wchar_t *flag)
{
    const wchar_t *cmd;

    cmd = GetCommandLineW();
    return cmd && flag && wcsstr(cmd, flag) != 0;
}

void scp_config_init(ScpAppConfig *config)
{
    if (!config) {
        return;
    }
    ZeroMemory(config, sizeof(*config));
    config->carplay_width = 758UL;
    config->carplay_height = 828UL;
    config->carplay_physical_width = 379UL;
    config->carplay_physical_height = 414UL;
    config->player_x = 2UL;
    config->player_y = 80UL;
    config->player_width = 758UL;
    config->player_height = 828UL;
    config->timeout_ms = SCP_DEFAULT_TIMEOUT_MS;
    config->target_frames = 0UL;
    config->capture_h264 = 1;
    config->capture_only_ui_stream = 1;
    config->hardware_presenter = 1;
    config->ipi_endpoint = 1;
    config->hmi_startup = 1;
    config->ipi_setup = 1;
    copy_wide(config->log_path, MAX_PATH, SCP_DEFAULT_LOG_PATH);
    copy_wide(config->capture_path, MAX_PATH, SCP_DEFAULT_CAPTURE_PATH);
}

void scp_config_parse_command_line(ScpAppConfig *config)
{
    int player_width_set;
    int player_height_set;

    if (!config) {
        return;
    }

    player_width_set = scp_command_has_flag(L"--player-width=");
    player_height_set = scp_command_has_flag(L"--player-height=");

    read_ulong_option(L"--carplay-width=", 1UL, 4096UL, &config->carplay_width);
    read_ulong_option(L"--carplay-height=", 1UL, 4096UL, &config->carplay_height);
    read_ulong_option(L"--carplay-physical-width=", 1UL, 10000UL, &config->carplay_physical_width);
    read_ulong_option(L"--carplay-physical-height=", 1UL, 10000UL, &config->carplay_physical_height);
    read_ulong_option(L"--carplay-physic-width=", 1UL, 10000UL, &config->carplay_physical_width);
    read_ulong_option(L"--carplay-physic-height=", 1UL, 10000UL, &config->carplay_physical_height);
    read_ulong_option(L"--player-x=", 0UL, 4096UL, &config->player_x);
    read_ulong_option(L"--player-y=", 0UL, 4096UL, &config->player_y);
    read_ulong_option(L"--player-width=", 1UL, 4096UL, &config->player_width);
    read_ulong_option(L"--player-height=", 1UL, 4096UL, &config->player_height);
    read_ulong_option(L"--timeout-ms=", 1000UL, 600000UL, &config->timeout_ms);
    read_ulong_option(L"--target-frames=", 0UL, 100000UL, &config->target_frames);
    read_path_option(L"--log=", config->log_path, MAX_PATH);
    read_path_option(L"--capture=", config->capture_path, MAX_PATH);

    if (scp_command_has_flag(L"--no-capture")) {
        config->capture_h264 = 0;
    }
    if (scp_command_has_flag(L"--forward-native-video")) {
        config->capture_only_ui_stream = 0;
    }
    if (scp_command_has_flag(L"--no-hardware-presenter")) {
        config->hardware_presenter = 0;
    }
    if (scp_command_has_flag(L"--no-ipi-endpoint")) {
        config->ipi_endpoint = 0;
    }
    if (scp_command_has_flag(L"--no-hmi-startup")) {
        config->hmi_startup = 0;
    }
    if (scp_command_has_flag(L"--no-ipi-setup")) {
        config->ipi_setup = 0;
    }

    if (!player_width_set) {
        config->player_width = config->carplay_width;
    }
    if (!player_height_set) {
        config->player_height = config->carplay_height;
    }
}
