#include <stdio.h>
#include <string.h>
#include "helfetch.h"

int hf_get_mem(hf_mem_t *m)
{
    memset(m, 0, sizeof *m);
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return 0;

    unsigned long long total = 0, avail = 0, free_ = 0, buffers = 0, cached = 0, recl = 0;
    unsigned long long st = 0, sf = 0, v;
    int have_avail = 0;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if      (sscanf(line, "MemTotal: %llu kB", &v) == 1)     total = v;
        else if (sscanf(line, "MemAvailable: %llu kB", &v) == 1) { avail = v; have_avail = 1; }
        else if (sscanf(line, "MemFree: %llu kB", &v) == 1)      free_ = v;
        else if (sscanf(line, "Buffers: %llu kB", &v) == 1)      buffers = v;
        else if (sscanf(line, "Cached: %llu kB", &v) == 1)       cached = v;
        else if (sscanf(line, "SReclaimable: %llu kB", &v) == 1) recl = v;
        else if (sscanf(line, "SwapTotal: %llu kB", &v) == 1)    st = v;
        else if (sscanf(line, "SwapFree: %llu kB", &v) == 1)     sf = v;
    }
    fclose(f);
    if (!total) return 0;
    if (!have_avail) avail = free_ + buffers + cached + recl;
    if (avail > total) avail = total;

    m->total_kb      = total;
    m->used_kb       = total - avail;
    m->swap_total_kb = st;
    m->swap_used_kb  = st > sf ? st - sf : 0;
    return 1;
}
