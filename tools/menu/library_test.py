"""Drives the library in the simulator: the tiles of the games, the chosen game on the upper panel, the page for all games,
and the tabs of a game that is not running.

Usage: python -B tools/menu/library_test.py <adb serial of a simulator> [tiles] [pad] [sorting] [many] [names] [every] [tabs]
       [places] [scenes] [once] [states] [packs] [profiles] [panels] [touch]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 at 260 dpi (adb shell wm size 1920x1080; wm density 260).
The nine scenes that tools/panel-test/build.py builds must be in Download/DS, and that must be the only folder of games in
the app. It replaces the profiles, places, last scenes, states and save files of the scenes, some settings and the panel
pairing, so it refuses to run on a real device. A part takes one or two minutes.
"""
import html
import json
import re
import struct
import sys
import tempfile
import threading
import time
import zlib
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools/states'), str(ROOT / 'tools/packs')]
import menu_test
import resume_test as states
import twinpack
from menu_test import (A, APP, B, DIGEST, DOWN, FOLDER, L1, L3, LEFT, PAIR, R1, RIGHT, SAVES, SWITCH, UP, XBOX, Capture, Screen, adb,
                       check, gamepad, in_front, is_dark, press, profile, setting, shell, stored, until, write)
from resume_test import HOME, close, palette, place, running, shows, stop

LIBRARY = f'{APP}/me.magnum.melonds.ui.romlist.RomListActivity'
GAMES = ['Off Test', 'Panel Test', 'Prism Gallery', 'Prism Horizon', 'Prism Isle', 'Prism Letters', 'Prism Ridge', 'Prism Road', 'Prism Studio']
FILES = ['Off.nds', 'Twinleaf.nds', 'Gallery.nds', 'Horizon.nds', 'Isle.nds', 'Letters.nds', 'Prism.nds', 'Road.nds', 'Studio.nds']
TABS = ['Game', 'States', 'Display', 'Graphics', 'Sound', 'Controls', 'Cheats', 'Packs', 'System']
BUTTONS = ['Search', 'A–Z', 'Z–A', 'Newest', 'Oldest', 'Settings']
COLUMNS = 6
BACK, X, QUICK = 4, 99, f'{SAVES}/Gallery.ml0'


def games():
    """What the app knows about each game, by the name of its file."""
    return {game['fileName']: game for game in json.loads(shell(f'run-as {APP} cat files/rom_data.json'))}


def forget():
    """Takes back everything that was chosen for a game in the library."""
    menu_test.forget_played(totalPlayTime=0, config={
        'gbaSlotConfig': {'type': 'None'}, 'runtimeConsoleType': 'DEFAULT', 'runtimeMicSource': 'DEFAULT'})


def library(panels='', profiles='', dark=False, keep=False):
    """Opens the library as after a restart of the app. With two panels, Android only lists what is on the upper one."""
    close()
    shell('am force-stop com.android.documentsui')  # a file picker that is still open would lie over it
    if not keep:
        forget()
        states.prefer('rom_sorting_mode')
        states.prefer('rom_sorting_order')
    write('thor_dual', f'<boolean name="enabled" value="true" /><boolean name="oled" value="{str(dark).lower()}" />' + panels)
    write('game_profiles', profiles)
    shell(f'am start -W -n {LIBRARY}')
    if not until(lambda: Screen().has(*GAMES[:1] if panels else GAMES)):
        sys.exit(f'The library does not show the nine scenes. Is {FOLDER} its folder?')


def values(**values):
    """A profile of Prism Isle, as the app stores it."""
    text = json.dumps({'version': 2, 'game': {'code': 'TLIE', 'region': 'E', 'revision': 0, 'sha256': DIGEST}, 'values': values})
    return f'<string name="{DIGEST}">{html.escape(text)}</string>'


def chosen(screen=None):
    """The game that is chosen. Its tile is marked."""
    return next((name for name in (screen or Screen()).cursor() if name in GAMES or name.startswith('Many ')), None)


def pad_on(screen=None):
    """What the pad is on, a button above the tiles or the chosen game."""
    return ((screen or Screen()).cursor() or [None])[0]


def order(screen=None):
    """The games as their tiles show them, row by row."""
    places = {}
    for name, _, box in (screen or Screen()).nodes:
        if name in GAMES:
            places.setdefault(name, box)  # the line at the bottom has the name of the chosen one again
    return sorted(places, key=lambda name: (places[name][1], places[name][0]))


def all_games():
    """Opens the page for all games."""
    Screen().tap('Settings', wait=1)


def open_tabs(screen=None):
    return (screen or Screen()).has(*TABS, 'Back to the games')


def to(game):
    """Takes the pad to a tile, first to its row."""
    screen = Screen()
    names = order(screen)
    here, there = names.index(chosen(screen)), names.index(game)
    rows = there // COLUMNS - here // COLUMNS
    at = min(here + rows * COLUMNS, len(names) - 1)
    press(*([DOWN] * rows or [UP] * -rows), *([RIGHT] * (there - at) or [LEFT] * (at - there)), wait=.3)
    if chosen() != game:
        sys.exit(f'The pad does not get to {game}.')


def finger():
    """Touches the library where that does nothing."""
    Screen().tap('Your games', wait=.4)


def settled():
    """The picture of the game that has just been started, once it stands still."""
    until(running)
    parts, last, end = (range(8, 1912, 8), range(8, 1072, 8)), None, time.time() + 12
    while time.time() < end:
        now = Capture().area(*parts)
        if now == last and len(set(now)) > 4:
            return now
        last = now
        time.sleep(1)
    return last


