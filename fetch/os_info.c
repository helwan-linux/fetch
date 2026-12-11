#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <unistd.h>
#include "helfetch.h"

/* ------------------------------------------------------------ distro --- */
static void unquote(char *s)
{
    size_t n = strlen(s);
    if (n >= 2 && (s[0] == '"' || s[0] == '\'') && s[n - 1] == s[0]) {
        memmove(s, s + 1, n - 2);
        s[n - 2] = '\0';
    }
}

void hf_get_distro(hf_distro_t *d)
{
    memset(d, 0, sizeof *d);
    snprintf(d->name, sizeof d->name, "Linux");

    FILE *f = fopen("/etc/os-release", "r");
    if (!f) f = fopen("/usr/lib/os-release", "r");
    if (!f) return;

    char line[256], pretty[64] = "", name[64] = "";
    while (fgets(line, sizeof line, f)) {
        hf_trim(line);
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *val = eq + 1;
        unquote(val);
        if (!strcmp(line, "PRETTY_NAME")) snprintf(pretty, sizeof pretty, "%s", val);
        else if (!strcmp(line, "NAME"))   snprintf(name, sizeof name, "%s", val);
        else if (!strcmp(line, "ID"))     snprintf(d->id, sizeof d->id, "%s", val);
        if (hf_icontains(val, "helwan")) d->is_helwan = 1;
    }
    fclose(f);

    if (pretty[0])    snprintf(d->name, sizeof d->name, "%s", pretty);
    else if (name[0]) snprintf(d->name, sizeof d->name, "%s", name);
}

/* -------------------------------------------------------------- host --- */
static int bad_dmi(const char *s)
{
    static const char *junk[] = {
        "To be filled by O.E.M.", "System Product Name", "System manufacturer",
        "Default string", "Not Applicable", "None", "Unknown", "N/A", NULL
    };
    for (int i = 0; junk[i]; i++)
        if (!strcasecmp(s, junk[i])) return 1;
    return s[0] == '\0';
}

int hf_get_host(char *buf, size_t sz)
{
    char vendor[64] = "", model[64] = "", ver[64] = "";
    hf_read_line("/sys/class/dmi/id/sys_vendor", vendor, sizeof vendor);
    hf_read_line("/sys/class/dmi/id/product_name", model, sizeof model);
    hf_read_line("/sys/class/dmi/id/product_version", ver, sizeof ver);

    if (bad_dmi(vendor)) vendor[0] = '\0';
    if (bad_dmi(model))  model[0] = '\0';
    if (bad_dmi(ver))    ver[0] = '\0';

    if (!model[0] && !vendor[0]) {
        /* ARM / device-tree boards */
        if (hf_read_line("/sys/firmware/devicetree/base/model", model, sizeof model)) {
            snprintf(buf, sz, "%s", model);
            return 1;
        }
        return 0;
    }
    /* Lenovo puts the friendly name in product_version */
    if (!strcasecmp(vendor, "LENOVO") && ver[0])
        snprintf(buf, sz, "%s %s", vendor, ver);
    else if (ver[0] && strlen(ver) > 2 && !hf_icontains(model, ver))
        snprintf(buf, sz, "%s %s (%s)", vendor, model, ver);
    else
        snprintf(buf, sz, "%s %s", vendor, model);
    hf_trim(buf);
    return 1;
}

/* ------------------------------------------------------------ kernel --- */
void hf_get_kernel(char *buf, size_t sz)
{
    struct utsname u;
    if (uname(&u) != 0) { snprintf(buf, sz, "Unknown"); return; }
    snprintf(buf, sz, "Linux %s", u.release);
}

/* ------------------------------------------------------------ uptime --- */
void hf_get_uptime(char *buf, size_t sz)
{
    struct sysinfo si;
    if (sysinfo(&si) != 0) { snprintf(buf, sz, "Unknown"); return; }
    long up = si.uptime;
    long d = up / 86400, h = (up % 86400) / 3600, m = (up % 3600) / 60;
    buf[0] = '\0';
    size_t n = 0;
    if (d) n += snprintf(buf + n, sz - n, "%ld day%s, ", d, d == 1 ? "" : "s");
    if (d || h) n += snprintf(buf + n, sz - n, "%ld hour%s, ", h, h == 1 ? "" : "s");
    snprintf(buf + n, sz - n, "%ld min%s", m, m == 1 ? "" : "s");
}

/* ------------------------------------------------- shell / DE / term --- */
int hf_get_shell(char *buf, size_t sz)
{
    const char *s = getenv("SHELL");
    if (!s || !*s) return 0;
    const char *b = strrchr(s, '/');
    snprintf(buf, sz, "%s", b ? b + 1 : s);
    return 1;
}

int hf_get_desktop(char *buf, size_t sz)
{
    const char *de = getenv("XDG_CURRENT_DESKTOP");
    if (!de || !*de) de = getenv("DESKTOP_SESSION");
    const char *st = getenv("XDG_SESSION_TYPE");
    if (!de || !*de) {
        if (!st || !*st) return 0;
        snprintf(buf, sz, "%s", st);
        return 1;
    }
    if (st && *st && strcmp(st, "tty"))
        snprintf(buf, sz, "%s (%s)", de, st);
    else
        snprintf(buf, sz, "%s", de);
    return 1;
}

