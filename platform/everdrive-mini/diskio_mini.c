/* SPDX-License-Identifier: GPL-3.0-or-later
   FatFs <-> EverDrive GBA Mini SD driver, for slot. advance.
   Driver and policy from Warp Drive (c) 2026 Sergio Ayala.
   UI audio streams through DMA1, which the SD driver also needs, so a clip is
   allowed to finish before the card is touched. Interrupts are then masked:
   the driver was only ever proven on hardware without any running. */
#include "fatfs/ff.h"
#include "fatfs/diskio.h"
#include "cart/cart.h"
#include "mini.h"

#define REG_IME (*(volatile unsigned short *)0x04000208)
static unsigned short io_enter(void)
{
    if (REG_IME) mini_audio_idle();
    unsigned short ime = REG_IME;
    REG_IME = 0;
    return ime;
}
static DRESULT io_leave(unsigned short ime, int failed)
{
    REG_IME = ime;
    return failed ? RES_ERROR : RES_OK;
}
/* Some Analogue Pockets have corrupted data on this cartridge's bus. A single
   sector is nearly always FAT or directory data, so it is read until two reads
   agree; every write is read back. A mismatch becomes an error, never a guess. */
unsigned mini_io_mismatch;
static unsigned char check[512] __attribute__((aligned(4)));
static int batching;
static int careful = 1;
extern FATFS mini_volume;
void mini_careful(int on)
{
    if (on && !careful) mini_volume.winsect = 0xFFFFFFFF;
    careful = on;
}
static int same(const unsigned char *a) { for (int i = 0; i < 512; i++) if (a[i] != check[i]) return 0; return 1; }
static int read_checked(DWORD sector, BYTE *out, UINT count)
{
    if (count != 1 || !careful) return sd_read_safe(sector, out, count);
    for (int t = 0; t < 4; t++) {
        if (sd_read_safe(sector, out, 1) || sd_read_safe(sector, check, 1)) return 1;
        if (same(out)) return 0;
        mini_io_mismatch++;
    }
    return 1;
}
static int write_checked(DWORD sector, const BYTE *in, UINT count)
{
    if (!careful) return 1;
    if (batching) return sd_write(sector, in, count);   /* savesd.c rereads the whole file itself */
    for (int t = 0; t < 4; t++) {
        UINT i = 0;
        if (sd_write(sector, in, count)) return 1;
        for (; i < count; i++) if (sd_read_safe(sector + i, check, 1) || !same(in + i * 512)) break;
        if (i == count) return 0;
        mini_io_mismatch++;
    }
    return 1;
}
DSTATUS disk_initialize(BYTE drive)
{
    if (drive) return STA_NOINIT;
    unsigned short ime = io_enter();
    return io_leave(ime, sd_init()) ? STA_NOINIT : 0;
}
DSTATUS disk_status(BYTE drive) { return drive ? STA_NOINIT : 0; }
DRESULT disk_read(BYTE drive, BYTE *out, DWORD sector, UINT count)
{
    if (drive) return RES_PARERR;
    unsigned short ime = io_enter();
    return io_leave(ime, read_checked(sector, out, count));
}
DRESULT disk_write(BYTE drive, const BYTE *in, DWORD sector, UINT count)
{
    if (drive) return RES_PARERR;
    unsigned short ime = io_enter();
    return io_leave(ime, write_checked(sector, in, count));
}
DRESULT disk_ioctl(BYTE drive, BYTE command, void *buffer)
{
    (void)buffer;
    if (drive || command != CTRL_SYNC) return RES_PARERR;
    unsigned short ime = io_enter();
    return io_leave(ime, sd_stop_safe());
}
int storage_write_batch(int on)
{
    unsigned short ime = io_enter();
    sd_write_batch(on); batching = on;
    return io_leave(ime, on ? 0 : sd_stop_safe()) != RES_OK;
}
