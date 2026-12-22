/* SPDX-License-Identifier: GPL-3.0-or-later
   Test build only: when the card stays silent, try CMD0+CMD8 through several
   kinds of bus access and print one result per line. Nothing is written to
   the SD card. Command sequence as in Krikzz's MIT gba-ed-pub sample. */
#include "mini.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
#define R(n) (*(volatile u16 *)(0x09FC0000u + (n) * 2))
#define WAITCNT (*(volatile u16 *)0x04000204)
u16 diag_entry[12], diag_wait;
void diag_snapshot(void)                 /* before this program writes any register */
{
    diag_wait = WAITCNT;
    for (int i = 0; i < 12; i++) diag_entry[i] = i == 9 ? 0 : R(i);
}
enum { CPU, FAST, DMA, TWICE, SLOW };
static int how;
static u16 cfgv;
__attribute__((section(".iwram"), long_call, noinline, target("arm"))) static void put_fast(volatile u16 *a, u32 v) { *a = v; }
static void nap(int n) { while (n--) __asm__ volatile ("nop"); }
static void put(int r, u32 v)
{
    static volatile u16 one;
    volatile u16 *a = &R(r);
    if (how == FAST) put_fast(a, v);
    else if (how == DMA) {
        volatile u32 *d = (volatile u32 *)0x040000D4;
        one = v; d[0] = (u32)&one; d[1] = (u32)a; d[2] = 0x80000001;
        while (d[2] & 0x80000000) { }
    } else *a = v;
    if (how == TWICE && (r == 0 || r == 10 || r == 0x5A)) *a = v;
    if (how == SLOW) nap(300);
}
static void idle(void) { for (int n = 0; n < 20000 && (R(1) & 1); n++) { } if (how == SLOW) nap(300); }
static void mode(int m) { put(10, m); }
static u8 rep[6], loop;
static int cmd(int speed, u32 index, u32 arg)
{
    u8 f[7] = { 0xFF, 0x40 | index, arg >> 24, arg >> 16, arg >> 8, arg, 0 };
    u32 c = 0;
    for (int i = 1; i < 6; i++) { u32 b = f[i]; for (int k = 0; k < 8; k++, b <<= 1) { u32 t = ((b >> 7) ^ (c >> 6)) & 1; c = (c << 1) & 127; if (t) c ^= 9; } }
    f[6] = c << 1 | 1;
    mode(6 | speed);
    for (int i = 0; i < 7; i++) { put(8, f[i]); idle(); if (i == 1) loop = R(10); }
    (void)R(8); idle(); mode(speed);
    for (int n = 0; R(10) & 0xC0; n++) { if (n == 1500) return 0; (void)R(8); idle(); }
    mode(6 | speed);
    for (int i = 0; i < 5; i++) { rep[i] = R(8); idle(); }
    rep[5] = R(10);
    return 1;
}
static void clocks80(int speed) { mode(6 | speed); for (int i = 0; i < 40; i++) { put(9, 0xFFFF); idle(); } }
static char *hx(char *o, u32 v, int n) { while (n--) *o++ = "0123456789ABCDEF"[(v >> (n * 4)) & 15]; return o; }
static char *st(char *o, const char *s) { while (*s) *o++ = *s++; return o; }
static const struct { u8 how, init, speed, pre; u16 wait; } V[12] = {
    { CPU,   7, 0, 0, 0 }, { FAST,  7, 0, 0, 0 }, { DMA, 7, 0, 0, 0 }, { TWICE, 7, 0, 0, 0 },
    { SLOW,  7, 0, 0, 0 }, { CPU,   0, 0, 0, 0 }, { DMA, 0, 0, 0, 0 }, { CPU,   7, 0, 1, 0 },
    { CPU,   7, 1, 0, 0 }, { CPU,   7, 0, 1, 0x4317 }, { CPU, 3, 0, 1, 0x000F }, { SLOW, 0, 1, 1, 0 } };
void diag_run(void)
{
    char t[32], *o;
    volatile u16 *mem = (volatile u16 *)0x08300000;
    mini_clear();
    o = hx(st(t, "Mini test 6   wait "), diag_wait, 4); *o = 0; mini_text(t, 4, 2, 0x7FFF);
    for (int row = 0; row < 2; row++) {
        o = t;
        for (int i = 0; i < 6; i++) { o = hx(o, diag_entry[row * 6 + i], 4); if (i < 5) *o++ = ' '; }
        *o = 0; mini_text(t, 4, 13 + row * 9, 0x5294);
    }
    u32 m[4];
    how = CPU; put(0x5A, 0xA5); put(0, 7); mem[0] = 0x1111; m[0] = mem[0];
    put(0, 3); mem[0] = 0x2222; m[1] = mem[0];
    put(0, 7); mem[0] = 0x3333; m[2] = mem[0];
    how = DMA; put(0, 3); mem[0] = 0x4444; m[3] = mem[0]; put(0, 7);
    o = st(t, "mem "); for (int i = 0; i < 4; i++) { o = hx(o, m[i], 4); *o++ = ' '; } *o = 0; mini_text(t, 4, 32, 0x5294);
    for (int i = 0; i < 12; i++) {
        how = V[i].how; WAITCNT = V[i].wait;
        if (V[i].init) { cfgv = V[i].init; put(0x5A, 0xA5); put(0, cfgv); }
        int s = V[i].speed;
        put(10, s);
        for (int k = 0; k < 6; k++) rep[k] = 0;
        clocks80(s);
        if (V[i].pre) { cmd(s, 12, 0); clocks80(s); cmd(s, 0, 0); clocks80(s); cmd(s, 0, 0); } else cmd(s, 0, 0x1AA);
        clocks80(s);
        int ok = cmd(s, 8, 0x1AA);
        o = t; *o++ = 'A' + i; *o++ = ' '; o = hx(o, loop, 2); *o++ = ' ';
        for (int k = 0; k < 6; k++) o = hx(o, rep[k], 2);
        o = st(o, ok && rep[3] == 1 && rep[4] == 0xAA ? " YES" : ok ? " odd" : " no"); *o = 0;
        WAITCNT = 0;
        mini_text(t, 4, 43 + i * 9, ok ? 0x03E0 : 0x5294);
    }
    how = CPU; put(0x5A, 0xA5); put(0, 7);
    mini_text("Please photograph this", 4, 152, 0x7FFF);
    for (;;) { }
}
