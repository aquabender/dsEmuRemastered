"""Leaves a game in every way there is and checks how it goes on at the next start.

Usage: python -B tools/states/resume_test.py <adb serial of a simulator> [leave] [save] [broken] [android]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 (adb shell wm size 1920x1080).
It plays Prism Gallery and Prism Isle and replaces their states and save files, so it refuses to run on a real device.
Every part takes about a minute.
"""
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/menu'))
import menu_test
from menu_test import A, APP, B, DOWN, FOLDER, L3, RIGHT, SAVES, Capture, Screen, adb, check, gamepad, has_sound, press, setting, shell, until

PLACE, SAVE = f'{SAVES}/Gallery.ml9', f'{SAVES}/Gallery.sav'
PREFERENCES = f'shared_prefs/{APP}_preferences.xml'
ACTIVITY = f'{APP}/me.magnum.melonds.ui.emulator.EmulatorActivity'
HOME, SLEEP, WAKE, PALETTE = 3, 223, 224, 99
BANNERS = {'teal': (20, 93, 101), 'crimson': (150, 28, 44)}


def scene():
    """What the display shows: the color of the banner in the gallery, the isle or nothing of both."""
    capture = Capture()
    pixel = capture.at(748, 210)
    for name, color in BANNERS.items():
        if max(abs(one - other) for one, other in zip(pixel, color)) < 12:
            return name
    navy = capture.area(range(610, 630), range(300, 500, 20))
    return 'isle' if len(set(navy)) == 1 and max(navy[0]) > 20 else None


def shows(name, seconds=8):
    return until(lambda: scene() == name, seconds)


def running():
    return 'EmulatorActivity' in shell('dumpsys window | grep mCurrentFocus')


def start(game='Gallery', wait=True):
    shell(f'am start {"-W" if wait else ""} -a {APP}.LAUNCH_ROM -n {ACTIVITY} --es PATH {FOLDER}/{game}.nds')


def close():
    """Ends the app at once, like a crash or Android's own cleaning up. It gets no chance to save anything."""
    shell(f'am force-stop {APP}')


def fresh():
    close()
    shell(f'rm -f {SAVES}/Gallery.* {SAVES}/Isle.*')
    switch(True)
    prefer('continuing_rom')


def prefer(name, line=''):
    """Replaces one of the app's own settings. The app must not be running."""
    text = shell(f'run-as {APP} cat {PREFERENCES}')
    text = re.sub(rf'<(\w+) name="{name}".*?(/>|</\1>)', '', text).replace('</map>', f'{line}\n</map>')
    shell(f"run-as {APP} sh -c 'cat > {PREFERENCES}'", input=text)


def switch(on):
    prefer('continue_where_left_off', f'<boolean name="continue_where_left_off" value="{str(on).lower()}" />')


def stop(*keys):
    """Stops the game in the menu. The first press asks."""
    press(L3, wait=1)
    press(DOWN, RIGHT, A)
    press(A, *keys, wait=.1)
    return until(lambda: not running())


def palette():
    shell(f'input keyevent --longpress {PALETTE}')
    time.sleep(.5)


def place():
    """When the place was saved, once that is complete."""
    found = shell(f'stat -c "%s %y" {PLACE} 2>/dev/null || true').split(' ', 1)
    return found[1] if len(found) == 2 and int(found[0]) > 15_000_000 else None


def saved_after(before):
    return until(lambda: place() not in (None, before))


def write_save(letter):
    shell(f"head -c 8192 /dev/zero | tr '\\0' '{letter}' > {SAVE}" if letter else f': > {SAVE}')


def save():
    """The letter that fills the save file, or else a part of its content."""
    content = adb('exec-out', 'cat', SAVE)
    return chr(content[0]) if len(content) == 8192 and len(set(content)) == 1 else content[:20]


def crashes():
    return [line for line in shell('logcat -d -b main -b crash -v brief').splitlines() if 'FATAL EXCEPTION' in line or 'Fatal signal' in line]


