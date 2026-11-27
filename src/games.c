/*
 * Reading the list of games.
 * App IDs given on the command line win; otherwise games.txt next to the exe
 * is used (and created with an example if it doesn't exist yet).
 */
#include "idler.h"
#include <stdlib.h>

int read_games(int argc, char **argv, char ids[][APPID_LEN], int max)
{
    int n = 0;
    for (int i = 1; i < argc && n < max; i++)
        if (atoi(argv[i]) > 0) snprintf(ids[n++], APPID_LEN, "%d", atoi(argv[i]));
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
    while (fgets(line, sizeof line, fp) && n < max) {
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        if (*p == '#') continue; /* comment line */
        int id = atoi(p);
        if (id > 0) snprintf(ids[n++], APPID_LEN, "%d", id);
    }
    fclose(fp);
    return n;
}