def back_in_library():
    return until(lambda: not running()) and until(lambda: Screen().has(*GAMES))


def tiles():
    states.fresh()
    library()
    screen = Screen()
    check('every game has a tile, and the first one is chosen', order(screen) == GAMES and chosen(screen) == GAMES[0], order(screen))
    check('the line at the bottom is about it', screen.has('Not played yet', 'Play', 'Game settings'))
    finger()
    press(RIGHT)
    right = chosen()
    press(DOWN)
    down = chosen()
    press(RIGHT, RIGHT, DOWN)
    check('the pad chooses, also right after a finger, and it stops at the last one', [right, down, chosen()]
          == [GAMES[1], GAMES[7], GAMES[8]], right, down, chosen())
    press(UP, UP)
    screen = Screen()
    press(DOWN)
    check('above the first row are the buttons for all games, and down leads back', pad_on(screen) in BUTTONS
          and chosen(screen) == GAMES[2] and pad_on() == GAMES[2], pad_on(screen), pad_on())
    to('Prism Isle')
    press(A, wait=.1)
    check('A plays the chosen game', shows('isle'))
    check('Stop leads back to the same tile', stop() and back_in_library() and pad_on() == 'Prism Isle', pad_on())
    check('which goes on from there now', until(lambda: Screen().has('Where you left off', 'Continue')))
    finger()
    press(A, wait=.1)
    check('A also plays it right after a finger', shows('isle'))
    stop()
    back_in_library()
    Screen().tap('Prism Gallery', dy=-30, wait=1)
    check('a finger on another tile only chooses it', chosen() == 'Prism Gallery' and not running() and Screen().has('Not played yet'))
    Screen().tap('Prism Gallery', dy=-30, wait=.1)
    check('and the next one plays it', shows('teal'))
    stop()
    back_in_library()
    until(lambda: Screen().has('Continue'))
    Screen().tap('Continue', wait=.1)
    check('so does the button at the bottom', shows('teal'))


def pad():
    library()
    left, top, right, bottom = Screen().place('Prism Horizon')
    there = f'{(left + right) // 2} {(top + bottom) // 2}'
    shell(f'input swipe {there} {there} 900')
    time.sleep(1)
    screen = Screen()
    check('a finger that stays on a tile opens the tabs of its game', open_tabs(screen) and chosen(screen) == 'Prism Horizon')
    screen.tap('Close menu')
    check('the X closes them', not open_tabs() and chosen() == 'Prism Horizon')
    Screen().tap('Game settings', wait=1)
    check('the button at the bottom opens them, too', open_tabs())
    press(BACK, wait=1)
    check('Back leads to the tiles and not out of the app', not open_tabs() and Screen().has(*GAMES))
    press(L1, wait=1)
    opened = open_tabs()
    press(B, wait=1)
    press(RIGHT)
    check('L1 opens them, B closes them, and the pad goes on from the same tile', opened and pad_on() == 'Prism Isle', opened, pad_on())
    press(BACK, wait=1)
    check('Back on the tiles leaves the app', 'RomListActivity' not in in_front())
    library()
    gamepad((3, 16, 1), .1, (3, 16, 0), .4, (3, 0, 100), .1, (3, 0, 0), .4)
    check('the cross and the left stick of a gamepad make one step each', chosen() == GAMES[2], chosen())
    gamepad((3, 0, 100), 1.5, (3, 0, 0), .4)
    check('a stick that is held goes on to the last game', chosen() == GAMES[8], chosen())


def sorting():
    others = [game for game in GAMES if game != 'Prism Ridge']
    states.fresh()
    library()
    states.start('Prism')
    until(lambda: 'lastPlayed' in games()['Prism.nds'])
    library(keep=True)
    to('Prism Horizon')
    Screen().tap('A–Z', wait=1)
    screen = Screen()
    check('Newest: the last game is first and chosen, and the others go by their names', screen.has('Newest')
          and order(screen) == ['Prism Ridge', *others] and chosen(screen) == 'Prism Ridge', order(screen), chosen(screen))
    all_games()
    Screen().tap('Order: Oldest', wait=1)
    press(B, wait=1)
    screen = Screen()
    library(keep=True)
    check('Oldest turns that around, also after a restart', screen.has('Oldest') and order(screen) == order() == [*others, 'Prism Ridge']
          and chosen(screen) == 'Off Test', order(screen), order())
    to('Prism Gallery')
    cross, a = lambda axis, way: ((3, axis, way), .1, (3, axis, 0), .4), ((1, 304, 1), .1, (1, 304, 0), 1.0)
    gamepad(*cross(17, -1), *cross(16, 1), *a, *cross(17, 1))
    screen = Screen()
    check('the pad gets there, too: back to the names, and down to the first game', screen.has('A–Z') and order(screen) == GAMES
          and pad_on(screen) == chosen(screen) == 'Off Test', order(screen), pad_on(screen))


