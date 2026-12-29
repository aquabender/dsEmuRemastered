"""Plays Prism Studio in the simulator and checks what soft shadows change, and what they must not touch.

Usage: python -B tools/light/picture_test.py <adb serial of a simulator> [part ...]
Parts: shadows, menu. Both of them without a choice. Every part takes about a minute.
Needs what tools/textures/scene_test.py needs. It refuses to run on a real device for the same reasons.
"""
import re
import sys
import time
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'textures'))
import scene_test as scene
from scene_test import APP, BACK, DOWN, FOLDER, LEFT, MENU, NEXT_TAB, RIGHT, UP, VIEW, capture, check, part, press, shell, start, step

OFF, SOFT, STRONG = 0, 1, 2
GLASS = scene.VIEWS.index('GLASS')


def drop(old, new, x, y, w, h):
    """How much darker an area in pixels of the DS is now, from 0 to 1, for every column of the display."""
    return 1 - part(new, x, y, w, h).sum(axis=(0, 2)) / part(old, x, y, w, h).sum(axis=(0, 2))


def same(old, new, *area, by=0):
    return np.abs(part(old, *area) - part(new, *area)).max() <= by


def shadows():
    pictures = {}
    for strength in (OFF, SOFT, STRONG):
        start('Studio', {'shadows': strength})
        pictures[strength] = [capture()]
        for _ in scene.VIEWS[1:]:
            press(VIEW)
            time.sleep(.4)
            pictures[strength].append(capture())
    old = pictures[OFF]
    falls = {}
    for strength, name in ((SOFT, 'Soft'), (STRONG, 'Strong')):
        new = pictures[strength]
        check(f'{name} makes nothing brighter', all((b - a).max() <= 1 for a, b in zip(old, new)), [(b - a).max() for a, b in zip(old, new)])
        # The left and the back wall meet at column 32.
        fall = falls[strength] = drop(old[0], new[0], 33, 44, 27, 10).reshape(-1, 5).mean(1)
        check(f'{name}: the corner of the room is darker', fall[0] > .08, fall.round(3))
        check(f'{name}: it gets lighter with every step away from it', (np.diff(fall) < .01).all(), fall.round(3))
        check(f'{name}: and it ends', np.abs(fall[15:]).max() < .01, fall.round(3))
        # Where the back wall meets the floor.
        foot = 1 - part(new[0], 165, 130, 13, 15).sum(axis=(1, 2)) / part(old[0], 165, 130, 13, 15).sum(axis=(1, 2))
        check(f'{name}: so is the foot of the wall', foot[-1] > .08 and foot[-1] > foot[0] + .05, foot[::5].round(3))
        check(f'{name}: an even wall keeps its color', same(old[0], new[0], 2, 50, 12, 30, by=2))
        check(f'{name}: so does the sky', same(old[0], new[0], 100, 0, 150, 18))
        for x, y, w, h, what in ((8, 8, 64, 16, 'a flat label'), (8, 152, 128, 32, 'a larger one')):
            check(f'{name}: {what} over the room keeps its color', same(old[0], new[0], x, y, w, h))
        names = [[(part(view, 160, 176, 96, 10) == (8, 24, 56)).all(2) for view in views] for views in (old, new)]
        check(f'{name}: the 2D layer keeps its pixels', all((a == b).all() for a, b in zip(*names)) and sum(map(np.sum, names[0])) > 20000)
        check(f'{name}: a pane of glass throws no shadow', same(old[GLASS], new[GLASS], 10, 60, 34, 70, by=2))
    check('Strong is darker than Soft', falls[STRONG][0] > falls[SOFT][0] * 1.3 and
          all((b - a).max() <= 1 for a, b in zip(pictures[SOFT], pictures[STRONG])), (falls[SOFT][0], falls[STRONG][0]))


def menu():
    """The menu lies on the lower panel, and the game stands still above it."""
    def choice():
        stored = re.search(rf'name="{digest}">([^<]*)<', shell(f'run-as {APP} cat shared_prefs/game_profiles.xml'))
        profile = scene.json.loads(scene.html.unescape(stored[1]))
        return {**profile['values'], **profile.get('overrides', {})}.get('shadows', OFF)

    def look():
        time.sleep(2)
        return part(capture(), 150, 128, 28, 22)  # the foot of the wall, which the lower panel leaves free

    def open_graphics():
        step(MENU)
        time.sleep(1)
        step(NEXT_TAB, NEXT_TAB, NEXT_TAB, DOWN, DOWN, DOWN)  # 3D resolution, Textures, Soft shadows

    def darker(new, old):
        return 1 - new.sum() / old.sum()

    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        digest = start('Studio', {}, two=True)
        open_graphics()
        old = look()
        step(RIGHT)
        soft = look()
        step(RIGHT)
        strong = look()
        check('two steps to the right are Strong, for this game', choice() == STRONG, choice())
        check('the picture behind the menu changes with every step', .01 < darker(soft, old) < darker(strong, old), (darker(soft, old), darker(strong, old)))
        step(UP, UP, UP, LEFT)
        check('Original is one press away and forgets nothing', darker(look(), old) < .005 and choice() == STRONG)
        step(RIGHT)
        check('and so is the way back', (look() == strong).all())
        step(DOWN, DOWN, DOWN, LEFT, LEFT)
        check('Off is the old picture', (look() == old).all() and choice() == OFF)
        step(RIGHT, RIGHT, BACK)
        check('it stays when the game goes on', (look() == strong).all())
        shell(f'am force-stop {APP}')
        time.sleep(1)
        shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Studio.nds')
        time.sleep(3)
        check('and after a restart', (look() == strong).all())

        # The software renderer has no shadows. Without a 3D resolution of its own, the game gets OpenGL for them.
        shell(f'am force-stop {APP}')
        settings = shell(f'run-as {APP} cat shared_prefs/{APP}_preferences.xml')
        software = re.sub(r'<string name="video_renderer">.*?</string>', '', settings)
        shell(f"run-as {APP} sh -c 'cat > shared_prefs/{APP}_preferences.xml'", input=software)
        start('Studio', {'scale3d': 0}, two=True)
        open_graphics()
        old = look()
        step(RIGHT, RIGHT)
        new = look()
        check('the choice also works for a game with the software renderer', darker(new, old) > .02, darker(new, old))
        step(LEFT, LEFT)
        check('and the way back leads there again', (look() == old).all())
    finally:
        shell('settings delete global overlay_display_devices')
        time.sleep(1)


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    scene.main({'shadows': shadows, 'menu': menu})
