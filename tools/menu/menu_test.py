"""Drives the menu of a running game in the simulator and checks what each control really does.

Usage: python -B tools/menu/menu_test.py <adb serial of a simulator> [games] [settings] [speed] [pad] [panels] [touch] [launcher] [crash]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 with 260 dpi (adb shell "wm size 1920x1080; wm density 260").
It plays Prism Isle and replaces the game profiles, some settings and the panel pairing in the app,
so it refuses to run on a real device. It takes about four minutes.
"""
import hashlib
import html
import json
import os
import re
import struct
import subprocess
import sys
import time
import xml.etree.ElementTree as ElementTree
from pathlib import Path

ROM = Path(__file__).resolve().parents[1] / 'panel-test/Isle.nds'
DIGEST = hashlib.sha256(ROM.read_bytes()).hexdigest()
ADB = str(Path(os.environ['ANDROID_HOME'], 'platform-tools/adb'))
APP = 'io.github.aquabender.twinleaf.dev'
FOLDER = '/storage/emulated/0/Download/DS'
SAVES = f'/storage/emulated/0/Android/data/{APP}/files/saves'
TABS = ['Games', 'States', 'Display', 'Graphics', 'Sound', 'Controls', 'Cheats', 'Packs', 'Textures', 'System']
UP, DOWN, LEFT, RIGHT, A, B, X, L1, R1, L3, VIEW = 19, 20, 21, 22, 96, 97, 99, 102, 103, 106, 100
passed = failed = 0


def adb(*command, **options):
    return subprocess.run([ADB, '-s', sys.argv[1], *command], check=True, capture_output=True, **options).stdout


def shell(command, **options):
    return adb('shell', command, text=True, encoding='utf-8', **options).strip()


def press(*keys, wait=.35):
    for key in keys:
        shell(f'input keyevent {key}')
        time.sleep(.12)
    time.sleep(wait)


def in_front():
    """The window that gets the keys. Without "displays", Android would add the one from the last time an app hung."""
    return shell('dumpsys window displays | grep mCurrentFocus')


def write(name, content):
    shell(f"run-as {APP} sh -c 'cat > shared_prefs/{name}.xml'", input=f'<map>{content}</map>')


def stored(name, key):
    """One value from the app's own files, or None."""
    found = re.search(rf'name="{re.escape(key)}"(?: value="([^"]*)"|>([^<]*)<)', shell(f'run-as {APP} cat shared_prefs/{name}.xml'))
    return found and html.unescape(found[1] or found[2])


def setting(key):
    return stored(f'{APP}_preferences', key)


def profile():
    text = stored('game_profiles', DIGEST)
    if not text:
        return None
    text = json.loads(text)
    return {**text['values'], **text.get('overrides', {})}


def forget_played(**values):
    """Nobody has played anything yet. The Games tab has a card for each of the last games, and its buttons are below them."""
    known = shell(f'run-as {APP} cat files/rom_data.json 2>/dev/null || true')
    if known:
        games = [{name: value for name, value in {**game, **values}.items() if name != 'lastPlayed'} for game in json.loads(known)]
        shell(f"run-as {APP} sh -c 'cat > files/rom_data.json'", input=json.dumps(games))


class Screen:
    """The texts on the main display."""

    def __init__(self):
        for _ in range(4):
            text = adb('exec-out', 'uiautomator', 'dump', '/dev/tty').decode('utf-8', 'replace')
            if '</hierarchy>' in text:
                break
        root = ElementTree.fromstring(text[text.index('<?xml'):text.rindex('</hierarchy>') + 12])
        nodes = [node for node in root.iter('node')]
        self.nodes = [(node.get('content-desc') or node.get('text'), node.get('selected') == 'true',
                       [int(number) for number in re.findall(r'\d+', node.get('bounds'))]) for node in nodes]
        self.on = [node.get('content-desc') for node in nodes if node.get('checked') == 'true']
        self.focused = [node.get('content-desc') or node.get('text') for node in nodes if node.get('focused') == 'true']

    def has(self, *texts):
        return all(any(text in (name or '') for name, _, _ in self.nodes) for text in texts)

    def cursor(self):
        return [name for name, chosen, _ in self.nodes if chosen and name]

    def place(self, text):
        exact = [box for name, _, box in self.nodes if name == text] or [box for name, _, box in self.nodes if text in (name or '')]
        if not exact:
            sys.exit(f'"{text}" is not on the screen: {[name for name, _, _ in self.nodes if name]}')
        return exact[0]

    def tap(self, text, dx=0, dy=0, wait=.6):
        left, top, right, bottom = self.place(text)
        shell(f'input tap {(left + right) // 2 + dx} {(top + bottom) // 2 + dy}')
        time.sleep(wait)