def many():
    """A held cross goes through a long library faster than the cards can follow."""
    rom, folder = (ROOT / 'tools/panel-test/Isle.nds').read_bytes(), f'{FOLDER}/library-test'
    last = GAMES[7]  # 60 copies come first, so this one is in the twelfth row, in the second of six columns

    def hold(way, model):
        gamepad((3, 17, way), 2.6, (3, 17, 0), .6, model=model)
        return chosen()
    try:
        with tempfile.TemporaryDirectory() as copies:
            for number in range(60):
                name = f'Many {number:05}'.encode('utf-16-le')
                Path(copies, f'{number}.nds').write_bytes(rom.replace('Prism Isle'.encode('utf-16-le'), name))
            adb('push', copies, folder)
        close()
        shell(f'am start -W -n {LIBRARY}')
        found = until(lambda: len(games()) == 60 + len(GAMES), 20)
        close()  # the choice would stay with the game that was the first one before
        shell(f'am start -W -n {LIBRARY}')
        until(lambda: Screen().has('Many 00001'))
        hold(1, XBOX)
        all_games()
        Screen().tap('Order: Oldest', wait=1)
        first = until(lambda: chosen() == 'Many 00000')
        Screen().tap('Order: A–Z', wait=1)
        check('in a new order, a long library begins at its first game again', first and until(lambda: chosen() == 'Many 00000'), first, chosen())
        press(B, wait=1)
        press(RIGHT)
        first = chosen()
        down = hold(1, XBOX)
        there = pad_on()
        up = hold(-1, XBOX)
        check('a held cross goes down to the last row and up again, in its column', found and first == up == 'Many 00001'
              and down == there == last, len(games()), first, down, there, up)
        press(DOWN)
        gamepad((1, 545, 1), 1.8, (1, 545, 0), .6, model=SWITCH)
        check('so does a cross that is made of buttons', pad_on() == last, pad_on())
        shell(f'rm -r {folder}')
        all_games()
        Screen().tap('New games: Look now')
        check('Look now drops the games whose files are gone, and the choice stays', until(lambda: set(games()) == set(FILES))
              and until(lambda: Screen().has(*GAMES)) and chosen() == last, len(games()), chosen())
    finally:
        shell(f'rm -rf {folder}')


def names():
    library()
    to('Prism Isle')
    press(R1, wait=1)
    Screen().tap('Rename')
    shell('input text Atoll%sTwo')
    Screen().tap('OK', wait=1)
    check('Rename: the tabs show the new name', Screen().has('Atoll Two', 'Back to the games'))
    press(B, wait=1)
    screen = Screen()
    check('Rename: so does the tile, in its new place', screen.has('Atoll Two') and not screen.has('Prism Isle')
          and screen.place('Atoll Two')[0] < screen.place('Off Test')[0], screen.cursor())
    close()
    shell(f'am start -W -n {LIBRARY}')
    check('Rename: also after a restart', until(lambda: Screen().has('Atoll Two')))

    def empty():
        """Whether there is nothing in the place of the last tile of the first row. Android only lists the question above."""
        columns = range(1680, 1860, 6)
        seen = Capture().area(columns, range(170, 330, 6))
        rows = [seen[start:start + len(columns)] for start in range(0, len(seen), len(columns))]
        return all(max(color) - min(color) < 6 for row in rows for color in zip(*row))
    Screen().tap('Search', wait=1)
    full = not empty()
    shell('input text atoll')
    check('the search asks for a name, and the games follow at once', full and until(empty), full)
    press(66, wait=1)
    screen = Screen()
    check('it finds the new name', screen.has('Atoll Two', 'Show all', '“atoll”') and not screen.has('Prism Road'), screen.cursor())
    press(A, wait=.1)
    found = shows('isle') and stop() and until(lambda: Screen().has('Atoll Two'))
    check('and is still there after the game', found and not Screen().has('Prism Road'))
    press(B, wait=1)
    check('B brings all games back', Screen().has('Prism Road', 'Atoll Two', 'Your games'))
    Screen().tap('Search', wait=1)
    shell('input text nothing')
    press(66, wait=1)
    told = Screen().has('No game has this name')
    press(A, wait=1)
    check('a name that no game has', told and Screen().has('Prism Road', 'Your games'), told)
    press(R1, wait=1)
    Screen().tap('Rename')
    Screen().tap('ORIGINAL NAME', wait=1)
    check('Rename: the original name comes back', Screen().has('Prism Isle') and not Screen().has('Atoll Two'))

    def config():
        return games()['Isle.nds']['config']
    Screen().tap('Console: DS')
    check('Game: the console is stored', config()['runtimeConsoleType'] == 'DS', config())
    Screen().tap('Microphone: Off')
    check('Game: so is the microphone', config()['runtimeMicSource'] == 'NONE' and 'Microphone: Off' in Screen().on, config())
    Screen().tap('GBA slot: Rumble')
    check('Game: so is what is in the GBA slot', config()['gbaSlotConfig'] == {'type': 'RumblePak'}, config())
    Screen().tap('GBA slot: GBA game')
    check('Game: a GBA game asks for its files', Screen().has('GBA save file', 'Not chosen'))


def every():
    """The page for all games."""
    library()
    press(UP, RIGHT, RIGHT, RIGHT)
    there = pad_on()
    press(A, wait=1)
    screen = Screen()
    check('the pad opens the page for all games', there == 'Settings' and screen.has('9 games', 'Settings for all games: Open', 'Order',
          'Dark look', 'New games: Look now', 'Menu of the console: DSi', 'DSiWare: Open', 'Back to the games'), there)
    for button, activity in {'Settings for all games: Open': 'SettingsActivity', 'DSiWare: Open': 'DSiWareManagerActivity'}.items():
        Screen().tap(button, wait=1)
        opened = until(lambda: activity in in_front(), 4)
        press(BACK, wait=1)
        check(f'{button}, and Back leads to the page again', opened and until(lambda: Screen().has('9 games')), in_front())
    Screen().tap('Dark look', wait=2)
    check('Dark look counts at once, and the page stays', until(lambda: Screen().has('9 games')) and stored('thor_dual', 'oled') == 'true'
          and is_dark(range(500, 1400, 9), range(560, 860, 9)))
    press(B, wait=1)
    check('the tiles are dark, too', order() == GAMES and is_dark(range(500, 1400, 9), range(620, 900, 9)))
    all_games()
    Screen().tap('Dark look', wait=2)
    Screen().tap('Menu of the console: DS', wait=1.5)
    asked = Screen()
    check('without the files of a DS, its menu says so', not running() and asked.has('BIOS'), [name for name, _, _ in asked.nodes if name])


