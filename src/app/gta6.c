/*
 * gta6.c — process discovery and flag reads for GTA VI
 *
 * License: GPL-3.0-or-later
 */
#include "gta6.h"

#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#define APP_INFO_LEN 0x1000u

static int read_mem(uint32_t pid, uint64_t va, void *buf, size_t len)
{
    return mdbg_copyout((pid_t)pid, (intptr_t)va, buf, len) ? -1 : 0;
}

int gta6_find(uint32_t *pid_out, uint64_t *base_out)
{
    if (!pid_out || !base_out) return -1;

    /* The launched title is the only process exposing "eboot.bin"; verify the
     * mapping really is an ELF image before trusting it. */
    for (uint32_t pid = 1; pid < 4096; pid++) {
        uint32_t handle = 0;
        if (kernel_dynlib_handle((pid_t)pid, "eboot.bin", &handle) != 0) continue;

        intptr_t base = kernel_dynlib_mapbase_addr((pid_t)pid, handle);
        if (base <= 0) continue;

        uint8_t magic[4] = { 0 };
        if (read_mem(pid, (uint64_t)base, magic, sizeof(magic)) != 0) continue;
        if (!(magic[0] == 0x7f && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F'))
            continue;

        *pid_out = pid;
        *base_out = (uint64_t)base;
        return 0;
    }
    return -1;
}

int gta6_vehicle_flag(uint32_t pid, uint64_t base, uint8_t *out)
{
    if (!out) return -1;

    uint64_t director = 0;
    if (read_mem(pid, base + GTA6_DIRECTOR_RVA, &director, sizeof(director)) != 0)
        return -1;
    if (director < 0x1000 || director == UINT64_MAX) return -1;

    uint8_t flag = 0;
    if (read_mem(pid, director + GTA6_VEHICLE_OFFSET, &flag, 1) != 0)
        return -1;
    if (flag > 1) return -1;

    *out = flag;
    return 0;
}
