#!/usr/bin/env python3
"""Convert a Cart Studio Labels folder or ZIP for the shelf. GPL-3.0-or-later.
Usage: make_labels.py Labels.zip OUTPUT_DIR

Runs slot. advance's convert_labels.py after repairing two things it stops on
or misreads: accented names in ZIPs made on a Mac, and names ending in a space.
"""
import subprocess, sys, tempfile, unicodedata, zipfile
from pathlib import Path

PLATFORMS = ('GBA', 'GB', 'GBC')

def fixed(name):
    try:
        name = name.encode('cp437').decode('utf-8')
    except UnicodeError:
        pass
    return unicodedata.normalize('NFC', name)

def entries(source):
    if source.is_dir():
        for path in source.rglob('*.png'):
            yield path.parent.name, path.name, path.read_bytes
    else:
        with zipfile.ZipFile(source) as z:
            for info in z.infolist():
                parts = info.filename.split('/')
                if '__MACOSX' in parts or len(parts) < 2 or not info.filename.endswith('.png'):
                    continue
                name = parts[-1] if info.flag_bits & 0x800 else fixed(parts[-1])
                yield parts[-2], unicodedata.normalize('NFC', name), lambda i=info: z.read(i)

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, output = Path(sys.argv[1]), Path(sys.argv[2])
    restore, count = [], 0
    with tempfile.TemporaryDirectory() as work:
        for platform, name, read in entries(source):
            if platform not in PLATFORMS or name.startswith('.') or '/' in name or '\\' in name:
                continue
            stem = name[:-4]
            safe = stem.rstrip(' .')
            if safe != stem:
                restore.append((platform, safe, stem))
            target = Path(work) / platform
            target.mkdir(exist_ok=True)
            (target / (safe + '.png')).write_bytes(read())
            count += 1
        if not count:
            sys.exit('No labels found. Expected GBA, GB or GBC folders of PNG files.')
        script = Path(__file__).with_name('convert_labels.py')
        subprocess.run([sys.executable, '-W', 'ignore', str(script), '--input', work, '--output', str(output)], check=True)
    for platform, safe, stem in restore:
        for kind in ('CARTS', 'CARTS_FLAT', 'LABELS'):
            path = output / 'SYSTEM/SLOT' / kind / platform / (safe + '.bmp')
            path.replace(path.with_name(stem + '.bmp'))

if __name__ == '__main__':
    main()
