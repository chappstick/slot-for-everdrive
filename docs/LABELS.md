# Cartridge labels

The menu does not read PNG or JPG files. It needs ready-made pictures of the
**whole cartridge** in one exact BMP format. `tools/make_labels.py` makes them.
Renaming a `.png` to `.bmp` does not work.

A game without a valid picture still works. It shows a plain cartridge with its file name.

## Make them

1. Put your games on the card first. Labels are matched by file name.
2. Open [Cart Studio](https://studio.slot-cfw.fyi/) in Chrome, select the card and choose your labels.
   It saves a `Labels` folder of PNG files on the card, or downloads a ZIP.
3. On a computer with Python 3, download this repository and run, from its folder:

   ```sh
   python3 -m pip install pillow
   python3 tools/make_labels.py /path/to/Labels out
   ```

   A `Labels` folder or a ZIP of it both work.
4. Open `out/SYSTEM/SLOT` and copy `CARTS`, `CARTS_FLAT` and `LABELS` into `SYSTEM/SLOT` on the card.

When you add games, convert the full `Labels` folder again and replace all three folders.
On a Mac, Finder replaces a folder instead of merging it.

## Where things go

```
SD card
├── Games
│   ├── GBA/Example Game.gba
│   ├── GB/
│   └── GBC/
├── Labels                          from Cart Studio; the menu does not read it
│   └── GBA/Example Game.png
└── SYSTEM/SLOT
    ├── CARTS/GBA/Example Game.bmp       used when Skeuomorphic is On
    ├── CARTS_FLAT/GBA/Example Game.bmp  used when Skeuomorphic is Off
    └── LABELS/GBA/Example Game.bmp      label only; made by the converter, not read by this menu
```

Each of the three folders has `GBA`, `GB` and `GBC` folders inside.

## File names

- The picture must have the **same name as the game**, apart from the ending:
  `Example Game (USA).gba` needs `Example Game (USA).bmp`. Spaces and punctuation count.
- The game's name must be under 100 characters, including its ending.

## Using your own images

Save a PNG as `Labels/GBA/<game name>.png` (or `GB`, `GBC`) and run the converter. Any size works;
it is scaled and cropped to fill the label. To avoid cropping, use these shapes:

| System | Good source size | Final label area |
|---|---|---|
| GBA | 1056 x 544 | 88 x 45 |
| GB | 892 x 796 | 74 x 66 |
| GBC | 892 x 796 | 74 x 66 |

Bold art reads best. Small text will not survive at the final size.

## Exact BMP format

For anyone writing their own converter. The menu checks all of this and ignores a file that differs.

| | GBA | GB and GBC |
|---|---|---|
| Cartridge picture | 120 x 71 | 104 x 112 |
| File size | 17,094 bytes | 23,350 bytes |

- Windows BMP with a 40-byte `BITMAPINFOHEADER`; pixel data starts at byte 54
- 16 bits per pixel, uncompressed (`BI_RGB`), 5 bits each for red, green and blue (RGB555)
- 1 plane, rows stored bottom to top (positive height), no padding or extra data
- The size field in the file header equals the real file size
- Transparent pixels are exact magenta, `0x7C1F` (255, 0, 255)

## If a label does not show

| What you see | Check |
|---|---|
| One game has a plain label | Its picture is missing or the name differs from the game's |
| Every game has a plain label | The folders are not directly inside `SYSTEM/SLOT` |
| Labels vanish when Skeuomorphic is changed | `CARTS` or `CARTS_FLAT` was not copied |
| Still plain with the right name | Convert it again; the file is not in the exact format |

## Copyright

Label scans belong to their owners. None are included here. Please do not add them to this
repository or to pull requests.
