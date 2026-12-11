#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "helfetch.h"

/* Strip marketing noise: "(R)", "(TM)", "CPU", "@ 2.60GHz", extra spaces */
static void clean_brand(char *s)
{
    static const char *junk[] = { "(R)", "(TM)", "(tm)", " CPU", "Processor", NULL };
    for (int i = 0; junk[i]; i++) {
        char *p;
        while ((p = strstr(s, junk[i])))
            memmove(p, p + strlen(junk[i]), strlen(p + strlen(junk[i])) + 1);
    }
    char *at = strstr(s, " @");
    if (at) *at = '\0';
    /* collapse repeated spaces */
    char *w = s;
    for (char *r = s; *r; r++)
        if (!(*r == ' ' && (w == s || w[-1] == ' '))) *w++ = *r;
    *w = '\0';
    hf_trim(s);
}

static double cpu_temp(void)
{
    static const char *good[] = { "coretemp", "k10temp", "zenpower", "cpu_thermal", "acpitz", NULL };
    DIR *d = opendir("/sys/class/hwmon");
    double found = -1;
    if (d) {
        struct dirent *e;
        int best = 99;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.') continue;
            char p[320], name[32];
            snprintf(p, sizeof p, "/sys/class/hwmon/%s/name", e->d_name);
            if (!hf_read_line(p, name, sizeof name)) continue;
            for (int i = 0; good[i]; i++) {
                if (strcmp(name, good[i]) || i >= best) continue;
                snprintf(p, sizeof p, "/sys/class/hwmon/%s/temp1_input", e->d_name);
                long long t = hf_read_ll(p, -1);
                if (t > 0) { found = t / 1000.0; best = i; }
            }
        }
        closedir(d);
    }
    if (found < 0) {
        long long t = hf_read_ll("/sys/class/thermal/thermal_zone0/temp", -1);
        if (t > 0) found = t / 1000.0;
    }
    return found;
}

void hf_get_cpu(hf_cpu_t *c)
{
    memset(c, 0, sizeof *c);
    c->temp_c = -1;

    /* identification comes straight from CPUID (assembly) */
    get_cpu_brand_asm(c->brand);
    get_cpu_vendor_asm(c->vendor);
    get_cpu_features_asm(c->features);
    clean_brand(c->brand);

    c->threads = (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (c->threads < 1) c->threads = 1;

    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        char line[256];
        unsigned sockets = 0;
        int per_pkg = 0;
        while (fgets(line, sizeof line, f)) {
            int v;
            if (!c->microcode[0] && !strncmp(line, "microcode", 9)) {
                char *p = strchr(line, ':');
                if (p) { snprintf(c->microcode, sizeof c->microcode, "%s", p + 2); hf_trim(c->microcode); }
            } else if (sscanf(line, "physical id : %d", &v) == 1 && v >= 0 && v < 32) {
                sockets |= 1u << v;
            } else if (!per_pkg && sscanf(line, "cpu cores : %d", &v) == 1) {
                per_pkg = v;
            }
        }
        fclose(f);
        int s = __builtin_popcount(sockets);
        c->cores = per_pkg > 0 ? per_pkg * (s ? s : 1) : c->threads;
    } else {
        c->cores = c->threads;
    }
    if (c->cores > c->threads) c->cores = c->threads;

    long long khz = hf_read_ll("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", -1);
    if (khz > 0) c->max_ghz = khz / 1e6;

    hf_read_line("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", c->governor, sizeof c->governor);

    for (int idx = 3; idx >= 2; idx--) {          /* prefer L3, fall back to L2 */
        char p[160], sz[24], lvl[8];
        snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu0/cache/index%d/size", idx);
        if (hf_read_line(p, sz, sizeof sz)) {
            snprintf(lvl, sizeof lvl, "L%d", idx);
            long kb = atol(sz);                        /* sysfs reports e.g. "12288K" */
            if (kb >= 1024) snprintf(c->cache, sizeof c->cache, "%ld MiB %s", kb / 1024, lvl);
            else            snprintf(c->cache, sizeof c->cache, "%ld KiB %s", kb, lvl);
            break;
        }
    }
    c->temp_c = cpu_temp();
}
