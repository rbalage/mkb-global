/*
 * sim.c — host simulator for the aim pipeline
 *
 * Reads a fixture of mouse deltas, runs the real mapping engine, and prints one
 * pad frame per line. Used for golden-file regression tests and offline tuning
 * without a console.
 *
 * Fixture format (whitespace separated, '#' comments):
 *     dx dy ads
 * where ads is 0 or 1. One line = one 8 ms injection frame; the simulator uses
 * the production velocity model (mouse_step_velocity), not the legacy delta
 * model.
 *
 * Usage: sim [-c config.ini] [-t TITLEID] [-d dt_ms] fixture
 *
 * License: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/apply.h"
#include "config/config.h"
#include "mapping/mapping.h"

int main(int argc, char **argv)
{
    const char *config_path = NULL;
    const char *title_id = NULL;
    const char *fixture = NULL;
    float dt_ms = 8.0f;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c") && i + 1 < argc) { config_path = argv[++i]; continue; }
        if (!strcmp(argv[i], "-t") && i + 1 < argc) { title_id = argv[++i]; continue; }
        if (!strcmp(argv[i], "-d") && i + 1 < argc) { dt_ms = (float)atof(argv[++i]); continue; }
        if (argv[i][0] == '-') {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
        fixture = argv[i];
    }

    if (!fixture) {
        fprintf(stderr, "usage: sim [-c config.ini] [-t TITLEID] [-d dt_ms] fixture\n");
        return 2;
    }

    mouse_cfg_t cfg;
    cfg_t file;
    if (config_path && cfg_load(&file, config_path) == 0)
        apply_mouse_profile(&cfg, &file, title_id);
    else
        apply_mouse_profile(&cfg, NULL, NULL);

    FILE *fp = fopen(fixture, "r");
    if (!fp) {
        fprintf(stderr, "cannot open %s\n", fixture);
        return 1;
    }

    char line[256];
    mouse_acc_t acc = { 0 };
    mouse_smooth_t st = { 0 };
    while (fgets(line, sizeof(line), fp)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';

        float dx, dy;
        int ads = 0;
        int n = sscanf(line, "%f %f %d", &dx, &dy, &ads);
        if (n < 2) continue;

        acc.ax += dx;
        acc.ay += dy;

        uint8_t x, y;
        mouse_step_velocity(&acc, &cfg, ads != 0, dt_ms, &st, &x, &y);
        printf("%u %u\n", x, y);
    }
    fclose(fp);
    return 0;
}