def tabs():
    states.fresh()
    library(profiles=values(widescreen=3, scale3d=4, textures=1, shadows=2, rim=1, sun=2, layout=1))
    to('Prism Isle')
    press(A, wait=.1)
    wanted = settled()
    states.fresh()
    library()
    to('Prism Isle')
    press(R1, wait=1)
    screen = Screen()
    check('the tabs are those of a running game, without what only that has', open_tabs(screen) and not screen.has('Resume')
          and not screen.has('Stop'))
    check('Game: nothing to go on from yet', screen.has('From the beginning', 'You have not left this game anywhere yet'))
    press(R1, wait=.6)
    check('States: there are none', Screen().has('There are no states of this game yet'))
    press(R1, DOWN, RIGHT, wait=.6)
    check('Display: the touch screen moves up, for this game', (profile() or {}).get('layout') == 1, profile())
    press(DOWN, DOWN, DOWN, RIGHT, wait=.6)
    check('Display: Wide 3D is in the profile', profile().get('widescreen') == 3, profile())
    press(R1, RIGHT, RIGHT, RIGHT, RIGHT, wait=.6)
    check('Graphics: 4x is in the profile, and there is no Original to compare with', profile().get('scale3d') == 4
          and not Screen().has('Picture'), profile())
    press(DOWN, RIGHT, wait=.6)
    check('Graphics: Smooth textures are in the profile', profile().get('textures') == 1, profile())
    press(DOWN, RIGHT, RIGHT, DOWN, RIGHT, DOWN, RIGHT, RIGHT, wait=.6)
    check('Graphics: so are soft shadows, rim light and sun shadows', [profile().get(name) for name in ('shadows', 'rim', 'sun')] == [2, 1, 2], profile())
    press(B, wait=1)
    press(A, wait=.1)
    check('the game starts with all of it', settled() == wanted)
    stop()
    back_in_library()

    press(R1, wait=1)
    press(R1, R1, R1, R1, wait=.6)
    volume = int(setting('volume') or 256)
    press(DOWN, LEFT if volume > 128 else RIGHT, wait=.8)
    check('Sound: a new volume', int(setting('volume')) != volume)
    press(R1, RIGHT, wait=1)
    screen = Screen()
    check('Controls: the stylus stick shows its picture and its values', profile().get('steering') == 1
          and screen.has('Try the left stick', 'Center X: 128'), profile())
    screen.tap('Try the left stick', dx=-60, dy=-150)
    check('Controls: a tap on the picture moves the center', 'centerX' in profile() and 'centerY' in profile())
    cheats = setting('cheats_enabled') == 'true'
    press(R1, A, wait=.6)
    check('Cheats: the switch counts for all games', (setting('cheats_enabled') == 'true') != cheats)
    press(A)
    press(R1, wait=.6)
    check('Packs: the choice of packs', Screen().has('Original art', 'Import a pack'))
    press(R1, wait=.6)
    shell('input swipe 960 800 960 300 300')
    time.sleep(.6)
    Screen().tap('Dark look', wait=2)
    check('System: the dark look counts at once, and the same tab is open', stored('thor_dual', 'oled') == 'true'
          and until(lambda: Screen().has('Dark look', 'Game profile', 'Back to the games')))
    check('System: and it is dark', is_dark(range(500, 1400, 9), range(560, 860, 9)))
    press(B, wait=1)
    press(R1, wait=1)
    press(L1, wait=.6)
    for _ in range(2):
        shell('input swipe 960 800 960 300 300')
        time.sleep(.5)
    Screen().tap('Dark look', wait=2)
    for _ in range(2):
        shell('input swipe 960 800 960 300 300')
        time.sleep(.5)
    Screen().tap('Game profile: Reset')
    asked = Screen()  # one look is enough, because the question goes away after five seconds
    check('System: Reset asks first', profile() is not None and asked.has('Reset this profile?'))
    asked.tap('Game profile: Reset')
    check('System: the second press resets the profile', until(lambda: profile() is None))


def left_off():
    """Leaves Prism Gallery with its second banner."""
    states.start()
    shows('teal')
    palette()
    return shows('crimson') and stop() and states.arrived()


