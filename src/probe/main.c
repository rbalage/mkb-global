/*
 * mkb-global — S0 probe
 *
 * Cél: kideríteni, mit lát egy payload a konzol /dev fájlrendszerében, és hogy a
 * virtuális-pad út alapja (/dev/hid) elérhető-e.
 *
 * Ez a build SEMMIT nem módosít: csak listáz, statol, megnyit (read-only vagy RDWR),
 * majd kilép. Nincs ioctl, nincs detach, nincs írás a rendszerre.
 *
 * Licenc: GPL-3.0-or-later
 */

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <unistd.h>

#define LOG_DIR  "/data/mkb"
#define LOG_PATH LOG_DIR "/probe.log"

static FILE *g_log;

static void logmsg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    fflush(stdout);

    if (g_log) {
        va_start(ap, fmt);
        vfprintf(g_log, fmt, ap);
        va_end(ap);
        fflush(g_log);
    }
}

static void list_dir(const char *path, const char *filter_note)
{
    DIR *d = opendir(path);
    if (!d) {
        logmsg("[dir] %s -> NEM NYITHATO (errno=%d %s)\n", path, errno, strerror(errno));
        return;
    }

    logmsg("[dir] %s %s\n", path, filter_note ? filter_note : "");
    struct dirent *de;
    int n = 0;
    while ((de = readdir(d)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) continue;
        logmsg("   - %s\n", de->d_name);
        if (++n >= 64) { logmsg("   ... (64 utan vagva)\n"); break; }
    }
    closedir(d);
}

static void probe_open(const char *path, int flags, const char *label)
{
    int fd = open(path, flags);
    if (fd < 0) {
        logmsg("[open] %-24s %-6s -> HIBA (errno=%d %s)\n", path, label, errno, strerror(errno));
        return;
    }
    struct stat st;
    if (fstat(fd, &st) == 0) {
        logmsg("[open] %-24s %-6s -> OK fd=%d mode=0%o size=%lld\n",
               path, label, fd, (unsigned)st.st_mode, (long long)st.st_size);
    } else {
        logmsg("[open] %-24s %-6s -> OK fd=%d (fstat hiba)\n", path, label, fd);
    }
    close(fd);
}

int main(void)
{
    mkdir(LOG_DIR, 0777);
    g_log = fopen(LOG_PATH, "a");
    if (!g_log) {
        printf("[probe] figyelem: %s nem irhato (errno=%d)\n", LOG_PATH, errno);
    }

    logmsg("\n===== mkb-global S0 probe =====\n");
    logmsg("build: %s %s\n", __DATE__, __TIME__);

    logmsg("uid=%d euid=%d pid=%d\n", (int)getuid(), (int)geteuid(), (int)getpid());

    list_dir("/dev", "(elso 64)");
    list_dir("/dev/usb", "");
    list_dir("/dev/hid", "");

    logmsg("\n--- kiemelt node-ok ---\n");
    probe_open("/dev/hid", O_RDWR, "RDWR");
    probe_open("/dev/hid", O_RDONLY, "RDONLY");
    probe_open("/dev/uhid", O_RDWR, "RDWR");
    probe_open("/dev/uhid0", O_RDWR, "RDWR");
    probe_open("/dev/klog", O_RDONLY, "RDONLY");

    logmsg("\n--- /dev/usb node probak ---\n");
    DIR *d = opendir("/dev/usb");
    if (d) {
        struct dirent *de;
        int tried = 0;
        while ((de = readdir(d)) != NULL && tried < 8) {
            if (de->d_name[0] == '.') continue;
            char path[128];
            snprintf(path, sizeof(path), "/dev/usb/%s", de->d_name);
            probe_open(path, O_RDWR, "RDWR");
            tried++;
        }
        closedir(d);
    }

    logmsg("\n--- vege ---\n");
    if (g_log) fclose(g_log);
    return 0;
}
