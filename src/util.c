/* Shared globals and the time stamp used by LOG(). */
#include "idler.h"

char g_dir[MAX_PATH];
char g_dll[MAX_PATH];

void log_time(char *buf, size_t n)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    snprintf(buf, n, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
}
