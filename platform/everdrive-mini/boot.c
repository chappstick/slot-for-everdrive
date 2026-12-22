/* SPDX-License-Identifier: GPL-3.0-or-later
   First stage: mount the card, complete the image, store the last save, then
   enter the shelf. The two-step load follows Warp Drive (c) 2026 Sergio Ayala.
   Nothing here may use code or data placed after __tail_lma until complete()
   has succeeded. */
#include <stdint.h>
#include "fatfs/ff.h"
#include "cart/cart.h"
#include "mini.h"
#include "slot_unscii.h"

extern const unsigned char __tail_lma[];
#define IMAGE ((const volatile uint32_t *)0x080000F0)
#define SCREEN ((volatile unsigned short *)0x06000000)
#define SELF "/GBASYS/GBAOS.gba"
FATFS mini_volume;

void mini_clear(void)
{
    volatile unsigned *v = (volatile unsigned *)SCREEN;
    for (int i = 0; i < 240 * 160 / 2; i++) v[i] = 0;
}
void mini_text(const char *text, int x, int y, unsigned short ink)
{
    for (; *text && x + 8 <= 240; text++, x += 8) {
        unsigned c = (unsigned char)*text;
        if (c < 32 || c > 126) c = '?';
        for (int r = 0; r < 8; r++)
            for (int b = 0; b < 8; b++)
                SCREEN[(y + r) * 240 + x + b] = (slot_unscii[c - 32][r] & (128 >> b)) ? ink : 0;
    }
}
extern unsigned char sd_fail_step, sd_fail_result, sd_fail_resp[5];
static char *hex(char *o, unsigned v) { *o++ = "0123456789ABCDEF"[(v >> 4) & 15]; *o++ = "0123456789ABCDEF"[v & 15]; return o; }
static void stop(const char *what, const char *hint, unsigned code)
{
    char n[] = "code 00";
    n[5] = "0123456789ABCDEF"[(code >> 4) & 15];
    n[6] = "0123456789ABCDEF"[code & 15];
    mini_clear();
    *(volatile unsigned short *)0x04000050 = 0;
    *(volatile unsigned short *)0x04000000 = 0x0403;
    mini_text("slot. advance", 12, 24, 0x7FFF);
    mini_text(what, 12, 56, 0x7FFF);
    mini_text(hint, 12, 72, 0x5294);
    mini_text(n, 12, 96, 0x5294);
    if (code >= 0x10 && code < 0x30) {
        char t[32], *o = t;
        const char *l = "step ";
        while (*l) *o++ = *l++;
        o = hex(o, sd_fail_step); *o++ = '-'; o = hex(o, sd_fail_result); *o++ = ' ';
        for (int i = 0; i < 5; i++) { *o++ = ' '; o = hex(o, sd_fail_resp[i]); }
        *o = 0;
        mini_text(t, 12, 110, 0x5294);
        o = t; l = "regs ";
        while (*l) *o++ = *l++;
        for (int i = 0; i < 4; i++) {
            static const unsigned char r[] = { 1, 5, 8, 10 };      /* status, FPGA version, CMD in, CMD peek */
            unsigned v = *(volatile unsigned short *)(0x09FC0000u + r[i] * 2);
            o = hex(o, v >> 8); o = hex(o, v); *o++ = ' ';
        }
        *o = 0;
        mini_text(t, 12, 122, 0x5294);
        mini_text("Mini test 6", 12, 140, 0x294A);
    }
    for (;;) { }
}
static uint32_t crc32_rom(uint32_t from, uint32_t to)
{
    static uint32_t table[256];
    const volatile uint32_t *w = (const volatile uint32_t *)(0x08000000u + from);
    uint32_t c = ~0u;
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int k = 0; k < 8; k++) v = (v >> 1) ^ (0xEDB88320u & (0u - (v & 1)));
            table[i] = v;
        }
    for (; from < to; from += 4) {      /* build.py pads the image to a word */
        c ^= *w++;
        for (int k = 0; k < 4; k++) c = table[c & 255] ^ (c >> 8);
    }
    return ~c;
}
/* 0 = done. Copies only from the tail on, never over running code, and only
   from a file carrying the same size and CRC as the image already running. */
static unsigned complete(void)
{
    static unsigned char b[4096] __attribute__((aligned(4)));
    const uint32_t size = IMAGE[1], crc = IMAGE[2];
    FIL f;
    UINT got;
    if (IMAGE[0] != 0x4D494C53u || size > 0x400000u) return 1;
    if (f_open(&f, SELF, FA_READ) != FR_OK) return 2;
    if (f_size(&f) != size || f_lseek(&f, 0xF0) != FR_OK ||
        f_read(&f, b, 16, &got) != FR_OK || got != 16) return 3;
    for (int i = 0; i < 4; i++) if (((uint32_t *)b)[i] != IMAGE[i]) return 4;
    uint32_t at = ((uint32_t)__tail_lma - 0x08000000u) & ~511u;
    /* The first partial sector holds .data's initialiser and is identical. */
    if (f_lseek(&f, at) != FR_OK) return 5;
    while (at < size) {
        UINT want = size - at < sizeof b ? size - at : sizeof b;
        if (f_read(&f, b, want, &got) != FR_OK || got != want) return 6;
        cart_copy_to_rom(b, (void *)(0x08000000u + at), (want + 1) & ~1u);
        at += want;
    }
    f_close(&f);
    return crc32_rom(0x100, size) == crc ? 0 : 7;
}
void diag_snapshot(void);
void diag_run(void) __attribute__((noreturn));
void boot_main(void)
{
    diag_snapshot();
    volatile unsigned short *tm = (volatile unsigned short *)0x04000108;
    *(volatile unsigned short *)0x04000204 = 0;   /* tested WAITCNT; faster ones hung Warp Drive */
    tm[1] = 0; tm[3] = 0; tm[0] = 0; tm[2] = 0;   /* TM2+TM3: 16384 Hz SD time-out clock */
    tm[3] = 0x0084; tm[1] = 0x0083;
    cart_begin();
    FRESULT r = f_mount(&mini_volume, "", 1);
    if (r == FR_NOT_READY) {
        *(volatile unsigned short *)0x04000050 = 0;
        *(volatile unsigned short *)0x04000000 = 0x0403;
        diag_run();
    }
    if (r != FR_OK) stop("Cannot read the SD card", r == FR_NO_FILESYSTEM ? "Format it as FAT32." : "Send a photo of this.", 0x10 + r);
    unsigned e = complete();
    if (e) stop("Menu file is incomplete", "Copy GBASYS/GBAOS.gba again", 0x30 + e);
    frontend_main();
    for (;;) { }
}
/* There is no heap. libc is linked for snprintf/qsort only. */
void *_sbrk(int increment) { (void)increment; return (void *)-1; }
