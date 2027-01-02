"""Plays Prism Studio in the simulator and checks what sharper textures change, and what they must not touch.

Usage: python -B tools/textures/scene_test.py <adb serial of a simulator> [part ...]
Parts: styles, motion, menu, packs. All of them without a choice. Every part takes about a minute.
Needs ANDROID_HOME, NumPy, the debug app and one display of 1920x1080 (adb shell wm size 1920x1080).
The part about packs also needs Pillow. It replaces the game profiles, the arrangement of the screens and
the renderer for all games in the app, so it refuses to run on a real device.
"""
import hashlib
import html
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SCENES = ROOT / 'tools/panel-test'
ADB = str(Path(os.environ['ANDROID_HOME'], 'platform-tools/adb'))
APP = 'io.github.aquabender.twinleaf.dev'
FOLDER = '/storage/emulated/0/Download/DS'
PLACE = f'/storage/emulated/0/Android/data/{APP}/files/saves'
FILM, BLINK, VIEW, RESET, MOVE = 100, 96, 99, 97, 109  # Android key codes for DS X, B, Y, A and Select
MENU, NEXT_TAB, UP, DOWN, LEFT, RIGHT, BACK = 106, 103, 19, 20, 21, 22, 97
ORIGINAL, SMOOTH, SHARP = 0, 1, 2
# The simulator shows the lower panel at half its size in the upper left corner.
PAIR = '<string name="upper">Built-in Screen|true|2280x1080</string><string name="lower">Overlay #1|false|1240x1080</string>'
# The upper LCD fills the display in whole steps, and the 3D world has the same size. So one pixel of it
# is one pixel of the display.
SCALE, ACROSS, BELOW = 5, 320, 60
VIEWS = ['ROOM', 'EYE', 'SIGN', 'DOTS', 'SKY', 'FILM', 'TREE', 'SHEET', 'FLOOR', 'GLASS', 'LAMP', 'DARK']
passed = failed = 0


def adb(*command, **options):
    return subprocess.run([ADB, '-s', sys.argv[1], *command], check=True, capture_output=True, **options).stdout


def shell(command, **options):
    return adb('shell', command, text=True, **options).strip()


def press(key, times=1, wait=.3):
    for _ in range(times):
        shell(f'input keyevent --longpress {key}')  # a short press is over before the game reads it
        time.sleep(wait)


def step(*keys):
    """Short presses, for the menu."""
    for key in keys:
        shell(f'input keyevent {key}')
        time.sleep(.2)


def capture(sides=0):
    """The upper LCD, 960 rows of 1280 pixels. A wide picture has more of them on both sides, given in pixels of the DS."""
    raw = adb('exec-out', 'screencap')
    width, height = struct.unpack_from('<II', raw)
    if (width, height) != (1920, 1080):
        sys.exit(f'The display has {width}x{height} pixels, not 1920x1080.')
    pixels = np.frombuffer(raw[len(raw) - width * height * 4:], np.uint8).reshape(height, width, 4)
    return pixels[BELOW:BELOW + 192 * SCALE, ACROSS - sides * SCALE:ACROSS + (256 + sides) * SCALE, :3].astype(int)


def check(name, good, more=''):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print('ok    ' if good else 'FAILED', name, more if not good else '')


def part(picture, x, y, w, h):
    """An area in pixels of the DS."""
    return picture[y * SCALE:(y + h) * SCALE, x * SCALE:(x + w) * SCALE]


