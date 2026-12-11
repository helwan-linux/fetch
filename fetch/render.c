#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "helfetch.h"

#define BAR_W 14

/* ------------------------------------------------------------- logos --- */
typedef struct {
    const char *name;
    const char *lines[16];
    int from[3], to[3];                 /* RGB gradient, top -> bottom */
} logo_t;

static const logo_t LOGOS[] = {
    { "helwan", {
        "      ▄▄▄████▄▄▄",
        "   ▄██▀▀▀▀▀▀▀▀▀▀██▄",
        " ▄██▀ ██      ██ ▀██▄",
        "██▀   ██      ██   ▀██",
        "██    ██      ██    ██",
        "██    ██████████    ██",
        "██    ██      ██    ██",
        "██▄   ██      ██   ▄██",
        " ▀██▄ ██      ██ ▄██▀",
        "   ▀██▄▄▄▄▄▄▄▄▄▄██▀",
        "      ▀▀▀████▀▀▀",
        NULL }, { 38, 120, 255 }, { 0, 235, 200 } },

    { "arch", {
        "        /\\",
        "       /  \\",
        "      /    \\",
        "     /      \\",
        "    /   ,,   \\",
        "   /   |  |   \\",
        "  /_-''    ''-_\\",
        NULL }, { 23, 147, 209 }, { 120, 220, 255 } },

    { "tux", {
        "     .--.",
        "    |o_o |",
        "    |:_/ |",
        "   //   \\ \\",
        "  (|     | )",
        " /'\\_   _/`\\",
        " \\___)=(___/",
        NULL }, { 255, 196, 0 }, { 255, 120, 40 } },
};
#define NLOGOS ((int)(sizeof LOGOS / sizeof LOGOS[0]))

int hf_logo_exists(const char *name)
{
    if (!name) return 0;
    if (!strcasecmp(name, "none")) return 1;
    for (int i = 0; i < NLOGOS; i++)
        if (!strcasecmp(name, LOGOS[i].name)) return 1;
    return 0;
}

void hf_list_logos(void)
{
    for (int i = 0; i < NLOGOS; i++) printf("%s\n", LOGOS[i].name);
    printf("none\n");
}

const char *hf_pick_logo(const char *requested, const hf_distro_t *d)
{
    if (requested && *requested) return requested;
    if (d->is_helwan) return "helwan";
    if (!strcmp(d->id, "arch") || !strcmp(d->id, "archlinux")) return "arch";
    return "tux";
}

static const logo_t *find_logo(const char *name)
{
    if (!name) return NULL;
    for (int i = 0; i < NLOGOS; i++)
        if (!strcasecmp(name, LOGOS[i].name)) return &LOGOS[i];
    return NULL;
}

/* ------------------------------------------------------------ colour --- */
static int g_color, g_true, g_256;

int hf_detect_color(void)
{
    const char *t = getenv("TERM");
    if (getenv("NO_COLOR") || !isatty(STDOUT_FILENO)) return 0;
    return !(t && !strcmp(t, "dumb"));
}

static void detect_depth(void)
{
    const char *ct = getenv("COLORTERM"), *t = getenv("TERM");
    g_true = ct && (strstr(ct, "truecolor") || strstr(ct, "24bit"));
    g_256  = g_true || (t && strstr(t, "256color"));
}

static int cube(int v) { return v * 5 / 255; }

/* writes the escape sequence for an RGB foreground colour (best effort) */
static void fg_rgb(char *o, size_t sz, int r, int g, int b)
{
    if (!g_color)      { o[0] = '\0'; return; }
    if (g_true)        snprintf(o, sz, "\033[38;2;%d;%d;%dm", r, g, b);
    else if (g_256)    snprintf(o, sz, "\033[38;5;%dm", 16 + 36 * cube(r) + 6 * cube(g) + cube(b));
    else               snprintf(o, sz, "\033[1;%dm", (b > 150 && g > 150) ? 36 : 34);
}

