"""Builds the checks in this folder with the NDK and runs them on a connected device or simulator.

Usage: python -B tools/widescreen/test_widescreen.py [adb serial]
Needs ANDROID_HOME.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SDK = Path(os.environ['ANDROID_HOME'])
TARGETS = {'x86_64': 'x86_64-linux-android24', 'arm64-v8a': 'aarch64-linux-android24'}
# Every program and the parts of the renderer that it checks.
PROGRAMS = {'widescreen_test': ['ViewShape.cpp'], 'wideview_test': ['WideGeometry.cpp', 'SideLines.cpp']}


def main(programs=PROGRAMS, tests=ROOT / 'tools/widescreen', sources=ROOT / 'app/src/main/cpp/renderer', options=()):
    adb = [str(SDK / 'platform-tools/adb'), *(['-s', sys.argv[1]] if len(sys.argv) > 1 else [])]
    abi = subprocess.run([*adb, 'shell', 'getprop', 'ro.product.cpu.abi'], capture_output=True, text=True, check=True).stdout.strip()
    ndk = next((SDK / 'ndk/28.0.13004108/toolchains/llvm/prebuilt').iterdir())
    failed = False
    with tempfile.TemporaryDirectory() as folder:
        for name, parts in programs.items():
            program = Path(folder, name)
            subprocess.run([
                str(ndk / 'bin/clang++'), f'--target={TARGETS[abi]}', '-std=c++17', '-O2', '-Wall', '-static-libstdc++',
                '-fsanitize=undefined', '-fno-sanitize-recover', '-static-libsan', *options,
                '-I', str(sources), '-isystem', str(ROOT / 'melonDS-android-lib/src'),
                str(tests / f'{name}.cpp'), *(str(sources / part) for part in parts),
                '-o', str(program)], check=True)
            remote = f'/data/local/tmp/{name}'
            subprocess.run([*adb, 'push', str(program), remote], check=True, stdout=subprocess.DEVNULL)
            print(name, end=': ', flush=True)
            run = subprocess.run([*adb, 'shell', f'chmod 755 {remote} && {remote}; code=$?; rm {remote}; exit $code'])
            failed = failed or run.returncode != 0
    sys.exit(failed)


if __name__ == '__main__':
    main()