class Capture:
    def __init__(self):
        raw = adb('exec-out', 'screencap')
        self.width, height = struct.unpack_from('<II', raw)
        if (self.width, height) != (1920, 1080):
            sys.exit(f'The display has {self.width}x{height} pixels, not 1920x1080.')
        self.pixels = raw[len(raw) - self.width * height * 4:]

    def at(self, x, y):
        start = (y * self.width + x) * 4
        return tuple(self.pixels[start:start + 3])

    def area(self, columns, rows):
        return [self.at(x, y) for y in rows for x in columns]


def check(name, good, *details):
    global passed, failed
    passed, failed = passed + bool(good), failed + (not good)
    print('ok    ' if good else 'FAILED', name, *([] if good else details), flush=True)


def is_dark(columns, rows):
    """Whether most of that part is dark. The picture of the game shines through a little."""
    pixels = Capture().area(columns, rows)
    return sum(sum(pixel) < 270 for pixel in pixels) > len(pixels) * .7


def until(done, seconds=8):
    """Waits for something that takes its time, for example a state with its picture."""
    end = time.time() + seconds
    while not (seen := done()) and time.time() < end:
        time.sleep(.2)
    return seen


def play(panels, values=None):
    # Without the place where the scene was left, it starts from the beginning.
    shell(f'am force-stop {APP}; rm -f {SAVES}/Isle.ml9')
    write('thor_dual', '<boolean name="enabled" value="true" /><boolean name="oled" value="false" />' + panels)
    text = json.dumps({'version': 2, 'game': {'code': 'TLIE', 'region': 'E', 'revision': 0, 'sha256': DIGEST}, 'values': values or {}})
    write('game_profiles', f'<string name="{DIGEST}">{html.escape(text)}</string>' if values else '')
    shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Isle.nds')
    time.sleep(4)


def has_sound():
    process = shell(f'pidof {APP} || true')
    return any(f'/{process} ' in line and 'state:started' in line for line in shell('dumpsys audio').splitlines()
               if 'AudioPlaybackConfiguration' in line)


