/*
 * apply.c — configuration → mapping settings
 * License: GPL-3.0-or-later
 */
#include "apply.h"

void apply_mouse_profile(mouse_cfg_t *cfg, const cfg_t *file, const char *title_id)
{
    mouse_cfg_defaults(cfg);
    if (!file || !file->loaded) return;

    cfg->sensitivity    = cfg_float(file, "mouse", "sensitivity", cfg->sensitivity);
    cfg->ads_multiplier = cfg_float(file, "mouse", "ads_multiplier", cfg->ads_multiplier);
    cfg->curve          = cfg_float(file, "mouse", "curve", cfg->curve);
    cfg->deadzone_counts= cfg_float(file, "mouse", "deadzone", cfg->deadzone_counts);
    cfg->max_step       = cfg_float(file, "mouse", "max_step", cfg->max_step);
    cfg->smoothing      = cfg_float(file, "mouse", "smoothing", cfg->smoothing);
    cfg->y_ratio        = cfg_float(file, "mouse", "y_ratio", cfg->y_ratio);
    cfg->invert_y       = cfg_bool(file, "mouse", "invert_y", cfg->invert_y);

    const cfg_section_t *p = cfg_profile(file, title_id);
    if (!p) return;

    cfg->sensitivity    = cfg_section_float(p, "sensitivity", cfg->sensitivity);
    cfg->ads_multiplier = cfg_section_float(p, "ads_multiplier", cfg->ads_multiplier);
    cfg->curve          = cfg_section_float(p, "curve", cfg->curve);
    cfg->deadzone_counts= cfg_section_float(p, "deadzone", cfg->deadzone_counts);
    cfg->max_step       = cfg_section_float(p, "max_step", cfg->max_step);
    cfg->smoothing      = cfg_section_float(p, "smoothing", cfg->smoothing);
    cfg->y_ratio        = cfg_section_float(p, "y_ratio", cfg->y_ratio);
}
