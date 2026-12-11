#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>
#include "helfetch.h"

static int real_fs(const char *t)
{
    static const char *ok[] = { "ext4", "ext3", "ext2", "btrfs", "xfs", "f2fs", "zfs",
                                "ntfs", "ntfs3", "fuseblk", "vfat", "exfat", "reiserfs", NULL };
    for (int i = 0; ok[i]; i++)
        if (!strcmp(t, ok[i])) return 1;
    return 0;
}

/* Lists real, block-device-backed mounts (de-duplicated by device so btrfs
 * subvolumes are not counted twice).  "/" always comes first. */
int hf_get_disks(hf_disk_t *out, int max, int all)
{
    FILE *f = fopen("/proc/self/mounts", "r");
    if (!f) return 0;

    char devs[16][48];
    int n = 0;
    char line[512];
    while (n < max && n < 16 && fgets(line, sizeof line, f)) {
        char dev[48], mnt[48], fs[16];
        if (sscanf(line, "%47s %47s %15s", dev, mnt, fs) != 3) continue;
        if (strncmp(dev, "/dev/", 5) || !real_fs(fs)) continue;
        if (!all && (!strncmp(mnt, "/boot", 5) || !strncmp(mnt, "/efi", 4))) continue;
        if (!strncmp(dev, "/dev/loop", 9)) continue;

        int dup = 0;
        for (int i = 0; i < n; i++)
            if (!strcmp(devs[i], dev)) { dup = 1; break; }
        if (dup) continue;

        struct statvfs s;
        if (statvfs(mnt, &s) != 0 || s.f_blocks == 0) continue;

        hf_disk_t *d = &out[n];
        snprintf(d->mount, sizeof d->mount, "%s", mnt);
        snprintf(d->fs, sizeof d->fs, "%s", fs);
        d->total = (unsigned long long)s.f_blocks * s.f_frsize;
        d->used  = d->total - (unsigned long long)s.f_bfree * s.f_frsize;
        snprintf(devs[n], sizeof devs[n], "%s", dev);
        n++;
    }
    fclose(f);

    if (n == 0) {                         /* containers, tmpfs roots, ... */
        struct statvfs s;
        if (statvfs("/", &s) == 0 && s.f_blocks) {
            hf_disk_t *d = &out[0];
            snprintf(d->mount, sizeof d->mount, "/");
            snprintf(d->fs, sizeof d->fs, "?");
            d->total = (unsigned long long)s.f_blocks * s.f_frsize;
            d->used  = d->total - (unsigned long long)s.f_bfree * s.f_frsize;
            n = 1;
        }
    }
    return n;
}
