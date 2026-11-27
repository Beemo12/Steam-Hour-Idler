/*
 * Steam Hour Idler (no login)
 *
 * Uses the Steam client that is already running and logged in on this PC.
 * For each App ID it starts a tiny hidden helper (child.c) that tells Steam
 * "this game is running". Nothing is downloaded or launched, and no username
 * or password is needed. While it runs, Windows will not go to sleep.
 *
 * The same exe is used for both roles:
 *   SteamHourIdler.exe              -> main process (this file)
 *   SteamHourIdler.exe --child 730  -> helper for one game
 */
#include "idler.h"
#include <shlwapi.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>

static HANDLE g_job;   /* all helpers are in this job, so they close when we close */
static char g_ids[MAX_GAMES][APPID_LEN];
static PROCESS_INFORMATION g_pi[MAX_GAMES];
static int g_n;

static BOOL WINAPI on_ctrl(DWORD t)
{
    (void)t;
    LOG("Stopping. Games are no longer shown as playing.");
    CloseHandle(g_job);
    ExitProcess(0);
    return TRUE;
}

/* Starts the helper process for game i. */
static int spawn(int i)
{
    char exe[MAX_PATH], cmd[MAX_PATH + 64];
    GetModuleFileNameA(NULL, exe, sizeof exe);
    snprintf(cmd, sizeof cmd, "\"%s\" --child %s", exe, g_ids[i]);
    STARTUPINFOA si = {0};
    si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, g_dir, &si, &g_pi[i])) return 0;
    AssignProcessToJobObject(g_job, g_pi[i].hProcess);
    ResumeThread(g_pi[i].hThread);
    CloseHandle(g_pi[i].hThread);
    return 1;
}

int main(int argc, char **argv)
{
    GetModuleFileNameA(NULL, g_dir, sizeof g_dir);
    PathRemoveFileSpecA(g_dir);

    if (argc == 3 && strcmp(argv[1], "--child") == 0) {
        if (!find_dll()) return 2;
        return run_child(argv[2]);
    }

    SetConsoleTitleA("Steam Hour Idler");
    printf("Steam Hour Idler  -  no login needed, uses your running Steam client\n");
    printf("Close this window or press Ctrl+C to stop.\n\n");

    g_n = read_games(argc, argv, g_ids, MAX_GAMES);
    if (!g_n) { LOG("No App IDs found. Put them in games.txt next to this program."); system("pause"); return 1; }

    if (!find_dll()) {
        LOG("Could not find steam_api64.dll.");
        LOG("Fix: copy steam_api64.dll from any installed Steam game folder next to this program.");
        system("pause"); return 1;
    }
    LOG("Using %s", g_dll);

    while (!steam_logged_in()) {
        LOG("Steam is not running or not logged in. Starting Steam...");
        ShellExecuteA(NULL, "open", "steam://open/main", NULL, NULL, SW_SHOWMINNOACTIVE);
        for (int i = 0; i < 12 && !steam_logged_in(); i++) Sleep(5000);
    }

    /* Kill all helpers automatically if this process ends, even if it crashes. */
    g_job = CreateJobObjectA(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li);
    SetConsoleCtrlHandler(on_ctrl, TRUE);

    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    LOG("Sleep is blocked while this runs.");

    /* Start all helpers, then check which ones are still alive. */
    for (int i = 0; i < g_n; i++) { spawn(i); Sleep(300); }
    Sleep(4000);
    int okc = 0;
    for (int i = 0; i < g_n; i++) {
        DWORD code; GetExitCodeProcess(g_pi[i].hProcess, &code);
        if (code == STILL_ACTIVE) { okc++; LOG("Idling %s", g_ids[i]); }
        else LOG("App %s failed (code %lu). Do you own it? Is it a valid App ID?", g_ids[i], code);
    }
    LOG("%d of %d game(s) idling.", okc, g_n);

    /* Every minute: restart helpers that stopped (except code 3 = not owned). */
    ULONGLONG start = GetTickCount64(), lastNote = start;
    for (;;) {
        Sleep(60000);
        if (!steam_logged_in()) continue;
        for (int i = 0; i < g_n; i++) {
            DWORD code; GetExitCodeProcess(g_pi[i].hProcess, &code);
            if (code != STILL_ACTIVE && code != 3) { CloseHandle(g_pi[i].hProcess); spawn(i); LOG("Restarted %s", g_ids[i]); }
        }
        if (GetTickCount64() - lastNote >= 30ULL * 60 * 1000) {
            lastNote = GetTickCount64();
            LOG("Still idling. %.1f h this session.", (lastNote - start) / 3600000.0);
        }
    }
}
