#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "helfetch.h"

static long long rd(const char *base, const char *name)
{
    char p[320];
    snprintf(p, sizeof p, "%s/%s", base, name);
    return hf_read_ll(p, -1);
}

void hf_get_battery(hf_batt_t *b)
{
    memset(b, 0, sizeof *b);
    b->health = b->minutes_left = b->cycles = b->limit = b->ac_online = -1;
    b->power_w = -1.0;

    DIR *d = opendir("/sys/class/power_supply");
    if (!d) return;

    char base[300] = "";
    struct dirent *e;
    while ((e = readdir(d))) {
        char p[320], type[24];
        snprintf(p, sizeof p, "/sys/class/power_supply/%s/type", e->d_name);
        if (!hf_read_line(p, type, sizeof type)) continue;
        if (!strcmp(type, "Battery") && !base[0])
            snprintf(base, sizeof base, "/sys/class/power_supply/%s", e->d_name);
        else if (!strcmp(type, "Mains")) {
            snprintf(p, sizeof p, "/sys/class/power_supply/%s", e->d_name);
            long long o = rd(p, "online");
            if (o >= 0) b->ac_online = (int)o;
        }
    }
    closedir(d);
    if (!base[0]) return;

    long long cap = rd(base, "capacity");
    if (cap < 0) return;
    b->present = 1;
    b->capacity = (int)cap;

    char sp[320];
    snprintf(sp, sizeof sp, "%s/status", base);
    if (!hf_read_line(sp, b->status, sizeof b->status))
        snprintf(b->status, sizeof b->status, "Unknown");

    /* energy_* (µWh) or charge_* (µAh) depending on the driver */
    long long now = rd(base, "energy_now"), full = rd(base, "energy_full"),
              design = rd(base, "energy_full_design"), rate = rd(base, "power_now");
    long long volt = rd(base, "voltage_now");
    if (now < 0 || full < 0) {
        long long cn = rd(base, "charge_now"), cf = rd(base, "charge_full"),
                  cd = rd(base, "charge_full_design"), cur = rd(base, "current_now");
        if (cn >= 0 && cf >= 0 && volt > 0) {
            now = cn * volt / 1000000; full = cf * volt / 1000000;
            design = cd >= 0 ? cd * volt / 1000000 : -1;
            rate = cur >= 0 ? cur * volt / 1000000 : -1;
        }
    }

    if (full > 0 && design > 0) {
        int h = (int)(full * 100 / design);
        b->health = h > 100 ? 100 : h;
    }
    if (rate > 0) {
        b->power_w = rate / 1e6;
        if (now >= 0 && full > 0) {
            double hrs = -1;
            if (!strcmp(b->status, "Discharging"))   hrs = (double)now / rate;
            else if (!strcmp(b->status, "Charging")) hrs = (double)(full - now) / rate;
            if (hrs >= 0 && hrs < 99) b->minutes_left = (int)(hrs * 60);
        }
    }
    long long cyc = rd(base, "cycle_count");
    if (cyc > 0) b->cycles = (int)cyc;
    long long lim = rd(base, "charge_control_end_threshold");
    if (lim > 0 && lim < 100) b->limit = (int)lim;
}
