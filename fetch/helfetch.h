/*
 * helfetch - Helwan Linux system information tool
 * C + x86_64 NASM assembly.  GPL-3.0
 */
#ifndef HELFETCH_H
#define HELFETCH_H

#include <stddef.h>

#define HF_VERSION "2.0.5"

/* ---------------------------------------------------------------- asm --- */
extern void get_cpu_brand_asm(char *buf);          /* >= 49 bytes, NUL-terminated  */
extern void get_cpu_vendor_asm(char *buf);         /* >= 13 bytes, NUL-terminated  */
extern void get_cpu_features_asm(char *buf);       /* >= 128 bytes, "AES, AVX, ..." */
extern unsigned long long get_clock_cycles_asm(void);

/* --------------------------------------------------------------- util --- */
void      hf_trim(char *s);
int       hf_read_line(const char *path, char *buf, size_t sz);
long long hf_read_ll(const char *path, long long def);
int       hf_icontains(const char *hay, const char *needle);
void      hf_fmt_kib(unsigned long long kib, char *out, size_t sz);
size_t    hf_utf8_len(const char *s);
int       hf_count_dirs(const char *path);
long long hf_mtime_age_days(const char *path);          /* -1 if missing */

/* ------------------------------------------------------------ os_info --- */
typedef struct {
    char name[64];
    char id[32];
    int  is_helwan;
} hf_distro_t;

void hf_get_distro(hf_distro_t *d);
int  hf_get_host(char *buf, size_t sz);
void hf_get_kernel(char *buf, size_t sz);
void hf_get_uptime(char *buf, size_t sz);
int  hf_get_shell(char *buf, size_t sz);
int  hf_get_desktop(char *buf, size_t sz);
int  hf_get_terminal(char *buf, size_t sz);
void hf_get_init(char *buf, size_t sz);
void hf_get_load(char *buf, size_t sz);
int  hf_get_procs(void);
void hf_get_boot(char *buf, size_t sz);
int  hf_get_display(char *buf, size_t sz);
int  hf_get_net(char *buf, size_t sz);
int  hf_get_locale(char *buf, size_t sz);
int  hf_get_entropy(char *buf, size_t sz);

/* ------------------------------------------------------------ pkg_info --- */
int  hf_get_packages(char *buf, size_t sz);
int  hf_get_last_update(char *buf, size_t sz);

/* ------------------------------------------------------------ cpu_info --- */
typedef struct {
    char   brand[64];
    char   vendor[16];
    char   features[160];
    char   microcode[32];
    char   governor[24];
    char   cache[32];
    int    cores;
    int    threads;
    double max_ghz;
    double temp_c;           /* < 0 when unknown */
} hf_cpu_t;

void hf_get_cpu(hf_cpu_t *c);

/* ------------------------------------------------------------ gpu_info --- */
typedef struct {
    char name[96];
    char driver[24];
    char vram[24];
    char temp[16];
    int  busy;               /* -1 when unknown */
} hf_gpu_t;

int hf_get_gpus(hf_gpu_t *out, int max);

/* ------------------------------------------------------------ mem_info --- */
typedef struct {
    unsigned long long total_kb, used_kb, swap_total_kb, swap_used_kb;
} hf_mem_t;

int hf_get_mem(hf_mem_t *m);

/* ----------------------------------------------------------- disk_info --- */
typedef struct {
    char mount[48];
    char fs[16];
    unsigned long long total, used;     /* bytes */
} hf_disk_t;

int hf_get_disks(hf_disk_t *out, int max, int all);

/* ---------------------------------------------------------- power_info --- */
typedef struct {
    int  present;
    int  capacity;           /* % */
    char status[24];
    int  health;             /* % of design capacity, -1 unknown */
    double power_w;          /* < 0 unknown */
    int  minutes_left;       /* -1 unknown */
    int  cycles;             /* -1 unknown */
    int  limit;              /* charge limit %, -1 unknown */
    int  ac_online;          /* -1 unknown */
} hf_batt_t;

void hf_get_battery(hf_batt_t *b);

/* ------------------------------------------------------------- render --- */
#define HF_MAX_ROWS 80

enum { HF_ROW = 0, HF_SECTION = 1, HF_BLANK = 2 };

typedef struct {
    int  kind;
    char key[20];
    char val[224];
    int  pct;                /* >= 0 draws a usage bar */
} hf_row_t;

typedef struct {
    hf_row_t r[HF_MAX_ROWS];
    int n;
} hf_list_t;

typedef struct {
    int         color;       /* 0 = plain text            */
    int         palette;     /* draw the colour blocks    */
    const char *logo;        /* NULL/"none" = no logo     */
} hf_opts_t;

void hf_add_section(hf_list_t *l, const char *title);
void hf_add(hf_list_t *l, const char *key, int pct, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));
void hf_render(const hf_list_t *l, const hf_opts_t *o);
void hf_render_json(const hf_list_t *l);
const char *hf_pick_logo(const char *requested, const hf_distro_t *d);
int  hf_logo_exists(const char *name);
void hf_list_logos(void);
int  hf_detect_color(void);

#endif
