/*
 * apply.h — bind configuration to the mapping engine (incl. per-title profiles)
 * License: GPL-3.0-or-later
 */
#ifndef MKB_APPLY_H
#define MKB_APPLY_H

#include "config/config.h"
#include "mapping/mapping.h"

/* Starts from defaults, applies [mouse], then the profile for title_id (if any). */
void apply_mouse_profile(mouse_cfg_t *cfg, const cfg_t *file, const char *title_id);

#endif /* MKB_APPLY_H */