static const char *RST() { return g_color ? "\033[0m" : ""; }
static const char *DIM() { return g_color ? "\033[2m" : ""; }
static const char *BLD() { return g_color ? "\033[1m" : ""; }

static void lerp_rgb(const logo_t *lg, double t, int *r, int *g, int *b)
{
    *r = (int)(lg->from[0] + (lg->to[0] - lg->from[0]) * t);
    *g = (int)(lg->from[1] + (lg->to[1] - lg->from[1]) * t);
    *b = (int)(lg->from[2] + (lg->to[2] - lg->from[2]) * t);
}

/* ------------------------------------------------------------- build --- */
void hf_add_section(hf_list_t *l, const char *title)
{
    if (l->n + 2 >= HF_MAX_ROWS) return;
    if (l->n > 0) { l->r[l->n].kind = HF_BLANK; l->r[l->n].key[0] = l->r[l->n].val[0] = '\0'; l->r[l->n++].pct = -1; }
    hf_row_t *r = &l->r[l->n++];
    r->kind = HF_SECTION;
    r->pct = -1;
    r->key[0] = '\0';
    snprintf(r->val, sizeof r->val, "%s", title);
}

void hf_add(hf_list_t *l, const char *key, int pct, const char *fmt, ...)
{
    if (l->n >= HF_MAX_ROWS) return;
    hf_row_t *r = &l->r[l->n++];
    r->kind = HF_ROW;
    r->pct = pct > 100 ? 100 : pct;
    snprintf(r->key, sizeof r->key, "%s", key);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(r->val, sizeof r->val, fmt, ap);
    va_end(ap);
}

