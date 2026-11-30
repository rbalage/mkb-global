/*
 * title.c — foreground title id for automatic profile selection
 *
 * Origin: the API pair is the same one used by PS5-KBM-Bridge (GPL-3.0):
 *   sceSystemServiceGetAppIdOfRunningBigApp / sceSystemServiceGetAppTitleId
 * Read-only system-service calls; no game memory, no patching.
 *
 * License: GPL-3.0-or-later
 */
#include "title.h"

#include <ctype.h>
#include <string.h>

extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int sceSystemServiceGetAppTitleId(int app_id, char *title_id);

bool title_running(char out[16])
{
    if (!out) return false;
    out[0] = '\0';

    int app = sceSystemServiceGetAppIdOfRunningBigApp();
    if (app < 0) return false;

    char tid[16];
    memset(tid, 0, sizeof(tid));
    if (sceSystemServiceGetAppTitleId(app, tid) != 0) return false;

    size_t n = strnlen(tid, sizeof(tid) - 1);
    if (n < 4) return false;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)tid[i])) return false;

    memcpy(out, tid, n);
    out[n] = '\0';
    return true;
}