def start(rom, values, pack=None, wait=3, two=False):
    data = (SCENES / f'{rom}.nds').read_bytes()
    digest, code = hashlib.sha256(data).hexdigest(), data[12:16].decode()
    game = {'code': code, 'region': code[3], 'revision': data[0x1e], 'sha256': digest}
    profile = {'version': 2, 'game': game, 'values': {'scale3d': SCALE, 'topFilter': 1, **values}}
    if pack:
        profile['assetPackId'] = pack
    if shell(f"sha256sum '{FOLDER}/{rom}.nds' 2>/dev/null | cut -c1-64") != digest:
        adb('push', str(SCENES / f'{rom}.nds'), f'{FOLDER}/{rom}.nds')
    # Without the place where the scene was left, it starts from the beginning.
    shell(f'am force-stop {APP}; rm -f {PLACE}/{rom}.ml9')
    write('game_profiles', f'<string name="{digest}">{html.escape(json.dumps(profile))}</string>')
    # The upper LCD has the display for itself, in whole steps.
    write('thor_dual', '<boolean name="enabled" value="true" /><boolean name="integer" value="true" />' + (PAIR if two else
          '<boolean name="single" value="true" /><int name="oneKind" value="0" /><int name="oneSmall" value="0" />'))
    shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/{rom}.nds')
    time.sleep(wait)
    return digest


def write(name, content):
    shell(f"run-as {APP} sh -c 'cat > shared_prefs/{name}.xml'", input=f'<map>{content}</map>')


def slanted(area):
    """How many of the borders run neither level nor upright. The squares of the DS have nothing but such borders."""
    across, down = np.abs(np.diff(area, axis=1)).max(2)[:-1] > 2, np.abs(np.diff(area, axis=0)).max(2)[:, :-1] > 2
    return (across & down).sum() / max((across | down).sum(), 1)


def coarse(area):
    return slanted(area) < .05


def clean(area):
    return slanted(area) > .2


def eye(picture):
    """The picture with the eye, in the view that is close to it."""
    return part(picture, 48, 16, 160, 158)


def styles():
    pictures = {}
    for style in (ORIGINAL, SMOOTH, SHARP):
        start('Studio', {'textures': style})
        pictures[style] = [capture()]
        for _ in VIEWS[1:]:
            press(VIEW)
            time.sleep(.4)
            pictures[style].append(capture())
    old = pictures[ORIGINAL]

    check('Original shows the squares of the DS', coarse(eye(old[1])), slanted(eye(old[1])))
    for style, name in ((SMOOTH, 'Smooth'), (SHARP, 'Sharp')):
        new = pictures[style]
        # Nothing in the last view has a texture.
        check(f'{name} changes every other view', all((np.abs(a - b).max(2) > 24).mean() > .002 for a, b in zip(old[:-1], new)))
        check(f'{name} makes curves of them', clean(eye(new[1])), slanted(eye(new[1])))
        check(f'{name}: a flat label in its own size keeps its pixels', (part(old[0], 8, 8, 64, 16) == part(new[0], 8, 8, 64, 16)).all())
        check(f'{name}: the same label twice as large does not', (np.abs(part(old[0], 8, 152, 128, 32) - part(new[0], 8, 152, 128, 32)).max(2) > 24).mean() > .02)
        # The 2D hardware draws the name of the view, in one dark color.
        names = [[(part(view, 160, 176, 96, 10) == (8, 24, 56)).all(2) for view in views] for views in (old, new)]
        check(f'{name}: the 2D layer keeps its pixels', all((a == b).all() for a, b in zip(*names)) and sum(map(np.sum, names[0])) > 20000)
        # Walls, ball and column have no texture. At the left border of the eye's view, one sees only wall.
        check(f'{name}: surfaces without a texture stay the same', (part(old[1], 0, 0, 44, 190) == part(new[1], 0, 0, 44, 190)).all() and (old[-1] == new[-1]).all())
        # One side of the crate shows a red picture up to the floor. Below it, the texture goes on with a white one.
        side, clearer = part(old[7], 160, 162, 44, 30), part(new[7], 160, 162, 44, 30)
        red = (side[..., 0] > 180) & (side[..., 1] < 80) & (side[..., 2] < 80)
        change = np.abs(side[red] - clearer[red]).max(1)
        check(f'{name}: nothing of the next picture shows where a surface ends', red.sum() > 5000 and change.max() <= 2, (red.sum(), change.max()))
        # Two plates in front of the sky, which has no texture.
        plates = [(part(old[7], 232, y, 9, 9), part(new[7], 232, y, 9, 9)) for y in (24, 56)]
        check(f'{name}: a surface that shows a single texel keeps its color', all(len(np.unique(a.reshape(-1, 3), axis=0)) == 1 and (a == b).all()
              and (a[0, 0] != part(old[7], 250, 24, 1, 1)[0, 0]).any() for a, b in plates), [(a[0, 0].tolist(), b[0, 0].tolist()) for a, b in plates])
    # The tree is set to repeat. Its trunk is brown, and above the crown there must be nothing of it.
    trunk = lambda area: ((area[..., 0] > area[..., 2] + 40) & (area[..., 0] < 130) & (area[..., 1] < 80)).sum()
    check('nothing of the trunk shows above the crown', trunk(part(pictures[SHARP][6], 60, 20, 130, 8)) <= trunk(part(old[6], 60, 20, 130, 8)))


