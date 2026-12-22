# Changes to these files

Taken from [Warp Drive](https://github.com/sergiosmartdesign/Warp-Drive) commit
`1a0ce7ab4fd9c52b27d179b0ca93d9458c0c419a`, (c) 2026 Sergio Ayala, GPL-3.0-or-later.
Modified for this port on 2026-12-22:

- `cart/cart_hw.h`: SD time-outs use timers 2+3 (0+1 drive UI audio); a pause around each register access.
- `cart/cart_sd.c`: start-up sends CMD12, then CMD0 with argument 0 twice; up to eight attempts, a time-based power-up wait and a record of the last failure.
- `savesd.c`: folders under `/SLOTADV`, title check for this image, aligned buffer.
- `prefs.h`, `boottime.h`: small stand-ins for Warp Drive's own.
- `fatfs/ffconf.h`: string functions on, UTF-8 names, code page 437.
- `../loader.c` is a reduced rewrite of Warp Drive's loader; its header lists the differences.

FatFs (c) ChaN has its own licence, in `fatfs/LICENSE.txt`.