int hf_get_terminal(char *buf, size_t sz)
{
    const char *t = getenv("TERM_PROGRAM");
    if (!t || !*t) {
        if (getenv("KITTY_WINDOW_ID"))        t = "kitty";
        else if (getenv("ALACRITTY_SOCKET") || getenv("ALACRITTY_LOG")) t = "alacritty";
        else if (getenv("WEZTERM_EXECUTABLE")) t = "wezterm";
        else if (getenv("KONSOLE_VERSION"))   t = "konsole";
        else if (getenv("GNOME_TERMINAL_SCREEN") || getenv("VTE_VERSION")) t = "vte-based";
        else t = getenv("TERM");
    }
    if (!t || !*t) return 0;
    snprintf(buf, sz, "%s", t);
    return 1;
}

void hf_get_init(char *buf, size_t sz)
{
    if (!hf_read_line("/proc/1/comm", buf, sz)) snprintf(buf, sz, "Unknown");
}

/* ------------------------------------------------------ load / procs --- */
void hf_get_load(char *buf, size_t sz)
{
    double l[3];
    if (getloadavg(l, 3) != 3) { snprintf(buf, sz, "N/A"); return; }
    snprintf(buf, sz, "%.2f, %.2f, %.2f", l[0], l[1], l[2]);
}

int hf_get_procs(void)
{
    DIR *d = opendir("/proc");
    if (!d) return -1;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)))
        if (e->d_name[0] >= '0' && e->d_name[0] <= '9') n++;
    closedir(d);
    return n;
}

/* -------------------------------------------------------------- boot --- */
void hf_get_boot(char *buf, size_t sz)
{
    struct stat s;
    if (stat("/sys/firmware/efi", &s) != 0) {
        snprintf(buf, sz, "Legacy BIOS");
        return;
    }
    /* SecureBoot EFI variable: 4 attribute bytes + 1 data byte */
    const char *sb = "/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c";
    FILE *f = fopen(sb, "rb");
    if (f) {
        unsigned char v[5];
        size_t n = fread(v, 1, sizeof v, f);
        fclose(f);
        if (n == 5) {
            snprintf(buf, sz, "UEFI (Secure Boot %s)", v[4] ? "on" : "off");
            return;
        }
    }
    snprintf(buf, sz, "UEFI");
}

/* ----------------------------------------------------------- display --- */
int hf_get_display(char *buf, size_t sz)
{
    DIR *d = opendir("/sys/class/drm");
    if (!d) return 0;
    buf[0] = '\0';
    size_t n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "card", 4) || !strchr(e->d_name, '-')) continue;
        char p[320], st[32], mode[32];
        snprintf(p, sizeof p, "/sys/class/drm/%s/status", e->d_name);
        if (!hf_read_line(p, st, sizeof st) || strcmp(st, "connected")) continue;
        snprintf(p, sizeof p, "/sys/class/drm/%s/modes", e->d_name);
        if (!hf_read_line(p, mode, sizeof mode)) continue;
        if (n && n < sz) n += snprintf(buf + n, sz - n, ", ");
        if (n < sz) n += snprintf(buf + n, sz - n, "%s", mode);
    }
    closedir(d);
    return buf[0] != '\0';
}

/* ----------------------------------------------------------- network --- */
static int virtual_iface(const char *n)
{
    static const char *pre[] = { "lo", "docker", "br-", "veth", "virbr", "vmnet", "tun", "tap", NULL };
    for (int i = 0; pre[i]; i++)
        if (!strncmp(n, pre[i], strlen(pre[i]))) return 1;
    return 0;
}

int hf_get_net(char *buf, size_t sz)
{
    struct ifaddrs *ifa, *p;
    if (getifaddrs(&ifa) != 0) return 0;
    int found = 0;
    for (p = ifa; p && !found; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
        if (!(p->ifa_flags & IFF_UP) || (p->ifa_flags & IFF_LOOPBACK)) continue;
        if (virtual_iface(p->ifa_name)) continue;
        char ip[INET_ADDRSTRLEN];
        struct sockaddr_in *a = (struct sockaddr_in *)p->ifa_addr;
        if (!inet_ntop(AF_INET, &a->sin_addr, ip, sizeof ip)) continue;
        snprintf(buf, sz, "%s (%s)", ip, p->ifa_name);
        found = 1;
    }
    freeifaddrs(ifa);
    return found;
}

int hf_get_locale(char *buf, size_t sz)
{
    const char *l = getenv("LC_ALL");
    if (!l || !*l) l = getenv("LANG");
    if (!l || !*l) return 0;
    snprintf(buf, sz, "%s", l);
    return 1;
}

int hf_get_entropy(char *buf, size_t sz)
{
    long long v = hf_read_ll("/proc/sys/kernel/random/entropy_avail", -1);
    if (v < 0) return 0;
    snprintf(buf, sz, "%lld bits", v);
    return 1;
}