def games_and_states():
    shell(f'rm -f {SAVES}/Isle.ml*; run-as {APP} rm -rf files/ss_screenshots shared_prefs/state_names.xml')
    play('')
    title = range(960, 1320, 3), range(200, 270, 3)  # names the view of the scene, on the top screen
    before = Capture().area(*title)
    press(L3, wait=1)
    screen = Screen()
    check('L3 opens the menu with ten tabs', screen.has(*TABS))
    check('the cursor starts on Resume', any('Resume' in name for name in screen.cursor()), screen.cursor())
    check('there is nothing to load quickly yet', screen.has('Quick load, Nothing saved yet'))
    press(RIGHT, A)
    check('Quick save keeps the place, and the menu stays open', until(lambda: Screen().has('Quick save, Saved', 'Quick load, Just now')))
    press(B)
    shell(f'input keyevent --longpress {VIEW}')
    time.sleep(.6)
    other = Capture().area(*title)
    check('B goes on with the game', other != before)
    press(L3, wait=1)
    press(RIGHT, RIGHT, A, wait=1)
    check('Quick load brings the saved moment back and closes the menu', Capture().area(*title) == before)

    state = f'{SAVES}/Isle.ml0'
    saved = shell(f'stat -c %y {state}')
    shell(f'input keyevent {L3}; input keyevent {RIGHT}; input keyevent {RIGHT}; input keyevent {A}')
    time.sleep(1.5)
    check('Quick load: somebody who is quick does not save instead', shell(f'stat -c %y {state}') == saved)

    def picture():
        # Right after a save there is none for a moment, because the old ones do not fit any more.
        return shell(f"run-as {APP} sh -c 'stat -c %y files/ss_screenshots/*/0.jpg files/ss_screenshots/*/0.png'; true").split('\n')
    old = picture()
    if 'Resume' not in str(Screen().nodes):
        press(L3, wait=1)
    press(RIGHT)
    shell(f'input keyevent {A} {B}')
    check('Quick save: it gets its picture even if the menu closes at once', until(lambda: len({*picture()} - {*old}) == 2), old, picture())

    press(L3, wait=1)
    press(R1, wait=1)
    screen = Screen()
    check('States: a new one comes first', 'New state: Save' in screen.cursor() and screen.has('Quick save: Load'), screen.cursor())
    press(A)
    check('States: it takes the first free place', until(lambda: Screen().has('Slot 1: Load', 'Slot 1: Delete', 'New state: Save')))
    Screen().tap('Slot 1: Rename', wait=1.2)
    shell('input text North%sCoast')
    Screen().tap('OK', wait=1)
    check('States: one can have a name', until(lambda: Screen().has('North Coast: Load', 'Slot 1  ')))
    screen = Screen()
    screen.tap('North Coast: Save')
    screen.tap('North Coast: Delete')
    asked = Screen()
    check('States: Delete and Replace ask first', asked.has('Delete this state?', 'North Coast: Load') and not asked.has('Replace this state?'))
    asked.tap('North Coast: Save')
    Screen().tap('North Coast: Save', wait=1.5)
    check('States: another one in its place keeps the name', until(lambda: Screen().has('North Coast: Load')))
    Screen().tap('North Coast: Delete')
    Screen().tap('North Coast: Delete', wait=1.5)
    check('States: the second press deletes it', until(lambda: not Screen().has('North Coast')) and Screen().has('Quick save: Load'))
    Screen().tap('New state: Save', wait=1)
    check('States: and its name', until(lambda: Screen().has('Slot 1: Load')))

    press(L1, DOWN, RIGHT, A)
    check('Stop asks first', Screen().has('Stop the game?'))
    press(A)
    check('the second press ends the game', until(lambda: 'EmulatorActivity' not in in_front()))


def pins():
    """What the player has on the first page."""
    def hold(text):
        left, top, right, bottom = Screen().place(text)
        x, y = (left + right) // 2, (top + bottom) // 2
        shell(f'input swipe {x} {y} {x} {y} 900')
        time.sleep(.6)
    play('')
    press(L3, wait=1)
    check('pins: Picture and Volume are there at first', Screen().has('Picture, pinned', 'Volume, pinned', 'X   Pin'))
    press(R1, R1, R1, R1, DOWN, X)
    check('pins: X takes Volume away', Screen().has('Volume is not in the Games tab any more') and not Screen().has('Volume, pinned'))
    press(DOWN, X)
    check('pins: X brings another setting', Screen().has('Interpolation is in the Games tab now', 'Interpolation, pinned'))
    press(L1, L1, L1, L1, wait=.6)
    screen = Screen()
    check('pins: the first page follows', screen.has('Picture, pinned', 'Interpolation, pinned') and not screen.has('Volume'))
    press(DOWN, DOWN, DOWN, LEFT, LEFT, LEFT, LEFT, RIGHT)  # from any value to the second one
    check('pins: a setting works there as in its own tab', until(lambda: stored(f'{APP}_preferences', 'audio_interpolation') == 'linear'),
          stored(f'{APP}_preferences', 'audio_interpolation'), Screen().cursor())
    hold('Interpolation, pinned')
    check('pins: a finger that stays on it takes it away', until(lambda: not Screen().has('Interpolation, pinned')))
    Screen().tap('Sound')
    hold('Bit depth')
    Screen().tap('Games')
    check('pins: or brings one', Screen().has('Bit depth, pinned'))
    shell(f'am force-stop {APP}')


