# helfetch 2.0

Fast system information for Helwan Linux — C + x86_64 NASM assembly, no runtime dependencies besides glibc.

```
helfetch            # default view
helfetch --full     # + CPU flags, cache, governor, microcode, load, network ...
helfetch --json     # machine-readable
helfetch --logo arch | tux | helwan | none
helfetch --bench    # collection time in ms and TSC cycles
```

Highlights: truecolor gradient logo (auto-falls back to 256/16 colors), usage bars with
green/yellow/red thresholds, real GPU model names from `pci.ids` (install `hwdata`),
battery time-left/health/charge-limit, multi-disk (btrfs-safe), auto-hides the logo on narrow
terminals, honours `NO_COLOR`, safe to pipe. IP address is shown only with `--full`.

Build: `cd fetch && make && ./helfetch`  (needs `gcc`, `nasm`, `make`).
Install: `sudo make install` (or `makepkg -si` with the PKGBUILD).
