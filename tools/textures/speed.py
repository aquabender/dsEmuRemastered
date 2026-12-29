"""Measures in the simulator what sharper textures cost while Prism Studio runs.

Usage: python -B tools/textures/speed.py <adb serial of a simulator> [rounds]
It needs the same things as scene_test.py and takes half a minute for each round. Nothing else should run on the
PC meanwhile. The graphics chip of the PC draws the pictures here, so the numbers cannot predict a real device.
"""
import re
import statistics
import sys
import time

from scene_test import APP, ORIGINAL, SHARP, SMOOTH, shell, start

NAMES = {ORIGINAL: 'Original', SMOOTH: 'Smooth', SHARP: 'Sharp'}


def spent():
    """Processor time so far in ms, for the threads that draw textures again and for all others."""
    beside = others = 0
    for row in shell(f'cat /proc/$(pidof {APP})/task/*/stat 2> /dev/null || true').splitlines():
        fields = row[row.rindex(')') + 2:].split()
        ticks = int(fields[11]) + int(fields[12])
        # Only these threads have a niceness of 5.
        if fields[16] == '5':
            beside += ticks * 10
        else:
            others += ticks * 10
    return beside, others


def new_textures(before=0, wait=2):
    """Waits until all textures are drawn again, and returns the processor time it took."""
    quiet = time.monotonic()
    last = before
    while time.monotonic() - quiet < wait:
        now = spent()[0]
        if now != last:
            quiet = time.monotonic()
            last = now
    return last - before


def pictures(seconds):
    """The times between two pictures on the display, in ms."""
    layer = next(line for line in shell('dumpsys SurfaceFlinger --list').splitlines() if line.startswith('SurfaceView') and '(BLAST)' in line)
    shell('dumpsys SurfaceFlinger --latency-clear')
    stamps, end = set(), time.monotonic() + seconds
    while time.monotonic() < end:
        time.sleep(.8)  # Android keeps the last 128 pictures
        rows = re.findall(r'^\d+\t(\d+)\t\d+$', shell(f"dumpsys SurfaceFlinger --latency '{layer}'"), re.M)
        stamps.update(int(shown) for shown in rows if 0 < int(shown) < 2 ** 62)
    ordered = sorted(stamps)
    return [(b - a) / 1e6 for a, b in zip(ordered, ordered[1:])]


def measure(seconds=5):
    """One line of the table while a game runs."""
    _, before = spent()
    began = time.monotonic()
    times = pictures(seconds)
    _, after = spent()
    work = (after - before) / (time.monotonic() - began)
    return f'{1000 / statistics.mean(times):5.1f} pictures a second, 95 % within {statistics.quantiles(times, n=20)[18]:5.1f} ms, processor {work:4.0f} ms a second'


def main():
    for turn in range(int(sys.argv[2]) if len(sys.argv) > 2 else 2):
        for style in (ORIGINAL, SMOOTH, SHARP):
            start('Studio', {'textures': style}, wait=0)
            work = new_textures()
            print(f'{turn + 1} {NAMES[style]:8}: {measure()}{f", new textures {work} ms once" if style else ""}', flush=True)
    shell(f'am force-stop {APP}')


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    main()
