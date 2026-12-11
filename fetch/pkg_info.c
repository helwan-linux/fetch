#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "helfetch.h"

static int count_dpkg(void)
{
    FILE *f = fopen("/var/lib/dpkg/status", "r");
    if (!f) return -1;
    char line[512];
    int n = 0;
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "Status: install ok installed", 28)) n++;
    fclose(f);
    return n;
}

/* "1234 (pacman), 12 (flatpak)" */
int hf_get_packages(char *buf, size_t sz)
{
    size_t n = 0;
    buf[0] = '\0';

    /* every package is one directory; ALPM_DB_VERSION is a plain file */
    int pac = hf_count_dirs("/var/lib/pacman/local");
    if (pac >= 0) n += snprintf(buf + n, sz - n, "%d (pacman)", pac);

    int deb = count_dpkg();
    if (deb >= 0 && n < sz) n += snprintf(buf + n, sz - n, "%s%d (dpkg)", n ? ", " : "", deb);

    int fp = hf_count_dirs("/var/lib/flatpak/app");
    const char *home = getenv("HOME");
    if (home) {
        char p[512];
        snprintf(p, sizeof p, "%s/.local/share/flatpak/app", home);
        int u = hf_count_dirs(p);
        if (u > 0) fp = (fp > 0 ? fp : 0) + u;
    }
    if (fp > 0 && n < sz) n += snprintf(buf + n, sz - n, "%s%d (flatpak)", n ? ", " : "", fp);

    return buf[0] != '\0';
}

int hf_get_last_update(char *buf, size_t sz)
{
    long long d = hf_mtime_age_days("/var/log/pacman.log");
    if (d < 0) d = hf_mtime_age_days("/var/log/apt/history.log");
    if (d < 0) return 0;
    if (d == 0)      snprintf(buf, sz, "today");
    else if (d == 1) snprintf(buf, sz, "yesterday");
    else             snprintf(buf, sz, "%lld days ago", d);
    return 1;
}
