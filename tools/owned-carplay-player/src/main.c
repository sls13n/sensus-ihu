#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "app_config.h"
#include "carplay_player_app.h"
#include "logger.h"

typedef struct ScpProcessRuntime {
    ScpLogger logger;
    volatile LONG watchdog_armed;
} ScpProcessRuntime;

static ScpProcessRuntime g_runtime;

static DWORD WINAPI watchdog_thread(LPVOID param)
{
    unsigned long wait_ms;

    wait_ms = (unsigned long)(DWORD)param;
    Sleep(wait_ms);
    if (InterlockedCompareExchange(&g_runtime.watchdog_armed, 0, 1) == 1) {
        scp_log(&g_runtime.logger,
                "SCP_WATCHDOG_TIMEOUT elapsed_ms=%lu action=TerminateProcess",
                wait_ms);
        scp_logger_close(&g_runtime.logger);
        TerminateProcess(GetCurrentProcess(), 99);
        ExitProcess(99);
    }
    return 0;
}

static void start_watchdog(unsigned long timeout_ms)
{
    HANDLE thread;
    DWORD thread_id;
    unsigned long watchdog_ms;

    watchdog_ms = timeout_ms + 20000UL;
    InterlockedExchange(&g_runtime.watchdog_armed, 1);
    thread = CreateThread(NULL, 0, watchdog_thread, (LPVOID)(DWORD)watchdog_ms, 0, &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
        scp_log(&g_runtime.logger,
                "SCP_WATCHDOG_ARMED timeout_ms=%lu watchdog_ms=%lu",
                timeout_ms,
                watchdog_ms);
    } else {
        scp_log(&g_runtime.logger,
                "SCP_WATCHDOG_ERROR reason=create_thread_failed gle=%lu",
                GetLastError());
    }
}

static void stop_watchdog(void)
{
    InterlockedExchange(&g_runtime.watchdog_armed, 0);
}

int main(void)
{
    ScpAppConfig config;
    int result;

    scp_config_init(&config);
    scp_config_parse_command_line(&config);
    scp_logger_init(&g_runtime.logger);
    scp_logger_open(&g_runtime.logger, config.log_path);

    scp_log(&g_runtime.logger,
            "SCP_START app=owned-carplay-player log=%ls capture=%ls",
            config.log_path,
            config.capture_path);
    start_watchdog(config.timeout_ms);
    result = scp_player_run(&config, &g_runtime.logger);
    stop_watchdog();
    scp_log(&g_runtime.logger, "SCP_EXIT result=%d", result);
    scp_logger_close(&g_runtime.logger);
    return result;
}
