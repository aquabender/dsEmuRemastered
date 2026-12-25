"""Builds widescreen_test.cpp with the NDK and runs it on a connected device or simulator.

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


def main():
    adb = [str(SDK / 'platform-tools/adb'), *(['-s', sys.argv[1]] if len(sys.argv) > 1 else [])]
    abi = subprocess.run([*adb, 'shell', 'getprop', 'ro.product.cpu.abi'], capture_output=True, text=True, check=True).stdout.strip()
    ndk = next((SDK / 'ndk/28.0.13004108/toolchains/llvm/prebuilt').iterdir())
    renderer = ROOT / 'app/src/main/cpp/renderer'
    with tempfile.TemporaryDirectory() as folder:
        program = Path(folder, 'widescreen_test')
        subprocess.run([
            str(ndk / 'bin/clang++'), f'--target={TARGETS[abi]}', '-std=c++17', '-O2', '-Wall', '-static-libstdc++',
            '-fsanitize=undefined', '-fno-sanitize-recover', '-static-libsan', '-I', str(renderer),
            str(ROOT / 'tools/widescreen/widescreen_test.cpp'), str(renderer / 'ViewShape.cpp'), '-o', str(program)], check=True)
        remote = '/data/local/tmp/widescreen_test'
        subprocess.run([*adb, 'push', str(program), remote], check=True, stdout=subprocess.DEVNULL)
        run = subprocess.run([*adb, 'shell', f'chmod 755 {remote} && {remote}; code=$?; rm {remote}; exit $code'])
    sys.exit(run.returncode)


if __name__ == '__main__':
    main()
