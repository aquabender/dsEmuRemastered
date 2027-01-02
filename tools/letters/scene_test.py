"""Plays Prism Letters in the simulator and checks the letters that the app draws again, and what it must not touch.

Usage: python -B tools/letters/scene_test.py <adb serial of a simulator> [part ...]
Parts: look, looks, play, menu, rows, pack. All of them without a choice. Every part takes less than a minute.
Needs what tools/textures/scene_test.py needs, 260 dpi (adb shell wm density 260) and Pillow.
It refuses to run on a real device for the same reasons.
"""
import re
import sys
import tempfile
import time
import zipfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools' / folder) for folder in ('textures', 'menu', 'panel-test')]
import menu_test
import scene_test as scene
from scene_test import APP, BACK, DOWN, FOLDER, LEFT, MENU, NEXT_TAB, RIGHT, SCALE, UP, adb, capture, check, part, press, shell, step

NAMES = 'Original', 'Smooth', 'Remastered', 'Re-Game'
ORIGINAL, SMOOTH, REMASTERED, REGAME = range(4)
TEXT, PLAY, LIGHT, RESET, SWAP = 99, 100, 96, 97, 107  # Android key codes for DS Y, X, B and A, and for the other LCD
SOURCE = (ROOT / 'tools/panel-test/letters.c').read_text(encoding='utf-8')

# Areas in pixels of the DS. The first ones are on the lower LCD.
TITLE, PAPER, DARK, THIN, NUMBER, BUTTONS = (0, 0, 256, 34), (8, 34, 240, 22), (8, 57, 240, 20), (8, 79, 240, 50), (8, 131, 240, 13), (0, 148, 256, 38)
LINES = {'soft letters on paper': PAPER, 'soft letters on dark': DARK, 'thin letters and those with a shadow': THIN, 'the number and its line': NUMBER}
DIGITS = 207, 132, 42, 11
NAME, SPEECH = (18, 108, 70, 15), (11, 125, 233, 58)


def written(only=None):
    """How many letters of each font are on the screens, and how many each text of the box has. Counts all signs or only some."""
    def count(text):
        return sum(only is None or sign in only for sign in re.sub(r'\\n|\s', '', text))

    lines = {font: 0 for font in ('thin', 'soft', 'shadowed')}
    for font, text in re.findall(r'print\((?:HUD|LCD),&(\w+),[^"\n]*"([^"]*)"', SOURCE):
        lines[font] += count(text)
    buttons = re.search(r'buttons\[4\] = \{(.*?)\}', SOURCE)[1]
    lines['thin'] += count(buttons.replace('"', '').replace(',', '')) + count('00000')  # the number
    texts = [count(text) for text in re.findall(r'"([^"]*)"', re.search(r'talk\[\] = \{(.*?)\};', SOURCE, re.S)[1])]
    return lines, texts


def start(style, wait=4, rom='Letters', **more):
    values = {'letters': style, 'touchFilter': 1, **more.pop('values', {})}
    return scene.start(rom, values, wait=wait, **more)


def both(style, **more):
    """The upper and the lower LCD."""
    start(style, **more)
    upper = capture()
    step(SWAP)
    time.sleep(.8)
    return upper, capture()


def squares(picture):
    """The same picture as the DS has it, and which of its pixels show more than one color."""
    lines, across = picture.shape[0] // SCALE, picture.shape[1] // SCALE
    cells = picture.reshape(lines, SCALE, across, SCALE, 3)
    return cells.mean((1, 3)), (cells.max((1, 3)) - cells.min((1, 3))).max(2) > 8


def around(marks):
    """Marks every pixel that touches a marked one."""
    wide = np.pad(marks, 1)
    return np.logical_or.reduce([np.roll(wide, (y, x), (0, 1)) for y in (-1, 0, 1) for x in (-1, 0, 1)])[1:-1, 1:-1]


