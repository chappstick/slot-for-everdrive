#!/usr/bin/env python3
"""Build GBASYS/GBAOS.gba for the EverDrive GBA Mini. GPL-3.0-or-later.
Needs arm-none-eabi-gcc with newlib (no devkitPro). Usage: python3 build.py OUT_DIR
"""
import re, struct, subprocess, sys, zlib, hashlib
from pathlib import Path
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = Path(sys.argv[1]).resolve(); OUT.mkdir(parents=True, exist_ok=True)
X = 'arm-none-eabi-'
WD = HERE / 'warpdrive'
def run(*a):
    p = subprocess.run([str(x) for x in a], capture_output=True, text=True)
    if p.returncode or p.stderr: print(p.stderr)
    if p.returncode: sys.exit('failed: ' + str(a[0]) + ' ' + str(a[-3]))
    return p.stdout
INC = [f'-I{d}' for d in (HERE, WD, WD/'fatfs', WD/'cart', ROOT/'common', HERE/'libgba/include')]
CPU = ['-mcpu=arm7tdmi', '-mthumb-interwork', '-fomit-frame-pointer', '-ffunction-sections', '-fdata-sections', '-fno-strict-aliasing', '-g']
THUMB = CPU + ['-mthumb', '-Os', '-Wall', '-Wextra', '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-parameter', '-Wno-sign-compare', '-Wno-pointer-sign', '-Wno-misleading-indentation', '-Wno-old-style-declaration', '-Wno-format-truncation', '-Wno-array-bounds', '-Wno-stringop-overflow']
BACK = ['-DBACKEND_ED', '-ffreestanding', '-fno-tree-loop-distribute-patterns']
LIB = CPU + ['-mthumb', '-Os', '-w', '-ffreestanding']
UNITS = [(HERE/'crt0.s', CPU), (HERE/'boot.c', THUMB+BACK), (HERE/'diag.c', THUMB+BACK), (HERE/'loader.c', THUMB+BACK),
  (HERE/'diskio_mini.c', THUMB+BACK), (HERE/'main.c', THUMB), (ROOT/'common/slot_blit.s', CPU),
  (WD/'cart/cart_io.c', CPU+['-marm', '-O2']+BACK), (WD/'cart/cart_sd.c', CPU+['-mthumb', '-O2']+BACK),
  *[(WD/f, THUMB+BACK) for f in ('savesd.c', 'savexfer.c', 'savetype.c', 'krikzz_reg.c', 'rtc_ed.c', 'rtc_util.c')],
  *[(WD/'fatfs'/f, LIB) for f in ('ff.c', 'ffunicode.c', 'ffsystem.c')],
  *[(HERE/'libgba'/f, LIB) for f in ('input.c', 'interrupt.c', 'InterruptDispatcher.s', 'IntrWait.c')]]
objs = []
for src, flags in UNITS:
    o = OUT / (src.stem + '.o'); objs.append(o)
    run(X+'gcc', *flags, *INC, '-c', src, '-o', o)
elf = OUT / 'slot-mini.elf'
run(X+'gcc', '-mcpu=arm7tdmi', '-mthumb', '-mthumb-interwork', '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs',
    '-Wl,--gc-sections,--no-warn-rwx-segments', f'-Wl,-T,{HERE/"gba.ld"},-Map,{OUT/"slot-mini.map"}', *objs, '-o', elf)
sym = {l.split()[2]: int(l.split()[0], 16) for l in run(X+'nm', '-n', elf).splitlines() if len(l.split()) == 3}
# Phase 2 must not reach back into the PSRAM it is overwriting.
dis = run(X+'objdump', '-d', '-r', f'--start-address={sym["__iwram_start"]}', f'--stop-address={sym["__phase2_end"]}', elf)
bad = sorted({h for h in re.findall(r'\b(?:0x)?(08[0-9a-f]{6})\b', dis) if h != '08000000'})
if bad: sys.exit('phase 2 refers to PSRAM: ' + ', '.join(bad))
raw = OUT / 'raw.gba'
run(X+'objcopy', '-O', 'binary', elf, raw)
rom = bytearray(raw.read_bytes()); rom += b'\0' * (-len(rom) % 4)
LOGO = bytes.fromhex(  # boot check data the GBA BIOS requires in every cartridge header
 '24ffae51699aa2213d84820a84e409ad11248b98c0817f21a352be199309ce20'
 '10464a4af82731ec58c7e83382e3cebf85f4df94ce4b09c194568ac01372a7fc'
 '9f844d73a3ca9a615897a327fc039876231dc7610304ae56bf38840040a70efd'
 'ff52fe036f9530f197fbc08560d68025a963be03014e38e2f9a234ffbb3e0344'
 '780090cb88113a9465c07c6387f03cafd625e48b380aac7221d4f807')
rom[4:0xA0] = LOGO
assert rom[0xF0:0xF4] == b'SLIM' and rom[0xA0:0xAC] == b'SLOT ADVANCE'
struct.pack_into('<II', rom, 0xF4, len(rom), zlib.crc32(bytes(rom[0x100:])))
rom[0xBD] = -(0x19 + sum(rom[0xA0:0xBD])) & 0xFF
(OUT / 'GBAOS.gba').write_bytes(rom)
print('GBAOS.gba', len(rom), hashlib.sha256(rom).hexdigest())
print('boot part %d of 131072; IWRAM to %#x (phase 2 to %#x); EWRAM to %#x' % (sym['__tail_lma']-0x08000000, sym['__ibss_end'], sym['__phase2_end'], sym['__bss_end']))
