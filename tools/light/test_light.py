"""Builds the checks of what the light needs to know about a frame, and runs them on a connected device or simulator.

Usage: python -B tools/light/test_light.py [adb serial]
Needs ANDROID_HOME.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/widescreen'))
import test_widescreen

if __name__ == '__main__':
    test_widescreen.main({'light_test': ['ViewDepth.cpp', 'ViewSamples.cpp', 'SunView.cpp']}, ROOT / 'tools/light')