def places():
    states.fresh()
    library()
    left_off()
    library()
    to('Prism Gallery')
    until(lambda: Screen().has('Where you left off', 'Continue'))
    press(X, wait=.4)
    asked = Screen()
    check('X on a tile asks before it starts over', asked.has('Give up this place and start over?') and not running())
    press(X, wait=.1)
    check('the second press starts the game from the beginning', shows('teal'))
    stop()
    states.arrived()
    left_off()
    library()
    to('Prism Gallery')
    press(R1, wait=1)
    check('Game: the place where it was left, with its date', until(lambda: Screen().has('Where you left off', 'Start over')))
    press(A, wait=.1)
    check('Game: Play goes on from there', shows('crimson'))
    stop()
    back_in_library()
    check('one panel: the tabs are open again after the game', until(open_tabs))
    press(RIGHT, A, wait=.3)
    asked = Screen()
    check('Game: Start over asks first', asked.has('Give up this place and start over?') and not running())
    asked.tap('Where you left off: Start over', wait=.1)
    check('Game: the second press starts from the beginning', shows('teal'))
    states.switch(False)
    library()
    to('Prism Gallery')
    press(R1, wait=1)
    check('with Continue switched off, it says so', until(lambda: Screen().has('From the beginning', 'Continuing is off')))
    states.switch(True)


def scenes():
    """The last scene of a game is on its tile, and it goes away with nothing but another one."""
    def banner():
        """The color of the banner on the tile of Prism Gallery. It is at this place of the scene."""
        left, top, right, _ = Screen().place('Prism Gallery')
        edge = 8
        wide = right - left - 2 * edge
        seen = Capture().at(round(left + edge + wide * .2056), round(top + edge + wide * .75 * .389))
        return next((name for name, color in states.BANNERS.items() if max(abs(one - other) for one, other in zip(seen, color)) < 45), seen)
    states.fresh()
    shell(f'run-as {APP} rm -rf files/scenes files/ss_screenshots')
    library()
    check('a game that was never played shows its icon', banner() not in states.BANNERS, banner())
    states.start()
    shows('teal')
    palette()
    shows('crimson')
    stop()
    states.arrived()
    back_in_library()
    check('after it, its tile shows what the game showed last', until(lambda: banner() == 'crimson'), banner())
    shell(f'am start -W -a {APP}.LAUNCH_ROM -n {states.ACTIVITY} --es PATH {FOLDER}/Gallery.nds')
    shows('crimson')
    palette()
    shows('gold')
    before = place()
    press(HOME)
    states.saved_after(before)
    library(keep=True)
    check('also when the app was left with the Home button', until(lambda: banner() == 'gold'), banner())
    shell(f'run-as {APP} rm -rf files/scenes')
    library(keep=True)
    check('without a scene, the picture of the newest state is there', until(lambda: banner() == 'gold'), banner())


def once():
    """Start over and the chosen state count for one start. Android can end the app and bring the game back."""
    states.fresh()
    library()
    left_off()
    library()
    to('Prism Gallery')
    press(R1, wait=1)
    press(RIGHT, A, wait=.4)
    press(A, wait=.1)
    started = shows('teal')
    palette()
    palette()
    shows('gold')
    before = place()
    press(HOME)
    states.saved_after(before)
    time.sleep(1)
    shell(f'am kill {APP}')
    gone = not shell(f'pidof {APP} || true')
    shell(f'am start -W -n {states.ACTIVITY}')
    check('Start over counts once', started and gone and shows('gold'), started, gone, states.scene())
    stop()
    library(keep=True)
    to('Prism Gallery')
    press(R1, wait=1)
    shell('input swipe 960 800 960 300 300')
    time.sleep(.6)
    check('Game: when it was played last, although the library did not start it', Screen().has('Last played') and not Screen().has('Never'))


def saved_states():
    states.fresh()
    library()
    states.start()
    shows('teal')
    press(L3, wait=1)
    press(RIGHT, A, wait=1)  # a quick save of the first banner
    until(lambda: Screen().has('Quick load, Just now'))
    press(B, wait=.6)
    palette()
    shows('crimson')
    stop()
    states.arrived()
    library()
    to('Prism Gallery')
    press(R1, R1, wait=1)
    screen = Screen()
    check('States: the states of the game, and no way to save one', screen.has('Quick save', 'Where you left off: Play from here')
          and not screen.has('Slot 1') and not screen.has(': Save'))
    screen.tap('Quick save: Play from here', wait=.1)
    check('States: the game starts from the chosen one', shows('teal'))
    close()

    left = place()
    states.write_save('B')
    library()
    to('Prism Gallery')
    press(R1, R1, wait=1)
    Screen().tap('Quick save: Play from here', wait=.5)
    asked = until(lambda: Screen().has('PLAY FROM HERE', 'CANCEL'))
    check('States: it asks before it replaces another save file', asked and states.save() == 'B')
    Screen().tap('CANCEL')
    check('States: Cancel changes nothing', back_in_library() and states.save() == 'B' and place() == left, states.save())
    Screen().tap('Quick save: Play from here', wait=.5)
    until(lambda: Screen().has('PLAY FROM HERE'))
    Screen().tap('PLAY FROM HERE')
    check('States: Play from here starts it', shows('teal'))
    close()

    left = place()
    size = int(shell(f'stat -c %s {QUICK}'))
    shell(f'head -c {size // 2} {QUICK} > {SAVES}/cut; cat {SAVES}/cut > {QUICK}; rm {SAVES}/cut')
    library()
    to('Prism Gallery')
    press(R1, R1, wait=1)
    Screen().tap('Quick save: Play from here', wait=.1)
    opened = until(running)
    check('States: a damaged state leads back to the library, and the place stays', opened and back_in_library() and place() == left
          and states.scene() is None)
    Screen().tap('Quick save: Delete')
    asked = Screen()
    check('States: Delete asks first', asked.has('Delete this state?') and '0' != shell(f'ls {QUICK} | wc -l'))
    asked.tap('Quick save: Delete', wait=1)
    check('States: the second press deletes the state', until(lambda: not Screen().has('Quick save')))