def settings():
    play('')
    press(L3, wait=1)
    press(R1, R1, DOWN, RIGHT, wait=.5)
    check('Display: the touch screen moves up, for this game', (profile() or {}).get('layout') == 1, profile())
    press(DOWN, DOWN, DOWN, RIGHT, wait=.5)
    check('Display: Wide 3D is in the profile', profile().get('widescreen') == 3)
    press(R1, DOWN, RIGHT, RIGHT, RIGHT, RIGHT, wait=.5)
    check('Graphics: 4x is in the profile', profile().get('scale3d') == 4)
    press(DOWN, RIGHT, wait=.5)
    check('Graphics: Smooth textures are in the profile', profile().get('textures') == 1)
    press(DOWN, RIGHT, DOWN, RIGHT, RIGHT, DOWN, RIGHT, wait=.5)
    check('Graphics: soft shadows, rim light and sun shadows each have their own switch',
          [profile().get(name) for name in ('shadows', 'rim', 'sun')] == [1, 2, 1], profile())
    press(DOWN, RIGHT, DOWN, RIGHT, RIGHT, wait=.5)
    values = profile()
    check('Graphics: each screen has its own filter', (values.get('topFilter'), values.get('touchFilter')) == (1, 2))
    press(UP, UP, UP, UP, UP, UP, UP, LEFT, wait=.5)
    on = Screen().on
    check('Graphics: Original is on and never saved', profile() == values and 'Picture: Original' in on, profile(), on)
    press(RIGHT)

    volume = int(setting('volume') or 256)
    press(R1, DOWN, LEFT if volume > 128 else RIGHT, wait=.6)
    changed = int(setting('volume'))
    press(B, wait=1.2)
    check('Sound: a new volume counts and the game keeps its sound', changed != volume and has_sound())

    press(L3, wait=1)
    press(L1, L1, L1, L1, L1, RIGHT, wait=1)
    screen = Screen()
    check('Controls: the stylus stick shows its picture and its values', profile().get('steering') == 1
          and screen.has('Try the left stick', 'Center X: 128'))
    screen.tap('Try the left stick', dx=-60, dy=-150)
    check('Controls: a tap on the picture moves the center', 'centerX' in profile() and 'centerY' in profile())

    cheats = setting('cheats_enabled') == 'true'
    press(R1, A, wait=.5)
    check('Cheats: the switch counts for all games', (setting('cheats_enabled') == 'true') != cheats)
    press(A)

    press(R1, R1, R1, wait=.6)
    shell('input swipe 480 800 480 300 300')  # this tab is longer than one panel
    time.sleep(.6)
    Screen().tap('Dark look', wait=1)  # on the words, not on the switch
    screen = Screen()
    check('System: the dark look counts at once and the page stays open', stored('thor_dual', 'oled') == 'true'
          and screen.has('Game profile') and is_dark(range(100, 860, 9), range(560, 1000, 9)))
    screen.tap('Dark look', wait=1)
    press(DOWN)
    check('a pad goes on where the finger was', 'Dark look' in Screen().cursor())
    press(DOWN, RIGHT, RIGHT, A)
    check('System: Reset asks first', profile() is not None and Screen().has('Reset this profile?'))
    press(A, wait=.6)
    check('System: the second press resets the profile', until(lambda: profile() is None))


PAIR = '<string name="upper">Built-in Screen|true|2280x1080</string><string name="lower">Overlay #1|false|1240x1080</string>'
# The simulator shows the lower panel at half its size in the upper left corner.
LOWER = range(20, 600, 5), range(20, 520, 5)


def speed():
    """What a game costs, in the Speed row of the Graphics tab. The battery of the simulator says what the test wants."""
    def row():
        shell('input swipe 250 950 250 250 200; input swipe 250 950 250 250 200')
        time.sleep(.8)
        return next((name for name, _, _ in Screen().nodes if name and 'frames per second' in name), '')

    def said():
        press(L3, wait=1.1)
        Screen().tap('Graphics')
        return row()

    def numbers(text):
        found = re.search(r'Last (\d+) s: (\d+\.\d) ms processor time per picture', text)
        return (int(found[1]), float(found[2])) if found else (0, 0)

    try:
        shell('dumpsys battery unplug; dumpsys battery set temp 342; dumpsys battery set voltage 4000')
        play('')
        text = said()
        check('Speed: right after the start, the numbers want a few seconds of play', 'play for a few seconds first' in text, text)
        press(B, wait=8)
        text = said()
        count, cost = numbers(text)
        check('Speed: then they say what a picture costs', 5 <= count <= 9 and .2 < cost < 100, text)
        check('Speed: and what the battery says', 'battery 34 °C' in text and re.search(r'  ·  \d+\.\d W  ·  ', text), text)
        time.sleep(6)
        press(R1, L1, wait=.5)
        later = row()
        check('Speed: a pause does not count', numbers(later) == (count, cost), text, later)
        shell('dumpsys battery set ac 1')
        press(B, wait=8)
        text = said()
        check('Speed: nobody can tell the power while it charges', numbers(text)[0] >= 5 and 'power only without the charger' in text, text)
    finally:
        shell('dumpsys battery reset')


