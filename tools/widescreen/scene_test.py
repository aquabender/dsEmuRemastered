"""Plays Prism Isle with Wide 3D in the simulator and checks what stands beside the old 4:3 picture.

Usage: python -B tools/widescreen/scene_test.py <adb serial of a simulator>
Needs ANDROID_HOME, the debug app and one display of 1920x1080 (adb shell wm size 1920x1080).
It replaces the game profiles and the arrangement of the screens in the app, so it refuses to run on a real device.
"""
import hashlib
import json
import os
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROM = ROOT / 'tools/panel-test/Isle.nds'
LIST = ROOT / 'app/src/main/assets/wide3d.txt'
ADB = str(Path(os.environ['ANDROID_HOME'], 'platform-tools/adb'))
APP = 'io.github.aquabender.twinleaf.dev'
FOLDER = '/storage/emulated/0/Download/DS'
PLACE = f'/storage/emulated/0/Android/data/{APP}/files/saves/Isle.ml9'  # where the scene was left
VIEW, EFFECT, LIMIT, RESET, LEFT, RIGHT = 100, 96, 99, 97, 21, 22  # Android key codes for DS X, B, Y, A and the D-pad

# The 3D LCD on this display. The sides leave out a few pixels where two pictures meet.
MIDDLE, BORDERS, LCD, HEIGHT = 960, (600, 1320), range(600, 1320), 540
SIDES = [*range(482, 598), *range(1322, 1438)]
GOLD, ROSE, WOOD = (255, 190, 65), (255, 97, 113), (148, 89, 48)
passed = failed = 0


def adb(*command, **options):
    return subprocess.run([ADB, '-s', sys.argv[1], *command], check=True, capture_output=True, **options).stdout


def shell(command, **options):
    return adb('shell', command, text=True, **options).strip()


def press(key, times=1):
    for _ in range(times):
        shell(f'input keyevent --longpress {key}')  # a short press is over before the game reads it
        time.sleep(.3)


class Capture:
    def __init__(self):
        time.sleep(.5)
        raw = adb('exec-out', 'screencap')
        self.width, height = struct.unpack_from('<II', raw)
        if (self.width, height) != (1920, 1080):
            sys.exit(f'The display has {self.width}x{height} pixels, not 1920x1080.')
        self.pixels = raw[len(raw) - self.width * height * 4:]

    def at(self, x, y):
        start = (round(y) * self.width + round(x)) * 4
        return tuple(self.pixels[start:start + 3])

    def area(self, columns, rows=range(HEIGHT)):
        return [self.at(x, y) for y in rows for x in columns]


def check(name, good):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print('ok    ' if good else 'FAILED', name)


def like(a, b):
    return all(abs(x - y) <= 12 for x, y in zip(a, b))


def lit(capture):
    pixels = capture.area(SIDES, range(0, HEIGHT, 3))
    return sum(max(pixel) > 0 for pixel in pixels) / len(pixels)


def limit():
    """Where the app's list says that this build of the scene keeps the limit of its own view."""
    header = ROM.read_bytes()[:0x160]
    version = f"{header[12:16].decode()}-{int.from_bytes(header[0x15e:], 'little'):04X} "
    line = next((line for line in LIST.read_text().splitlines() if line.startswith(version)), None)
    if not line:
        sys.exit(f'{LIST.name} has no line for this build of the scene. tools/panel-test/build.py --isle prints it.')
    return int(line[len(version):].split(':')[0], 16) - 0x02000000


def memory(state):
    """The main memory of the DS in a saved state."""
    at = 16
    while state[at:at + 4] != b'NDSG':
        at += int.from_bytes(state[at + 4:at + 8], 'little')
    return state[at + 20:]