def leave():
    fresh()
    start()
    check('a game without a place starts from the beginning', shows('teal'))
    palette()
    check('Stop saves the place', shows('crimson') and stop() and place())
    start()
    check('and the next start goes on from there', shows('crimson'))

    palette()  # gold, which the test does not know
    palette()
    before = place()
    press(HOME)
    check('leaving the app saves the place', saved_after(before))
    close()
    start()
    check('and it counts even if the app is gone afterwards', shows('teal'))

    palette()
    before = place()
    press(SLEEP)
    asleep = saved_after(before)
    press(WAKE)
    check('sleep saves the place, and the game is still there afterwards', asleep and shows('crimson') and running())
    palette()
    check('it reacts after sleep', until(lambda: scene() != 'crimson'))
    palette()

    start('Isle')
    Screen().tap('OK')
    check('another game replaces it', shows('isle'))
    press(HOME)
    until(lambda: shell(f'stat -c %s {SAVES}/Isle.ml9 2>/dev/null || true') > '15')
    time.sleep(1)
    shell(f'am kill {APP}')
    gone = not shell(f'pidof {APP} || true')
    shell(f'am start -W -n {ACTIVITY}')  # like a tap on the app in the overview
    check('Android brings the last game back, not the first one', gone and shows('isle'))
    start()
    Screen().tap('OK')
    check('and the first one goes on where it was left', shows('teal'))
    check('its place has a picture', shell(f"run-as {APP} find files/ss_screenshots -name 9.png -size +1k").count('9.png') >= 2)


def save_file():
    fresh()
    write_save('A')
    start()
    shows('teal')
    palette()
    stop()
    shell(f'touch {SAVE}')
    start()
    check('a save file with a new date and the same content is no reason to ask', shows('crimson'))
    stop()

    write_save('B')
    before = place()
    start()
    asked = until(lambda: Screen().has('The save file has changed', 'CONTINUE', 'USE SAVE FILE'))
    check('another save file is a reason to ask', asked and save() == 'B')
    press(4)
    check('Back leaves both as they are', until(lambda: not running()) and save() == 'B' and place() == before)

    start()
    until(lambda: Screen().has('USE SAVE FILE'))
    Screen().tap('USE SAVE FILE')
    check('Use save file starts from the beginning', shows('teal'))
    palette()
    stop()
    check('and keeps the save file', save() == 'B')

    write_save('C')
    start()
    until(lambda: Screen().has('CONTINUE'))
    press(HOME)
    time.sleep(1)
    start()  # the question is still open, so this only brings the app back
    until(lambda: Screen().has('CONTINUE'))
    Screen().tap('CONTINUE')
    check('Continue goes on, even if the app was away during the question', shows('crimson'))
    palette()
    check('and the game is not frozen', until(lambda: scene() != 'crimson'))
    check('the save file is the one from back then', until(lambda: save() == 'B'), save())
    palette()
    palette()
    stop()

    write_save('')
    start()
    check('an empty save file is a reason to ask, too', until(lambda: Screen().has('missing or empty')))
    button, left = [(1, 304, 1), .06, (1, 304, 0), .4], [(3, 16, -1), .06, (3, 16, 0), .4]
    gamepad(*button, *button)
    check('a pad that only presses A replaces nothing', shows('teal') and save() == b'', scene(), save())
    close()
    start()
    until(lambda: Screen().has('missing or empty'))
    gamepad(*left, *left, *button)
    check('a pad can continue, too', shows('crimson') and until(lambda: save() == 'B'), scene(), save())


