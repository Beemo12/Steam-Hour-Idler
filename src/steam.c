/*
 * Finding Steam on this PC.
 *
 * steam_api64.dll is Valve's library and is not shipped with this program.
 * Almost every Steam game has a copy, so we look through the installed games
 * in all Steam library folders and copy the first one we find next to the exe.
 */
#include "idler.h"
#include <shlwapi.h>
#include <string.h>

/* Reads the Steam install folder from the registry. */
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

/* Searches dir and its subfolders (up to depth levels deep) for steam_api64.dll. */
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

int find_dll(void)
{
    /* Already copied next to the exe? */
    char local[MAX_PATH]; snprintf(local, sizeof local, "%s\\steam_api64.dll", g_dir);
    if (PathFileExistsA(local)) { strcpy(g_dll, local); return 1; }

    char sp[MAX_PATH]; if (!steam_path(sp, sizeof sp)) return 0;

    /* Collect all Steam library folders from libraryfolders.vdf */
    char libs[16][MAX_PATH]; int nl = 0;
    snprintf(libs[nl++], MAX_PATH, "%s", sp);
    char vdf[MAX_PATH]; snprintf(vdf, sizeof vdf, "%s\\steamapps\\libraryfolders.vdf", sp);
    FILE *fp = fopen(vdf, "r");
    if (fp) {
        char line[1024];
        while (fgets(line, sizeof line, fp) && nl < 16) {
            /* Lines look like:  "path"   "D:\\SteamLibrary" */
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

int steam_logged_in(void)
{
    HKEY k; DWORD v = 0, sz = sizeof v;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam\\ActiveProcess", 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    RegQueryValueExA(k, "ActiveUser", NULL, NULL, (BYTE *)&v, &sz);
    RegCloseKey(k);
    return v != 0;
}
