#define _GNU_SOURCE
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "helfetch.h"

static const char *pci_db[] = {
    "/usr/share/hwdata/pci.ids", "/usr/share/misc/pci.ids",
    "/usr/share/pci.ids", "/var/lib/pciutils/pci.ids", NULL
};

static const char *vendor_short(unsigned v)
{
    switch (v) {
    case 0x8086: return "Intel";
    case 0x10de: return "NVIDIA";
    case 0x1002: case 0x1022: return "AMD";
    case 0x1af4: return "Virtio";
    case 0x15ad: return "VMware";
    case 0x80ee: return "VirtualBox";
    case 0x1234: return "QEMU";
    case 0x1414: return "Microsoft";
    default:     return NULL;
    }
}

/* Look the device up in pci.ids; prefer the marketing name inside [...] */
static int pci_lookup(unsigned ven, unsigned dev, char *out, size_t sz)
{
    for (int i = 0; pci_db[i]; i++) {
        FILE *f = fopen(pci_db[i], "r");
        if (!f) continue;
        char line[256], vtag[8], dtag[8];
        snprintf(vtag, sizeof vtag, "%04x", ven);
        snprintf(dtag, sizeof dtag, "%04x", dev);
        int in_vendor = 0, found = 0;
        while (fgets(line, sizeof line, f)) {
            if (line[0] == '#' || line[0] == '\n') continue;
            if (line[0] != '\t') {
                if (in_vendor) break;                      /* left our vendor block */
                in_vendor = !strncmp(line, vtag, 4) && line[4] == ' ';
                continue;
            }
            if (!in_vendor || line[1] == '\t') continue;   /* subsystem lines */
            if (strncmp(line + 1, dtag, 4) || line[5] != ' ') continue;
            char *name = line + 6;
            while (*name == ' ') name++;
            hf_trim(name);
            char *lb = strrchr(name, '['), *rb = lb ? strrchr(lb, ']') : NULL;
            if (lb && rb && rb > lb + 1) { *rb = '\0'; name = lb + 1; }
            snprintf(out, sz, "%s", name);
            found = 1;
            break;
        }
        fclose(f);
        if (found) return 1;
    }
    return 0;
}

static unsigned read_hex(const char *path)
{
    char b[32];
    if (!hf_read_line(path, b, sizeof b)) return 0;
    return (unsigned)strtoul(b, NULL, 16);
}

static void gpu_temp(const char *dev_path, char *out, size_t sz)
{
    char base[320];
    snprintf(base, sizeof base, "%s/hwmon", dev_path);
    DIR *d = opendir(base);
    out[0] = '\0';
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "hwmon", 5)) continue;
        char p[400];
        snprintf(p, sizeof p, "%s/%s/temp1_input", base, e->d_name);
        long long t = hf_read_ll(p, -1);
        if (t > 0) { snprintf(out, sz, "%.0f°C", t / 1000.0); break; }
    }
    closedir(d);
}

int hf_get_gpus(hf_gpu_t *out, int max)
{
    DIR *d = opendir("/sys/class/drm");
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while (n < max && (e = readdir(d))) {
        if (strncmp(e->d_name, "card", 4) || strchr(e->d_name, '-')) continue;

        char dp[300], p[400], cls[16];
        snprintf(dp, sizeof dp, "/sys/class/drm/%s/device", e->d_name);
        snprintf(p, sizeof p, "%s/class", dp);
        if (!hf_read_line(p, cls, sizeof cls) || strncmp(cls, "0x03", 4)) continue;

        hf_gpu_t *g = &out[n];
        memset(g, 0, sizeof *g);
        g->busy = -1;

        snprintf(p, sizeof p, "%s/vendor", dp);
        unsigned ven = read_hex(p);
        snprintf(p, sizeof p, "%s/device", dp);
        unsigned dev = read_hex(p);

        char model[80] = "";
        const char *vs = vendor_short(ven);
        if (pci_lookup(ven, dev, model, sizeof model)) {
            /* avoid "NVIDIA NVIDIA GeForce ..." */
            if (vs && strncasecmp(model, vs, strlen(vs)) != 0)
                snprintf(g->name, sizeof g->name, "%s %s", vs, model);
            else
                snprintf(g->name, sizeof g->name, "%s", model);
        } else {
            snprintf(g->name, sizeof g->name, "%s GPU [%04x:%04x]", vs ? vs : "Unknown", ven, dev);
        }

        char link[300];
        snprintf(p, sizeof p, "%s/driver", dp);
        ssize_t r = readlink(p, link, sizeof link - 1);
        if (r > 0) {
            link[r] = '\0';
            const char *b = strrchr(link, '/');
            snprintf(g->driver, sizeof g->driver, "%s", b ? b + 1 : link);
        }

        snprintf(p, sizeof p, "%s/mem_info_vram_total", dp);
        long long vram = hf_read_ll(p, -1);
        if (vram >= 1073741824LL)
            snprintf(g->vram, sizeof g->vram, "%.0f GiB", vram / 1073741824.0);
        else if (vram > 0)
            snprintf(g->vram, sizeof g->vram, "%lld MiB", vram >> 20);
        snprintf(p, sizeof p, "%s/gpu_busy_percent", dp);
        g->busy = (int)hf_read_ll(p, -1);
        gpu_temp(dp, g->temp, sizeof g->temp);
        n++;
    }
    closedir(d);
    return n;
}