def broken():
    fresh()
    start()
    shows('teal')
    palette()
    stop()
    shell(f'cp {PLACE} {SAVES}/good.state')
    size = int(shell(f'stat -c %s {PLACE}'))
    broken_files = {
        'a cut state': f'head -c {size // 2} {SAVES}/good.state > {PLACE}',
        'a state without content': f'head -c {size} /dev/zero > {PLACE}',
        'an empty state': f': > {PLACE}',
    }
    for name, command in broken_files.items():
        shell(command)
        start()
        check(f'{name}: the game starts from the beginning', shows('teal'))
        close()

    start('Isle')
    shows('isle')
    press(HOME)
    until(lambda: shell(f'stat -c %s {SAVES}/Isle.ml9 2>/dev/null || true') > '15')
    time.sleep(1)
    close()
    shell(f'cp {SAVES}/Isle.ml9 {PLACE}')
    start()
    check('a state of another game: the game starts from the beginning', shows('teal'))
    close()

    shell(f'cp {SAVES}/good.state {PLACE}')
    start()
    until(lambda: setting('continuing_rom'), 4)
    close()
    check('an app that ends right after the start leaves a mark', setting('continuing_rom'))
    start()
    check('then the next start does without the place', shows('teal'))
    check('and takes the mark away', until(lambda: not setting('continuing_rom')))
    close()
    start()
    check('the one after that tries it again', shows('crimson'))
    check('and takes the mark away once the game runs', until(lambda: not setting('continuing_rom')))
    close()

    switch(False)
    before = place()
    start()
    check('switched off: the game starts from the beginning', shows('teal'))
    press(HOME)
    time.sleep(1.5)
    start('Isle')
    Screen().tap('OK')
    check('switched off: nothing is saved', shows('isle') and place() == before)
    close()
    switch(True)
    shell(f'rm {SAVES}/good.state')


def android():
    fresh()
    start()
    shows('teal')
    palette()
    press(L3, wait=1)
    press(DOWN, RIGHT, A)
    shell(f'input keyevent {A} {HOME}')
    check('Home right after Stop: the place is complete', until(place))
    time.sleep(1)
    start()
    check('Home right after Stop: and the game goes on from it', shows('crimson'))
    stop()

    # The library is open now or the app is in the background. A warm start takes less than a second.
    start(wait=False)
    time.sleep(.5)
    shell(f'input keyevent {HOME}')
    time.sleep(3)
    quiet = not running() and not has_sound()
    start()
    if Screen().has('Stop emulation?', 'OK') or Screen().has('OK'):
        Screen().tap('OK')
    check('a game that loads in the background waits there without sound', quiet and shows('crimson'))
    palette()
    check('and it runs afterwards', until(lambda: scene() != 'crimson') and has_sound())
    palette()
    palette()
    stop()

    start(wait=False)
    for _ in range(6):
        shell(f'input keyevent {L3}')
    time.sleep(2)
    press(B)
    palette()
    palette()
    check('the menu button during the start does not freeze the game', shows('teal') and has_sound())
    close()

    start()
    shows('crimson')  # what the last Stop has saved
    shell('settings put global always_finish_activities 1')
    try:
        before = place()
        press(HOME)
        check('Android closes the activity: the place is complete', saved_after(before))
        check('Android closes the activity: nothing goes on in the background', until(lambda: not has_sound()))
        time.sleep(1)
        shell(f'am start -W -n {ACTIVITY}')
        check('Android closes the activity: the game comes back', shows('crimson') and has_sound())
    finally:
        shell('settings delete global always_finish_activities')


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    for game in ('Gallery', 'Isle'):
        adb('push', str(ROOT / f'tools/panel-test/{game}.nds'), f'{FOLDER}/{game}.nds')
    shell(f"am force-stop {APP}; run-as {APP} sh -c 'echo \"<map></map>\" > shared_prefs/game_profiles.xml'")
    menu_test.write('thor_dual', '<boolean name="enabled" value="true" /><boolean name="oled" value="false" />')
    parts = {'leave': leave, 'save': save_file, 'broken': broken, 'android': android}
    for name in sys.argv[2:] or parts:
        shell('logcat -c')
        parts[name]()
        found = crashes()
        check(f'{name}: no crash', not found, found)
    fresh()
    print(f'{menu_test.passed} of {menu_test.passed + menu_test.failed} checks passed')
    sys.exit(menu_test.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
