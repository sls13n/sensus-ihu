#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

#include "logger.h"

void scp_logger_init(ScpLogger *logger)
{
    if (!logger) {
        return;
    }
    logger->file = INVALID_HANDLE_VALUE;
}

int scp_logger_open(ScpLogger *logger, const wchar_t *path)
{
    if (!logger) {
        return 0;
    }
    scp_logger_close(logger);
    logger->file = CreateFileW(path,
                               GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL,
                               CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL,
                               NULL);
    if (logger->file == INVALID_HANDLE_VALUE) {
        logger->file = CreateFileW(L"sensus_carplay_player.log",
                                   GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   NULL,
                                   CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL,
                                   NULL);
    }
    return logger->file != INVALID_HANDLE_VALUE;
}

void scp_logger_close(ScpLogger *logger)
{
    if (!logger) {
        return;
    }
    if (logger->file != INVALID_HANDLE_VALUE && logger->file != NULL) {
        FlushFileBuffers(logger->file);
        CloseHandle(logger->file);
    }
    logger->file = INVALID_HANDLE_VALUE;
}

void scp_log(ScpLogger *logger, const char *fmt, ...)
{
    char line[1024];
    DWORD written;
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = _vsnprintf(line, sizeof(line) - 4, fmt, ap);
    va_end(ap);
    if (len < 0) {
        len = sizeof(line) - 4;
    }
    line[len++] = '\r';
    line[len++] = '\n';
    line[len] = '\0';

    printf("%s", line);
    if (logger && logger->file != INVALID_HANDLE_VALUE && logger->file != NULL) {
        WriteFile(logger->file, line, (DWORD)len, &written, NULL);
        FlushFileBuffers(logger->file);
    }
}
