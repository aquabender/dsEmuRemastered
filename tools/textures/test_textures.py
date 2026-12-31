"""Builds the checks of the texture filter with the NDK and runs them on a connected device or simulator.

Usage: python -B tools/textures/test_textures.py [adb serial]
Needs ANDROID_HOME.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/widescreen'))
import test_widescreen

if __name__ == '__main__':
    # The decoder of the core is only here to compare with. The app uses its own.
    test_widescreen.main({'texture_test': ['TextureFilter.cpp', 'SurfaceBorders.cpp', 'SeenTextures.cpp', 'TexturePack.cpp', ROOT / 'melonDS-android-lib/src/GPU3D_Texcache.cpp']},
                         ROOT / 'tools/textures', options=['-O3', '-ffast-math'])
