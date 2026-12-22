slot. advance v1.4 - UNOFFICIAL EverDrive GBA Mini / X5 port, test 6

Not made or supported by the slot. advance, Warp Drive or EverDrive authors.
Experimental. It has run on one X5 Mini in an Analogue Pocket, where one game's
save was confirmed after power-off. The rest was tested in an emulator only.

ANALOGUE POCKET: update it to the latest firmware from analogue.co first.
Before 2.6.0 some Pockets could damage files on EverDrive cards.

BEFORE YOU START
1. Turn the GBA on once with your current EverDrive menu, so it stores the save
   of the last game you played. Then turn it off.
2. Put the SD card in a computer and copy the WHOLE card to a folder there.
   This is your way back. Your saves are in GBASYS/save.

INSTALL
1. Copy ONE file: SD_CARD/GBASYS/GBAOS.gba from this ZIP into the GBASYS folder
   on your card, replacing the GBAOS.gba that is there.
   Do not replace the whole GBASYS folder: that would delete your saves.
2. Put games in Games/GBA, Games/GB and Games/GBC on the card (create the
   folders if needed). Folders named GBA, GB and GBC at the top level of the
   card also work. Keep file names the same: a save belongs to its file name.
3. Try one game you do not care about first. Save in the game, turn the GBA off
   and on, launch it again and check that the save is there.

GO BACK
Copy your original GBASYS/GBAOS.gba back onto the card. Turn the GBA on once
with this menu first, so that the last save is stored.

THINGS TO KNOW
- Saves are written to the card the next time you turn the GBA on, as with the
  stock menu. The previous save is kept as a .bak file.
- To leave a game, turn the GBA off. There is no in-game menu, hold-to-return
  or cheats in this version.
- The first launch of each game reads the whole file to find its save type.
- If a game does not save, press B on it and choose the save type yourself.
- GB/GBC games need an emulator (Goomba family) in GBASYS/emu, named gb.gba and
  gbc.gba. None is included. NES and other systems are not supported.
- FAT32 cards only. Up to 512 games per shelf; names under 100 characters.
- Settings > Set clock sets the cartridge clock.

CARTRIDGE LABELS
Make labels with Cart Studio (https://studio.slot-cfw.fyi), then convert them
with tools/make_labels.py from https://github.com/chappstick/slot-for-everdrive
and copy the result to SYSTEM/SLOT on the card.

SCREEN MESSAGES
- "Cannot read the SD card" / "Menu file is incomplete": copy GBAOS.gba again,
  or restore your original one.
- A red bar while loading: the card had a read error. Turn off and try again.
- Black screen that never ends: restore your original GBAOS.gba.

CREDITS AND LICENCE (GPL-3.0-or-later, no warranty)
slot. advance: FrankieT19. slot.: Brandon Kowalski and contributors, art by
Markus. EverDrive Mini hardware, SD, save and loading code: Warp Drive,
(c) 2026 Sergio Ayala. FatFs: ChaN. Unscii font: viznut. This work is based in
part on the work of devkitPro (https://devkitpro.org). Full source is in the
separate source ZIP.
