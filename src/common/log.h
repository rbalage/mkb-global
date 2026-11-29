/*
 * log.h — tiny logging helper (stdout + optional file)
 * License: GPL-3.0-or-later
 */
#ifndef MKB_LOG_H
#define MKB_LOG_H

#include <stdbool.h>

/* Opens <dir>/mkb.log for append (best effort). verbose enables debug lines. */
void log_init(const char *dir, bool verbose);
void log_close(void);

void log_info(const char *fmt, ...);
void log_warn(const char *fmt, ...);
void log_err(const char *fmt, ...);
void log_debug(const char *fmt, ...);

#endif /* MKB_LOG_H */
