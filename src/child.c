/*
 * The helper process for one game.
 *
 * It tells the Steamworks library which game it is (through environment
 * variables) and initialises it. From then on Steam shows that game as
 * "playing". The process then just sleeps, checking every 30 seconds
 * whether Steam is still running.
 *
 * Exit codes: 2 = could not load the dll, 3 = Steam refused this App ID
 * (usually: you don't own the game), 4 = Steam was closed.
 */
#include "idler.h"

typedef int (__cdecl *fn_bool)(void);
typedef int (__cdecl *fn_initflat)(char *err);

/* GetProcAddress returns a generic pointer; going through void* avoids compiler warnings. */
#define GET_FN(type, module, name) ((type)(void *)GetProcAddress(module, name))

int run_child(const char *appid)
{
    SetEnvironmentVariableA("SteamAppId", appid);
    SetEnvironmentVariableA("SteamGameId", appid);
    SetCurrentDirectoryA(g_dir);
    /* steam_appid.txt is not needed: the env vars are enough */

    HMODULE h = LoadLibraryA(g_dll);
    if (!h) return 2;

    /* Different Steamworks versions export different init functions. */
    fn_bool init = GET_FN(fn_bool, h, "SteamAPI_Init");
    if (!init) init = GET_FN(fn_bool, h, "SteamAPI_InitSafe");
    int ok = 0;
    if (init) {
        ok = init();
    } else {
        fn_initflat flat = GET_FN(fn_initflat, h, "SteamAPI_InitFlat");
        char err[1024] = {0};
        if (flat) ok = (flat(err) == 0);
    }
    if (!ok) return 3;

    fn_bool running = GET_FN(fn_bool, h, "SteamAPI_IsSteamRunning");
    fn_bool shut    = GET_FN(fn_bool, h, "SteamAPI_Shutdown");
    for (;;) {
        Sleep(30000);
        if (running && !running()) {
            if (shut) shut();
            return 4; /* Steam closed: the main process restarts us later */
        }
    }
}
