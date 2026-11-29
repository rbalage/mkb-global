/*
 * notify.h — PS5 system notification (no-op on host builds)
 * License: GPL-3.0-or-later
 */
#ifndef MKB_NOTIFY_H
#define MKB_NOTIFY_H

/* Shows a system notification on the console. Safe to call from any thread;
 * on host builds (tests) it is a no-op because libkernel is absent. */
void ps5_notify(const char *text);

#endif /* MKB_NOTIFY_H */
