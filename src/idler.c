/*
 * Steam Hour Idler (no login)
 * Uses the Steam client that is already running and logged in on this PC.
 * For each App ID it starts a tiny hidden helper that tells Steam "this game is running".
 * Nothing is downloaded or launched, and no username or password is needed.
 * While it runs, Windows will not go to sleep.
 *
 * Build: x86_64-w64-mingw32-gcc -O2 -s -o SteamHourIdler.exe idler.c -lshlwapi
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GAMES 32
typedef int  (__cdecl *fn_bool)(void);
typedef int  (__cdecl *fn_initflat)(char *err);

static char g_dir[MAX_PATH];
static char g_dll[MAX_PATH];

static void now(char *b, size_t n) { SYSTEMTIME t; GetLocalTime(&t); snprintf(b, n, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond); }
#define LOG(...) do { char _t[16]; now(_t, sizeof _t); printf("[%s] ", _t); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

/* ------------------------------------------------------------------ child */
static int run_child(const char *appid)
{
    SetEnvironmentVariableA("SteamAppId", appid);
    SetEnvironmentVariableA("SteamGameId", appid);
    SetCurrentDirectoryA(g_dir);
    /* steam_appid.txt is not needed: the env vars are enough */
    HMODULE h = LoadLibraryA(g_dll);
    if (!h) return 2;
    fn_bool init = (fn_bool)GetProcAddress(h, "SteamAPI_Init");
    if (!init) init = (fn_bool)GetProcAddress(h, "SteamAPI_InitSafe");
    int ok = 0;
    if (init) ok = init();
    else {
        fn_initflat flat = (fn_initflat)GetProcAddress(h, "SteamAPI_InitFlat");
        char err[1024] = {0};
        if (flat) ok = (flat(err) == 0);
    }
    if (!ok) return 3;
    fn_bool running = (fn_bool)GetProcAddress(h, "SteamAPI_IsSteamRunning");
    fn_bool shut    = (fn_bool)GetProcAddress(h, "SteamAPI_Shutdown");
    for (;;) {
        Sleep(30000);
        if (running && !running()) { if (shut) shut(); return 4; } /* Steam closed: parent restarts us later */
    }
}

/* ------------------------------------------------------- find steam_api64 */
static int steam_path(char *out, DWORD n)
{
    HKEY k; DWORD type, sz = n;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    LONG r = RegQueryValueExA(k, "SteamPath", NULL, &type, (BYTE *)out, &sz);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) return 0;
    for (char *p = out; *p; p++) if (*p == '/') *p = '\\';
    return 1;
}

static int search_dir(const char *dir, int depth)
{
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE f;
    snprintf(pat, sizeof pat, "%s\\steam_api64.dll", dir);
    if (PathFileExistsA(pat)) { strcpy(g_dll, pat); return 1; }
    if (depth <= 0) return 0;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
            char sub[MAX_PATH]; snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (search_dir(sub, depth - 1)) { FindClose(f); return 1; }
        }
    } while (FindNextFileA(f, &fd));
    FindClose(f);
    return 0;
}

