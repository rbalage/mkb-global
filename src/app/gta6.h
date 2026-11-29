/*
 * gta6.h — Grand Theft Auto VI runtime state helper (title-specific)
 *
 * Reads the on-foot / in-vehicle flag from the game's memory. Offsets are
 * version-locked to PPSA38500 v01.002.001 and were published by soldsawn in
 * ps5-gta6-rawaim (HANDOFF.md). See docs/GTA6.md.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_GTA6_H
#define MKB_GTA6_H

#include <stdbool.h>
#include <stdint.h>

#define GTA6_TITLE_ID        "PPSA38500"
#define GTA6_DIRECTOR_RVA    0x0adb8a30ULL /* g_camGameplayDirector */
#define GTA6_VEHICLE_OFFSET  0x0c1c       /* uint8_t: 0 = on foot, 1 = in vehicle */

/* Restricts the pid scan (defaults 50..600). */
void gta6_set_pid_range(int min_pid, int max_pid);

/* Finds the running game process and its eboot base. 0 on success. */
int gta6_find(uint32_t *pid, uint64_t *base);

/* Reads the vehicle flag. 0 on success. */
int gta6_vehicle_flag(uint32_t pid, uint64_t base, uint8_t *out);

/* Background watcher: finds the game, polls the flag and publishes it.
 * Never blocks the input loop. */
int  gta6_watch_start(void);
void gta6_watch_stop(void);

/* Latest published flag. Returns true when it is fresh and plausible. */
bool gta6_watch_get(uint8_t *flag);

/* Title id of the running game (currently GTA VI), for profile auto-select. */
bool gta6_watch_title(char out[16]);

#endif /* MKB_GTA6_H */
