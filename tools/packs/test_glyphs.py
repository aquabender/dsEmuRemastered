"""Builds glyph_test.cpp with the NDK and runs it on a connected device or simulator.

Usage: python -B tools/packs/test_glyphs.py PACK.zip [adb serial]
Needs ANDROID_HOME, Pillow and a pack with a font, such as the one gallery_art.py writes.
"""
import io
import json
import os
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SDK = Path(os.environ['ANDROID_HOME'])
TARGETS = {'x86_64': 'x86_64-linux-android24', 'arm64-v8a': 'aarch64-linux-android24'}


def main():
    pack = zipfile.ZipFile(sys.argv[1])
    adb = [str(SDK / 'platform-tools/adb'), *(['-s', sys.argv[2]] if len(sys.argv) > 2 else [])]
    abi = subprocess.run([*adb, 'shell', 'getprop', 'ro.product.cpu.abi'], capture_output=True, text=True, check=True).stdout.strip()
    ndk = next((SDK / 'ndk/28.0.13004108/toolchains/llvm/prebuilt').iterdir())

    font = json.loads(pack.read('pack.json'))['fonts'][0]
    sheet = Image.open(io.BytesIO(pack.read(font['source']))).convert('RGBA')
    glyphs = [glyph for glyph in font['glyphs'] if len(glyph['char']) == 1 and ord(glyph['char']) < 128]
    data = struct.pack('<3i', *sheet.size, len(glyphs))
    data += b''.join(struct.pack('<5i', ord(g['char']), g['x'], g['y'], g['w'], g['h']) for g in glyphs)

    with tempfile.TemporaryDirectory() as folder:
        program, sheet_file = Path(folder, 'glyph_test'), Path(folder, 'glyph_test.font')
        sheet_file.write_bytes(data + sheet.tobytes())
        subprocess.run([
            str(ndk / 'bin/clang++'), f'--target={TARGETS[abi]}', '-std=c++17', '-O2', '-Wall', '-static-libstdc++',
            *(['-fsanitize=undefined', '-fno-sanitize-recover', '-static-libsan'] if '--checked' in sys.argv else []),
            '-I', str(ROOT / 'melonDS-android-lib/src'), '-I', str(ROOT / 'app/src/main/cpp/renderer'),
            str(ROOT / 'tools/packs/glyph_test.cpp'), str(ROOT / 'app/src/main/cpp/renderer/GlyphFinder.cpp'),
            '-o', str(program)], check=True)
        remote = '/data/local/tmp/'
        subprocess.run([*adb, 'push', str(program), str(sheet_file), remote], check=True, stdout=subprocess.DEVNULL)
        run = subprocess.run([*adb, 'shell', f'cd {remote} && chmod 755 glyph_test && ./glyph_test glyph_test.font; '
                              'code=$?; rm glyph_test glyph_test.font; exit $code'])
    sys.exit(run.returncode)


if __name__ == '__main__':
    main()