def motion():
    start('Studio', {'textures': SHARP})
    still = capture()
    press(MOVE)
    time.sleep(1)
    check('nothing changes when the game moves all textures in its memory', (capture() == still).all())
    press(MOVE)
    time.sleep(1)
    check('nor on the way back', (capture() == still).all())

    press(VIEW, 5)  # the film
    time.sleep(.7)
    area = lambda picture: part(picture, 50, 20, 150, 150)
    beside = lambda picture: part(picture, 0, 0, 45, 190)
    calm = capture()
    check('a film that stands still is sharp', clean(area(calm)), slanted(area(calm)))
    press(FILM)
    time.sleep(1.5)
    frames = [capture() for _ in range(6)]
    check('a film that runs shows its own squares', all(coarse(area(frame)) for frame in frames), [slanted(area(frame)) for frame in frames])
    check('it runs', all((a != b).any() for a, b in zip(frames, frames[1:])))
    check('the rest of the picture does not notice', all((beside(frame) == beside(calm)).all() for frame in frames))
    press(FILM)
    time.sleep(2)
    check('it gets sharp again when it stops', clean(area(capture())))

    press(RESET)
    press(VIEW)  # the eye
    press(BLINK)
    time.sleep(6)  # the eye blinks every 1.6 seconds
    frames = [capture() for _ in range(12)]
    check('an eye that blinks is sharp in every step', all(clean(eye(frame)) for frame in frames), [slanted(eye(frame)) for frame in frames])
    press(BLINK)
    press(VIEW, 9)  # the lamp
    press(BLINK)
    time.sleep(3)
    lamp = [part(capture(), 100, 50, 56, 56) for _ in range(10)]
    check('a lamp that changes its colors is sharp in every step', all(clean(frame) for frame in lamp), [slanted(frame) for frame in lamp])
    check('and it changes', len({frame.tobytes() for frame in lamp}) > 2)