/* ------------------------------------------------------------ layout --- */
static int term_cols(void)
{
    struct winsize ws;
    if (isatty(STDOUT_FILENO) && ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return ws.ws_col;
    return 0;                                   /* piped: never truncate */
}

static void truncate_utf8(char *s, size_t max_cols)
{
    if (hf_utf8_len(s) <= max_cols) return;
    size_t cols = 0, i = 0;
    while (s[i]) {
        if (((unsigned char)s[i] & 0xC0) != 0x80) {
            if (cols == max_cols - 1) break;
            cols++;
        }
        i++;
    }
    strcpy(s + i, "…");
}

static void draw_bar(int pct)
{
    int filled = (pct * BAR_W + 50) / 100;
    int r, g, b;
    if (pct < 60)      { r = 80;  g = 220; b = 120; }
    else if (pct < 85) { r = 255; g = 200; b = 60;  }
    else               { r = 255; g = 85;  b = 85;  }
    char c[40];
    fg_rgb(c, sizeof c, r, g, b);
    if (g_color) {
        printf(" %s", c);
        for (int i = 0; i < filled; i++) printf("█");
        printf("%s", DIM());
        for (int i = filled; i < BAR_W; i++) printf("░");
        printf("%s %3d%%", RST(), pct);
    } else {
        printf(" [");
        for (int i = 0; i < BAR_W; i++) putchar(i < filled ? '#' : '-');
        printf("] %3d%%", pct);
    }
}

void hf_render(const hf_list_t *l, const hf_opts_t *o)
{
    g_color = o->color;
    detect_depth();

    const logo_t *lg = find_logo(o->logo);
    int cols = term_cols();

    int nlogo = 0, lw = 0;
    if (lg) {
        for (; lg->lines[nlogo]; nlogo++) {
            int w = (int)hf_utf8_len(lg->lines[nlogo]);
            if (w > lw) lw = w;
        }
        lw += 3;
        if (cols && cols < lw + 44) { lg = NULL; nlogo = 0; lw = 0; }   /* too narrow */
    }
    const logo_t *theme = lg ? lg : &LOGOS[0];

    int kw = 10;
    for (int i = 0; i < l->n; i++)
        if (l->r[i].kind == HF_ROW && (int)strlen(l->r[i].key) + 2 > kw) kw = (int)strlen(l->r[i].key) + 2;

    char key_c[40], sec_c[40], tmp[40];
    int r, g, b;
    lerp_rgb(theme, 0.85, &r, &g, &b);
    fg_rgb(key_c, sizeof key_c, r, g, b);
    fg_rgb(sec_c, sizeof sec_c, 255, 196, 0);        /* gold, like the original yellow */

    int total = l->n;
    int palette_rows = o->palette && g_color ? 3 : 0;
    int lines = (total + palette_rows > nlogo) ? total + palette_rows : nlogo;
    int logo_off = (lines - nlogo) > 0 && total > nlogo ? (lines - nlogo) / 2 : 0;   /* centre the logo */

    puts("");
    for (int i = 0; i < lines; i++) {
        /* ---- left column: logo ---- */
        int li = i - logo_off;
        if (lg && li >= 0 && li < nlogo) {
            double t = nlogo > 1 ? (double)li / (nlogo - 1) : 0;
            lerp_rgb(lg, t, &r, &g, &b);
            fg_rgb(tmp, sizeof tmp, r, g, b);
            int w = (int)hf_utf8_len(lg->lines[li]);
            printf("  %s%s%s%s%*s", tmp, BLD(), lg->lines[li], RST(), lw - w, "");
        } else if (lg) {
            printf("%*s", lw + 2, "");
        } else {
            printf("  ");
        }

        /* ---- right column: info ---- */
        if (i < total) {
            const hf_row_t *row = &l->r[i];
            char val[224];
            snprintf(val, sizeof val, "%s", row->val);
            int room = cols ? cols - (lg ? lw + 2 : 2) - kw - 1 - (row->pct >= 0 ? BAR_W + 7 : 0) : 0;
            if (row->kind == HF_SECTION) {
                int n = (int)hf_utf8_len(val);
                printf("%s%s── %s %s", DIM(), sec_c, val, DIM());
                for (int k = 0; k < 40 - n - 4 && (!cols || k < room); k++) printf("─");
                printf("%s", RST());
            } else if (row->kind == HF_ROW) {
                if (cols && room > 8) truncate_utf8(val, (size_t)room);
                printf("%s%s%-*s%s%s", key_c, BLD(), kw, row->key, RST(), val);
                if (row->pct >= 0) draw_bar(row->pct);
            }
        } else if (i >= total + 1 && i < total + 3 && palette_rows) {
            for (int c = 0; c < 8; c++) printf("\033[%dm   ", (i == total + 1 ? 40 : 100) + c);
            printf("\033[0m");
        }
        putchar('\n');
    }
    puts("");
}

/* -------------------------------------------------------------- json --- */
static void json_str(const char *s)
{
    putchar('"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { putchar('\\'); putchar(c); }
        else if (c < 0x20)         printf("\\u%04x", c);
        else                       putchar(c);
    }
    putchar('"');
}

static void json_key(const char *k)
{
    char s[40];
    size_t j = 0;
    for (size_t i = 0; k[i] && j < sizeof s - 1; i++) {
        unsigned char c = (unsigned char)k[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) s[j++] = c;
        else if (c >= 'A' && c <= 'Z') s[j++] = c + 32;
        else if (j && s[j - 1] != '_') s[j++] = '_';
    }
    while (j && s[j - 1] == '_') j--;
    s[j] = '\0';
    json_str(s);
}

void hf_render_json(const hf_list_t *l)
{
    int first = 1;
    puts("{");
    for (int i = 0; i < l->n; i++) {
        const hf_row_t *r = &l->r[i];
        if (r->kind != HF_ROW) continue;
        printf("%s  ", first ? "" : ",\n");
        first = 0;
        json_key(r->key);
        printf(": ");
        json_str(r->val);
        if (r->pct >= 0) {
            printf(",\n  ");
            char k[40];
            snprintf(k, sizeof k, "%s percent", r->key);
            json_key(k);
            printf(": %d", r->pct);
        }
    }
    puts("\n}");
}
