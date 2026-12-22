/* SPDX-FileCopyrightText: 2026 Sergio Ayala (Warp Drive loader.c)
 * SPDX-License-Identifier: GPL-3.0-or-later */
/* Game loader for the EverDrive GBA Mini, reduced from Warp Drive's loader.c
   (hardware sequence, 4-sector reads, 16 MiB banking, launch) and adapted to
   slot. advance's mode 3 screen. Cheats and themed progress art are removed.

   Phase 1 runs from PSRAM with FatFs and turns the files into sector runs.
   Phase 2 runs from IWRAM with data in EWRAM while the game overwrites PSRAM;
   it must not call or read anything at 0x08xxxxxx (build.py checks).

   Differences from Warp Drive that matter for saves:
   - the new save is put in the cartridge BEFORE the records name the game, so
     losing power during the copy cannot attach the previous game's save to it;
     launch() repeats the write in the original, hardware-tested position;
   - phase 2 retries a failed read, then stops with a message instead of
     returning into menu code that no longer exists. */
#include "fatfs/ff.h"
#include "cart/cart.h"
#include "savetype.h"
#include "savesd.h"
#include "savexfer.h"
#include "mini.h"

#define PHASE2 __attribute__((section(".iwram"), long_call, noinline))
#define SECTOR 512u
#define MAX_RUNS 512
#define MAX_ROM (32u * 1024 * 1024)
#define ROM_HALF 0x01000000u
#define SCREEN ((volatile u16 *)0x06000000)
#define BAR_X 40
#define BAR_Y 92
#define BAR_W 160

typedef struct { u32 sector, count; } run_t;
static run_t runs[MAX_RUNS];
static DWORD clmt[MAX_RUNS * 2 + 2];
static int run_count, seg_split = -1;
static u32 rom_bytes, seg0_len, fill_q, save_restore_len;
static u8 save_type, game_rtc;

/* ---------------- phase 2: IWRAM only ---------------- */
PHASE2 static void bar(u32 done)
{
    u32 fill = ((done >> 10) * fill_q) >> 16;    /* reciprocal: no libgcc division here */
    if (fill > BAR_W) fill = BAR_W;
    for (u32 y = BAR_Y; y < BAR_Y + 4; y++)
        for (u32 x = 0; x < fill; x++) SCREEN[y * 240 + BAR_X + x] = 0x7FFF;
}
PHASE2 static void halted(void)
{
    for (u32 y = BAR_Y; y < BAR_Y + 4; y++)      /* red bar: the text above says what to do */
        for (u32 x = 0; x < BAR_W; x++) SCREEN[y * 240 + BAR_X + x] = 0x001F;
    for (;;) { }
}
PHASE2 static volatile u16 *rom_at(u32 off)
{
    cart_set_rom_bank(off >= ROM_HALF);
    return (volatile u16 *)(0x08000000u + (off & (ROM_HALF - 1)));
}
PHASE2 static void rom_put(const u8 *src, u32 off, u32 bytes)
{
    u32 lo = (off < ROM_HALF && off + bytes > ROM_HALF) ? ROM_HALF - off : bytes;
    cart_copy_to_rom(src, (void *)rom_at(off), lo);
    if (lo < bytes) cart_copy_to_rom(src + lo, (void *)rom_at(off + lo), bytes - lo);
    cart_set_rom_bank(0);
}
PHASE2 static void launch(void)
{
    *(volatile u16 *)0x04000208 = 0;
    *(volatile u16 *)0x04000200 = 0;
    *(volatile u16 *)0x04000202 = 0xFFFF;
    *(volatile u16 *)0x04000084 = 0;
    for (int i = 0; i < 4; i++) *(volatile u16 *)(0x040000BA + i * 12) = 0;
    for (int i = 0; i < 4; i++) *(volatile u16 *)(0x04000102 + i * 4) = 0;
    savexfer_to_cart(save_type, savesd_buf, save_restore_len);
    cart_set_save(save_type);
    cart_set_rtc(game_rtc);
    cart_seal();                                 /* PSRAM stays mapped */
    *(volatile u8 *)0x03007FFA = 0;
    __asm__ volatile ("swi 0x26" ::: "memory");  /* BIOS HardReset */
    for (;;) { }
}
PHASE2 static void blast(void)
{
    static u8 buf[SECTOR * 4] __attribute__((aligned(4)));
    u32 dst = 0, tick = 0, seg_end = seg_split < 0 ? rom_bytes : seg0_len;
    for (int r = 0; r < run_count; r++) {
        if (r == seg_split) { dst = seg0_len; seg_end = rom_bytes; }
        u32 sector = runs[r].sector, left = runs[r].count;
        while (left && dst < seg_end) {
            u32 n = left > 4 ? 4 : left;         /* longer bursts hung on hardware */
            int bad = 1;
            for (int t = 0; bad && t < 4; t++) { bad = sd_read(sector, buf, n); if (bad) sd_stop(); }
            if (bad) halted();
            u32 bytes = n * SECTOR;
            if (dst + bytes > seg_end) bytes = (seg_end - dst + 1) & ~1u;
            rom_put(buf, dst, bytes);
            dst += bytes; sector += n; left -= n;
            if ((++tick & 31) == 0) bar(dst);
        }
    }
    sd_stop();                                   /* leave the card idle for the game */
    cart_set_big_rom(rom_bytes > ROM_HALF);
    launch();
}