def on_lower():
    """Whether the menu covers the lower panel. It is much lighter than the scene."""
    pixels = Capture().area(*LOWER)
    return sum(min(pixel) > 90 for pixel in pixels) > len(pixels) * .8


def two_panels():
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        play(PAIR, {'layout': 1, 'scale3d': 1})
        beside, world = range(1690, 1910, 4), range(700, 1660, 4)
        playing = Capture()
        press(L3, wait=1.2)
        paused = Capture()
        check('two panels: the menu is on the lower one', on_lower())
        check('two panels: the upper one still shows the game', paused.area(world, range(600, 1000, 9)) == playing.area(world, range(600, 1000, 9)))
        press(R1, R1, DOWN, RIGHT, wait=1)
        wide = Capture()
        sides = wide.area(beside, range(0, 1080, 9))
        check('two panels: Wide 3D is visible while the menu is open', sum(max(pixel) > 0 for pixel in sides) > len(sides) * .99
              and max(max(pixel) for pixel in paused.area(beside, range(0, 1080, 9))) == 0)
        press(R1, LEFT, wait=1)
        check('two panels: Original is visible while the menu is open', max(max(pixel) for pixel in Capture().area(beside, range(0, 1080, 9))) == 0)
        press(RIGHT, wait=1)
        check('two panels: and so is the way back', Capture().area(beside, range(0, 1080, 9)) == sides)

        press(L1, DOWN, DOWN, A, wait=1.5)
        check('two panels: the menu stays when the panels are set up again', on_lower())
        shell('settings delete global overlay_display_devices')
        check('the menu moves over when its panel goes away', until(lambda: Screen().has('Whole pixels', 'Change tab')))
        shell('settings put global overlay_display_devices 1240x1080/320')
        check('and it goes back with the panel', until(on_lower) and not Screen().has('Change tab'))
        press(223, wait=1.5)
        press(224, wait=2)
        check('the menu is still there after sleep', until(on_lower))
        press(B, wait=1)
        check('and B still goes back to the game', not on_lower())
    finally:
        shell('settings delete global overlay_display_devices')


def touch():
    """A finger on the lower panel. Android lists no texts there, so these are places for 1240x1080 at 320 dpi."""
    display, swapped, whole, one, reset, leave = (420, 180), (1060, 324), (1120, 646), (1120, 782), (470, 546), (1176, 72)
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)

    def tap(*places, wait=.8):
        panel = max(map(int, re.findall(r'mDisplayId=(\d+)', shell('dumpsys display'))))
        for x, y in places:
            shell(f'input -d {panel} tap {x} {y}')
            time.sleep(wait)

    def upper():
        return Capture().area(range(700, 1660, 4), range(0, 1080, 9))
    try:
        play(PAIR, {'layout': 0, 'scale3d': 1})
        start = upper()
        shell(f'input keyevent --longpress {VIEW}')
        press(L3, wait=1.2)
        changed = upper() != start
        tap(reset)
        check('touch: Reset asks first', changed and on_lower() and upper() != start)
        tap(reset, wait=3)
        check('touch: the second press resets the game', not on_lower() and until(lambda: upper() == start))
        press(L3, wait=1.2)
        tap(display, swapped)
        check('touch: a tab and a pill', profile()['layout'] == 1 and upper() != start)
        tap(whole)
        check('touch: a switch', stored('thor_dual', 'integer') == 'true')
        tap(whole, one, wait=1.2)
        check('touch: One panel takes the menu to the upper one', until(lambda: Screen().has('Panels: One', 'Change tab')))
        Screen().tap('Panels: Both', wait=1.5)
        check('Both panels bring it back and keep which one is the upper', until(on_lower) and 'Built-in' in (stored('thor_dual', 'upper') or ''))
        tap(leave, wait=1)
        check('touch: the X goes back to the game', not on_lower())
        play('<boolean name="single" value="true" />')
        press(L3, wait=1.2)
        press(R1, R1, wait=.8)
        Screen().tap('Panels: Both', wait=1.5)
        asked = Screen()
        check('Both panels: without an upper one the app asks', asked.has('Which is upper?'))
        asked.tap('This panel above', wait=2)
        press(L3, wait=1.2)
        check('Both panels: and the menu is on the lower one then', until(on_lower))
    finally:
        shell('settings delete global overlay_display_devices')


