"""Compiles every shader that Twinleaf DS adds or changes with the compiler of the NDK, without a device.

Android's emulator only offers OpenGL ES 3.1, so the app compiles its shaders there as version 3.1. The Thor uses 3.2.
This checks both. Usage: set ANDROID_HOME, then: python tools/check_shaders.py
"""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / 'melonDS-android-lib/src'
OWN = ROOT / 'app/src/main/cpp/renderer'
HEADER = '#version 320 es'


def read(path):
    return path.read_text(encoding='utf-8').replace('\r\n', '\n')


def strings(path):
    """Every shader text of a file by its name."""
    return {name: (HEADER if header else '') + text
            for name, header, text in re.findall(r'(\w+)\s*=\s*(kShaderHeader )?R"\((.*?)\)"', read(path), re.S)}


def patched(text, function):
    """The text with the changes that a function of TextureReplacer.cpp makes to it."""
    body = read(OWN / 'TextureReplacer.cpp').split(f'TextureReplacer::{function}(', 1)[1].split('TextureReplacer::Patch', 1)[0]
    edits = re.findall(r'\{"((?:[^"\\]|\\.)*)",\s*R"\((.*?)\)"\}', body, re.S)
    assert edits, function
    for old, new in edits:
        assert text.count(old) == 1, (function, old)
        text = text.replace(old, new)
    return text


def shaders():
    core3d, core2d = strings(CORE / 'GPU3D_OpenGL_shaders.h'), strings(CORE / 'GPU_OpenGL_shaders.h')
    own, side = strings(OWN / 'PackCompositor.cpp'), strings(OWN / 'SideCompositor.cpp')
    light, letters = strings(OWN / 'SceneLight.cpp'), strings(OWN / 'ScreenLetters.cpp')
    vertex, fragment = HEADER + core3d['kRenderVSCommon'], HEADER + core3d['kRenderFSCommon']
    for kind in ('Z', 'W'):
        yield f'render{kind}.vert', vertex + core3d['kRenderVS_' + kind]
        yield f'pack{kind}.vert', patched(vertex + core3d['kRenderVS_' + kind], 'PatchVertexShader')
    for kind in ('ZO', 'WO', 'ZT', 'WT'):
        yield f'render{kind}.frag', fragment + core3d['kRenderFS_' + kind]
        yield f'pack{kind}.frag', patched(fragment, 'PatchFragmentShader') + core3d['kRenderFS_' + kind]
    yield 'compositor.vert', core2d['kCompositorVS']
    yield 'compositor.frag', core2d['kCompositorFS_Nearest'].replace('precision mediump float;', 'precision highp float;')
    yield 'images.vert', own['VertexShader']
    yield 'images.frag', own['FragmentShader']
    yield 'letters.vert', letters['VertexShader']
    yield 'letters.frag', letters['FragmentShader']
    yield 'side.vert', side['VertexShader']
    yield 'side.exact.frag', side['FragmentShader']
    yield 'side.full.frag', '#define FULL_COLOR\n' + side['FragmentShader']
    yield 'light.vert', light['VertexShader']
    for name in ('Shade', 'Smooth', 'Apply'):
        yield f'light{name}.frag', light['Header'] + light['Common'] + light[name + 'Shader']
    yield 'sun.vert', light['Header'] + light['SunVertexShader']


def main():
    sdk = Path(os.environ['ANDROID_HOME'])
    glslc = next((sdk / 'ndk').glob('*/shader-tools/*/glslc*'))
    with tempfile.TemporaryDirectory() as folder:
        def compile_(job):
            name, text, version = job
            text = text.lstrip()
            if not text.startswith('#version'):
                text = HEADER + '\n' + text
            file = Path(folder) / f'{version}_{name}'
            file.write_text(text.replace(HEADER, f'#version {version} es', 1), encoding='utf-8')
            result = subprocess.run([str(glslc), '--target-env=opengl', '-fauto-map-locations', '-fauto-bind-uniforms', '-o', '-', str(file)], capture_output=True)
            if result.returncode:
                print(f'FAILED {name} as version {version}:\n{result.stderr.decode()[:1500]}')
            return result.returncode == 0

        jobs = [(name, text, version) for name, text in shaders() for version in (310, 320)]
        with ThreadPoolExecutor(3) as pool:
            passed = list(pool.map(compile_, jobs))
    print(f'{sum(passed)} of {len(passed)} shaders compiled')
    return 0 if all(passed) else 1


if __name__ == '__main__':
    sys.exit(main())