def strays(picture, done, empty):
    """How wide and high the part is that looks neither like the finished text nor like the empty box, in pixels of the DS."""
    strange = (np.abs(picture - done).max(2) > 2) & (np.abs(picture - empty).max(2) > 2)
    return tuple(int(np.ptp(np.flatnonzero(strange.any(side)))) // SCALE + 1 if strange.any() else 0 for side in (0, 1))


def summary():
    """What the end of the Graphics tab says about the letters: those of the app and those of a pack."""
    step(MENU)
    time.sleep(1)
    step(NEXT_TAB, NEXT_TAB, NEXT_TAB)
    shell('input swipe 250 950 250 250 200; input swipe 250 950 250 250 200')
    time.sleep(.8)
    text = '\n'.join(name for name, _, _ in menu_test.Screen().nodes if name)
    step(BACK)
    time.sleep(.6)
    own, pack = re.search(rf'(?:{"|".join(NAMES)}) letters: (\d+) on the screens', text), re.search(r'textures replaced, (\d+) letters', text)
    return int(own[1]) if own else 0, int(pack[1]) if pack else 0


def only_letters(before, after, least, most):
    """Both LCDs in two looks: the letters change and have so many times the ink of the game, and nothing else changes.
    The result says for each group of lines which part of the ink is somewhere else."""
    (old_upper, old), (upper, new), moved = before, after, {}
    check('the title is only a picture and keeps its pixels', (part(old, *TITLE) == part(new, *TITLE)).all())
    for name, area in LINES.items():
        (before, _), (after, mixed) = squares(part(old, *area)), squares(part(new, *area))
        # Every line of an area has one color where no letter is.
        paper = before[:, :1]
        ink = np.abs(before - paper).max(2) > 4
        touched = np.abs(after - before).max(2) > 2
        check(f'{name}: many pixels have a border inside now', mixed[ink].mean() > .3, mixed[ink].mean())
        # The letters can have a stroke beside the one of the game, and a shadow lies one pixel further.
        near = around(around(around(ink)))
        check(f'{name}: only letters change', not (touched & ~near).any(), (touched & ~near).sum())
        amounts = [np.abs((picture - paper).sum()) for picture in (before, after)]
        check(f'{name}: they are as bold as they should be', least < amounts[1] / amounts[0] < most, amounts[1] / amounts[0])
        moved[name] = np.abs(after - before).sum() / 2 / np.abs(before - paper).sum()
    frames = np.ones((192, 256), bool)
    for x, y, w, h in (*LINES.values(), BUTTONS):
        frames[y:y + h, x:x + w] = False
    check('nothing changes beside the lines', not (np.abs(squares(new)[0] - squares(old)[0]).max(2) > 0)[frames].any())

    changed = np.abs(squares(upper)[0] - squares(old_upper)[0]).max(2) > 2
    for x, y, w, h in (NAME, SPEECH):
        check('the letters over the 3D world change too', changed[y:y + h, x:x + w].mean() > .05, changed[y:y + h, x:x + w].mean())
        changed[y:y + h, x:x + w] = False
    check('and the 3D world does not', not changed.any(), changed.sum())
    return moved


def look():
    plain, smooth = both(ORIGINAL), both(SMOOTH)
    fonts, texts = written()
    said = summary()[0]
    check('every letter on both screens is drawn again', said == sum(fonts.values()) + texts[0], (said, fonts, texts))
    check('Original shows the squares of the DS', not squares(plain[1])[1].any())
    for name, moved in only_letters(plain, smooth, .92, 1.03).items():
        # The strokes of the typeface lie a little beside those of the game. Letters drawn from their pixels stay closer.
        least = .09 if 'soft' in name else .185
        check(f'{name}: they come from the typeface', least < moved < least * 1.7, moved)

    # The choice needs more pixels than the DS has.
    plain, choice = (both(style, values={'scale3d': 1}) for style in (ORIGINAL, SMOOTH))
    check('at 1x nothing changes at all', all((a == b).all() for a, b in zip(plain, choice)))


def looks():
    """Remastered and Re-Game have the letters of the app, and only their strokes are different."""
    fonts, texts = written()
    plain, seen = both(ORIGINAL), [both(SMOOTH)]
    for style, least, most in ((REMASTERED, .9, 2), (REGAME, .8, 1.1)):
        seen.append(both(style))
        said = summary()
        check(f'{NAMES[style]}: every letter on both screens is drawn again', said == (sum(fonts.values()) + texts[0], 0), (said, fonts, texts))
        only_letters(plain, seen[-1], least, most)
        for other, picture in enumerate(seen[:-1]):
            check(f'{NAMES[style]} is not {NAMES[other + 1]}', all((a != b).any() for a, b in zip(picture, seen[-1])))


def play():
    _, texts = written()
    still = both(SMOOTH)[1]
    whole = sum(written()[0].values())
    dimmed = {}
    for name in ('darker', 'brighter'):
        press(LIGHT, wait=.8)
        dimmed[name] = capture()
    check('letters stay smooth when the screen gets darker', np.abs(dimmed['darker'] - still * 9 / 16).max() < 9, np.abs(dimmed['darker'] - still * 9 / 16).max())
    check('and brighter', np.abs(dimmed['brighter'] - (still + (255 - still) * 7 / 16)).max() < 9, np.abs(dimmed['brighter'] - (still + (255 - still) * 7 / 16)).max())
    press(LIGHT, wait=.8)
    check('and afterwards they are the same', (capture() == still).all())

    press(PLAY)
    time.sleep(.5)
    frames = [capture() for _ in range(10)]
    digits = [part(frame, *DIGITS) for frame in frames]
    check('a number that runs is smooth in every picture', all(squares(area)[1].sum() > 25 for area in digits), [squares(area)[1].sum() for area in digits])
    check('and it runs', all((a != b).any() for a, b in zip(digits, digits[1:])))
    x, y, w, h = (side * SCALE for side in DIGITS)
    for frame in (*frames, still):
        frame[y:y + h, x:x + w] = 0
    check('the other letters stay still', all((frame == still).all() for frame in frames))
    press(PLAY)

    step(SWAP)
    for text in (1, 2):
        press(TEXT, wait=0)
        typing = [part(capture(), *SPEECH).astype(int) for _ in range(4)]
        time.sleep(2)
        done = part(capture(), *SPEECH).astype(int)
        check(f'text {text + 1} is smooth', scene.clean(done), scene.slanted(done))
        # The letters are dark, so the brightest color of a pixel is that of the box. The letter that came last may have its old look for a moment.
        sizes = [strays(area, done, np.maximum.reduce([*typing, done])) for area in typing[1:]]
        check(f'text {text + 1}: what the game has written so far looks as it does at the end', all(w <= 12 and h <= 16 for w, h in sizes), sizes)
        check(f'text {text + 1}: and it was still writing', any((area != done).any() for area in typing[1:]))
        said = summary()[0]
        check(f'text {text + 1}: every letter is drawn again', said == whole + texts[text], (said, whole + texts[text]))
    press(RESET)
    time.sleep(2.5)
    check('and so is the first one after a restart of the scene', summary()[0] == whole + texts[0])


def menu():
    """The menu lies on the lower panel, and the game stands still above it."""
    def choice():
        stored = re.search(rf'name="{digest}">([^<]*)<', shell(f'run-as {APP} cat shared_prefs/game_profiles.xml'))
        profile = scene.json.loads(scene.html.unescape(stored[1]))
        return {**profile['values'], **profile.get('overrides', {})}.get('letters', ORIGINAL)

    def look():
        time.sleep(1.2)
        return part(capture(), 90, 125, 150, 58)  # what the lower panel leaves free of the box

    def settled():
        # The app finds out how to draw a letter when it first needs it, so the last ones can come a moment later.
        new = look()
        for _ in range(5):
            before, new = new, look()
            if (before == new).all():
                break
        return new

    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        digest = scene.start('Letters', {}, two=True, wait=4)
        step(MENU)
        time.sleep(1)
        step(NEXT_TAB, NEXT_TAB, NEXT_TAB, DOWN, DOWN, DOWN)  # Graphics: 3D resolution, Textures, Letters
        old = look()
        step(RIGHT)
        new = settled()
        check('one step to the right is Smooth, for this game', choice() == SMOOTH, choice())
        check('the picture behind the menu changes', scene.slanted(new) > scene.slanted(old) + .1, (scene.slanted(old), scene.slanted(new)))
        seen = [old, new]
        for style in (REMASTERED, REGAME):
            step(RIGHT)
            seen.append(settled())
            check(f'one more step is {NAMES[style]}, and the picture changes again', choice() == style and all((seen[-1] != other).any() for other in seen[:-1]), choice())
        step(LEFT, LEFT)
        check('and Smooth looks as before', (settled() == new).all() and choice() == SMOOTH, choice())
        step(UP, UP, UP, LEFT)
        check('Original is one press away and forgets nothing', not squares(look())[1].any() and choice() == SMOOTH, choice())
        step(RIGHT)
        check('and so is the way back', (look() == new).all())
        step(DOWN, DOWN, DOWN, LEFT)
        check('Letters: Original is the old picture', (look() == old).all() and choice() == ORIGINAL)
        step(RIGHT, BACK)
        check('it stays when the game goes on', (look() == new).all())
        shell(f'am force-stop {APP}')
        time.sleep(1)
        shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Letters.nds')
        time.sleep(4)
        check('and after a restart', (look() == new).all())
    finally:
        shell('settings delete global overlay_display_devices')
        time.sleep(1)


def rows():
    """What the menu says about the letters of a game, before and after the app has read its file."""
    def says(*texts):
        step(MENU)
        time.sleep(1)
        step(NEXT_TAB, NEXT_TAB, NEXT_TAB)
        time.sleep(.5)
        screen = menu_test.Screen()
        return screen.has('Letters', *texts)

    shell(f'am force-stop {APP}; run-as {APP} rm -f shared_prefs/game_facts.xml')
    digest = start(ORIGINAL, rom='Letters')
    check('a game with a font has the choice', says('Smooth has no stairs', *NAMES))
    known = shell(f'run-as {APP} cat shared_prefs/game_facts.xml')
    check('the app remembers how many letters it can draw', re.search(rf'"letters:{digest}" value="\d\d+"', known), known)
    digest = start(SMOOTH, rom='Studio')
    check('a game without one says so', says('They stay as they are, because the app cannot read them'))
    check('and that is remembered too', f'"letters:{digest}" value="0"' in shell(f'run-as {APP} cat shared_prefs/game_facts.xml'))


def pack():
    """A pack with the letters of one of the fonts. They come first, and the app draws the others."""
    import gallery_art
    rom = (scene.SCENES / 'Letters.nds').read_bytes()
    plain = {style: both(style) for style in (ORIGINAL, SMOOTH)}
    fonts, texts = written()
    with tempfile.TemporaryDirectory() as folder:
        made = gallery_art.build_pack([], rom, Path(folder, 'pack.zip'))
        name, signs = made['id'], {glyph['char'] for glyph in made['fonts'][0]['glyphs']}
        with zipfile.ZipFile(Path(folder, 'pack.zip')) as zipped:
            zipped.extractall(Path(folder, 'files'))
        adb('push', str(Path(folder, 'files')), '/data/local/tmp/pack')
    place = f'files/packs/{scene.hashlib.sha256(rom).hexdigest()}'
    shell(f"run-as {APP} sh -c 'rm -rf {place}; mkdir -p {place}; cp -r /data/local/tmp/pack {place}/{name}'; rm -r /data/local/tmp/pack")
    packed, said = {}, {}
    for style in (ORIGINAL, SMOOTH):
        packed[style] = both(style, pack=name)
        said[style] = summary()
    # The font of the pack also fits the letters with a shadow. It leaves out one sign.
    own = written(signs)[0]['thin'] + written(signs)[0]['shadowed']
    check('the pack draws the letters of its font', said[ORIGINAL] == (0, own), (said, own))
    check('and the app only the others', said[SMOOTH] == (sum(fonts.values()) + texts[0] - own, own), (said, own))
    lower = {'pack': packed[SMOOTH][1], 'pack alone': packed[ORIGINAL][1], 'app alone': plain[SMOOTH][1]}
    same = lambda a, b, area: (part(lower[a], *area) == part(lower[b], *area)).all()
    check('the letters of the pack look the same with and without those of the app', same('pack', 'pack alone', NUMBER) and same('pack', 'pack alone', BUTTONS))
    check('they are not those of the app', not same('pack', 'app alone', NUMBER))
    check('and the other way around', same('pack', 'app alone', PAPER) and same('pack', 'app alone', DARK) and not same('pack', 'pack alone', PAPER))
    shell(f'am force-stop {APP}; run-as {APP} rm -rf {place}')


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    scene.main({'look': look, 'looks': looks, 'play': play, 'menu': menu, 'rows': rows, 'pack': pack})