static int find_dll(void)
{
    char local[MAX_PATH]; snprintf(local, sizeof local, "%s\\steam_api64.dll", g_dir);
    if (PathFileExistsA(local)) { strcpy(g_dll, local); return 1; }

    char sp[MAX_PATH]; if (!steam_path(sp, sizeof sp)) return 0;
    /* collect library folders from libraryfolders.vdf */
    char libs[16][MAX_PATH]; int nl = 0;
    snprintf(libs[nl++], MAX_PATH, "%s", sp);
    char vdf[MAX_PATH]; snprintf(vdf, sizeof vdf, "%s\\steamapps\\libraryfolders.vdf", sp);
    FILE *fp = fopen(vdf, "r");
    if (fp) {
        char line[1024];
        while (fgets(line, sizeof line, fp) && nl < 16) {
            char *p = strstr(line, "\"path\"");
            if (!p) continue;
            p = strchr(p + 6, '"'); if (!p) continue; p++;
            char *e = strrchr(p, '"'); if (!e || e <= p) continue; *e = 0;
            char path[MAX_PATH]; int j = 0;
            for (char *q = p; *q && j < MAX_PATH - 1; q++) { if (q[0] == '\\' && q[1] == '\\') q++; path[j++] = *q; }
            path[j] = 0;
            if (_stricmp(path, sp) != 0) snprintf(libs[nl++], MAX_PATH, "%s", path);
        }
        fclose(fp);
    }
    for (int i = 0; i < nl; i++) {
        char common[MAX_PATH]; snprintf(common, sizeof common, "%s\\steamapps\\common", libs[i]);
        if (search_dir(common, 4)) {
            if (CopyFileA(g_dll, local, FALSE)) strcpy(g_dll, local); /* cache next to the exe */
            return 1;
        }
    }
    return 0;
}

static int steam_logged_in(void)
{
    HKEY k; DWORD v = 0, sz = sizeof v;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam\\ActiveProcess", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    RegQueryValueExA(k, "ActiveUser", NULL, NULL, (BYTE *)&v, &sz);
    RegCloseKey(k);
    return v != 0;
}

/* ------------------------------------------------------------------ parent */
static HANDLE g_job;
static char g_ids[MAX_GAMES][16];
static PROCESS_INFORMATION g_pi[MAX_GAMES];
static int g_n;

static BOOL WINAPI on_ctrl(DWORD t) { (void)t; LOG("Stopping. Games are no longer shown as playing."); CloseHandle(g_job); ExitProcess(0); return TRUE; }

static int spawn(int i)
{
    char exe[MAX_PATH], cmd[MAX_PATH + 64];
    GetModuleFileNameA(NULL, exe, sizeof exe);
    snprintf(cmd, sizeof cmd, "\"%s\" --child %s", exe, g_ids[i]);
    STARTUPINFOA si = { sizeof si };
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, g_dir, &si, &g_pi[i])) return 0;
    AssignProcessToJobObject(g_job, g_pi[i].hProcess);
    ResumeThread(g_pi[i].hThread);
    CloseHandle(g_pi[i].hThread);
    return 1;
}

static int read_games(int argc, char **argv)
{
    int n = 0;
    for (int i = 1; i < argc && n < MAX_GAMES; i++) if (atoi(argv[i]) > 0) snprintf(g_ids[n++], 16, "%d", atoi(argv[i]));
    if (n) return n;
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\games.txt", g_dir);
    FILE *fp = fopen(path, "r");
    if (!fp) {
        fp = fopen(path, "w");
        if (fp) { fputs("# One Steam App ID per line (max 32). The number is in the store link: store.steampowered.com/app/730/\n730\n", fp); fclose(fp); }
        fp = fopen(path, "r");
        if (!fp) return 0;
    }
    char line[256];
    while (fgets(line, sizeof line, fp) && n < MAX_GAMES) {
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        if (*p == '#') continue;
        int id = atoi(p);
        if (id > 0) snprintf(g_ids[n++], 16, "%d", id);
    }
    fclose(fp);
    return n;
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

    g_n = read_games(argc, argv);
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

    g_job = CreateJobObjectA(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li);
    SetConsoleCtrlHandler(on_ctrl, TRUE);

    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    LOG("Sleep is blocked while this runs.");

    for (int i = 0; i < g_n; i++) { spawn(i); Sleep(300); }
    Sleep(4000);
    int okc = 0;
    for (int i = 0; i < g_n; i++) {
        DWORD code; GetExitCodeProcess(g_pi[i].hProcess, &code);
        if (code == STILL_ACTIVE) { okc++; LOG("Idling %s", g_ids[i]); }
        else LOG("App %s failed (code %lu). Do you own it? Is it a valid App ID?", g_ids[i], code);
    }
    LOG("%d of %d game(s) idling.", okc, g_n);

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
