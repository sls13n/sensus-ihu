#ifndef SENSUS_CARPLAY_PLAYER_LOGGER_H
#define SENSUS_CARPLAY_PLAYER_LOGGER_H

#include <windows.h>

typedef struct ScpLogger {
    HANDLE file;
} ScpLogger;

void scp_logger_init(ScpLogger *logger);
int scp_logger_open(ScpLogger *logger, const wchar_t *path);
void scp_logger_close(ScpLogger *logger);
void scp_log(ScpLogger *logger, const char *fmt, ...);

#endif