PICTURES = 'files/ss_screenshots'


def named_states():
    """Names and pictures of states, in a game and in the library."""
    def app(command):
        return shell(f"run-as {APP} sh -c '{command}'")

    def tab():
        library(keep=True)
        to('Prism Gallery')
        press(R1, R1, wait=1.5)

    def red():
        """How much of the picture on the first card is red."""
        left, _, _, _ = Screen().place('Slot 1')
        seen = Capture().area(range(left + 20, left + 260, 8), range(330, 430, 8))
        return sum(r > 200 and g < 60 and b < 60 for r, g, b in seen) / len(seen)

    states.fresh()
    app(f'rm -rf {PICTURES} shared_prefs/state_names.xml')
    library()
    states.start()
    shows('teal')
    press(L3, wait=1)
    press(R1, A, wait=2)
    until(lambda: Screen().has('Slot 1: Load'))
    press(B, wait=.6)
    stop()
    states.arrived()
    tab()
    check('names: a state without one has the number of its place', until(lambda: Screen().has('Slot 1: Play from here', 'Slot 1: Rename')))
    Screen().tap('Slot 1: Rename', wait=1.2)
    shell('input text Teal%sbanner')
    Screen().tap('OK', wait=1)
    check('names: the library can give it one', until(lambda: Screen().has('Teal banner: Play from here', 'Slot 1  ')))
    tab()
    check('names: it stays after a restart of the app', until(lambda: Screen().has('Teal banner: Play from here')))
    Screen().tap('Teal banner: Rename', wait=1.2)
    Screen().tap('NO NAME', wait=1)
    check('names: and the library can take it away', until(lambda: Screen().has('Slot 1: Play from here')))

    sharp = app(f'ls {PICTURES}/*/1.jpg')
    with tempfile.TemporaryDirectory() as folder:
        plain = Path(folder, 'red.jpg')
        Image.new('RGB', (1280, 960), (255, 0, 0)).save(plain)
        adb('push', str(plain), '/data/local/tmp/red.jpg')
    app(f'cp /data/local/tmp/red.jpg {sharp}')
    tab()
    check('pictures: the sharp one of a state is on its card', until(lambda: red() > .95), red())
    app(f'touch -t 202601010000 {sharp}')  # as if an older build had saved another state there since
    tab()
    check('pictures: one that is older than the state is not', until(lambda: red() < .05), red())
    app(f'rm {sharp}')
    tab()
    check('pictures: a state of an older build shows its small one', len({*Capture().area(range(60, 600, 9), range(330, 430, 9))}) > 3)
    Screen().tap('Slot 1: Delete')
    Screen().tap('Slot 1: Delete', wait=1)
    check('pictures: both go with the state', until(lambda: not app(f'ls {PICTURES}/*/1.* 2>/dev/null || true')), app(f'ls {PICTURES}/*'))
    shell('rm -f /data/local/tmp/red.jpg')


DOWNLOADS = FOLDER.rsplit('/', 1)[0]
EXPORT = f'Twinleaf-{DIGEST[:10]}.json'


def pick(file):
    """Chooses a file in Download with Android's file picker."""
    if not until(lambda: Screen().has(file), 4):
        Screen().tap('Show roots', wait=1)
        Screen().tap('Downloads', wait=1.5)
    screen = Screen()
    if file not in [name for name, _, _ in screen.nodes]:  # only a corner of its row, which opens a preview
        shell('input swipe 960 900 960 400 300')
        time.sleep(.8)
        screen = Screen()
    screen.tap(file, wait=1)


def end_app():
    """Android can end the app while its file picker is open. What was picked still has to reach the right game."""
    shell(f'am kill {APP}')
    return not shell(f'pidof {APP} || true')


def packs():
    game = {'code': 'TLIE', 'region': 'E', 'revision': 0, 'sha256': DIGEST}

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    image = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 8, 8, 8, 6, 0, 0, 0))
             + chunk(b'IDAT', zlib.compress((b'\0' + b'\x40\xa0\xff\xff' * 8) * 8)) + chunk(b'IEND', b''))

    def pack(name, title, owner):
        path = Path(__file__).with_name(name)
        try:
            twinpack.write_pack(path, {'format': 'twinleaf-pack', 'version': 1, 'id': 'library-test', 'name': title, 'game': owner,
                                       'textures': [{'id': f'f3-8x8-{"1" * 16}-any', 'file': 'a.png'}]}, {'a.png': image})
            adb('shell', f"cat > '{DOWNLOADS}/{name}'", input=path.read_bytes())
        finally:
            path.unlink(missing_ok=True)

    def in_use():
        text = stored('game_profiles', DIGEST)
        return text and json.loads(text).get('assetPackId')
    states.fresh()
    shell(f'run-as {APP} rm -rf files/packs/{DIGEST}')
    try:
        pack('library-test-a.zip', 'Test pack', game)
        pack('library-test-b.zip', 'Wrong pack', {**game, 'code': 'TLTE', 'sha256': '7' * 64})
        library()
        to('Prism Isle')
        press(R1, wait=1)
        press(L1, L1, wait=.6)
        Screen().tap('Import a pack: Choose file', wait=2)
        gone = end_app()
        pick('library-test-a.zip')
        check('Packs: an import reaches its game, although the app was gone', gone
              and until(lambda: Screen().has('Test pack is installed and in use')) and in_use() == 'library-test'
              and chosen() == 'Prism Isle', gone, in_use())
        Screen().tap('Import a pack: Choose file', wait=2)
        pick('library-test-b.zip')
        check('Packs: a pack of another game is refused', until(lambda: Screen().has('Refused: ')) and in_use() == 'library-test')
        Screen().tap('Original art: Use')
        check('Packs: back to the original art', until(lambda: not in_use()), in_use())
        Screen().tap('Test pack: Delete')
        asked = Screen()
        asked.tap('Test pack: Delete', wait=1)
        check('Packs: Delete asks first', asked.has('Delete this pack?') and until(lambda: not Screen().has('Test pack: Delete')))
    finally:
        shell(f'rm -f {DOWNLOADS}/library-test-a.zip {DOWNLOADS}/library-test-b.zip')


