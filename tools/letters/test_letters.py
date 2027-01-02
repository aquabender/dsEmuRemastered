"""Builds letter_test.cpp with the NDK and runs it on a connected device or simulator, with fonts made by game_fonts.py.

Usage: python -B tools/letters/test_letters.py [adb serial] [--checked]
Needs ANDROID_HOME, numpy and Pillow. With --checked, the program also watches itself for undefined behavior.
"""
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from struct import pack

import game_fonts as g

ROOT = Path(__file__).resolve().parents[2]
SDK = Path(os.environ['ANDROID_HOME'])
TARGETS = {'x86_64': 'x86_64-linux-android24', 'arm64-v8a': 'aarch64-linux-android24'}


def files():
    """A game with every way to keep a font that the app knows, between files that are none. Returns the fonts too."""
    thin, soft, shadowed, large, simple = g.thin(), g.soft(), g.shadowed(), g.soft(7), g.thin()[:40]
    lying = g.nftr(thin[:20], 1, turn=1)
    simple = [[row[::-1] for row in cell] for cell in simple]
    content = {
        'readme.txt': b'Nothing here is a font.',
        'font/thin.nftr': g.nftr(thin, 1),
        'font/soft.lz': g.pack_lz(g.nftr(soft, 2)),
        'font/shadow.bin': b'LZ77' + g.pack_lz(g.nftr(shadowed, 2), longer=True),
        'font/again.nftr': g.nftr(thin, 1),
        'font/lying.nftr': lying,
        'data/noise.bin': g.noise(3000, 1),
        'data/packed.bin': g.pack_lz(g.noise(500, 2) + bytes(900)),
        'data/large.narc': g.pack_lz(g.archive([b'first', g.pack_lz(g.nftr(large, 3)), g.noise(77, 3)])),
        'data/zeros.bin': bytes(700),
    }
    content |= {f'menu/simple_{name}.bin': data for name, data in g.plain(simple).items()}
    return content, [thin, soft, shadowed, large, simple]


def main():
    serial = [a for a in sys.argv[1:] if not a.startswith('--')]
    adb = [str(SDK / 'platform-tools/adb'), *(['-s', serial[0]] if serial else [])]
    abi = subprocess.run([*adb, 'shell', 'getprop', 'ro.product.cpu.abi'], capture_output=True, text=True, check=True).stdout.strip()
    ndk = next((SDK / 'ndk/28.0.13004108/toolchains/llvm/prebuilt').iterdir())
    source = ROOT / 'app/src/main/cpp/renderer'

    content, fonts = files()
    rom = bytearray(0x400)
    end = g.add_files(rom, content, 0x400)
    facts = pack('<I', len(fonts))
    for font in fonts:
        facts += pack('<3I', len(font[0][0]), len(font[0]), len(font)) + g.CHARACTERS[:len(font)].encode('utf-16-le')
        facts += bytes(shade for cell in font for row in cell for shade in row)

    with tempfile.TemporaryDirectory() as folder:
        program = Path(folder, 'letter_test')
        Path(folder, 'letters.rom').write_bytes(rom[:end])
        Path(folder, 'letters.txt').write_bytes(facts)
        # Every access to a list is checked.
        compiler = [str(ndk / 'bin/clang++'), f'--target={TARGETS[abi]}', '-std=c++17', '-O2', '-Wall', '-Wextra',
                    '-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE',
                    *(['-fsanitize=undefined', '-fno-sanitize-recover', '-static-libsan'] if '--checked' in sys.argv else [])]
        sources = [ROOT / 'tools/letters/letter_test.cpp',
                   *(source / f'{name}.cpp' for name in ('Alphabet', 'GameFonts', 'GameLetters', 'GlyphFinder', 'LetterPen', 'SoftPen', 'TypefacePen'))]
        with tempfile.TemporaryDirectory() as built, ThreadPoolExecutor() as pool:
            parts = [str(Path(built, f'{path.stem}.o')) for path in sources]
            list(pool.map(lambda path, part: subprocess.run(
                [*compiler, '-I', str(ROOT / 'melonDS-android-lib/src'), '-I', str(source), '-c', str(path), '-o', part], check=True), sources, parts))
            subprocess.run([*compiler, '-static-libstdc++', *parts, '-o', str(program)], check=True)
        remote = '/data/local/tmp/letter_test'
        subprocess.run([*adb, 'shell', f'mkdir -p {remote}'], check=True)
        subprocess.run([*adb, 'push', *(str(f) for f in Path(folder).iterdir()), remote], check=True, stdout=subprocess.DEVNULL)
        run = subprocess.run([*adb, 'shell', f'cd {remote} && chmod 755 letter_test && ./letter_test .; '
                              f'code=$?; cd / && rm -r {remote}; exit $code'])
    sys.exit(run.returncode)


if __name__ == '__main__':
    main()
