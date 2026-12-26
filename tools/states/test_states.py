"""Checks how the app compares a stored state with a game, on a connected device or simulator.

Usage: python -B tools/states/test_states.py [adb serial]
Needs ANDROID_HOME.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/widescreen'))
import test_widescreen

if __name__ == '__main__':
    test_widescreen.main({'statefit_test': ['StateFit.cpp']}, ROOT / 'tools/states', ROOT / 'app/src/main/cpp')
