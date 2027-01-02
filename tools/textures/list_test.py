"""Checks the Textures tab: the list of all 3D textures, and the pack that it saves.

Usage: python -B tools/textures/list_test.py <adb serial of a simulator> [list] [save] [film]
The simulator needs the app and the folder of the test scenes, see docs/TESTS.md. Needs ANDROID_HOME, NumPy and Pillow.
"""
import io
import json
import re
import sys
import time
import zipfile

import numpy as np
from PIL import Image

import scene_test as scene
from scene_test import APP, SCENES, SHARP, SMOOTH, adb, capture, press, shell, start

sys.path[:0] = [str(SCENES), str(SCENES.parent / 'packs'), str(SCENES.parent / 'menu')]
import gallery_art
import menu_test
import twinpack
from menu_test import L3, Screen, check, until

DOWNLOADS = '/storage/emulated/0/Download'
NAME = 'Prism Gallery textures'
FILM, PALETTE, VIEW, MOVE = scene.FILM, 99, scene.VIEW, scene.MOVE


def expected():
    """The ids of everything in Prism Gallery, with the entry of the art and the colors for each."""
    found = {}
    for t in gallery_art.build():
        kinds = len(t['images'])
        for kind in range(kinds):
            colors = t['palette'][len(t['palette']) // kinds * kind:][:len(t['palette']) // kinds]
            found[twinpack.identity(t['fmt'], t['w'], t['h'], t['texels'], colors, t['clear0'], t['aux'])] = t, colors
    return found


def decode(t, colors):
    """The texture as the DS shows it, in steps of 255 with alpha at the end."""
    data, rgb = np.frombuffer(t['texels'], np.uint8), lambda color: np.array([color >> shift & 31 for shift in (0, 5, 10)], float)
    palette = np.array([rgb(int(color)) for color in colors])
    alpha = np.full(t['w'] * t['h'], 31.)
    if t['fmt'] == 7:
        texels = np.frombuffer(t['texels'], '<u2').astype(int)
        result, alpha = np.stack([texels >> shift & 31 for shift in (0, 5, 10)], -1), (texels >> 15) * 31.
    elif t['fmt'] == 5:
        result, alpha = np.zeros((t['h'], t['w'], 3)), np.zeros((t['h'], t['w']))
        for block, word in enumerate(np.frombuffer(t['aux'], '<u2').astype(int)):
            first, mode = (word & 0x3FFF) * 2, word >> 14
            c = [palette[first + i] if first + i < len(palette) else np.zeros(3) for i in range(4)]
            half = {1: (c[0] + c[1]) / 2, 3: (c[0] * 5 + c[1] * 3) / 8}.get(mode, c[2])
            four = [c[0], c[1], half, (c[0] * 3 + c[1] * 5) / 8 if mode == 3 else c[3]]
            y, x = block // (t['w'] // 4) * 4, block % (t['w'] // 4) * 4
            for row in range(4):
                for column in range(4):
                    index = data[block * 4 + row] >> column * 2 & 3
                    result[y + row, x + column], alpha[y + row, x + column] = four[index], 0 if index == 3 and mode < 2 else 31
    else:
        if t['fmt'] == 1:
            index, alpha = data & 31, (data >> 5) * 4. + (data >> 6)
        elif t['fmt'] == 6:
            index, alpha = data & 7, (data >> 3) * 1.
        else:
            bits = {2: 2, 3: 4, 4: 8}[t['fmt']]
            index = np.stack([data >> shift & (1 << bits) - 1 for shift in range(0, 8, bits)], -1).reshape(-1)
            alpha[(index == 0) & t['clear0']] = 0
        result = palette[np.minimum(index, len(palette) - 1)]
    return np.concatenate([np.reshape(result, (t['h'], t['w'], 3)), np.reshape(alpha, (t['h'], t['w'], 1))], -1) * 255 / 31


def open_tab(wanted='Save as an HD pack'):
    press(L3)
    until(lambda: Screen().has('Close menu'))
    Screen().tap('Textures')
    return until(lambda: (screen := Screen()).has(wanted) and screen)


def close():
    press(L3)
    until(lambda: not Screen().has('Close menu'))


def count(screen):
    """How many textures there are, and how many of them are on the screens."""
    texts = [text for text, *_ in screen.nodes if text]
    find = lambda pattern: next((int(found[1]) for text in texts if (found := re.search(pattern, text))), 0)
    return find(r'(\d+) textures?$'), find(r'^(\d+) on screen now')


def listed():
    """The list has every texture of the scene, once for each set of colors."""
    ids = expected()
    start('Gallery', {}, wait=4)
    screen = open_tab()
    check('the tab opens', screen)
    check('the list has what the scene shows', count(screen) == (10, 10), count(screen))
    tiles = [text for text, *_ in screen.nodes if text and text.startswith('Texture ')]
    check('every texture has a tile', len(tiles) == 12, tiles)  # with the two large pictures of the chosen one
    names = set()
    for left, top, right, bottom in [box for text, _, box in screen.nodes if text and text.startswith('Texture ')][1:4]:
        shell(f'input tap {(left + right) // 2} {(top + bottom) // 2}')
        time.sleep(.5)
        names |= {text for text, *_ in Screen().nodes if text and re.match(r'f\d', text)}
    check('their names are those of a pack', len(names) == 3 and names <= set(ids), names - set(ids))
    close()
    press(PALETTE, 2)
    time.sleep(.5)
    check('other colors make another texture', (now := count(open_tab())) == (12, 10), now)
    # While the scene moves its textures, some of them are black for one frame, and the list looks at every third one.
    for _ in range(4):
        close()
        press(MOVE)
        time.sleep(1)
        if (now := count(open_tab())) == (12, 10):
            break
        close()
        start('Gallery', {}, wait=4)
        press(PALETTE, 2)
        time.sleep(.5)
        open_tab()
    check('but another place in memory does not', now == (12, 10), now)
    check('nothing is in the way of new ones', not Screen().has('New textures only come in'))
    Screen().tap('Graphics')
    Screen().tap('Picture: Original')
    Screen().tap('Textures')
    check('on Original, it says that no new ones come in', until(lambda: Screen().has('New textures only come in')))
    check('and keeps the list', count(Screen())[0] == 12)
    close()
    start('Horizon', {}, wait=4)  # it has no textures
    check('another game starts with an empty list', open_tab('Nothing yet.'))


def choose_file():
    """Android asks for a place and a name. The app has made up a good one."""
    Screen().tap('Save file')
    picker = until(lambda: (screen := Screen()).has('SAVE') and not screen.has('Save as an HD pack') and screen)
    check('Android asks where to save it, with a name for it', picker and picker.has(f'{NAME}.zip'))
    picker.tap('SAVE')


def image(pack, name):
    return np.asarray(Image.open(io.BytesIO(pack.read(name))).convert('RGBA')).astype(int)


def saved():
    """The file is an HD pack with everything four times as large, and the app takes it."""
    ids = expected()
    shell(f"rm -f {DOWNLOADS}/*textures*.zip")
    digest = start('Gallery', {}, wait=4)
    shell(f'run-as {APP} rm -rf files/packs')
    plain = capture()
    press(PALETTE, 2)
    open_tab()
    choose_file()
    check('the app says when it is done', until(lambda: Screen().has('12 textures saved. Import the file'), 20))
    pack = zipfile.ZipFile(io.BytesIO(adb('exec-out', f"cat '{DOWNLOADS}/{NAME}.zip'")))
    check('the zip is complete', pack.testzip() is None)
    files = {'pack.json', 'READ-ME.txt'} | {f'{folder}/{one}.png' for folder in ('textures', 'originals') for one in ids}
    check('it has an image and an original for everything', set(pack.namelist()) == files, set(pack.namelist()) ^ files)
    manifest = json.loads(pack.read('pack.json'))
    check('the pack is for this game', manifest['game']['sha256'] == digest and manifest['name'] == NAME, manifest['name'])
    check('it names them all', {t['id']: t['file'] for t in manifest['textures']} == {one: f'textures/{one}.png' for one in ids})
    for one, (t, colors) in ids.items():
        original, large, wanted = image(pack, f'originals/{one}.png'), image(pack, f'textures/{one}.png'), decode(t, colors)
        seen = wanted[..., 3] > 0
        check(f'{t["name"]}: the original has the size of the DS', original.shape == wanted.shape, original.shape)
        check(f'{t["name"]}: it is as clear', np.abs(original - wanted)[..., 3].max() <= 1, np.abs(original - wanted)[..., 3].max())
        check(f'{t["name"]}: it has the same colors', np.abs(original - wanted)[seen].max() <= 1, np.abs(original - wanted)[seen].max())
        check(f'{t["name"]}: the image is four times as large', large.shape[:2] == (4 * t['h'], 4 * t['w']), large.shape)
        # Edges are smooth now, so only the average has to fit.
        small = large.reshape(t['h'], 4, t['w'], 4, 4).mean((1, 3))
        far = np.abs((small - wanted)[..., :3] * wanted[..., 3:] / 255).mean()
        check(f'{t["name"]}: and shows the same', far < 12, far)

    Screen().tap('Packs')
    until(lambda: Screen().has('Choose file'))
    Screen().tap('Choose file')
    until(lambda: Screen().has(f'{NAME}.zip'))
    Screen().tap(f'{NAME}.zip')
    check('the app takes its own file', until(lambda: Screen().has(f'{NAME} is installed and in use'), 20))
    check('and shows it in the list of packs', Screen().has('12 textures'))
    close()
    press(97)  # back to the first frame
    time.sleep(3)
    packed = capture()
    start('Gallery', {'textures': SHARP}, wait=5)
    filtered = capture()
    # The filter leaves pictures alone that are drawn flat in their own size, like the fern. A pack does not.
    rest = np.ones(plain.shape[:2], bool)
    rest[104 * scene.SCALE:172 * scene.SCALE, :84 * scene.SCALE] = False
    # An image of a pack keeps all bits of its colors, and the DS rounds them down. That is a difference of up to 4.
    differ = lambda one, other, where: (np.abs(one - other).max(2) > 8)[where].mean()
    near, far = differ(packed, filtered, rest), differ(plain, filtered, rest)
    check('the game looks as if the filter draws its textures', near < .01 < far / 10, near, far)
    check('and the fern is smooth too', differ(plain, packed, ~rest) > .1, differ(plain, packed, ~rest))
    start('Gallery', {}, wait=1)
    shell(f"am force-stop {APP}; run-as {APP} rm -rf files/packs; rm -f '{DOWNLOADS}/{NAME}.zip'")


def film():
    """A film shows a new picture all the time, but it does not fill the list. All pictures of an eye that blinks are in it."""
    start('Studio', {}, wait=4)
    press(VIEW, 5)
    time.sleep(1)
    before = count(open_tab())[0]
    close()
    press(FILM)
    time.sleep(8)
    after = count(open_tab())[0]
    check('a film adds a few of its pictures', before < after <= before + 6, before, after)
    close()
    press(scene.RESET)
    press(VIEW)
    press(scene.BLINK)
    time.sleep(7)  # it blinks every 1.6 seconds, and each of its pictures stays for a fifteenth of a second
    blinked = count(open_tab())[0]
    check('an eye adds all of them', blinked == after + 3, after, blinked)


def main(parts):
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    every = {'list': listed, 'save': saved, 'film': film}
    for name in parts or every:
        every[name]()
    shell(f'am force-stop {APP}')
    print(f'{menu_test.passed} of {menu_test.passed + menu_test.failed} checks passed')
    sys.exit(menu_test.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    main(sys.argv[2:])
