"""Checks how both screens share one panel, and the menu beside the game, in the simulator.

Usage: python -B tools/menu/one_panel_test.py <adb serial of a simulator> [places] [corners] [touch] [edges] [cross] [swap] [sticks]
       [menu] [look] [speed] [away] [wide] [upright] [both] [switch] [stuck] [endless] [library]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 with 260 dpi
(adb shell "wm size 1920x1080; wm density 260"). It plays the panel test and replaces the game profiles
and the panel settings in the app, so it refuses to run on a real device. Each part takes about a minute.
The parts "stuck" and "endless" need JAVA_HOME too, for the debugger of the JDK.
"""
import hashlib
import html
import json
import os
import re
import subprocess
import sys
import threading
import time
from contextlib import contextmanager
from pathlib import Path

import menu_test as m
from menu_test import A, B, DOWN, L1, L3, LEFT, R1, RIGHT, UP, Screen, adb, check, press, shell, until

R3 = 107
# The scene fills its screens with the first two colors, draws in white where the pen is, and has a yellow cursor for the cross.
TOP = TOUCH = WHITE = YELLOW = None  # read_colors() finds them, because each graphics driver rounds them in its own way
LARGE, STACKED, BESIDE = 0, 1, 2
NW, NE, SW, SE = range(4)


def picture():
    return Picture(m.adb('exec-out', 'screencap'))


