"""Measures in the simulator what sharper textures cost while Prism Studio runs.

Usage: python -B tools/textures/speed.py <adb serial of a simulator> [rounds]
It needs the same things as scene_test.py and takes half a minute for each round. Nothing else should run on the
PC meanwhile. The graphics chip of the PC draws the pictures here, so the numbers cannot predict a real device.
"""
import re
import statistics
import sys
import time

from scene_test import APP, FILM, MOVE, ORIGINAL, SHARP, SMOOTH, VIEW, press, shell, start

NAMES = {ORIGINAL: 'Original', SMOOTH: 'Smooth', SHARP: 'Sharp'}


def spent():
    """Processor time so far in ms, for the threads that draw textures again and for all others."""
    beside = others = 0
    for row in shell(f'cat /proc/$(pidof {APP})/task/*/stat').splitlines():
        fields = row[row.rindex(')') + 2:].split()
        ticks = int(fields[11]) + int(fields[12])
        # Only these threads have a niceness of 5.
        if fields[16] == '5':
            beside += ticks * 10
        else:
            others += ticks * 10
    return beside, others


def wait_until_ready():
    """Waits until no texture is missing. Returns the time from the first to the last work on them, and its processor time."""
    began = ended = None
    before = last = spent()[0]
    quiet = time.monotonic()
    while time.monotonic() - quiet < 1.2:
        time.sleep(.03)
        now = spent()[0]
        if now != last:
            quiet = ended = time.monotonic()
            began = began or ended
            last = now
    return (ended - began) * 1000 if began else 0, last - before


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
            start('Studio', {'textures': style}, wait=1)
            wall, work = wait_until_ready()
            ready = f'ready after {wall:4.0f} ms with {work:4.0f} ms of work' if style else ''
            print(f'{turn + 1} {NAMES[style]:8} the room: {measure()} {ready}', flush=True)
    shell(f'am force-stop {APP}')


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    main()