def copies():
    states.fresh()
    shell(f'rm -f {DOWNLOADS}/{EXPORT}')  # what this test left when it was stopped halfway
    try:
        adb('shell', f'cat > {DOWNLOADS}/library-test-c.json', input=b'{"version": 2, "values": 5}')
        library(profiles=values(widescreen=3, layout=1))
        before = stored('game_profiles', DIGEST)
        to('Prism Isle')
        press(R1, wait=1)
        press(L1, wait=.6)
        for _ in range(2):
            shell('input swipe 960 800 960 300 300')
            time.sleep(.5)
        Screen().tap('Game profile: Export', wait=2)
        gone = end_app()
        Screen().tap('SAVE', wait=1)
        saved = until(lambda: Screen().has('The profile is saved'))
        check('System: Export writes the profile, although the app was gone', gone and saved
              and json.loads(shell(f'cat {DOWNLOADS}/{EXPORT}')) == json.loads(before), gone, saved)
        Screen().tap('Game profile: Reset')
        Screen().tap('Game profile: Reset')
        reset = until(lambda: profile() is None)
        Screen().tap('Game profile: Import', wait=2)
        pick(EXPORT)
        check('System: Import brings it back', reset and until(lambda: Screen().has('The profile is in use'))
              and profile() == {'widescreen': 3, 'layout': 1}, reset, profile())
        Screen().tap('Game profile: Import', wait=2)
        pick('library-test-c.json')
        check('System: a file that is no profile is refused', until(lambda: Screen().has('Import refused: '))
              and profile() == {'widescreen': 3, 'layout': 1}, profile())
    finally:
        shell(f'rm -f {DOWNLOADS}/library-test-c.json {DOWNLOADS}/{EXPORT}')


def upper(screen=None):
    """The game that the upper panel shows. Android does not list what is on the lower one."""
    return next((name for name, _, _ in (screen or Screen()).nodes if name in GAMES), None)


def lower_part(rows, columns=range(20, 600, 3)):
    """A part of the lower panel, in dp. The simulator shows that at half its size in the upper left corner."""
    return Capture().area(columns, rows)