XBOX, SWITCH = (0x045e, 0x028e), (0x057e, 0x2009)


def gamepad(*events, model=XBOX):
    """Plays (type, code, value) and pauses in seconds on a gamepad that Android takes for a real one.

    Android knows the cross of the first model as an axis only, and that of the second one also as four buttons."""
    def axis(code, end):
        return {'code': code, 'info': {'value': 0, 'minimum': -end, 'maximum': end, 'fuzz': 0, 'flat': 0, 'resolution': 0}}
    lines = [{'command': 'register', 'name': 'Test pad', 'vid': model[0], 'pid': model[1], 'bus': 'usb',
              'configuration': [{'type': 100, 'data': [1, 3]}, {'type': 101, 'data': [304, 305, 307, 308, 310, 311, 317, 318, *range(544, 548)]},
                                {'type': 103, 'data': [*range(6), 16, 17]}],
              'abs_info': [axis(code, 100) for code in range(6)] + [axis(16, 1), axis(17, 1)]}, 1.5, *events, .4]
    lines = [{'command': 'delay', 'duration': int(line * 1000)} if isinstance(line, float) else line if isinstance(line, dict)
             else {'command': 'inject', 'events': [*line, 0, 0, 0]} for line in lines]
    adb('shell', 'uinput', '-', input='\n'.join(json.dumps({'id': 1, **line}) for line in lines).encode())
    time.sleep(.4)


def real_pad():
    play('')
    def button(code): return (1, code, 1), .06, (1, code, 0), .15
    def cross(axis, way): return (3, 16 + axis, way), .06, (3, 16 + axis, 0), .15
    r1, down, right = button(311), cross(1, 1), cross(0, 1)
    gamepad(*button(317), 1.0, *r1, *r1, *down, *right, *down, *down, *down, *right, *r1, *down, *right)
    check('pad: a cross that is an axis goes one step at a time',
          [(profile() or {}).get(name) for name in ('layout', 'widescreen', 'scale3d')] == [1, 3, 1], profile())
    # This pad tells about its cross as an axis and as buttons, a moment apart.
    gamepad((3, 16, 1), (1, 547, 1), .06, (3, 16, 0), (1, 547, 0), .3, model=SWITCH)
    check('pad: a cross that is reported twice counts once', profile().get('scale3d') == 2)
    # From the resolution to the volume: next tab, one row down.
    volume = int(setting('volume') or 256)
    way = -1 if volume > 128 else 1
    gamepad(*r1, *down, (3, 0, 100 * way), 1.3, (3, 0, 0), .5)
    moved = abs(int(setting('volume')) - volume) * 100 / 256
    check('pad: a held stick repeats', 25 <= moved <= 60, moved)
    gamepad(*r1, *right, .5, (3, 1, 100), .8, (3, 1, 0), .2)
    screen = Screen()
    check('pad: the stick tries the stylus and leaves the cursor where it is', profile().get('steering') == 1 and 'Left stick: Stylus' in screen.cursor(),
          profile(), screen.cursor())
    # The game never stands still, and Android's list of texts waits for that. The menu is much lighter than the scene.
    page = range(40, 920, 20), range(600, 1000, 20)
    menu = Capture().area(*page)
    gamepad(*button(305), 1.0)
    game = Capture().area(*page)
    check('pad: B goes back to the game', sum(min(pixel) > 90 for pixel in game) < sum(min(pixel) > 90 for pixel in menu) / 2)


def system_tab():
    """Opens the menu at the end of the System tab. A crash or a problem has its row there."""
    press(L3, wait=1.1)
    Screen().tap('System')
    shell('input swipe 480 900 480 200 200; input swipe 480 900 480 200 200')
    time.sleep(.8)
    return Screen()