def main():
    number = limit()
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    digest = hashlib.sha256(ROM.read_bytes()).hexdigest()
    profile = json.dumps({'version': 2, 'game': {'code': 'TLIE', 'region': 'E', 'revision': 0, 'sha256': digest},
                          'values': {'scale3d': 4, 'widescreen': 3, 'layout': 1}})
    adb('push', str(ROM), f'{FOLDER}/Isle.nds')
    # Without the place where the scene was left, it starts from the beginning.
    shell(f'am force-stop {APP}; rm -f {PLACE}')
    shell(f"run-as {APP} sh -c 'cat > shared_prefs/game_profiles.xml'",
          input=f'<map><string name="{digest}">{profile.replace(chr(34), "&quot;")}</string></map>')
    # Both screens are on the display, one above the other and without a gap.
    shell(f"run-as {APP} sh -c 'cat > shared_prefs/thor_dual.xml'", input='<map><boolean name="enabled" value="true" /></map>')
    shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Isle.nds')
    time.sleep(4)

    world = Capture()
    beside = world.area(SIDES)
    check('the island goes on at both sides', lit(world) > .99)

    press(VIEW, 4)
    painted = Capture()
    # Above the trees one sees the lighthouse at the left border and nothing but sky at the right one.
    twins = [(painted.at(border - 1 - step, 76), painted.at(border + step, 76)) for border in BORDERS for step in range(3, 110)]
    check('a sky painted as one 3D picture goes on like in a mirror', sum(like(*pair) for pair in twins) >= len(twins) - 4)
    press(VIEW, 2)

    press(EFFECT, 6)
    sprites, found = Capture(), []
    for color, sign in ((GOLD, -1), (ROSE, 1)):
        for x, y, z in ((2.7, -1.2, 4.9), (4.0, .3, 6.0)):
            column, row = MIDDLE + sign * x / z / .41421 * 270, 270 - y / z / .41421 * 270
            found += [like(sprites.at(column + step, row), color) for step in (-18, 18)]
    check('sprites that face the camera are whole at the old border and beside it', all(found))

    press(EFFECT)
    film = Capture()
    clear = range(100, 300)  # lines without hearts, button and text
    check('a window that hides one column at each border does not end the view',
          film.area(SIDES) == beside and film.area(range(482, 1438), clear) == world.area(range(482, 1438), clear))
    press(EFFECT)
    check('a text box ends on the LCD', Capture().area(SIDES) == beside)
    press(EFFECT)
    check('the world goes on beside a map with a torn edge', Capture().area(SIDES) == beside)
    press(EFFECT)
    check('nothing is beside a picture that hides the world', lit(Capture()) == 0)
    press(EFFECT)
    check('nothing is beside a circle that leaves one border', lit(Capture()) == 0)
    press(RIGHT, 4)
    check('a larger circle opens the sides', lit(Capture()) > .9)
    press(LEFT, 9)
    check('nothing is beside a small circle', lit(Capture()) == 0)
    press(EFFECT)
    check('nothing is beside a menu that leaves one column of the world at each border', lit(Capture()) == 0)
    press(EFFECT)
    shutter, rows = Capture(), range(255, 285)
    visible = lambda columns, rows: [max(pixel) > 0 for pixel in shutter.area(columns, rows)]
    # With a radius of 140 DS pixels it is 12 of them wider than the LCD at each side.
    check('a closing circle goes on beside the LCD', all(visible([*range(570, 598), *range(1322, 1350)], rows))
          and not any(visible([*range(482, 560), *range(1360, 1438)], rows)) and not any(visible(SIDES, range(80))))
    check('there is no dark line between the LCD and the rest of the circle', all(visible(range(1310, 1322), rows)))
    # Higher up it is two or three DS pixels narrower than the LCD.
    check('the circle has no notch at the old border', not any(visible([*range(580, 605), *range(1315, 1340)], range(91, 95))))
    press(VIEW, 5)
    press(EFFECT)
    room = Capture()
    shelf = room.area(range(1322, 1375), range(145, 195))
    check('a shelf in a dark room goes on beside the LCD', all(like(pixel, WOOD) for pixel in shelf) and lit(room) < .2)
    walls = room.area([*range(676, 794), *range(1126, 1244)], range(70, 375))
    check('the second coat of a wall covers the first one', not any(like(pixel, GOLD) for pixel in walls))

    press(RESET)
    press(LIMIT, 2)
    check('a game that looks no further than 4:3 leaves things out', Capture().area(SIDES) != beside)
    press(LIMIT)
    check('nothing is missing if the app knows this limit', Capture().area(SIDES) == beside)
    shell('input keyevent HOME')  # leaving the app saves the state of the scene
    time.sleep(3)
    check('a saved state holds the own limit of the game',
          memory(adb('exec-out', 'cat', PLACE))[number:number + 4] == bytes.fromhex('1000a0e3'))

    shell(f'am force-stop {APP}')
    print(f'{passed} of {passed + failed} checks passed')
    sys.exit(failed > 0)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main()
