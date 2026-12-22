/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SLOT_MINI_H
#define SLOT_MINI_H
#define MINI_PORT_LABEL "Unofficial Mini test 6"
void frontend_main(void);              /* main.c, in the image tail */
void mini_audio_idle(void);            /* wait for the UI clip and release DMA1 */
void mini_text(const char *text, int x, int y, unsigned short ink);   /* boot.c: direct to mode 3 VRAM */
void mini_clear(void);
extern unsigned mini_io_mismatch;
/* Checked card access, on by default. Turned off only while browsing, when a
   bad read can do no more than spoil a picture. Writes are refused then, and
   turning it back on drops the cached sector, so nothing read unchecked can
   ever be modified and written back. */
void mini_careful(int on);
/* loader.c. Both return a message only when the game did not start. */
const char *mini_launch_gba(const char *path);
const char *mini_launch_emulated(const char *emulator, const char *path);
#endif