def report(screen):
    """The open report about a crash or a problem."""
    return next((name for name, _, _ in screen.nodes if name and name.startswith('Twinleaf DS ') and '\n' in name), '')


def last_crash():
    """Ends the running game in several ways, and looks for what the System tab says about that later."""
    def system():
        play('')
        return system_tab()

    def details():
        system().tap('Show', wait=1.2)
        return Screen()

    process = lambda: shell(f'pidof {APP} || true')

    def end(command):
        old = process()
        shell(command.replace('PID', old))
        # Android starts the app again if there is still something below the game.
        until(lambda: process() != old)
        time.sleep(1)

    # Otherwise Android asks what to do with an app that keeps crashing.
    shell('settings put global hide_error_dialogs 1')
    try:
        play('')
        shell(f'am clear-exit-info --user all {APP}; run-as {APP} rm -f files/last_problem.txt')
        play('')
        press(3, wait=1.5)
        shell(f'am kill {APP}')
        time.sleep(1)
        screen = system()
        check('no crash: an app that was closed says nothing', screen.has('All settings') and not screen.has('Last crash') and not screen.has('Last problem'))

        end(f'am crash {APP}')
        screen = details()
        said = report(screen)
        check('crash: an exception is there with its place in the code', 'An error in the app' in said and ', thread main' in said
              and 'shell-induced crash' in said and '\tat android.app.ActivityThread' in said, said[:400])
        screen.tap('SHARE', wait=2)
        check('crash: the text can be passed on', 'Chooser' in shell('dumpsys activity activities | grep -i resumed'))
        press(4, wait=1.2)
        check('crash: and then the menu is still open', Screen().has('Last crash', 'All settings'))
        shell(f'run-as {APP} rm files/last_crash.txt')
        said = report(details())
        check('crash: without its own note, the app finds the exception in the log', 'shell-induced crash' in said, said[:400])

        # A running game has its own handler for SIGSEGV, and that ignores one from outside.
        end(f'run-as {APP} kill -ABRT PID')
        said = report(details())
        check('crash: one in native code has its signal, its thread and its place', 'An error in native code' in said
              and 'Signal 6 (SIGABRT)' in said and '\nThread: ' in said and '\n#00 lib' in said, said[:400])

        end(f'run-as {APP} kill -TERM PID')
        said = report(details())
        check('crash: a game that Android ends is one too', 'It was ended while it was in use' in said and 'SIGNALED' in said, said[:400])
    finally:
        shell(f'settings delete global hide_error_dialogs; am clear-exit-info --user all {APP}')


def launcher():
    """The home screen starts another game while the menu is open."""
    def another():
        shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es PATH {FOLDER}/Horizon.nds')
        check('the app asks first', until(lambda: Screen().has('Emulator running')))
    play('')
    press(L3, wait=1)
    another()
    Screen().tap('NO')
    check('No keeps the menu', until(lambda: Screen().has('Close menu', 'Prism Isle')))
    check('and the game waits behind it', not has_sound())
    another()
    Screen().tap('OK')
    check('OK closes the menu of the game before', until(lambda: not Screen().has('Close menu')))
    time.sleep(2)
    press(L3, wait=1)
    check('and the next one is that of the new game', until(lambda: Screen().has('Close menu', 'Prism Horizon', 'Textures')))


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    adb('push', str(ROM), f'{FOLDER}/Isle.nds')
    shell(f'am force-stop {APP}')
    forget_played()
    # Rewind adds a row to the States tab.
    shell(f"run-as {APP} sed -i 's/name=\"enable_rewind\" value=\"true\"/name=\"enable_rewind\" value=\"false\"/' shared_prefs/{APP}_preferences.xml")
    parts = {'games': games_and_states, 'pins': pins, 'settings': settings, 'speed': speed, 'pad': real_pad, 'panels': two_panels, 'touch': touch, 'launcher': launcher, 'crash': last_crash}
    for name in sys.argv[2:] or parts:
        parts[name]()
    shell(f'am force-stop {APP}')
    print(f'{passed} of {passed + failed} checks passed')
    sys.exit(failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
