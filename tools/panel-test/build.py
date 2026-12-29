# Python 3.10+ and Android NDK r28. No SDK assets, BIOS or logo required.
import os
import sys
from pathlib import Path
from struct import pack_into
from subprocess import run
from tempfile import TemporaryDirectory

here = Path(__file__).resolve().parent
wide = sys.argv[1:] == ['--wide']
road = sys.argv[1:] == ['--road']
isle = sys.argv[1:] == ['--isle']
studio = sys.argv[1:] == ['--studio']
letters = sys.argv[1:] == ['--letters']
prism = wide or road or isle or studio or letters or sys.argv[1:] == ['--prism']
gallery = sys.argv[1:] == ['--gallery']
off = sys.argv[1:] == ['--off']
if sys.argv[1:] and not prism and not gallery and not off:
    raise SystemExit('Usage: build.py [--prism | --wide | --road | --isle | --studio | --letters | --gallery | --off]')
ndk = Path(os.environ['ANDROID_HOME']) / 'ndk/28.0.13004108'
tools = next((ndk / 'toolchains/llvm/prebuilt').glob('*/bin'))
textured = gallery or studio or letters
rom = bytearray((256 if textured else 128) * 1024)
rom[:16] = b'PRISM       TL3E' if prism else b'TWINLEAF    ####'
if wide:
    rom[:16] = b'HORIZON     TLWE'
if road:
    rom[:16] = b'ROAD        TLRE'
if isle:
    rom[:16] = b'ISLE        TLIE'
if studio:
    rom[:16] = b'STUDIO      TLSE'
if letters:
    rom[:16] = b'LETTERS     TLLE'
if gallery:
    rom[:16] = b'GALLERY     TLTE'
if off:
    rom[:16] = b'OFF         TLOE'
flags = ['-DHORIZON'] if wide else ['-DROAD'] if road else ['-DISLE'] if isle else ['-DOFF'] if off else []
if gallery:
    # Written by gallery_art.py and kept in Git, so this build needs no image libraries.
    flags = ['-DART="' + (here / 'gallery.bin').as_posix() + '"']
if studio:
    # The same for studio_art.py.
    flags = ['-DSTUDIO', '-DART="' + (here / 'studio.bin').as_posix() + '"']
if letters:
    # The same for letters_art.py, which also makes the files of this ROM and says where they lie.
    flags = ['-DLETTERS', '-DART="' + (here / 'letters.bin').as_posix() + '"']
    files = (here / 'letters.files').read_bytes()
    rom[0x40:0x50], rom[0x31000:0x31000 + len(files) - 16] = files[:16], files[16:]
pack_into('<II', rom, 0x80, len(rom), 0x200)

with TemporaryDirectory() as temp:
    for cpu, arch, addr, offset, header in [
        # Some carry their textures or fonts in the ARM9 binary, after the banner.
        (9, 'arm946e-s', 0x02000000, 0x10c00 if textured else 0x200, 0x20),
        (7, 'arm7tdmi', 0x03800000, 0x8000, 0x30),
    ]:
        out = Path(temp) / 'panel.bin'
        symbols = Path(temp) / 'symbols.txt'
        run([tools / 'clang', '--target=arm-none-eabi', '-mcpu=' + arch,
             *flags, '-marm', '-DARM' + str(cpu), '-O2', '-ffreestanding', '-nostdlib',
             '-fuse-ld=lld', '-Wl,--oformat=binary,-Ttext=' + hex(addr) + ',-e,start,-Map=' + symbols.as_posix(),
             here / ('panels.c' if cpu == 7 else 'gallery.c' if gallery else 'prism.c' if prism else 'panels.c'),
             '-o', out], check=True)
        data = out.read_bytes()
        if road and cpu == 9:
            # The linker says where this build keeps the 4:3 ratio, in its code and in its data.
            found = {line.split()[-1]: int(line.split()[0], 16) for line in symbols.read_text().splitlines()[1:] if line.strip()}
            ratios = [found['lens_ratio'], found['camera']]
            assert all(data[at - addr:][:4] == bytes.fromhex('55150000') for at in ratios)
        if isle and cpu == 9:
            # And here it says where the instruction is that holds the limit of the game's own view.
            reach = next(int(line.split()[0], 16) for line in symbols.read_text().splitlines() if line.endswith(' isle_reach'))
            assert data[reach - addr:][:4] == bytes.fromhex('1000a0e3')
        assert len(data) < (0x20000 if offset == 0x10c00 else 0x7000)
        rom[offset:offset+len(data)] = data
        pack_into('<IIII', rom, header, offset, addr, addr, len(data))

def crc(data):
    value = 0xffff
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xa001 if value & 1 else 0)
    return value

# The Android library reads the English title from a version 1 DS banner.
banner = 0x10000
pack_into('<I', rom, 0x68, banner)
pack_into('<H', rom, banner, 1)
for y in range(32):
    for x in range(32):
        tile = (y // 8) * 4 + x // 8
        pixel = (y % 8) * 8 + (x % 8)
        color = (2 if y < 16 else 3) if 4 <= x <= 27 and 3 <= y % 16 <= 12 else 1
        rom[banner + 32 + 32 * tile + pixel // 2] |= color << (4 * (x % 2))
pack_into('<HHHH', rom, banner + 0x220, 0, 0x2841, 0x7ee0, 0x37e4)
title = (('Prism Gallery' if gallery else 'Prism Horizon' if wide else 'Prism Road' if road else 'Prism Isle' if isle else 'Prism Studio' if studio else 'Prism Letters' if letters else 'Prism Ridge' if prism else 'Off Test' if off else 'Panel Test') + '\nTwinleaf DS').encode('utf-16-le')
for lang in range(6):
    pos = banner + 0x240 + lang * 256
    rom[pos:pos+len(title)] = title
pack_into('<H', rom, banner + 2, crc(rom[banner+32:banner+0x840]))
pack_into('<H', rom, 0x15c, crc(rom[0xc0:0x15c]))
pack_into('<H', rom, 0x15e, crc(rom[:0x15e]))
(here / ('Gallery.nds' if gallery else 'Horizon.nds' if wide else 'Road.nds' if road else 'Isle.nds' if isle else 'Studio.nds' if studio else 'Letters.nds' if letters else 'Prism.nds' if prism else 'Off.nds' if off else 'Twinleaf.nds')).write_bytes(rom)

if road:
    # The line for this exact build in app/src/main/assets/widescreen.txt.
    print(f"TLRE-{int.from_bytes(rom[0x15e:0x160], 'little'):04X}", *(f'{at:08X}:1555>199A/1C72' for at in ratios))
if isle:
    # The line for this exact build in app/src/main/assets/wide3d.txt.
    print(f"TLIE-{int.from_bytes(rom[0x15e:0x160], 'little'):04X} {reach:08X}:0010>0016,{reach + 2:08X}:E3A0>E3A0")
