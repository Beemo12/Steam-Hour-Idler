/*
 * Steam Hour Idler (no login)
 * Shared definitions used by all source files.
 */
#ifndef IDLER_H
#define IDLER_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

#define MAX_GAMES 32     /* maximum number of games idled at once */
#define APPID_LEN 16     /* room for one App ID as text */

/* Folder of the exe, and the full path of the steam_api64.dll we use. */
extern char g_dir[MAX_PATH];
extern char g_dll[MAX_PATH];

/* Prints a line with the current time in front, e.g. [12:34:56] Idling 730 */
void log_time(char *buf, size_t n);
#define LOG(...) do { char _t[16]; log_time(_t, sizeof _t); printf("[%s] ", _t); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

/* steam.c: finding Steam and its library */
int find_dll(void);          /* fills g_dll, returns 1 on success */
int steam_logged_in(void);   /* 1 if Steam is running and logged in */

/* child.c: the hidden helper process for one game */
int run_child(const char *appid);

/* games.c: reading the list of App IDs */
int read_games(int argc, char **argv, char ids[][APPID_LEN], int max);

#endif
