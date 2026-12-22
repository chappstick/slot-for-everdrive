# slot for EverDrive

An **unofficial** port of [slot. advance](https://github.com/FrankieT19/slot-advance) to the
**EverDrive GBA Mini / X5 Mini**, which slot. advance itself does not support. It replaces the
stock menu with a shelf of cartridges with label art, favourites and themes.

slot. is by Brandon Kowalski and contributors, with art by Markus. slot. advance is by FrankieT19.
The EverDrive Mini hardware code comes from Warp Drive by Sergio Ayala. See [CREDITS.md](CREDITS.md).

**Made with the help of [Claude Code](https://claude.com/claude-code).**

> [!WARNING]
> **Make a backup before you try this.** This is experimental and could damage or lose your saves.
>
> 1. Turn the console on once with your current menu, so it stores your last save. Turn it off.
> 2. Copy your **whole SD card** to a computer, including the `GBASYS` folder. Your saves are in
>    `GBASYS/save`, and your original menu is `GBASYS/GBAOS.gba`.
> 3. Open the copy and check that the files are there.
>
> Better still, try it on a **spare SD card** and keep your original card as it is. Do not put the original
> card back in the cartridge until it is backed up: the stock menu may write the cartridge's current save to it.

Please do not send bug reports about this port to the original authors.

## Status

| | |
|---|---|
| X5 Mini in an Analogue Pocket (firmware 3.0) | Boots, launches games, one game's save confirmed after power-off |
| Original GBA, SP, Micro, DS | Not tested |
| SRAM, Flash 64/128 KB, EEPROM 512 B/8 KB, 32 MB games | Pass in an emulator with a model of the cartridge |
| Older full-size EverDrive GBA X5 | Not tested |
| EverDrive GBA Pro | Do not use this. Use the official slot. advance build |

## Install

1. **Make a backup**, as described at the top of this page.
2. Copy [`SD_CARD/GBASYS/GBAOS.gba`](SD_CARD/GBASYS/GBAOS.gba) into the card's `GBASYS` folder, replacing the
   file there. Do not replace the whole folder: your saves are in `GBASYS/save`.
3. Put games in `Games/GBA`, `Games/GB` and `Games/GBC`. Saves are matched by file name.
4. Test with a game you do not care about: save, power off, power on, wait for the shelf, check the save.

The card must be FAT32. To go back, restore your original `GBASYS/GBAOS.gba`.

**Analogue Pocket:** update its firmware first. Krikzz reported some units corrupting EverDrive files,
and Analogue changed the cartridge timing in 2.6.0.

## Good to know

- Saves reach the card the **next time you turn the console on**. Wait for the shelf before removing the card.
- Turn the power off to leave a game. There is no in-game menu, hold-to-return or cheats.
- GB/GBC games need a Goomba-family emulator as `GBASYS/emu/gb.gba` and `gbc.gba`. None is included.
- Press B on a GBA game to choose its save type or turn on its clock.
- Up to 512 games per shelf; file names must be under 100 characters.
- *Settings > About* shows "SD retries" if any SD read or write had to be repeated. It should not appear.

## Labels

The menu cannot read PNG or JPG files. Each game needs a picture of its whole cartridge as a
**16-bit RGB555 BMP** with the **same file name as the game**:

| System | Picture size | Goes in |
|---|---|---|
| GBA | 120 x 71 | `SYSTEM/SLOT/CARTS/GBA` and `SYSTEM/SLOT/CARTS_FLAT/GBA` |
| GB | 104 x 112 | `SYSTEM/SLOT/CARTS/GB` and `SYSTEM/SLOT/CARTS_FLAT/GB` |
| GBC | 104 x 112 | `SYSTEM/SLOT/CARTS/GBC` and `SYSTEM/SLOT/CARTS_FLAT/GBC` |

You do not have to make these by hand. Choose labels with [Cart Studio](https://studio.slot-cfw.fyi/), then
convert its `Labels` folder or ZIP on a Mac, Windows or Linux computer with Python 3:

```sh
python3 -m pip install pillow
python3 tools/make_labels.py Labels.zip out
```

Copy the three folders in `out/SYSTEM/SLOT` into `SYSTEM/SLOT` on the card.

**[Full label guide](docs/LABELS.md):** using your own images, the exact format, and what to check if a label
does not show. No label art is included here.

## Build

Needs Python 3 and `arm-none-eabi-gcc` with newlib (built with 13.2; devkitPro is not needed).

```sh
python3 platform/everdrive-mini/build.py build
```

`build/GBAOS.gba` is the menu. [docs/NOTES.md](docs/NOTES.md) covers the design and what real hardware taught us.
`test/` holds the emulator model of the cartridge.

## Licence

GPL-3.0-or-later, with third-party parts under their own licences in `licenses/`. No warranty.
