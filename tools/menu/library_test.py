"""Drives the library in the simulator: the cards of the games, and the tabs of a game that is not running.

Usage: python -B tools/menu/library_test.py <adb serial of a simulator> [cards] [pad] [sorting] [many] [names] [tabs]
       [places] [once] [states] [packs] [profiles] [panels] [touch]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 (adb shell wm size 1920x1080). The nine scenes that
tools/panel-test/build.py builds must be in Download/DS, and that must be the only folder of games in the app.
It replaces the profiles, places, states and save files of the scenes, some settings and the panel pairing, so it refuses
to run on a real device. A part takes one or two minutes.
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

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'tools/states'), str(ROOT / 'tools/packs')]
import menu_test
import resume_test as states
import twinpack
from menu_test import (A, APP, B, DIGEST, DOWN, FOLDER, L1, L3, LEFT, PAIR, R1, RIGHT, SAVES, SWITCH, UP, XBOX, Capture, Screen, adb,
                       check, gamepad, in_front, on_lower, press, profile, setting, shell, stored, until, write)
from resume_test import HOME, close, palette, place, running, shows, stop

LIBRARY = f'{APP}/me.magnum.melonds.ui.romlist.RomListActivity'
GAMES = ['Off Test', 'Panel Test', 'Prism Gallery', 'Prism Horizon', 'Prism Isle', 'Prism Letters', 'Prism Ridge', 'Prism Road', 'Prism Studio']
FILES = ['Off.nds', 'Twinleaf.nds', 'Gallery.nds', 'Horizon.nds', 'Isle.nds', 'Letters.nds', 'Prism.nds', 'Road.nds', 'Studio.nds']
TABS = ['Game', 'States', 'Display', 'Graphics', 'Sound', 'Controls', 'Cheats', 'Packs', 'System']
BACK, QUICK = 4, f'{SAVES}/Gallery.ml0'


def games():
    """What the app knows about each game, by the name of its file."""
    return {game['fileName']: game for game in json.loads(shell(f'run-as {APP} cat files/rom_data.json'))}


def forget():
    """Takes back everything that was chosen for a game in the library."""
    menu_test.forget_played(totalPlayTime=0, config={
        'gbaSlotConfig': {'type': 'None'}, 'runtimeConsoleType': 'DEFAULT', 'runtimeMicSource': 'DEFAULT'})


def library(panels='', profiles='', dark=False, keep=False):
    """Opens the library as after a restart of the app."""
    close()
    shell('am force-stop com.android.documentsui')  # a file picker that is still open would lie over it
    if not keep:
        forget()
        states.prefer('rom_sorting_mode')
        states.prefer('rom_sorting_order')
    write('thor_dual', f'<boolean name="enabled" value="true" /><boolean name="oled" value="{str(dark).lower()}" />' + panels)
    write('game_profiles', profiles)
    shell(f'am start -W -n {LIBRARY}')
    if not until(lambda: Screen().has(*GAMES)):
        sys.exit(f'The library does not show the nine scenes. Is {FOLDER} its folder?')


def values(**values):
    """A profile of Prism Isle, as the app stores it."""
    text = json.dumps({'version': 2, 'game': {'code': 'TLIE', 'region': 'E', 'revision': 0, 'sha256': DIGEST}, 'values': values})
    return f'<string name="{DIGEST}">{html.escape(text)}</string>'


def chosen(screen=None):
    """The card that the tabs belong to. Its view comes before all others that are marked."""
    return ((screen or Screen()).cursor() or [None])[0]


def open_tabs(screen=None):
    return (screen or Screen()).has(*TABS, 'Back to the games')


def to(game):
    """Takes the pad to a card, first to its row. The first press after a finger only shows where the pad is."""
    press(RIGHT, wait=.2)
    for _ in GAMES:
        screen = Screen()
        at = chosen(screen)
        if at == game:
            return
        here, there = screen.place(at if at in GAMES else game), screen.place(game)
        press(UP if here[1] > there[1] else DOWN if here[1] < there[1] else RIGHT if here[0] < there[0] else LEFT, wait=.2)
    sys.exit(f'The pad does not get to {game}.')


def finger():
    """Touches the app where that does nothing, between its bar and the cards. The ring of the pad goes away then."""
    shell('input tap 960 172')
    time.sleep(.4)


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


def finger_on_play(game):
    left, _, right, bottom = Screen().place(game)
    shell(f'input tap {(left + right) // 2} {bottom - 50}')


def back_in_library():
    return until(lambda: not running()) and until(lambda: Screen().has(*GAMES))


def cards():
    states.fresh()
    library()
    screen = Screen()
    check('every game has a card with what is on its cartridge', screen.has('USA', '128 KB', 'TLIE', 'Play'))
    check('homemade games without an ID show none', not screen.has('####'))
    finger()
    first = chosen(screen)
    quiet = not set(GAMES) & set(Screen().focused)
    press(RIGHT)
    there = Screen()
    press(RIGHT)
    check('after a finger, the pad starts on the chosen card and takes the choice along', quiet and first in there.focused
          and chosen(there) == first == GAMES[0] and chosen() == GAMES[1], quiet, first, there.focused, chosen())
    press(DOWN)
    check('it goes down to the next row', chosen() == GAMES[7], chosen())

    to('Prism Isle')
    press(A, wait=.1)
    check('A plays the chosen game', shows('isle'))
    check('Stop leads back to the same card, and the pad is on it', stop() and back_in_library() and chosen() == 'Prism Isle'
          and 'Prism Isle' in Screen().focused, chosen(), Screen().focused)
    finger()
    press(A, wait=.1)
    check('A also plays it right after a finger', shows('isle'))
    stop()
    back_in_library()
    finger_on_play('Prism Gallery')
    check('a finger on Play plays, too', shows('teal'))
    stop()
    check('and that card is the chosen one then', back_in_library() and chosen() == 'Prism Gallery', chosen())


def pad():
    library()
    Screen().tap('Prism Horizon', dy=-60, wait=1)
    screen = Screen()
    check('one panel: a finger on a card opens its tabs', open_tabs(screen) and chosen(screen) == 'Prism Horizon')
    screen.tap('Close menu')
    check('one panel: the X closes them', not open_tabs() and chosen() == 'Prism Horizon')
    press(R1, wait=1)
    check('one panel: R1 opens them', open_tabs())
    press(BACK, wait=1)
    check('one panel: Back leads to the cards and not out of the app', not open_tabs() and Screen().has(*GAMES))
    press(R1, B, wait=1)
    check('one panel: with B the pad is on the card again', not open_tabs() and 'Prism Horizon' in Screen().focused)
    press(RIGHT)
    press(R1, wait=1)
    press(B, wait=1)
    screen = Screen()
    check('and it goes on from there, also without any finger', chosen(screen) == 'Prism Isle' and 'Prism Isle' in screen.focused,
          chosen(screen), screen.focused)
    press(UP)
    away = not set(GAMES) & set(Screen().focused)
    press(DOWN)
    check('it comes back from the bar at the top to the same card', away and chosen() == 'Prism Isle', away, chosen())
    finger()
    close()
    connected = threading.Thread(target=gamepad, args=[12.0])
    connected.start()
    time.sleep(2)
    shell(f'am start -W -n {LIBRARY}')
    check('with a gamepad, the ring is there from the start', until(lambda: GAMES[0] in Screen().focused), Screen().focused)
    connected.join()


def order(screen=None):
    """The games as their cards show them, row by row."""
    places = {name: box for name, _, box in (screen or Screen()).nodes if name in GAMES}
    return sorted(places, key=lambda name: (places[name][1], places[name][0]))


def sort(by):
    Screen().tap('Sort ROMs')
    Screen().tap(by, wait=1)


def sorting():
    others = [game for game in GAMES if game != 'Prism Ridge']
    states.fresh()
    library()
    states.start('Prism')
    until(lambda: 'lastPlayed' in games()['Prism.nds'])
    library(keep=True)
    to('Prism Horizon')
    sort('Recently played')
    screen = Screen()
    check('Recently played: the last game is first and chosen, and the others go by their names',
          order(screen) == ['Prism Ridge', *others] and chosen(screen) == 'Prism Ridge', order(screen), chosen(screen))
    sort('Recently played')
    screen = Screen()
    library(keep=True)
    check('the same again turns the order around, also after a restart', order(screen) == order() == [*others, 'Prism Ridge']
          and chosen(screen) == 'Off Test', order(screen), order())
    to('Prism Gallery')
    cross, a = lambda axis, way: ((3, axis, way), .1, (3, axis, 0), .4), ((1, 304, 1), .1, (1, 304, 0), 1.0)
    gamepad(*cross(17, -1), *cross(16, 1), *a, *cross(17, 1), *a, *cross(17, 1))
    screen = Screen()
    check('the pad gets there too: Alphabetically, and down to the first card', order(screen) == GAMES
          and chosen(screen) == 'Off Test' and 'Off Test' in screen.focused, order(screen), chosen(screen), screen.focused)


def many():
    """A held cross goes through a long library faster than the cards can follow."""
    rom, folder = (ROOT / 'tools/panel-test/Isle.nds').read_bytes(), f'{FOLDER}/library-test'
    last = GAMES[7]  # 60 copies come first, so this one is in the twelfth row, in the second of six columns

    def hold(way, model):
        gamepad((3, 17, way), 1.8, (3, 17, 0), .6, model=model)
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
        sort('Recently played')
        sort('Recently played')
        check('in a new order, a long library begins at its first card again', chosen() == 'Many 00000', chosen())
        sort('Alphabetically')
        press(RIGHT, RIGHT)
        first = chosen()
        down = hold(1, XBOX)
        there = down in Screen().focused
        up = hold(-1, XBOX)
        check('a held cross goes down to the last row and up again, in its column', found and first == up == 'Many 00001'
              and down == last and there, len(games()), first, down, there, up)
        press(DOWN)
        gamepad((1, 545, 1), 1.8, (1, 545, 0), .6, model=SWITCH)
        check('so does a cross that is made of buttons', chosen() == last and last in Screen().focused, chosen())
        shell(f'rm -r {folder}')
        Screen().tap('More options', wait=1)
        Screen().tap('Refresh ROM list')
        check('Refresh drops the games whose files are gone, and the choice stays', until(lambda: set(games()) == set(FILES))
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
    press(RIGHT)
    screen = Screen()
    check('Rename: so does the card, in its new place', screen.has('Atoll Two') and not screen.has('Prism Isle')
          and screen.place('Atoll Two')[0] < screen.place('Off Test')[0], chosen(screen))
    close()
    shell(f'am start -W -n {LIBRARY}')
    check('Rename: also after a restart', until(lambda: Screen().has('Atoll Two')))
    screen = Screen()
    screen.tap('Search ROMs', wait=1)
    shell('input text atoll')
    check('the search finds the new name', until(lambda: not Screen().has('Prism Road')) and Screen().has('Atoll Two'))
    press(BACK, wait=1)
    if not Screen().has('Prism Road'):  # with a keyboard on the screen, the first one only closes that
        press(BACK, wait=1)
    check('and closing it brings all games back', until(lambda: Screen().has('Prism Road', 'Atoll Two')))
    Screen().tap('Atoll Two', dy=-60, wait=1)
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
    dark = Capture().area(range(500, 1400, 9), range(560, 860, 9))
    check('System: and it is dark', sum(max(pixel) < 60 for pixel in dark) > len(dark) * .7)
    press(B, wait=1)
    cards = Capture().area(range(500, 1400, 9), range(600, 900, 9))
    check('the cards are dark, too', not open_tabs() and sum(max(pixel) < 60 for pixel in cards) > len(cards) * .7)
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
    press(R1, A, wait=2)  # a quick save of the first banner
    until(lambda: Screen().has('Quick save: Load'))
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


def lower_part(rows, columns=range(20, 600, 3)):
    """A part of the lower panel. The simulator shows that at half its size in the upper left corner."""
    return Capture().area(columns, rows)


# The upper panel shines through. Its clock is higher up, and it would change the picture once a minute.
GAME_ID, HINT = range(42, 56, 1), range(518, 536, 1)


def panels():
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)
    try:
        states.fresh()
        library(PAIR)
        check('two panels: the tabs are on the lower one', until(on_lower) and not Screen().has('Back to the games'))
        press(RIGHT, wait=1)
        first = lower_part(GAME_ID)
        press(RIGHT, wait=1.2)
        second = lower_part(GAME_ID)
        press(LEFT, wait=1.2)
        check('two panels: they belong to the chosen card', first != second and lower_part(GAME_ID) == first and chosen() == GAMES[0])
        to('Prism Isle')
        time.sleep(1)
        outside = lower_part(HINT)
        press(R1, wait=.8)
        check('two panels: R1 takes the pad into the tabs', lower_part(HINT) != outside and chosen() == 'Prism Isle')
        press(R1, R1, RIGHT, wait=.8)
        check('two panels: the pad changes a value there', (profile() or {}).get('layout') == 1 and chosen() == 'Prism Isle', profile())
        press(B, wait=.8)
        same = lower_part(HINT) == outside
        press(LEFT, wait=1.2)
        check('two panels: B takes it back to the cards', same and chosen() == 'Prism Horizon', same, chosen())
        press(RIGHT, wait=1)
        press(BACK, wait=1)
        check('two panels: Back on the cards leaves the app', 'RomListActivity' not in in_front())
        shell(f'am start -W -n {LIBRARY}')
        until(on_lower)

        press(R1, wait=.6)
        shell('settings delete global overlay_display_devices')
        check('the tabs move over when their panel goes away', until(open_tabs))
        shell('settings put global overlay_display_devices 1240x1080/320')
        check('and they go back with it, and still belong to the same card', until(on_lower) and not open_tabs()
              and chosen() == 'Prism Isle', chosen())
        press(223, wait=1.5)
        press(224, wait=2)
        check('they are still there after sleep', until(on_lower))
        press(B, wait=.6)
        press(A, wait=.1)
        check('and A on a card plays the game on both panels', until(running) and until(lambda: not on_lower()))
        time.sleep(3)
        press(L3, wait=1.5)
        press(DOWN, RIGHT, A)
        press(A, wait=.1)
        check('after the game the tabs are on the lower panel again', back_in_library() and until(on_lower))
    finally:
        shell('settings delete global overlay_display_devices')


def touch():
    """A finger on the lower panel. Android lists no texts there, so these are places for 1240x1080 at 320 dpi."""
    display, swapped, one, play = (438, 230), (1058, 376), (1118, 768), (290, 456)
    shell('settings put global overlay_display_devices 1240x1080/320')
    time.sleep(2)

    def tap(*places, wait=.8):
        panel = max(map(int, re.findall(r'mDisplayId=(\d+)', shell('dumpsys display'))))
        for x, y in places:
            shell(f'input -d {panel} tap {x} {y}')
            time.sleep(wait)
    try:
        states.fresh()
        library(PAIR)
        until(on_lower)
        Screen().tap('Prism Isle', dy=-60, wait=1.2)
        check('touch: a card is chosen, and its tabs are on the lower panel', chosen() == 'Prism Isle' and on_lower() and not running())
        tap(display, swapped)
        check('touch: a tab and a pill', (profile() or {}).get('layout') == 1, profile())
        tap((100, 230), play, wait=.3)
        check('touch: Play on the lower panel starts the game', until(running))
        time.sleep(3)
        press(L3, wait=1.5)
        press(DOWN, RIGHT, A)
        press(A, wait=.1)
        back_in_library()
        until(on_lower)
        Screen().tap('Sort ROMs', wait=1)
        tap(play, wait=1.5)
        check('touch: Play waits while a menu of the upper panel is open', not running() and not until(running, 2))
        press(BACK, wait=1)
        press(R1, wait=.6)
        inside = lower_part(HINT)
        Screen().tap('Prism Ridge', dy=-60, wait=1.2)
        check('touch: a card takes the pad out of the tabs', lower_part(HINT) != inside and chosen() == 'Prism Ridge')
        tap(display, one, wait=1.5)
        check('touch: One panel brings the tabs over the library', until(lambda: Screen().has('Panels: One', 'Back to the games')))
        Screen().tap('Panels: Both', wait=1.5)
        check('touch: Both brings them back', until(on_lower) and not open_tabs())
    finally:
        shell('settings delete global overlay_display_devices')


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    shell(f'am force-stop {APP}')
    parts = {'cards': cards, 'pad': pad, 'sorting': sorting, 'many': many, 'names': names, 'tabs': tabs, 'places': places,
             'once': once, 'states': saved_states, 'packs': packs, 'profiles': copies, 'panels': panels, 'touch': touch}
    for name in sys.argv[2:] or parts:
        parts[name]()
    shell(f'am force-stop {APP}')
    print(f'{menu_test.passed} of {menu_test.passed + menu_test.failed} checks passed')
    sys.exit(menu_test.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
