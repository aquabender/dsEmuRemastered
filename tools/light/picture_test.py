"""Plays Prism Studio and other scenes in the simulator and checks what the light changes, and what it must not touch.

Usage: python -B tools/light/picture_test.py <adb serial of a simulator> [part ...]
Parts: shadows, rim, sun, places, others, menu. All of them without a choice. Every part takes about a minute.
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
BOTH = 109  # Select in the island scene


def drop(old, new, x, y, w, h):
    """How much darker an area in pixels of the DS is now, from 0 to 1, for every column of the display."""
    return 1 - part(new, x, y, w, h).sum(axis=(0, 2)) / part(old, x, y, w, h).sum(axis=(0, 2))


def same(old, new, *area, by=0):
    return np.abs(part(old, *area) - part(new, *area)).max() <= by


def take(field):
    """All views of the scene with a kind of light off, on Soft and on Strong."""
    pictures = {}
    for strength in (OFF, SOFT, STRONG):
        start('Studio', {field: strength})
        pictures[strength] = [capture()]
        for _ in scene.VIEWS[1:]:
            press(VIEW)
            time.sleep(.4)
            pictures[strength].append(capture())
    return pictures


def check_the_rest(name, old, new):
    """What no light may touch."""
    check(f'{name}: the sky keeps its color', same(old[0], new[0], 100, 0, 150, 18))
    for x, y, w, h, what in ((9, 9, 62, 14, 'a flat label'), (10, 154, 124, 28, 'a larger one')):
        check(f'{name}: {what} over the room keeps its color', same(old[0], new[0], x, y, w, h))
    names = [[(part(view, 160, 176, 96, 10) == (8, 24, 56)).all(2) for view in views] for views in (old, new)]
    check(f'{name}: the 2D layer keeps its pixels', all((a == b).all() for a, b in zip(*names)) and sum(map(np.sum, names[0])) > 20000)


def shadows():
    pictures = take('shadows')
    old = pictures[OFF]
    falls = {}
    for strength, name in ((SOFT, 'Soft'), (STRONG, 'Strong')):
        new = pictures[strength]
        check(f'{name} makes nothing brighter', all((b - a).max() <= 1 for a, b in zip(old, new)), [(b - a).max() for a, b in zip(old, new)])
        # The left and the back wall meet at column 32. The pictures on the wall begin further down.
        fall = falls[strength] = drop(old[0], new[0], 33, 42, 27, 5).reshape(-1, 5).mean(1)
        check(f'{name}: the corner of the room is darker', fall[0] > .08, fall.round(3))
        check(f'{name}: it gets lighter with every step away from it', (np.diff(fall) < .01).all(), fall.round(3))
        check(f'{name}: and it ends', np.abs(fall[15:]).max() < .01, fall.round(3))
        # Where the back wall meets the floor.
        foot = 1 - part(new[0], 165, 130, 13, 15).sum(axis=(1, 2)) / part(old[0], 165, 130, 13, 15).sum(axis=(1, 2))
        check(f'{name}: so is the foot of the wall', foot[-1] > .08 and foot[-1] > foot[0] + .05, foot[::5].round(3))
        # No corner turns black, and a thin picture on the wall does not get a thick border.
        check(f'{name}: there is always some light left', all((b >= a * (.44 if strength == SOFT else .14) - 1).all() for a, b in zip(old, new)))
        check(f'{name}: an even wall keeps its color', same(old[0], new[0], 2, 50, 12, 30))
        check(f'{name}: the edge of the picture is no corner', same(old[0], new[0], 252, 166, 4, 24) and same(old[0], new[0], 134, 188, 22, 4))
        check(f'{name}: a pane of glass throws no shadow', same(old[GLASS], new[GLASS], 10, 60, 34, 70, by=2))
        check_the_rest(name, old, new)
    check('Strong is darker than Soft', falls[STRONG][0] > falls[SOFT][0] * 1.3 and
          all((b - a).max() <= 1 for a, b in zip(pictures[SOFT], pictures[STRONG])), (falls[SOFT][0], falls[STRONG][0]))


def rim():
    pictures = take('rim')
    old = pictures[OFF]
    # The crate and the tree in front of the wall, where the light comes from: above and a little from the left.
    edges = {'the crate': (190, 130, 20, 4), 'the tree': (50, 96, 24, 4), 'the ball': (130, 146, 12, 6), 'the column': (206, 60, 2, 40)}
    more = {}
    for strength, name in ((SOFT, 'Soft'), (STRONG, 'Strong')):
        new = pictures[strength]
        check(f'{name} makes nothing darker', all((b - a).min() >= -1 for a, b in zip(old, new)), [(b - a).min() for a, b in zip(old, new)])
        more[strength] = {what: (part(new[0], *area) - part(old[0], *area)).max() for what, area in edges.items()}
        check(f'{name}: the upper edges are brighter', min(more[strength].values()) >= 10, more[strength])
        lit = [((b - a).max(2) > 4).mean() for a, b in zip(old, new)]
        check(f'{name}: but only the edges', .002 < lit[0] < .05 and max(lit) < .05, np.round(lit, 4))
        for x, y, w, h, what in ((2, 50, 12, 30, 'an even wall'), (240, 184, 12, 6, 'the floor'), (218, 150, 10, 16, 'the side of the crate that faces right'), (140, 60, 20, 20, 'a picture')):
            check(f'{name}: {what} keeps its color', same(old[0], new[0], x, y, w, h))
        check_the_rest(name, old, new)
    check('Strong is brighter than Soft', all(more[STRONG][what] > more[SOFT][what] * 1.4 for what in edges), more)


def sun():
    pictures = take('sun')
    old = pictures[OFF]
    for strength, name, dark in ((SOFT, 'Soft', .35), (STRONG, 'Strong', .55)):
        new = pictures[strength]
        check(f'{name} makes nothing brighter', all((b - a).max() <= 1 for a, b in zip(old, new)), [(b - a).max() for a, b in zip(old, new)])
        for x, y, w, h, what in ((236, 164, 6, 4, 'the crate throws a shadow on the floor'), (36, 100, 3, 20, 'the left wall throws one on the back wall')):
            fall = drop(old[0], new[0], x, y, w, h).mean()
            check(f'{name}: {what}', abs(fall - dark) < .03, fall)
        # The light comes over the left shoulder. The shadow of the glass on the wall only has the lines of its frame.
        line, inside = drop(old[0], new[0], 121, 130, 28, 12).max(), drop(old[0], new[0], 125, 129, 4, 3).max()
        check(f'{name}: the frame of the glass throws one, but not the glass', line > dark * .2 and inside < .02, (line, inside))
        for x, y, w, h, what in ((240, 184, 12, 6, 'the floor in the sun'), (180, 80, 10, 14, 'the wall in the sun'), (2, 50, 12, 30, 'the wall that faces away from it'),
                                 (218, 150, 10, 16, 'the side of the crate that faces away from it'), (140, 60, 20, 20, 'a picture')):
            check(f'{name}: {what} keeps its color', same(old[0], new[0], x, y, w, h))
        check_the_rest(name, old, new)
    # The scene shows the same frame again and again, so the sun must not move either.
    start('Studio', {'sun': STRONG})
    frames = [capture() for _ in range(6)]
    check('nothing flickers', all((frame == frames[0]).all() for frame in frames))
    start('Studio', {'shadows': SOFT, 'rim': SOFT, 'sun': SOFT, 'textures': 1})
    together = capture()
    check('all of it works together', drop(old[0], together, 236, 164, 6, 4).mean() > .2 and (part(together, 178, 129, 18, 5) - part(old[0], 178, 129, 18, 5)).max() > 10)


def places():
    """What a game can have at the end of its world: a sky, a horizon, closed walls, or a floor that gets dark."""
    def look(rom, values, times=0):
        start(rom, values)
        press(VIEW if rom == 'Studio' else scene.FILM, times)
        time.sleep(.5)
        return capture()

    def like(picture, column):
        """Where a row has the same color as in one column of the DS. The sky and the water only change from row to row."""
        return (picture == picture[:, column * scene.SCALE][:, None]).all(2)

    everything = {'shadows': STRONG, 'rim': STRONG, 'sun': STRONG}
    old, new = look('Road', {}), look('Road', everything)
    sky = like(old, 157)[:75 * scene.SCALE]
    change = np.abs(new - old)[:75 * scene.SCALE][sky]
    check('a sky far behind everything keeps its color', sky.mean() > .4 and change.max() <= 8 and (change > 2).mean() < .001, (sky.mean(), change.max(), (change > 2).mean()))
    check('while the trees throw shadows on the ground', drop(old, new, 150, 137, 12, 3).mean() > .45, drop(old, new, 150, 137, 12, 3).mean())

    old, new = (look('Isle', {'large': 1, **values}, 1) for values in ({}, everything))
    water = like(old, 108)[114 * scene.SCALE:126 * scene.SCALE]
    more = (new - old)[114 * scene.SCALE:126 * scene.SCALE][water]
    check('the horizon gets no line of light', water.mean() > .1 and more.max() <= 2, (water.mean(), more.max()))
    # One half of each tree stands a little in front of the other one, nearly in line with the sun.
    shade = part(new, 14, 80, 1, 40).sum(axis=(1, 2)) / part(old, 14, 80, 1, 40).sum(axis=(1, 2))
    check('a shadow on a surface that is nearly in line with the sun has no stripes', shade.max() < .8 and np.abs(np.diff(shade)).max() < .02, (shade.max(), np.abs(np.diff(shade)).max()))

    # Every wall of this room has two sides, so the sun would never get in.
    old, new = look('Gallery', {}), look('Gallery', {'sun': STRONG})
    check('a closed room does not get darker as a whole', 1 - new.sum() / old.sum() < .03, 1 - new.sum() / old.sum())
    check('but the things in it throw shadows', drop(old, new, 102, 174, 8, 3).mean() > .1, drop(old, new, 102, 174, 8, 3).mean())

    old, new = (look('Studio', values, len(scene.VIEWS) - 1) for values in ({}, {'rim': STRONG}))
    light = [(part(new, x, y, w, h) - part(old, x, y, w, h)).max() for x, y, w, h in ((66, 134, 16, 6), (26, 160, 14, 6))]
    check('a floor that ends in the dark has a bright edge, but not in the dark', light[0] > 40 and light[1] <= 20, light)


def others():
    """The light together with a wide picture, with 3D on both LCDs and with the images of an HD pack."""
    side = 43  # so many more pixels of the DS on both sides are 16:9

    def look(values):
        start('Isle', {'large': 1, **values})
        return capture(side)

    everything = {'shadows': STRONG, 'rim': STRONG, 'sun': STRONG}
    lit, wide, both = look(everything), look({'widescreen': 3}), look({'widescreen': 3, **everything})
    # Without the last pixels, because the light does not know what goes on behind the border of a picture.
    middle = np.abs(part(lit, side + 16, 0, 224, 192) - part(both, side + 16, 0, 224, 192)).max(2)
    check('the middle of a wide picture gets the same light', (middle > 12).mean() < .005, ((middle > 12).mean(), middle.max()))
    for x, name in ((0, 'left'), (side + 256, 'right')):
        dark = (part(both, x, 0, side, 192).sum(2) < part(wide, x, 0, side, 192).sum(2) * .6).mean()
        check(f'its {name} side has shadows too', .01 < dark < .3, dark)

    # Each LCD gets a new picture every other frame. In between, it shows the last one again as the DS has kept it.
    for large, lcd in ((1, 'lower'), (0, 'upper')):
        start('Isle', {'large': large, **everything})
        press(BOTH)
        time.sleep(1.5)
        kinds = []
        for _ in range(16):
            shot = capture()
            if not any(np.abs(shot - kind).max() <= 2 for kind in kinds):
                kinds.append(shot)
        check(f'with 3D on both LCDs, the light on the {lcd} one stands still', len(kinds) == 2, len(kinds))
        coarse = [kind.reshape(48, 20, 64, 20, 3).mean((1, 3)) for kind in kinds]
        check('and what the DS keeps has the same light', np.abs(coarse[0] - coarse[-1]).mean() < 3.5, np.abs(coarse[0] - coarse[-1]).mean())

    folder, name = scene.install_pack()
    pictures = {}
    for pack in (None, name):
        for values in ({}, {'shadows': STRONG, 'sun': STRONG}):
            start('Gallery', values, pack, wait=4)
            pictures[pack, len(values)] = capture().sum(2)
    clear = np.minimum(pictures[None, 0], pictures[name, 0]) > 120
    check('the images of a pack show up under the light', (np.abs(pictures[None, 2] - pictures[name, 2]) > 48).mean() > .05)
    apart = np.abs(pictures[None, 2] / np.maximum(pictures[None, 0], 1) - pictures[name, 2] / np.maximum(pictures[name, 0], 1))[clear]
    check('and get the same shadows as those of the game', clear.mean() > .5 and (apart > .1).mean() < .02, (clear.mean(), (apart > .1).mean()))
    shell(f'am force-stop {APP}; run-as {APP} rm -rf {folder}')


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
    scene.main({'shadows': shadows, 'rim': rim, 'sun': sun, 'places': places, 'others': others, 'menu': menu})
