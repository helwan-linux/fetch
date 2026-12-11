#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "helfetch.h"

void hf_trim(char *s)
{
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
}

int hf_read_line(const char *path, char *buf, size_t sz)
{
    buf[0] = '\0';
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    if (!fgets(buf, (int)sz, f)) { fclose(f); buf[0] = '\0'; return 0; }
    fclose(f);
    hf_trim(buf);
    return buf[0] != '\0';
}

long long hf_read_ll(const char *path, long long def)
{
    char b[64];
    if (!hf_read_line(path, b, sizeof b)) return def;
    char *end;
    long long v = strtoll(b, &end, 10);
    return end == b ? def : v;
}

int hf_icontains(const char *hay, const char *needle)
{
    return hay && needle && strcasestr(hay, needle) != NULL;
}

void hf_fmt_kib(unsigned long long kib, char *out, size_t sz)
{
    if (kib >= 1024ULL * 1024)
        snprintf(out, sz, "%.1f GiB", kib / 1048576.0);
    else
        snprintf(out, sz, "%llu MiB", kib / 1024);
}

size_t hf_utf8_len(const char *s)
{
    size_t n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80) n++;
    return n;
}

int hf_count_dirs(const char *path)
{
    DIR *d = opendir(path);
    if (!d) return -1;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (e->d_type == DT_DIR) { n++; continue; }
        if (e->d_type == DT_UNKNOWN) {
            char p[512];
            struct stat st;
            snprintf(p, sizeof p, "%s/%s", path, e->d_name);
            if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) n++;
        }
    }
    closedir(d);
    return n;
}

long long hf_mtime_age_days(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    time_t now = time(NULL);
    return now > st.st_mtime ? (long long)((now - st.st_mtime) / 86400) : 0;
}