def menu():
    """The menu lies on the lower panel, and the game stands still above it."""
    def choice():
        stored = re.search(rf'name="{digest}">([^<]*)<', shell(f'run-as {APP} cat shared_prefs/game_profiles.xml'))
        profile = json.loads(html.unescape(stored[1]))
        return {**profile['values'], **profile.get('overrides', {})}.get('textures', ORIGINAL)

    def look():
        time.sleep(2)
        return part(capture(), 125, 16, 83, 158)  # the half of the eye that the lower panel leaves free

    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        digest = start('Studio', {}, two=True)
        press(VIEW)
        step(MENU)
        time.sleep(1)
        step(NEXT_TAB, NEXT_TAB, NEXT_TAB, DOWN, DOWN)  # Graphics: 3D resolution, Textures
        old = look()
        step(RIGHT, RIGHT)
        new = look()
        check('two steps to the right are Sharp, for this game', choice() == SHARP, choice())
        check('the picture behind the menu changes at once', coarse(old) and clean(new), (slanted(old), slanted(new)))
        step(UP, UP, LEFT)
        plain = look()
        check('Original is one press away and forgets nothing', coarse(plain) and choice() == SHARP, (slanted(plain), choice()))
        step(RIGHT)
        check('and so is the way back', (look() == new).all())
        # The better textures are made beside the game, which stands still. So its last picture is another one every time.
        back = []
        for _ in range(8):
            step(LEFT)
            time.sleep(1)
            step(RIGHT)
            back.append(bool((look() == new).all()))
        check('however often', all(back), back)
        step(DOWN, DOWN, LEFT)
        smooth = look()
        check('Smooth looks different', clean(smooth) and (smooth != new).any() and choice() == SMOOTH, (slanted(smooth), choice()))
        step(LEFT)
        check('without a filter, the picture is the old one', (look() == old).all() and choice() == ORIGINAL)
        step(RIGHT, RIGHT, BACK)
        check('it stays when the game goes on', (look() == new).all())
        shell(f'am force-stop {APP}')
        time.sleep(1)
        shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Studio.nds')
        time.sleep(3)
        press(VIEW, wait=.6)
        check('and after a restart', (look() == new).all())

        # The software renderer cannot do this. Without a 3D resolution of its own, the game gets OpenGL for it.
        shell(f'am force-stop {APP}')
        settings = shell(f'run-as {APP} cat shared_prefs/{APP}_preferences.xml')
        software = re.sub(r'<string name="video_renderer">.*?</string>', '', settings)
        shell(f"run-as {APP} sh -c 'cat > shared_prefs/{APP}_preferences.xml'", input=software)
        start('Studio', {'scale3d': 0}, two=True)
        press(VIEW)
        step(MENU)
        time.sleep(1)
        step(NEXT_TAB, NEXT_TAB, NEXT_TAB, DOWN, DOWN)
        old = look()
        step(RIGHT, RIGHT)
        new = look()
        check('the choice also works for a game with the software renderer', coarse(old) and clean(new), (slanted(old), slanted(new)))
        step(LEFT, LEFT)
        check('and the way back leads there again', (look() == old).all())
    finally:
        shell('settings delete global overlay_display_devices')
        time.sleep(1)


def install_pack():
    """The pack of Prism Gallery. Returns the folder of the game and the name of the pack."""
    digest = hashlib.sha256((SCENES / 'Gallery.nds').read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory() as folder:
        pack, files = Path(folder, 'pack.zip'), Path(folder, 'files')
        subprocess.run([sys.executable, '-B', str(SCENES / 'gallery_art.py'), '--pack', str(SCENES / 'Gallery.nds'), str(pack)],
                       check=True, capture_output=True)
        with zipfile.ZipFile(pack) as zipped:
            name = json.loads(zipped.read('pack.json'))['id']
            zipped.extractall(files)
        adb('push', str(files), '/data/local/tmp/pack')
        shell(f"run-as {APP} sh -c 'rm -rf files/packs/{digest}; mkdir -p files/packs/{digest}; cp -r /data/local/tmp/pack files/packs/{digest}/{name}'")
        shell('rm -r /data/local/tmp/pack')
    return f'files/packs/{digest}', name


def packs():
    """The images of a pack come first. The filter only gets what the pack leaves out."""
    folder, name = install_pack()
    pictures = {}
    for used, style in ((None, ORIGINAL), (name, ORIGINAL), (name, SHARP)):
        start('Gallery', {'textures': style}, used, wait=4)
        pictures[used, style] = capture()
    changed = lambda a, b: np.abs(pictures[a] - pictures[b]).max(2) > 16
    of_pack, of_filter = changed((None, ORIGINAL), (name, ORIGINAL)), changed((name, ORIGINAL), (name, SHARP))
    check('the pack shows its images', of_pack.mean() > .05, of_pack.mean())
    check('the filter gets what the pack leaves out', of_filter.mean() > .002, of_filter.mean())
    check('and nothing else', (of_pack & of_filter).sum() < .02 * of_filter.sum(), (of_pack & of_filter).sum() / max(of_filter.sum(), 1))
    shell(f'am force-stop {APP}; run-as {APP} rm -rf {folder}')


def main(parts):
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    for name in sys.argv[2:] or parts:
        parts[name]()
    shell(f'am force-stop {APP}')
    print(f'{passed} of {passed + failed} checks passed')
    sys.exit(failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    main({'styles': styles, 'motion': motion, 'menu': menu, 'packs': packs})
