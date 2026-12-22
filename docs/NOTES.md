# Port notes

## Structure

- The cartridge's bootloader copies only the first 128 KiB of `GBAOS.gba` (found by Warp Drive). `boot.c` and
  everything it needs sit below that line. It mounts the card, reads the rest of the image and checks its CRC.
- `main.c` stores the last game's save before doing anything else, then runs slot. advance's shelf.
- `loader.c` maps the game into sector runs, then copies it from IWRAM while it overwrites the menu. `build.py`
  fails if that code refers back to PSRAM.
- One 128 KiB buffer serves both as the frame buffer and as the save buffer. They are never needed together.
- UI sound uses timers 0/1 and DMA1. SD reads need DMA1, so a sound finishes before the card is touched.
- A game's save goes into the cartridge before the records name that game, so losing power mid-load cannot
  attach one game's save to another.

- Shelf switching (test 6): each shelf's artwork folder is read once to record where every picture starts. Before, each
  picture was opened by path, which searched the folder again. The visible carts load first and the rest stream in the
  background, and the last shelf is saved after a pause. In the emulator model, opening a 126-game shelf went from
  about 1,300 SD read commands to about 115.

## Hardware findings

Tested on an X5 Mini (FPGA version register `0x0103`) in an Analogue Pocket with firmware 3.0.

- **SD start-up.** With one card, `CMD0` with argument `0x1AA` never brought a reply to `CMD8`. After `CMD12` and
  `CMD0` with argument 0, it answered at once, whatever bus speed or access method was used. It is not known which
  of the two changes was needed, so both are kept.
- **Bus pauses.** Pauses were added around register accesses while looking for that fault. The diagnostic showed
  they were not the cause. They remain as a precaution.
- **Checked I/O.** Because of the reports of corrupted files on some Pockets, single-sector reads are done twice and
  compared, and writes are read back. Since test 6 this is off while only browsing, when a bad read can do no more
  than spoil a picture. Writes are refused in that state, and the cached sector is dropped before it is turned back on. Save files are reread in full before they replace the old one.

If the card does not answer, the menu runs `diag.c`, which tries twelve methods and prints the results.

## Test builds

| | |
|---|---|
| 1 | First build. On hardware: "Cannot read the SD card", code 13 |
| 2 | Retries and failure details. Same failure |
| 3 | Bus pauses and a slower fallback. Same failure |
| 4 | Diagnostic screen. Showed which reset works |
| 5 | Corrected reset, checked I/O. Boots, launches a game and keeps its save |
| 6 | Faster shelf switching. Running on the same hardware, no problems reported so far |

## Emulator model

`test/edm.inc` models the registers, SD card (at command and data-line level), PSRAM and save chips inside mGBA.
From the repository root: clone mGBA at the commit in `test/mgba-commit.txt`, apply `test/mgba.patch`, copy `edm.inc`
to `src/gba/`, build a static `libmgba.a` in `mgba/b`, then in `test/` run `cc.sh`, `mk.sh`, `mk2.sh` and `all.sh`.
It needs mtools, dosfstools and Pillow. `EDM_STRICT=1` reproduces the SD start-up fault above.
