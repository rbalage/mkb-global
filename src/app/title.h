/*
 * title.h — foreground title id (read-only system service)
 * License: GPL-3.0-or-later
 */
#ifndef MKB_TITLE_H
#define MKB_TITLE_H

#include <stdbool.h>

/* Fills out[16] with the running big app's title id (e.g. PPSA38500).
 * Returns false on the home screen, in an app without a title, or on error.
 * Read-only: no game memory is touched. */
bool title_running(char out[16]);

#endif /* MKB_TITLE_H */
