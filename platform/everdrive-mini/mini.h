/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SLOT_MINI_H
#define SLOT_MINI_H
#define MINI_PORT_LABEL "Unofficial Mini test 5"
void frontend_main(void);              /* main.c, in the image tail */
void mini_audio_idle(void);            /* wait for the UI clip and release DMA1 */
void mini_text(const char *text, int x, int y, unsigned short ink);   /* boot.c: direct to mode 3 VRAM */
void mini_clear(void);
extern unsigned mini_io_mismatch;
/* loader.c. Both return a message only when the game did not start. */
const char *mini_launch_gba(const char *path);
const char *mini_launch_emulated(const char *emulator, const char *path);
#endif