class Picture:
    """The whole display. Boxes are left, top, right and bottom."""

    def __init__(self, raw):
        self.width, self.height = (int.from_bytes(raw[at:at + 4], 'little') for at in (0, 4))
        self.row = self.width * 4
        self.pixels = raw[len(raw) - self.row * self.height:]

    def at(self, x, y):
        return self.pixels[y * self.row + x * 4:][:3]

    def box(self, color, inside=None):
        """The smallest box around everything of one color."""
        left, top, right, bottom = inside or (0, 0, self.width, self.height)
        found = []
        for y in range(top, bottom):
            line = self.pixels[y * self.row + left * 4:y * self.row + right * 4]
            first = line.find(color)
            while first % 4 and first >= 0:
                first = line.find(color, first + 1)
            if first < 0:
                continue
            last = line.rfind(color)
            while last % 4:
                last = line.rfind(color, 0, last + 3)
            found.append((first // 4, last // 4, y))
        return found and (left + min(row[0] for row in found), found[0][2], left + max(row[1] for row in found) + 1, found[-1][2] + 1)

    def part(self, box):
        left, top, right, bottom = box
        return b''.join(self.pixels[y * self.row + left * 4:y * self.row + right * 4] for y in range(top, bottom))

    def screens(self):
        """Where the top screen and the touch screen are."""
        return self.box(TOP), self.box(TOUCH)


class Game:
    def __init__(self, name):
        self.name, self.file = name, m.ROM.with_name(f'{name}.nds')
        data = self.file.read_bytes()
        self.digest = hashlib.sha256(data).hexdigest()
        self.key = {'code': data[12:16].decode(), 'region': chr(data[15]), 'revision': data[0x1e], 'sha256': self.digest}


PANELS, ISLE = Game('Twinleaf'), Game('Isle')


def near(one, other, far=1):
    return bool(one) and bool(other) and all(abs(a - b) <= far for a, b in zip(one, other))


def play(kind=STACKED, small=2, corner=NE, gap=0, more='', game=PANELS, **values):
    shell(f'am force-stop {m.APP}; rm -f {m.SAVES}/{game.name}.ml9')
    m.write('thor_dual', '<boolean name="enabled" value="true" /><boolean name="oled" value="false" />'
            f'<int name="oneKind" value="{kind}" /><int name="oneSmall" value="{small}" /><int name="oneCorner" value="{corner}" />'
            f'<int name="oneGap" value="{gap}" />{more}')
    text = json.dumps({'version': 2, 'game': game.key, 'values': values})
    m.write('game_profiles', f'<string name="{game.digest}">{html.escape(text)}</string>')
    start(game)


def prefer(key, value):
    """Changes one of the settings for all games."""
    file = f'shared_prefs/{m.APP}_preferences.xml'
    shell(f'am force-stop {m.APP}')
    known = shell(f'run-as {m.APP} cat {file}')
    others = re.sub(rf'\s*<string name="{key}">[^<]*</string>', '', known)
    shell(f"run-as {m.APP} sh -c 'cat > {file}'", input=others.replace('</map>', f'<string name="{key}">{value}</string>\n</map>'))


def start(game=PANELS):
    shell(f'am start -W -a {m.APP}.LAUNCH_ROM -n {m.APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {m.FOLDER}/{game.name}.nds')
    if game is PANELS and TOP:
        until(lambda: picture().box(TOP), 12)
        time.sleep(.6)
    else:
        time.sleep(3)


def read_colors():
    global TOP, TOUCH, WHITE, YELLOW
    play()
    seen = picture()
    TOP, TOUCH, YELLOW = (seen.at(*place) + b'\xff' for place in ((640, 270), (640, 700), (960, 270)))
    WHITE = YELLOW[:1] * 3 + b'\xff'
    if len({TOP, TOUCH, YELLOW}) < 3 or YELLOW[2] > 60 or YELLOW[0] < 200:
        sys.exit(f'The scene does not look as expected: {TOP}, {TOUCH}, {YELLOW}')


def profile():
    text = json.loads(m.stored('game_profiles', PANELS.digest) or '{}')
    return {**text.get('values', {}), **text.get('overrides', {})}


def one(name):
    return m.stored('thor_dual', name)


def compare(*cases):
    for name, choice, top, touch in cases:
        play(**choice)
        seen = picture().screens()
        check(f'places: {name}', near(seen[0], top) and (near(seen[1], touch) if touch else not seen[1]), seen, (top, touch))


def places():
    """Two screens on 1920x1080, where the boxes are easy to work out by hand."""
    compare(
        ('stacked', {}, (600, 0, 1320, 540), (600, 540, 1320, 1080)),
        ('stacked with a gap of half a screen', {'gap': 96}, (672, 0, 1248, 432), (672, 648, 1248, 1080)),
        ('stacked, touch screen above', {'layout': 1}, (600, 540, 1320, 1080), (600, 0, 1320, 540)),
        ('side by side', {'kind': BESIDE}, (0, 180, 960, 900), (960, 180, 1920, 900)),
        ('a quarter turn to the right', {'turn': 1}, (960, 0, 1770, 1080), (150, 0, 960, 1080)),
        ('upside down', {'turn': 2}, (600, 540, 1320, 1080), (600, 0, 1320, 540)),
        ('held like a book', {'turn': 3}, (150, 0, 960, 1080), (960, 0, 1770, 1080)),
    )


def corners():
    """One large screen. It is in the middle of what the small one leaves."""
    compare(
        ('one large, small one at the upper right', {'kind': LARGE}, (0, 0, 1440, 1080), (1440, 0, 1920, 360)),
        ('one large, small one at the lower left', {'kind': LARGE, 'corner': SW}, (480, 0, 1920, 1080), (0, 720, 480, 1080)),
        ('one large touch screen', {'kind': LARGE, 'corner': SW, 'large': 1}, (0, 720, 480, 1080), (480, 0, 1920, 1080)),
        ('one large, small one of size S', {'kind': LARGE, 'small': 1}, (60, 0, 1500, 1080), (1560, 0, 1920, 270)),
        ('one large, small one of size L lies over it', {'kind': LARGE, 'small': 3}, (0, 0, 1440, 1080), (1200, 0, 1920, 540)),
        ('one large and nothing else', {'kind': LARGE, 'small': 0}, (240, 0, 1680, 1080), None),
        ('one large, held like a book', {'kind': LARGE, 'turn': 3}, (420, 0, 1230, 1080), (1650, 0, 1920, 360)),
    )


def spot(box, turn, x, y):
    """Where a pixel of the DS is on the panel, if its screen fills this box."""
    left, top, right, bottom = box
    along, down = (x + .5) / 256, (y + .5) / 192
    width, height = right - left, bottom - top
    return [round(value) for value in (
        (left + along * width, top + down * height), (right - down * width, top + along * height),
        (right - along * width, bottom - down * height), (left + down * width, bottom - along * height))[turn]]


def pen(start, end=None, time=250):
    """A contact that lasts long enough for the scene, which looks once per frame."""
    shell(f'input swipe {" ".join(map(str, [*start, *(end or start)]))} {time}')


def wipe():
    """B of the DS wipes the marks away. The scene looks at its buttons once per frame, so this takes a moment."""
    shell(f'input keyevent --longpress {A}')
    time.sleep(.3)


def middle(box):
    return box and ((box[0] + box[2]) / 2, (box[1] + box[3]) / 2)


def touch():
    """The scene draws where the DS has felt the pen. The mark must be under the finger, however the screens are."""
    for name, choice in (
        ('stacked', {}), ('stacked with a gap', {'gap': 96}), ('side by side', {'kind': BESIDE}),
        ('small touch screen', {'kind': LARGE}), ('large touch screen', {'kind': LARGE, 'large': 1}),
        ('a quarter turn to the right', {'turn': 1}), ('upside down', {'turn': 2}), ('like a book', {'turn': 3}),
        ('small touch screen, like a book', {'kind': LARGE, 'corner': SE, 'turn': 3}),
    ):
        play(**choice)
        turn = choice.get('turn', 0)
        top, screen = picture().screens()
        # In the upper left part of the DS screen, away from the marks that the scene has there anyway.
        target = spot(screen, turn, 60, 40)
        pen(target)
        pen(spot(top, turn, 200, 150))
        seen = picture().box(WHITE, screen)
        size = max(screen[2] - screen[0], screen[3] - screen[1]) / 256
        good = seen and all(abs(a - b) <= 2 * size + 1 for a, b in zip(middle(seen), target)) and seen[2] - seen[0] <= 5 * size + 2
        check(f'touch: {name}', good, seen, target)



def edges():
    # The small top screen lies over the touch screen here. A finger still reaches what is below it.
    play(kind=LARGE, large=1, small=3, corner=NE)
    top, _ = picture().screens()
    pen((top[0] + 60, top[1] + 200), (top[0] - 200, top[1] + 200), 600)
    seen = picture().box(WHITE, (0, 0, top[0], 1080))
    check('touch: a line that begins below the small screen', seen and seen[2] >= top[0] - 6 and abs(seen[0] - (top[0] - 200)) < 12, seen, top)

    # The outermost pixels are a part of a turned picture too.
    play(turn=2)
    _, screen = picture().screens()
    for name, corner, target in (('first', (screen[0], screen[1]), (255, 191)), ('last', (screen[2] - 1, screen[3] - 1), (0, 0))):
        wipe()
        pen(corner)
        seen = middle(picture().box(WHITE, screen))
        check(f'touch: the {name} pixel of a turned screen', seen and all(abs(a - b) < 14 for a, b in zip(seen, spot(screen, 2, *target))), seen, corner)

    # A contact that leaves the small screen stays at its edge. The scene looks at the pen once per frame, and this one
    # moves by 21 pixels in that time, so the line can begin a little further to the right.
    play(kind=LARGE, corner=SW)
    _, screen = picture().screens()
    pen(middle(screen) and [round(value) for value in middle(screen)], (screen[2] + 500, round(middle(screen)[1])), 600)
    seen = picture().box(WHITE, screen)
    check('touch: a line that leaves the small screen ends at its edge', seen and screen[2] - seen[2] <= 4 and seen[0] < middle(screen)[0] + 25, seen, screen)


def hold(axis, way, long=.5):
    return (3, 16 + axis, way), long, (3, 16 + axis, 0), .2


def cross():
    """Up is always up in the picture."""
    for turn in range(4):
        play(turn=turn)
        start = middle(picture().box(YELLOW))
        m.gamepad(*hold(0, 1))
        right = middle(picture().box(YELLOW))
        m.gamepad(*hold(1, -1))
        up = middle(picture().box(YELLOW))
        check(f'cross: turned by {turn * 90} degrees', right[0] > start[0] + 20 and abs(right[1] - start[1]) < 3
              and up[1] < right[1] - 20 and abs(up[0] - right[0]) < 3, start, right, up)


def swap():
    """R3 swaps the screens in every arrangement, and the pen goes with the touch screen."""
    for name, choice in (('stacked', {}), ('side by side', {'kind': BESIDE, 'gap': 32}), ('one large', {'kind': LARGE}), ('like a book', {'turn': 3})):
        play(**choice)
        before = picture().screens()
        press(R3, wait=.5)
        swapped = picture().screens()
        target = spot(swapped[1], choice.get('turn', 0), 60, 40)
        pen(target)
        seen = middle(picture().box(WHITE, swapped[1]))
        press(R3, wait=.5)
        check(f'R3: {name}', near(swapped[0], before[1], 2) and near(swapped[1], before[0], 2) and seen
              and all(abs(a - b) <= 14 for a, b in zip(seen, target)) and near(picture().screens()[0], before[0], 0), before, swapped, seen, target)


MENU = (0, 0, 960, 1080)
SMALL = (976, 255, 1904, 777)


def shrunk(box):
    """Where something from the whole panel is beside the menu."""
    left, top, right, bottom = SMALL
    return tuple(round(left + value * (right - left) / 1920) if index % 2 == 0 else round(top + value * (bottom - top) / 1080)
                 for index, value in enumerate(box))


def menu_is_open():
    seen = picture()
    light = [min(seen.at(x, y)) > 90 for x in range(20, 940, 20) for y in range(300, 1000, 20)]
    return sum(light) > len(light) * .8


def menu():
    play()
    before = picture().screens()
    press(L3, wait=1.2)
    beside = picture()
    check('menu: it takes one half, and the whole picture is in the other', menu_is_open()
          and all(near(beside.box(color, SMALL), shrunk(box), 2) for color, box in zip((TOP, TOUCH), before)),
          [beside.box(color, SMALL) for color in (TOP, TOUCH)], [shrunk(box) for box in before])
    press(R1, R1, wait=.8)
    screen = Screen()
    check('menu: Display has the rows for one panel', screen.has('Screens: Stacked', 'Upper screen: Top screen', 'Gap: 0', 'Turn: 0°', 'Whole pixels')
          and 'Screens: Stacked' in screen.cursor(), screen.cursor())
    for name, keys, stored, top in (
        ('one large', (LEFT,), ('oneKind', '0'), (0, 0, 1440, 1080)),
        ('the touch screen is the large one', (DOWN, RIGHT), None, (1440, 0, 1920, 360)),
        ('a small one of size L', (DOWN, RIGHT), ('oneSmall', '3'), (1200, 0, 1920, 540)),
        ('and in the lower left corner', (DOWN, RIGHT), ('oneCorner', '2'), (0, 540, 720, 1080)),
        ('upside down it stays in this corner', (DOWN, RIGHT, RIGHT), None, (0, 540, 720, 1080)),
    ):
        press(*keys, wait=.6)
        seen = picture().box(TOP, SMALL)
        check(f'menu: {name}', (not stored or one(stored[0]) == stored[1]) and near(seen, shrunk(top), 2), stored and one(stored[0]), seen, shrunk(top))
    check('menu: the profile has the large screen and the turn', (profile().get('large'), profile().get('turn'), profile().get('layout', 0)) == (1, 2, 0),
          profile())
    press(B, wait=.8)
    after = picture().screens()
    check('menu: B brings the picture back to its full size', near(after[0], (0, 540, 720, 1080), 2) and near(after[1], (480, 0, 1920, 1080), 2), after)
    target = 1500, 300
    pen(target)
    # Not where the small screen covers the touch screen, because the scene has a white dot there that always moves.
    seen = middle(picture().box(WHITE, (after[0][2], *after[1][1:])))
    check('menu: and a finger reaches the game again', seen and all(abs(a - b) <= 14 for a, b in zip(seen, target)), seen)
    shell(f'am force-stop {m.APP}')
    start()
    check('menu: everything is still there after a new start', picture().screens() == after, picture().screens(), after)

    press(L3, wait=1.2)
    press(R1, R1, wait=.6)
    for name, keys, top, touch in (
        ('side by side', (RIGHT, RIGHT), (960, 180, 1920, 900), (0, 180, 960, 900)),
        ('stacked', (LEFT,), (600, 540, 1320, 1080), (600, 0, 1320, 540)),
    ):
        press(*keys, wait=.6)
        seen = [picture().box(color, SMALL) for color in (TOP, TOUCH)]
        # Upside down, the first screen of a pair is on the other side.
        check(f'menu: {name} takes the choice for two screens', near(seen[0], shrunk(top), 2) and near(seen[1], shrunk(touch), 2), seen,
              shrunk(top), shrunk(touch))
    screen = Screen()
    check('menu: the names of the rows follow the turn', screen.has('Lower screen: Top screen', 'Turn: 180°'))
    screen.tap('Gap: 96')
    check('menu: a finger works too', one('oneGap') == '96' and near(picture().box(TOP, SMALL), shrunk((672, 648, 1248, 1080)), 2))
    screen.tap('Close menu', wait=.8)
    check('menu: the X closes it', near(picture().box(TOP), (672, 648, 1248, 1080), 2))


def away():
    """The menu and the picture beside it are still right after sleep, after a visit to the home screen and in another size."""
    play(kind=BESIDE)
    screens = picture().screens()
    press(L3, wait=1.2)
    beside = [shrunk(box) for box in screens]

    def right():
        seen = picture()
        return menu_is_open() and all(near(seen.box(color, SMALL), box, 2) for color, box in zip((TOP, TOUCH), beside))
    check('away: the menu is beside the game', right())
    press(223, wait=1.5)
    press(224, wait=1)
    check('away: after sleep', until(right))
    press(3, wait=1.5)
    shell(f'am start -W -n {m.APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --activity-reorder-to-front')
    back = until(right)
    check('away: after a visit to the home screen', back, *(() if back else (menu_is_open(), picture().box(TOP, SMALL), picture().box(TOUCH, SMALL), beside, m.in_front())))
    try:
        shell('wm size 1240x1080')
        check('away: the panel gets smaller', until(lambda: near(picture().box(TOP), (666, 411, 945, 620), 2) and share((0, 0, 650, 1080)) > .7),
              picture().screens())
    finally:
        shell('wm size 1920x1080')
    check('away: and large again', until(right))
    press(B, wait=.8)
    check('away: B goes on with the game in its full size', until(lambda: picture().screens() == screens), picture().screens(), screens)


def during(action, look, wait=1.0):
    """What [look] finds while [action] is still going on."""
    worker = threading.Thread(target=action)
    worker.start()
    time.sleep(wait)
    seen = look()
    going = worker.is_alive()
    worker.join()
    time.sleep(.6)
    return seen if going else None


def look():
    """Hold Y, or a finger beside the menu, for the full size."""
    play()
    full = picture().screens()
    press(L3, wait=1.2)
    small = picture()
    for name, action in (('Y', lambda: m.gamepad((1, 308, 1), 2.5, (1, 308, 0))), ('a finger', lambda: shell('input swipe 1500 500 1500 500 2500'))):
        seen = during(action, picture, 2.4 if name == 'Y' else 1.0)
        check(f'look: holding {name} shows the full size', seen and seen.screens() == full, seen and seen.screens(), full)
        after = picture()
        check(f'look: and then the menu is back ({name})', menu_is_open() and after.box(TOP, SMALL) == small.box(TOP, SMALL))
    seen = during(lambda: m.gamepad((1, 308, 1), 2.0, (1, 305, 1), .1, (1, 305, 0), 1.0, (1, 308, 0)), picture, 4.0)
    check('look: B does nothing while Y is held', seen and seen.screens() == full and menu_is_open(), seen and seen.screens())
    # The scene goes on after the menu closes, so the white tick moves.
    tick = picture().box(WHITE, SMALL)
    check('look: the game has not gone on', tick == small.box(WHITE, SMALL), tick)
    press(L3, wait=.8)
    check('look: L3 closes the menu', picture().screens() == full)


def speed():
    """The speed display belongs to the full size of the picture."""
    prefer('fps_counter_position', 'top_right')
    try:
        play()
        shown = lambda: picture().box(b'\xff' * 4, (1700, 0, 1920, 90))
        check('speed: it is in its corner', until(shown))
        press(L3, wait=1.2)
        check('speed: the menu takes it away', menu_is_open() and not shown(), shown())
        press(B)
        check('speed: and it comes back', until(shown))
    finally:
        prefer('fps_counter_position', 'hidden')


def sticks():
    """The stylus stick and the cursor stick point to where the player sees them point."""
    for turn, name in ((1, 'to the right'), (3, 'like a book')):
        play(turn=turn, steering=1, cursor=1, press=2, radius=60)
        screen = picture().screens()[1]
        centre = spot(screen, turn, 128, 96)
        size = (screen[3] - screen[1]) / 256
        # The stick only counts after it has been in its middle.
        m.gamepad((3, 0, 4), .1, (3, 0, 100), .4, (3, 0, 0), .2)
        seen = middle(picture().box(WHITE, screen))
        check(f'sticks: the stylus, {name}', seen and abs(seen[0] - centre[0] - 60 * size) < 3 * size and abs(seen[1] - centre[1]) < 3 * size, seen, centre)
        wipe()
        m.gamepad((3, 4, -100), .5, (3, 4, 0), .3, (1, 311, 1), .2, (1, 311, 0))
        seen = middle(picture().box(WHITE, screen))
        check(f'sticks: the cursor, {name}', seen and centre[1] - seen[1] > 40 * size and abs(seen[0] - centre[0]) < 9 * size, seen, centre)


def ends(box, turn):
    """The parts of a wide picture that are left and right of what a DS shows."""
    left, top, right, bottom = box
    wide, high = (right - left) // 8, (bottom - top) // 8
    first, last = ((left, top, left + wide, bottom), (right - wide, top, right, bottom)) if turn % 2 == 0 else (
        (left, top, right, top + high), (left, bottom - high, right, bottom))
    return (first, last) if turn < 2 else (last, first)


def wide():
    """Wide 3D has its room in every arrangement. The scene has a gold light at the left end and a green one at the right end."""
    gold = green = None
    for name, choice, box in (
        ('stacked', {}, (480, 540, 1440, 1080)),
        ('side by side', {'kind': BESIDE}, (960, 270, 1920, 810)),
        ('one large', {'kind': LARGE, 'large': 1}, (0, 0, 1920, 1080)),
        ('a quarter turn to the right', {'turn': 1}, (353, 0, 960, 1080)),
        ('side by side, upside down', {'kind': BESIDE, 'turn': 2}, (0, 270, 960, 810)),
        ('one large, like a book', {'kind': LARGE, 'large': 1, 'turn': 3}, (656, 0, 1263, 1080)),
    ):
        play(game=ISLE, widescreen=3, **choice)
        seen = picture()
        turn = choice.get('turn', 0)
        if not gold:
            gold, green = seen.at(534, 909) + b'\xff', seen.at(1377, 909) + b'\xff'
        first, last = ends(box, turn)
        x, y = (box[0] + box[2]) // 2, (box[1] + box[3]) // 2
        inside, outside = [(box[0] + 3, y), (box[2] - 4, y)], [(box[0] - 5, y), (box[2] + 4, y)]
        if turn % 2:
            inside, outside = [(x, box[1] + 3), (x, box[3] - 4)], [(x, box[1] - 5), (x, box[3] + 4)]
        check(f'wide: {name}', seen.box(gold, first) and seen.box(green, last) and not seen.box(gold, last) and not seen.box(green, first)
              and all(any(seen.at(*at)) for at in inside)
              and not any(any(seen.at(*at)) for at in outside if 0 <= at[0] < 1920 and 0 <= at[1] < 1080),
              gold, green, [seen.box(color, end) for color in (gold, green) for end in (first, last)], [seen.at(*at) for at in inside])

    # A finger on the picture beside the DS screen counts at the edge of that screen. The top screen shows where the pen is.
    play(game=ISLE, widescreen=3, turn=1)
    top = 960, 135, 1567, 945
    quiet = picture().part(top)
    beside, edge = (during(lambda: shell(f'input swipe {x} {y} {x} {y} 1500'), lambda: picture().part(top), .9) for x, y in ((700, 60), (700, 137)))
    check('wide: a finger beside a turned screen counts at its edge', beside and beside == edge != quiet)
    play(game=ISLE, widescreen=3, kind=LARGE)
    seen = picture()
    check('wide: a small screen keeps its own size', not any(seen.at(1436, 100)[index] != seen.at(1500, 1000)[index] for index in range(3))
          and any(seen.at(1445, 100)), seen.at(1436, 100), seen.at(1445, 100))
    press(L3, wait=1)
    press(R1, R1, wait=.9)
    check('wide: the menu says so', Screen().has('Wide 3D needs the large screen'))
    press(DOWN, RIGHT, wait=.9)
    check('wide: and it notices when the 3D world is on the large screen', wide_note(Screen()), [name for name, _, _ in Screen().nodes if name])


def wide_note(screen):
    """Whether the menu says that Wide 3D works. The names of its choices are longer."""
    return 'Wide 3D' in [name for name, _, _ in screen.nodes]


def share(box):
    """How much of a part of the panel is as light as the menu."""
    seen = picture()
    light = [min(seen.at(x, y)) > 90 for x in range(box[0] + 10, box[2] - 10, 20) for y in range(box[1] + 10, box[3] - 10, 20)]
    return sum(light) / len(light)


def upright():
    """Other shapes of a panel: one that stands upright, and the lower one of a Thor alone."""
    try:
        for name, size, density, screens, menu, small in (
            ('upright', (1080, 1920), 260, ((0, 150, 1080, 960), (0, 960, 1080, 1770)), (0, 960, 1080, 1920), (292, 15, 787, 895)),
            ('the lower one alone', (1240, 1080), 320, ((260, 0, 980, 540), (260, 540, 980, 1080)), (0, 0, 800, 1080), (820, 336, 1220, 684)),
        ):
            shell(f'am force-stop {m.APP}; wm size {size[0]}x{size[1]}; wm density {density}')
            time.sleep(1.5)
            play()
            seen = picture().screens()
            check(f'panels: {name}, the screens', all(near(a, b, 2) for a, b in zip(seen, screens)), seen, screens)
            press(L3, wait=1.2)
            across, down = (small[2] - small[0]) / size[0], (small[3] - small[1]) / size[1]
            wanted = [(small[0] + box[0] * across, small[1] + box[1] * down, small[0] + box[2] * across, small[1] + box[3] * down) for box in screens]
            seen = [picture().box(color, small) for color in (TOP, TOUCH)]
            check(f'panels: {name}, the menu and the game', share(menu) > .7 and all(near(a, b, 3) for a, b in zip(seen, wanted)), share(menu), seen, wanted)
            press(R1, R1, wait=.8)
            check(f'panels: {name}, the rows', Screen().has('Screens: One large', 'Screens: Stacked', 'Screens: Side by side'))
            press(RIGHT, B, wait=.8)
            seen = picture().screens()
            check(f'panels: {name}, side by side', seen[0][2] <= seen[1][0] and near((seen[0][1], seen[0][3]), (seen[1][1], seen[1][3])), seen)
    finally:
        shell('wm size 1920x1080; wm density 260')


def both():
    """With two panels nothing of this counts, and it comes back when one of them goes away."""
    alone = (420, 0, 1230, 1080), (1650, 0, 1920, 360)
    choice = {'kind': LARGE, 'gap': 32, 'turn': 3, 'large': 1}
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        play(more=m.PAIR)
        plain = picture().screens()
        play(more=m.PAIR, **choice)
        check('both: the pictures of two panels are as always', picture().screens() == plain and near(plain[0], (240, 0, 1680, 1080)), plain, picture().screens())
        shell('settings delete global overlay_display_devices')
        check('both: one panel has its own arrangement', until(lambda: near(picture().screens()[1], alone[0]) and near(picture().screens()[0], alone[1])),
              picture().screens())
        target = 700, 300
        pen(target)
        seen = middle(picture().box(WHITE, alone[0]))
        check('both: and the pen turns with it', seen and all(abs(a - b) < 14 for a, b in zip(seen, target)), seen)
        shell('settings put global overlay_display_devices 1240x1080/320')
        check('both: with the second panel, everything is back', until(lambda: picture().screens() == plain), picture().screens(), plain)
    finally:
        shell('settings delete global overlay_display_devices')


# Android writes this into its log when it takes away a window that something still draws into. "Drawing on panel" is from the app itself.
HELD = 'freed while being dequeued|unknown buffer|disconnect failed|disconnect: not connected|Drawing on panel|still busy with a panel'


def drawn():
    """How many pictures each panel gets in a second."""
    layers = [line for line in shell('dumpsys SurfaceFlinger --list').split('\n') if line.startswith('SurfaceView') and '(BLAST)' in line]
    shell('dumpsys SurfaceFlinger --latency-clear')
    time.sleep(1)
    times = (re.findall(r'^\d+\t(\d+)\t\d+$', shell(f"dumpsys SurfaceFlinger --latency '{layer}'"), re.M) for layer in layers)
    return [sum(0 < int(shown) < 2 ** 62 for shown in panel) for panel in times]


def switch():
    """Both panels, one of them and both again, while a game runs. Each time, a window that the game draws into goes away or comes back."""
    # A Thor has a home screen on its lower panel too.
    shell('settings put global overlay_display_devices 1240x1080/320,should_show_system_decorations')
    time.sleep(2)
    second = max(map(int, re.findall(r'mDisplayId=(\d+)', shell('dumpsys display'))))
    lower = lambda: m.Capture().area(*m.LOWER)
    alike = lambda one, other: sum(a == b for a, b in zip(one, other)) > len(one) * .99
    # The scene draws in white below the pen. The simulator shows the lower panel at half its size.
    white = lambda: max(min(pixel) for pixel in m.Capture().area(range(290, 332, 2), range(250, 292, 2)))
    log = lambda: re.findall(f'.*(?:{HELD}).*', shell('logcat -d'))
    try:
        for name, choice in (('one large', {'kind': LARGE, 'large': 1}), ('stacked', {'kind': STACKED, 'gap': 16}),
                             ('side by side', {'kind': BESIDE}), ('turned', {'kind': LARGE, 'turn': 1})):
            shell('logcat -c')
            play(more=m.PAIR, **choice)
            running, above, below = app(), picture().screens(), lower()
            press(L3, wait=1)
            press(R1, R1, DOWN, DOWN, DOWN, RIGHT, wait=.9)
            alone = Screen()
            check(f'switch: {name}: the menu goes to the panel that is left, and the pad stays on its row',
                  alone.has('Panels: Both') and 'Panels: One' in alone.cursor(), alone.cursor())
            alone.tap('Panels: Both', wait=1.2)
            check(f'switch: {name}: a finger brings the second panel back, with the menu on it', app() == running and until(m.on_lower))
            # After a finger, the first press only shows where the pad is.
            press(UP, *(RIGHT, LEFT) * 4, wait=.3)
            check(f'switch: {name}: so does the pad, several times in a row', app() == running and until(m.on_lower))
            press(B, wait=.8)
            check(f'switch: {name}: both pictures are as before', picture().screens() == above and alike(lower(), below), picture().screens(), above)
            pictures = drawn()
            check(f'switch: {name}: both panels get new pictures', len(pictures) == 2 and min(pictures) > 20, pictures)
            plain, touched = white(), during(lambda: shell(f'input -d {second} swipe 620 540 620 540 2600'), white)
            check(f'switch: {name}: a finger on the lower panel reaches the game', touched and touched > plain + 40, plain, touched)
            check(f'switch: {name}: nothing drew into a window that was gone', not log(), len(log()), *log()[:2])
        play(more=m.PAIR + '<boolean name="single" value="true" />', kind=LARGE, large=1)
        running = app()
        press(L3, wait=1)
        press(R1, R1, wait=.9)
        find_both().tap('Panels: Both', wait=1.2)
        press(B, wait=.8)
        pictures = drawn()
        check('switch: a game that began on one panel can go on on both', app() == running and len(pictures) == 2 and min(pictures) > 20, pictures)
        play(more=m.PAIR, game=ISLE, widescreen=3, kind=LARGE, large=1)
        press(L3, wait=1)
        press(R1, R1, DOWN, DOWN, DOWN, RIGHT, wait=1.2)
        alone = Screen()
        check('switch: what the menu says about Wide 3D belongs to the new arrangement', wide_note(alone), [name for name, _, _ in alone.nodes if name])
    finally:
        shell('settings delete global overlay_display_devices')


def app():
    return shell(f'pidof {m.APP} || true').strip()


@contextmanager
def debugger(running):
    """Gives commands to the debugger of the JDK. What it says is in the list when it is gone."""
    adb('forward', 'tcp:8702', f'jdwp:{running}')
    jdb = subprocess.Popen([str(Path(os.environ['JAVA_HOME'], 'bin/jdb')), '-connect',
                            'com.sun.jdi.SocketAttach:hostname=127.0.0.1,port=8702'],
                           stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    said = []

    def say(*lines):
        jdb.stdin.write('\n'.join(lines) + '\n')
        jdb.stdin.flush()

    try:
        time.sleep(2)
        yield say, said
    finally:
        jdb.kill()
        said.append(jdb.stdout.read())
        adb('forward', '--remove', 'tcp:8702')


def answers(running):
    """Android waits five seconds for an answer to a key, and then it ends the app. The menu ignores this one."""
    keys = [subprocess.Popen([m.ADB, '-s', sys.argv[1], 'shell', f'input keyevent {m.VIEW}']) for _ in range(2)]
    alive = not until(lambda: app() != running, 9)
    for key in keys:
        key.wait()
    return alive


def find_both():
    """Where the finger finds "Panels: Both". With all rows for one panel, it lies further down in the Display tab."""
    for _ in range(3):
        if Screen().has('Panels: Both'):
            break
        shell('input swipe 480 900 480 400 300')
        time.sleep(.6)
    return Screen()


def stuck():
    """A debugger holds the thread that draws while the panels are switched. Nothing else may wait for it, or Android ends the game."""
    place = 'me.magnum.melonds.ui.emulator.EmulatorSurfaceView.doFrame'
    shell(f'am clear-exit-info --user all {m.APP}; run-as {m.APP} rm -f files/last_problem.txt')
    shell('settings put global hide_error_dialogs 1; settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        for name, single in ('from one panel to both', True), ('from both panels to one', False):
            play(more=m.PAIR + f'<boolean name="single" value="{str(single).lower()}" />', kind=LARGE, large=1)
            running = app()
            press(L3, wait=1)
            press(R1, R1, *([] if single else [DOWN] * 3), wait=.8)
            box = find_both().place('Panels: Both') if single else None
            with debugger(running) as (say, said):
                say(f'stop thread in {place}')
                time.sleep(2)
                if single:
                    shell(f'input tap {(box[0] + box[2]) // 2} {(box[1] + box[3]) // 2}')
                else:
                    press(RIGHT, wait=.2)
                alive = answers(running)
                if alive:
                    say(f'clear {place}', 'resume')
                    time.sleep(1.5)
            held = 'FrameRenderThread' in said[0]
            check(f'stuck: {name}: the game waits for nothing', held and alive, held, alive)
            if not alive:
                continue
            time.sleep(1)
            press(B, wait=1)
            pictures = drawn()
            check(f'stuck: {name}: and it goes on afterwards', len(pictures) == 1 + single and min(pictures) > 20, pictures)
        m.system_tab().tap('Show', wait=1.2)
        said = m.report(Screen())
        check('stuck: the System tab says later what the thread was busy with', 'Last problem' in said and 'still busy with a panel' in said
              and f'\tat {place}' in said, said[:400])
    finally:
        shell('settings delete global overlay_display_devices; settings delete global hide_error_dialogs')


def endless():
    """Android can name a time for the next picture that never comes. While the menu pauses the game, no picture ends that wait either.
    On a Thor, this ended part 4 when the owner went back to both panels."""
    import library_test as lib
    place = 'me.magnum.melonds.ui.emulator.render.FrameRenderCoordinator$FrameRenderThread.renderFrame'

    def never():
        with debugger(app()) as (say, said):
            # Only when everything stops, the debugger knows the variables of the thread.
            say(f'stop in {place}')
            time.sleep(1.5)
            say('set frameDeadlineNanos = java.lang.Long.MAX_VALUE')
            time.sleep(1)
            say(f'clear {place}', 'resume')
            time.sleep(1)
        return 'MAX_VALUE = 9223372036854775807' in said[0]

    shell(f'run-as {m.APP} rm -f files/last_problem.txt')
    shell('settings put global hide_error_dialogs 1; settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        play(more=m.PAIR + '<boolean name="single" value="true" />', kind=LARGE, large=1)
        running = app()
        press(L3, wait=1)
        press(R1, R1, wait=.8)
        set_, pictures, before = never(), drawn(), picture().screens()
        check('endless: the paused game is still drawn', set_ and len(pictures) == 1 and pictures[0] > 20, set_, pictures)
        press(RIGHT, wait=.8)
        check('endless: a choice in the menu shows at once', picture().screens() != before, before)
        find_both().tap('Panels: Both', wait=1)
        check('endless: a finger brings the second panel back', answers(running) and until(m.on_lower), app() == running)
        if app() == running:
            # After a finger, the first press only shows where the pad is.
            press(UP)
            set_, start = never(), time.time()
            press(RIGHT, wait=0)
            took, problem = time.time() - start, shell(f'run-as {m.APP} cat files/last_problem.txt 2>/dev/null || true')
            check('endless: the second panel goes away without a pause', set_ and took < 1 and not problem, set_, took, problem[:200])
            press(LEFT, wait=.8)
            press(B, wait=1)
            pictures = drawn()
            check('endless: and the game goes on on both', len(pictures) == 2 and min(pictures) > 20, pictures)
        # Saving the place would draw one more picture.
        shell(f'settings delete global overlay_display_devices; am force-stop {m.APP}')
        lib.states.switch(False)
        play(kind=LARGE, large=1)
        running = app()
        press(L3, wait=1)
        set_ = never()
        press(DOWN, RIGHT, A, A, wait=1.5)
        shell(f'am start -n {m.APP}/me.magnum.melonds.ui.romlist.RomListActivity')
        opened = until(lambda: 'RomListActivity' in m.in_front())
        check('endless: Stop leads back to the library', set_ and opened and answers(running), set_, m.in_front(), app() == running)
    finally:
        shell(f'settings delete global overlay_display_devices; settings delete global hide_error_dialogs; am force-stop {m.APP}')
        lib.states.switch(True)


def library():
    """The same choices for a game that is not running."""
    import library_test as lib
    lib.states.fresh()
    lib.library()
    lib.to('Panel Test')
    press(R1, wait=1)
    press(R1, R1, wait=.6)
    check('library: Display has the same rows', Screen().has('Screens: Stacked', 'Upper screen: Top screen', 'Gap: 0', 'Turn: 0°'))
    press(LEFT, DOWN, RIGHT, DOWN, LEFT, DOWN, RIGHT, wait=.6)
    check('library: one large screen and a small one in a corner', (one('oneKind'), one('oneSmall'), one('oneCorner'), profile().get('large'))
          == ('0', '1', '2', 1), profile())
    press(B, wait=.8)
    press(A, wait=.5)
    check('library: the game starts with them', until(lambda: near(picture().box(TOUCH), (420, 0, 1860, 1080)) and near(picture().box(TOP), (0, 810, 360, 1080))),
          picture().screens())


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    for game in (PANELS, ISLE):
        m.adb('push', str(game.file), f'{m.FOLDER}/{game.name}.nds')
    parts = {'places': places, 'corners': corners, 'touch': touch, 'edges': edges, 'cross': cross, 'swap': swap, 'sticks': sticks, 'menu': menu, 'look': look, 'speed': speed, 'away': away,
             'wide': wide, 'upright': upright, 'both': both, 'switch': switch, 'stuck': stuck, 'endless': endless, 'library': library}
    read_colors()
    for name in sys.argv[2:] or parts:
        parts[name]()
    shell(f'am force-stop {m.APP}')
    print(f'{m.passed} of {m.passed + m.failed} checks passed')
    sys.exit(m.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