/* ---------------- phase 1 ---------------- */
void loader_mark(const char *what)
{
    int n = 0;
    while (what[n]) n++;
    for (int y = 104; y < 114; y++) for (int x = 0; x < 240; x++) SCREEN[y * 240 + x] = 0;
    if (n < 30) mini_text(what, (240 - n * 8) / 2, 105, 0x4210);
}
static const char *base_name(const char *path)
{
    const char *b = path;
    for (; *path; path++) if (*path == '/') b = path + 1;
    return b;
}
static void screen(const char *path)
{
    char title[29];
    const char *b = base_name(path), *dot = 0;
    int n = 0;
    for (const char *s = b; *s; s++) if (*s == '.') dot = s;
    while (b[n] && b + n != dot && n < 28) { title[n] = b[n]; n++; }
    title[n] = 0;
    *(volatile u16 *)0x04000050 = 0;             /* undo any fade; the page is redrawn */
    mini_clear();
    mini_text(title, (240 - n * 8) / 2, 68, 0x7FFF);
    for (int y = BAR_Y; y < BAR_Y + 4; y++)
        for (int x = 0; x < BAR_W; x++) SCREEN[y * 240 + BAR_X + x] = 0x1CE7;
    mini_text("Red bar: SD error. Restart.", 12, 146, 0x2108);
    u32 k = rom_bytes >> 10;
    fill_q = ((u32)BAR_W << 16) / (k ? k : 1);
}
/* The whole ROM is read once per game to find how it saves. */
static int scan_save_type(FIL *f, u8 *db, u8 *rtc)
{
    u32 keep = 0, done = 0;
    save_rank = RANK_NONE; save_rtc_sig = 0;
    if (f_lseek(f, 0) != FR_OK) return 0;
    while (done < rom_bytes) {
        UINT got = 0, want = rom_bytes - done < 0x10000u ? rom_bytes - done : 0x10000u;
        if (f_read(f, savesd_buf + SIG_KEEP, want, &got) != FR_OK || got != want) return 0;
        scan_save_chunk(savesd_buf, got, &keep);
        done += got;
        bar(done);
    }
    *db = savesd_rank_to_db(save_rank);
    *rtc = save_rtc_sig;
    return 1;
}
static const char *map_append(FIL *f)
{
    f->cltbl = clmt;
    clmt[0] = sizeof clmt / sizeof *clmt;
    FRESULT r = f_lseek(f, CREATE_LINKMAP);
    if (r == FR_NOT_ENOUGH_CORE) return "File is too fragmented";
    if (r != FR_OK) return "Cannot map the game file";
    FATFS *fs = f->obj.fs;
    for (u32 k = 1; clmt[k]; k += 2) {
        if (run_count >= MAX_RUNS) return "File is too fragmented";
        runs[run_count].sector = (u32)fs->database + ((u32)clmt[k + 1] - 2) * fs->csize;
        runs[run_count++].count = (u32)clmt[k] * fs->csize;
    }
    return 0;
}
static const char *start(const char *path, const u8 *header, u8 db, u8 rtc, int emulated)
{
    loader_mark("Loading your save");
    int keep = savesd_before_launch(path);
    if (keep < 0) return "Last save is not stored yet";
    save_type = savesd_bi_type(db);
    game_rtc = rtc;
    save_restore_len = keep ? 0 : savesd_prepare_ex(path, db, emulated);

    unsigned short ime = *(volatile u16 *)0x04000208;
    *(volatile u16 *)0x04000208 = 0;
    if (save_restore_len) savexfer_to_cart(save_type, savesd_buf, save_restore_len);
    cart_set_save(CART_SAVE_NONE);
    *(volatile u16 *)0x04000208 = ime;

    if (!savesd_register_ex(path, header, rom_bytes, db, rtc, emulated)) {
        savesd_launch_failed(path);
        return "Cannot write to the SD card";
    }
    loader_mark(savesd_kreg_warn ? "Do not switch menus now" : "Loading");
    cart_set_big_rom(0);
    /* No interrupt handler, sound or DMA may survive into phase 2. */
    *(volatile u16 *)0x04000208 = 0;
    *(volatile u16 *)0x04000200 = 0;
    for (int i = 0; i < 4; i++) *(volatile u16 *)(0x040000BA + i * 12) = 0;
    bar(0);
    for (int y = BAR_Y; y < BAR_Y + 4; y++)
        for (int x = 0; x < BAR_W; x++) SCREEN[y * 240 + BAR_X + x] = 0x1CE7;
    blast();
    return "Launch failed";
}
const char *mini_launch_gba(const char *path)
{
    static u8 header[0xC0];
    FIL f;
    UINT got = 0;
    if (f_open(&f, path, FA_READ) != FR_OK) return "Cannot open the game";
    rom_bytes = (u32)f_size(&f);
    if (rom_bytes < sizeof header || rom_bytes > MAX_ROM) { f_close(&f); return "Game size is not supported"; }
    if (f_read(&f, header, sizeof header, &got) != FR_OK || got != sizeof header) { f_close(&f); return "Cannot read the game"; }
    screen(path);
    u8 db = DB_SRM, rtc = 0;
    if (!savesd_type_cached(header, rom_bytes, &db, &rtc)) {
        loader_mark("First launch: checking");
        if (!scan_save_type(&f, &db, &rtc)) { f_close(&f); return "Cannot read the game"; }
        savesd_type_store(header, rom_bytes, db, rtc);
        screen(path);
    }
    savesd_romcfg(path, &db, &rtc);
    run_count = 0; seg_split = -1;
    const char *e = map_append(&f);
    f_close(&f);
    return e ? e : start(path, header, db, rtc, 0);
}
/* Goomba-family emulators find a GB/GBC ROM appended straight after them. */
const char *mini_launch_emulated(const char *emulator, const char *path)
{
    static u8 header[0xC0];
    FIL f;
    UINT got = 0;
    if (f_open(&f, emulator, FA_READ) != FR_OK) return "Emulator is missing";
    seg0_len = (u32)f_size(&f);
    if (f_read(&f, header, sizeof header, &got) != FR_OK || got != sizeof header || header[0xB2] != 0x96) {
        f_close(&f); return "Emulator file is not valid";
    }
    run_count = 0;
    const char *e = map_append(&f);
    f_close(&f);
    if (e) return e;
    seg_split = run_count;
    if (f_open(&f, path, FA_READ) != FR_OK) return "Cannot open the game";
    rom_bytes = seg0_len + (u32)f_size(&f);
    e = rom_bytes > ROM_HALF ? "Game size is not supported" : map_append(&f);
    f_close(&f);
    if (e) return e;
    screen(path);
    return start(path, header, DB_SRM, 0, 1);
}
