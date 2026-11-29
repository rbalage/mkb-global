/*
 * notify.c — PS5 system notification
 *
 * sceKernelSendNotificationRequest has no public header; the layout matches
 * the payload SDK / VI-Patch. The symbol is weak so host builds link and run
 * with a silent no-op.
 *
 * License: GPL-3.0-or-later
 */
#include "notify.h"

#include <stdio.h>
#include <string.h>

typedef struct { char pad[45]; char msg[3075]; } kmsg_t;

#ifdef MKB_PS5
extern int sceKernelSendNotificationRequest(int, kmsg_t *, size_t, int);
#endif

void ps5_notify(const char *text)
{
    if (!text || !*text) return;
#ifdef MKB_PS5
    kmsg_t n;
    memset(&n, 0, sizeof(n));
    snprintf(n.msg, sizeof(n.msg), "%s", text);
    sceKernelSendNotificationRequest(0, &n, sizeof(n), 0);
#else
    (void)text;   /* host tests: silent */
#endif
}
