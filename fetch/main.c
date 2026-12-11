#define _GNU_SOURCE
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>
#include "helfetch.h"

static void fmt_bytes(unsigned long long b, char *o, size_t sz)
{
    if (b >= 1ULL << 40)      snprintf(o, sz, "%.2f TiB", b / 1099511627776.0);
    else if (b >= 1ULL << 30) snprintf(o, sz, "%.1f GiB", b / 1073741824.0);
    else                      snprintf(o, sz, "%llu MiB", b >> 20);
}

static void usage(void)
{
    puts("helfetch " HF_VERSION " - fast system information (C + x86_64 assembly)\n"
         "\n"
         "Usage: helfetch [options]\n"
         "  -f, --full         full view (default): CPU flags, load, network, ...\n"
         "  -s, --compact      short view only\n"
         "  -j, --json         machine-readable JSON output\n"
         "  -l, --logo NAME    helwan | arch | tux | none   (or env HELFETCH_LOGO)\n"
         "  -n, --no-logo      hide the logo\n"
         "  -c, --no-color     plain text (also honours NO_COLOR)\n"
         "  -p, --no-palette   hide the colour blocks\n"
         "      --color        force colour even when piped\n"
         "      --list-logos   list available logos\n"
         "      --bench        print timing (ms + TSC cycles) to stderr\n"
         "  -v, --version      show version\n"
         "  -h, --help         show this help");
}