def tile(index):
    """The middle of the scene on a tile of the lower panel, in dp. There are three in a row."""
    return 109 + 201 * (index % 3), 135 + 192 * (index // 3)


def marked(index):
    """Whether the thick blue line is around that tile. It is at the edge, and the scene begins a little further in."""
    x, y = tile(index)
    line = lower_part(range(y - 30, y + 30, 4), range(x - 98, x - 95))
    return sum(blue > 170 and red < 120 for red, _, blue in line) > len(line) * .6


def scene_above():
    """How many colors the upper panel shows where no text is and the simulator puts nothing over it."""
    return len(set(Capture().area(range(700, 1900, 30), range(80, 560, 30))))


KEYS, HINT = 'L1 R1   Settings of the game', range(518, 536, 1)


def waking():
    """After sleep, the second panel can be there later than the first one. The tiles go from one to the other then."""
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        states.fresh()
        library(PAIR)
        rounds = []
        for number in range(6):
            press(BACK, wait=1)
            shell(f'am start -W -n {LIBRARY}')
            time.sleep(1)
            press(223, wait=1.5)
            press(224, wait=1.5)
            press(LEFT if number % 2 else RIGHT, wait=.6)
            rounds.append(bool(until(lambda: upper() == GAMES[(number + 1) % 2])))
        check('two panels: after every sleep both are there, and the pad works', all(rounds), rounds)
    finally:
        shell('settings delete global overlay_display_devices')


def panels():
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        states.fresh()
        shell(f'run-as {APP} rm -rf files/scenes files/ss_screenshots')
        library(PAIR)
        screen = Screen()
        check('two panels: the upper one shows the chosen game and the keys, and the lower one the tiles', upper(screen) == GAMES[0]
              and screen.has('Not played yet', 'A   Play', KEYS) and not screen.has('Your games') and until(lambda: marked(0)))
        press(RIGHT, wait=.6)
        right = upper(), marked(1), marked(0)
        press(DOWN, wait=.6)
        check('two panels: the pad chooses on the lower one', right == (GAMES[1], True, False) and upper() == 'Prism Isle' and marked(4),
              right, upper())
        plain = scene_above()
        press(R1, wait=1)
        inside = Screen()
        press(R1, R1, RIGHT, wait=.8)
        check('two panels: R1 opens the tabs on the lower one, and the pad changes a value there', not inside.has(KEYS)
              and upper(inside) == 'Prism Isle' and not open_tabs(inside) and (profile() or {}).get('layout') == 1, profile())
        press(B, wait=.8)
        back = marked(4) and Screen().has(KEYS)
        press(LEFT, wait=.6)
        check('two panels: B leads back to the tiles', back and upper() == 'Prism Horizon', back, upper())
        press(RIGHT, wait=1)
        press(BACK, wait=1)
        check('two panels: Back on the tiles leaves the app', 'RomListActivity' not in in_front())
        shell(f'am start -W -n {LIBRARY}')
        check('two panels: and it comes back to the same game', until(lambda: marked(4)) and upper() == 'Prism Isle', upper())

        press(R1, wait=.6)
        shell('settings delete global overlay_display_devices')
        check('the tabs move over when their panel goes away', until(open_tabs))
        shell('settings put global overlay_display_devices 1240x1080/320')
        check('and they go back with it, and still belong to the same game', until(lambda: not open_tabs())
              and until(lambda: upper() == 'Prism Isle') and not Screen().has(KEYS), upper())
        press(223, wait=1.5)
        press(224, wait=2)
        tabs_there = until(lambda: upper() == 'Prism Isle') and not Screen().has(KEYS) and not marked(4)
        press(B, wait=.8)
        check('they are still there after sleep', tabs_there and marked(4) and Screen().has(KEYS))
        press(A, wait=.1)
        check('and A plays the game on both panels', until(running) and until(lambda: not marked(4)))
        time.sleep(3)
        press(L3, wait=1.5)
        press(DOWN, RIGHT, A)
        press(A, wait=.1)
        check('after the game, the upper panel shows its last scene', until(lambda: not running()) and until(lambda: marked(4))
              and until(lambda: Screen().has('Where you left off', 'A   Continue', 'X   Start over', KEYS)) and scene_above() > plain + 20,
              plain, scene_above())
        press(UP, UP, RIGHT, RIGHT, A, wait=1)
        more = Screen()
        press(A, wait=1)
        opened = 'SettingsActivity' in in_front()
        press(BACK, wait=1)
        press(B, wait=1)
        check('the page for all games is on the lower panel, too', not more.has(KEYS) and opened and Screen().has(KEYS) and not marked(4), opened)
    finally:
        shell('settings delete global overlay_display_devices')


def touch():
    """A finger on the lower panel. Android lists no texts there, so these are places in dp, for 1240x1080 at 320 dpi."""
    settings, search = (478, 507), (361, 32)
    display, touch_screen, one, rename, play, close = (220, 90), (530, 162), (560, 391), (545, 268), (204, 204), (588, 36)
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)

    def tap(*places, wait=.8):
        panel = max(map(int, re.findall(r'mDisplayId=(\d+)', shell('dumpsys display'))))
        for x, y in places:
            shell(f'input -d {panel} tap {2 * x} {2 * y}')
            time.sleep(wait)
    try:
        states.fresh()
        library(PAIR)
        until(lambda: marked(0))
        tap(tile(4))
        check('touch: a tap on a tile chooses it', upper() == 'Prism Isle' and marked(4) and not running(), upper())
        tap(tile(4), wait=.3)
        check('touch: the next one plays the game', until(running))
        time.sleep(3)
        press(L3, wait=1.5)
        press(DOWN, RIGHT, A)
        press(A, wait=.1)
        until(lambda: not running())
        until(lambda: marked(4))
        time.sleep(1)
        tap(settings)
        opened = not Screen().has(KEYS)
        tap(display, touch_screen)
        check('touch: the button for the tabs, a tab and a pill', opened and (profile() or {}).get('layout') == 1, opened, profile())
        tap(one, wait=1.5)
        check('touch: One panel brings the tabs over the library', until(open_tabs))
        shell('input swipe 1300 800 1300 300 300')  # one panel has more rows above this one
        time.sleep(.6)
        Screen().tap('Panels: Both', wait=1.5)
        check('touch: Both brings them back', until(lambda: not open_tabs() and not Screen().has(KEYS)))
        tap(close)
        check('touch: the X leads back to the tiles', marked(4) and Screen().has(KEYS))
        tap(search, wait=1.5)
        asked = until(lambda: Screen().has('CANCEL'))
        shell('input text gallery')
        time.sleep(.8)
        tap(tile(0), wait=.3)
        check('touch: the search is on the upper panel, and a tap on what it has found plays that', asked and until(running), asked)
        time.sleep(3)
        press(L3, wait=1.5)
        press(DOWN, RIGHT, A)
        press(A, wait=.1)
        until(lambda: not running())
        check('touch: the question for a name is gone then, and its games are still there', until(lambda: upper() == 'Prism Gallery')
              and not Screen().has('CANCEL') and until(lambda: marked(0)), upper())
        press(B, wait=1)
        tap(settings, wait=1)
        tap(rename, wait=1)
        tap(play, wait=1.5)
        check('touch: Play waits while the upper panel asks something', Screen().has('CANCEL') and not until(running, 2))
        Screen().tap('CANCEL', wait=1)
        tap(play, wait=.3)
        check('touch: and it plays after that', until(running))
    finally:
        shell('settings delete global overlay_display_devices')


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    shell(f'am force-stop {APP}')
    parts = {'tiles': tiles, 'pad': pad, 'sorting': sorting, 'many': many, 'names': names, 'every': every, 'tabs': tabs,
             'places': places, 'scenes': scenes, 'once': once, 'states': saved_states, 'named': named_states, 'packs': packs, 'profiles': copies, 'panels': panels, 'waking': waking, 'touch': touch}
    for name in sys.argv[2:] or parts:
        parts[name]()
    shell(f'am force-stop {APP}')
    print(f'{menu_test.passed} of {menu_test.passed + menu_test.failed} checks passed')
    sys.exit(menu_test.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
