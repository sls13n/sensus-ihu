#include <stdio.h>
#include <windows.h>

#define MS_PER_SECOND 1000UL
#define SECONDS_PER_MINUTE 60UL
#define SECONDS_PER_HOUR (60UL * SECONDS_PER_MINUTE)
#define SECONDS_PER_DAY (24UL * SECONDS_PER_HOUR)

static void print_uptime(DWORD uptime_ms)
{
    unsigned long total_seconds = (unsigned long)(uptime_ms / MS_PER_SECOND);
    unsigned long days = total_seconds / SECONDS_PER_DAY;
    unsigned long hours;
    unsigned long minutes;
    unsigned long seconds;

    total_seconds %= SECONDS_PER_DAY;
    hours = total_seconds / SECONDS_PER_HOUR;
    total_seconds %= SECONDS_PER_HOUR;
    minutes = total_seconds / SECONDS_PER_MINUTE;
    seconds = total_seconds % SECONDS_PER_MINUTE;

    if (days == 1) {
        printf("up 1 day, %02lu:%02lu:%02lu\r\n", hours, minutes, seconds);
    } else if (days > 1) {
        printf("up %lu days, %02lu:%02lu:%02lu\r\n", days, hours, minutes, seconds);
    } else {
        printf("up %02lu:%02lu:%02lu\r\n", hours, minutes, seconds);
    }
}

int main(void)
{
    print_uptime(GetTickCount());
    return 0;
}