int main(int argc, char **argv)
{
    int full = 1, json = 0, no_logo = 0, palette = 1, bench = 0;
    int color = hf_detect_color();
    const char *logo_req = getenv("HELFETCH_LOGO");

    static const struct option opts[] = {
        { "full", 0, 0, 'f' }, { "compact", 0, 0, 's' }, { "json", 0, 0, 'j' }, { "logo", 1, 0, 'l' },
        { "no-logo", 0, 0, 'n' }, { "no-color", 0, 0, 'c' }, { "no-palette", 0, 0, 'p' },
        { "color", 0, 0, 1000 }, { "list-logos", 0, 0, 1001 }, { "bench", 0, 0, 1002 },
        { "version", 0, 0, 'v' }, { "help", 0, 0, 'h' }, { 0, 0, 0, 0 }
    };
    int c;
    while ((c = getopt_long(argc, argv, "fsjl:ncpvh", opts, NULL)) != -1) {
        switch (c) {
        case 'f': full = 1; break;
        case 's': full = 0; break;
        case 'j': json = 1; break;
        case 'l': logo_req = optarg; break;
        case 'n': no_logo = 1; break;
        case 'c': color = 0; break;
        case 'p': palette = 0; break;
        case 1000: color = 1; break;
        case 1001: hf_list_logos(); return 0;
        case 1002: bench = 1; break;
        case 'v': puts("helfetch " HF_VERSION); return 0;
        case 'h': usage(); return 0;
        default:  usage(); return 2;
        }
    }
    if (logo_req && *logo_req && !hf_logo_exists(logo_req)) {
        fprintf(stderr, "helfetch: unknown logo '%s' (try --list-logos)\n", logo_req);
        return 2;
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned long long cyc0 = get_clock_cycles_asm();

    static hf_list_t L;
    char buf[200], buf2[64];
    struct utsname un;
    uname(&un);

    hf_distro_t distro;
    hf_get_distro(&distro);

    /* ------------------------------------------------------- System --- */
    hf_add_section(&L, "System");
    hf_add(&L, "OS", -1, "%s %s", distro.name, un.machine);
    if (hf_get_host(buf, sizeof buf))       hf_add(&L, "Host", -1, "%s", buf);
    hf_get_kernel(buf, sizeof buf);         hf_add(&L, "Kernel", -1, "%s", buf);
    hf_get_uptime(buf, sizeof buf);         hf_add(&L, "Uptime", -1, "%s", buf);
    if (hf_get_packages(buf, sizeof buf))   hf_add(&L, "Packages", -1, "%s", buf);
    if (hf_get_last_update(buf, sizeof buf)) hf_add(&L, "Updated", -1, "%s", buf);
    if (hf_get_shell(buf, sizeof buf))      hf_add(&L, "Shell", -1, "%s", buf);
    if (hf_get_desktop(buf, sizeof buf))    hf_add(&L, "Desktop", -1, "%s", buf);
    if (hf_get_display(buf, sizeof buf))    hf_add(&L, "Display", -1, "%s", buf);
    if (hf_get_terminal(buf, sizeof buf))   hf_add(&L, "Terminal", -1, "%s", buf);
    hf_get_boot(buf, sizeof buf);           hf_add(&L, "Boot", -1, "%s", buf);

    /* ----------------------------------------------------- Hardware --- */
    hf_add_section(&L, "Hardware");
    hf_cpu_t cpu;
    hf_get_cpu(&cpu);
    if (cpu.max_ghz > 0)
        hf_add(&L, "CPU", -1, "%s (%dC/%dT) @ %.2f GHz", cpu.brand, cpu.cores, cpu.threads, cpu.max_ghz);
    else
        hf_add(&L, "CPU", -1, "%s (%dC/%dT)", cpu.brand, cpu.cores, cpu.threads);
    if (cpu.temp_c >= 0) hf_add(&L, "CPU Temp", -1, "%.0f°C", cpu.temp_c);

    hf_gpu_t gpus[4];
    int ng = hf_get_gpus(gpus, 4);
    for (int i = 0; i < ng; i++) {
        char key[16], val[200];
        size_t n = (size_t)snprintf(val, sizeof val, "%s", gpus[i].name);
        if (gpus[i].driver[0]) n += (size_t)snprintf(val + n, sizeof val - n, " [%s]", gpus[i].driver);
        if (n < sizeof val && gpus[i].vram[0]) n += (size_t)snprintf(val + n, sizeof val - n, ", %s", gpus[i].vram);
        if (n < sizeof val && gpus[i].temp[0]) n += (size_t)snprintf(val + n, sizeof val - n, ", %s", gpus[i].temp);
        if (n < sizeof val && gpus[i].busy >= 0) snprintf(val + n, sizeof val - n, ", %d%% load", gpus[i].busy);
        if (i == 0) snprintf(key, sizeof key, "GPU"); else snprintf(key, sizeof key, "GPU %d", i + 1);
        hf_add(&L, key, -1, "%s", val);
    }

    hf_mem_t mem;
    if (hf_get_mem(&mem)) {
        char u[24], t[24];
        hf_fmt_kib(mem.used_kb, u, sizeof u);
        hf_fmt_kib(mem.total_kb, t, sizeof t);
        hf_add(&L, "Memory", (int)(mem.used_kb * 100 / mem.total_kb), "%s / %s", u, t);
        if (mem.swap_total_kb) {
            hf_fmt_kib(mem.swap_used_kb, u, sizeof u);
            hf_fmt_kib(mem.swap_total_kb, t, sizeof t);
            hf_add(&L, "Swap", (int)(mem.swap_used_kb * 100 / mem.swap_total_kb), "%s / %s", u, t);
        }
    }

    hf_disk_t disks[6];
    int nd = hf_get_disks(disks, 6, full);
    for (int i = 0; i < nd; i++) {
        char u[24], t[24], key[20];
        fmt_bytes(disks[i].used, u, sizeof u);
        fmt_bytes(disks[i].total, t, sizeof t);
        snprintf(key, sizeof key, "Disk (%.12s)", disks[i].mount);
        hf_add(&L, key, (int)(disks[i].used * 100 / disks[i].total), "%s / %s (%s)", u, t, disks[i].fs);
    }

    hf_batt_t bat;
    hf_get_battery(&bat);
    if (bat.present) {
        char extra[120] = "";
        size_t n = 0;
        if (bat.minutes_left >= 0)
            n += (size_t)snprintf(extra + n, sizeof extra - n, ", %dh %02dm %s", bat.minutes_left / 60,
                                  bat.minutes_left % 60, !strcmp(bat.status, "Charging") ? "to full" : "left");
        if (full) {
            if (bat.power_w >= 0 && n < sizeof extra) n += (size_t)snprintf(extra + n, sizeof extra - n, ", %.1f W", bat.power_w);
            if (bat.health >= 0 && n < sizeof extra)  n += (size_t)snprintf(extra + n, sizeof extra - n, ", health %d%%", bat.health);
            if (bat.cycles >= 0 && n < sizeof extra)  n += (size_t)snprintf(extra + n, sizeof extra - n, ", %d cycles", bat.cycles);
        }
        if (bat.limit >= 0 && n < sizeof extra) snprintf(extra + n, sizeof extra - n, ", limit %d%%", bat.limit);
        hf_add(&L, "Battery", bat.capacity, "%s%s", bat.status, extra);
    }

    /* --------------------------------------------------- Details (-f) --- */
    if (full) {
        hf_add_section(&L, "Details");
        hf_add(&L, "Vendor", -1, "%s", cpu.vendor);
        if (cpu.features[0])  hf_add(&L, "Features", -1, "%s", cpu.features);
        if (cpu.cache[0])     hf_add(&L, "Cache", -1, "%s", cpu.cache);
        if (cpu.governor[0])  hf_add(&L, "Governor", -1, "%s", cpu.governor);
        if (cpu.microcode[0]) hf_add(&L, "Microcode", -1, "%s", cpu.microcode);
        hf_get_init(buf, sizeof buf);   hf_add(&L, "Init", -1, "%s", buf);
        hf_get_load(buf, sizeof buf);   hf_add(&L, "Load", -1, "%s", buf);
        int procs = hf_get_procs();
        if (procs >= 0) hf_add(&L, "Processes", -1, "%d", procs);
        if (hf_get_locale(buf, sizeof buf))  hf_add(&L, "Locale", -1, "%s", buf);
        if (hf_get_entropy(buf2, sizeof buf2)) hf_add(&L, "Entropy", -1, "%s", buf2);
        if (hf_get_net(buf, sizeof buf)) hf_add(&L, "Network", -1, "%s", buf);
    } else if (cpu.features[0]) {
        hf_add_section(&L, "CPU");
        hf_add(&L, "Features", -1, "%s", cpu.features);
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    unsigned long long cyc1 = get_clock_cycles_asm();

    if (json) {
        hf_render_json(&L);
    } else {
        hf_opts_t o = { color, palette, NULL };
        o.logo = no_logo ? "none" : hf_pick_logo(logo_req, &distro);
        hf_render(&L, &o);
    }

    if (bench) {
        double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        fprintf(stderr, "collected in %.2f ms (%llu TSC cycles)\n", ms, cyc1 - cyc0);
    }
    return 0;
}
