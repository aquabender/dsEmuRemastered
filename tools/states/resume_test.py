"""Leaves a game in every way there is and checks how it goes on at the next start.

Usage: python -B tools/states/resume_test.py <adb serial of a simulator> [--beside] [leave] [save] [write] [broken] [crash] [kill]
       [timing] [launcher]
Needs ANDROID_HOME, the debug app and one display of 1920x1080 (adb shell wm size 1920x1080).
It plays three scenes, which `python tools/panel-test/build.py` builds with --gallery, --isle and --off. It replaces their
states and save files, so it refuses to run on a real device.
Every part takes about a minute. With --beside the states and save files are next to the games. The app gets those files
from Android's own file service, which takes longer.
"""
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/menu'))
import menu_test
from menu_test import (A, APP, B, DOWN, FOLDER, L3, RIGHT, SAVES, Capture, Screen, adb, check, gamepad, has_sound, in_front, press,
                       shell, until)

BESIDE = '--beside' in sys.argv
if BESIDE:
    sys.argv.remove('--beside')
    SAVES = FOLDER
GAMES = 'Gallery', 'Isle', 'Off'
PLACE, SAVE = f'{SAVES}/Gallery.ml9', f'{SAVES}/Gallery.sav'
PREFERENCES = f'shared_prefs/{APP}_preferences.xml'
ACTIVITY = f'{APP}/me.magnum.melonds.ui.emulator.EmulatorActivity'
HOME, OVERVIEW, SLEEP, WAKE, PALETTE, DS_X = 3, 187, 223, 224, 99, 100
BANNERS = {'teal': (20, 93, 101), 'crimson': (150, 28, 44), 'gold': (207, 150, 36)}  # in the order of the palette button
ISLE = (8, 24, 56)
# A real pad, because Android's dialogs ignore the key events of `input`. The first press only shows where the cursor is.
PAD_A, PAD_LEFT = [(1, 304, 1), .06, (1, 304, 0), .4], [(3, 16, -1), .06, (3, 16, 0), .4]


def scene():
    """What the display shows: the color of the banner in the gallery, the isle or nothing of both."""
    def near(pixel, color):
        return max(abs(one - other) for one, other in zip(pixel, color)) < 12

    capture = Capture()
    for name, color in BANNERS.items():
        if near(capture.at(748, 210), color):
            return name
    return 'isle' if all(near(pixel, ISLE) for pixel in capture.area(range(610, 630), range(300, 500, 20))) else None


def shows(name, seconds=8):
    return until(lambda: scene() == name, seconds)


def plays(name):
    return shows(name) and until(has_sound)


def running():
    return 'EmulatorActivity' in in_front()


def start(game='Gallery', options='-W', before='', after=''):
    shell(f'{before} am start {options} -a {APP}.LAUNCH_ROM -n {ACTIVITY} --es PATH {FOLDER}/{game}.nds; {after}')


def close():
    """Ends the app at once, like Android's own cleaning up. It gets no chance to save anything."""
    shell(f'am force-stop {APP}')


def break_down():
    """Makes the app crash. The core handles wrong addresses itself, so this is what abort() does."""
    shell(f'run-as {APP} kill -ABRT $(pidof {APP})')
    until(lambda: not shell(f'pidof {APP} || true'))


def watched():
    """Whether the app has noted that a game is about to go on. It does that until the game runs."""
    return 'name="rom"' in shell(f'run-as {APP} cat shared_prefs/crash_watch.xml 2>/dev/null || true')


def waiting():
    """The places that have not arrived in the folder of the states."""
    return shell(f'run-as {APP} ls no_backup/left_off 2>/dev/null || true').splitlines()


def fresh():
    close()
    shell('rm -f ' + ' '.join(f'{SAVES}/{game}.{kind}' for game in GAMES for kind in ('ml?', 'sav')))
    prefer('use_rom_dir', f'<boolean name="use_rom_dir" value="{str(BESIDE).lower()}" />')
    switch(True)
    shell(f'run-as {APP} rm -rf no_backup/left_off shared_prefs/crash_watch.xml')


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


def pictures(action='-print'):
    """The places that have a picture. It is saved last."""
    return shell(f'run-as {APP} find files/ss_screenshots -name 9.png -size +1k {action}').splitlines()


def arrived():
    """Whether the place is complete in the folder of the states. The game can end before that."""
    return until(lambda: place() and not waiting())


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
    check('Stop saves the place', shows('crimson') and stop() and arrived())
    start()
    check('and the next start goes on from there', shows('crimson'))

    palette()
    before = place()
    press(HOME)
    check('leaving the app saves the place', saved_after(before))
    close()
    start()
    check('and it counts even if the app is gone afterwards', shows('gold'))

    palette()
    palette()
    before = place()
    press(SLEEP)
    asleep = saved_after(before)
    press(WAKE)
    check('sleep saves the place, and the game is still there afterwards', asleep and shows('crimson') and running())
    palette()
    check('it reacts after sleep', shows('gold'))

    shell(f'rm {PLACE}')
    pictures('-delete')
    press(OVERVIEW, wait=1)
    for _ in range(3):  # A swipe can miss while the overview is still opening. Then the game just goes on.
        shell('input swipe 960 600 960 0 120')
        gone = until(lambda: not shell(f'pidof {APP} || true'), 4)
        if gone:
            break
    check('swiping the app away in the overview saves the place', gone and place() and pictures())
    press(HOME)
    start()
    check('and the game goes on from it', shows('gold'))
    palette()

    start('Isle')
    Screen().tap('OK')
    check('another game replaces it', shows('isle'))
    press(HOME)
    until(lambda: shell(f'stat -c %s {SAVES}/Isle.ml9 2>/dev/null || true') > '15' and not waiting())
    time.sleep(1)
    shell(f'am kill {APP}')
    gone = not shell(f'pidof {APP} || true')
    shell(f'am start -W -n {ACTIVITY}')  # like a tap on the app in the overview
    check('Android brings the last game back, not the first one', gone and shows('isle'))
    start()
    Screen().tap('OK')
    check('and the first one goes on where it was left', shows('teal'))
    check('both places have a picture', len(pictures()) == 2)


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
    arrived()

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
    check('and the game is not frozen', shows('gold'))
    check('the save file is the one from back then', until(lambda: save() == 'B'), save())


def write():
    fresh()
    write_save('B')
    start()
    shows('teal')
    palette()
    stop()

    # By itself, the core writes a save file one or two seconds after a change. Here the app is gone by then.
    write_save('C')
    start()
    until(lambda: Screen().has('CONTINUE'))
    left, top, right, bottom = Screen().place('CONTINUE')
    shell(f'input tap {(left + right) // 2} {(top + bottom) // 2}; sleep .5; input keyevent {HOME}; sleep .4; am force-stop {APP}')
    check('leaving the app writes the save file, too', save() == 'B', save())
    start()
    check('so the next start has no reason to ask', shows('crimson'))
    stop()

    write_save('')
    start()
    check('an empty save file is a reason to ask, too', until(lambda: Screen().has('missing or empty')))
    gamepad(*PAD_A, *PAD_A)
    check('a pad that only presses A replaces nothing', shows('teal') and save() == b'', scene(), save())
    close()
    start()
    until(lambda: Screen().has('missing or empty'))
    gamepad(*PAD_LEFT, *PAD_LEFT, *PAD_A)
    check('a pad can continue, too', shows('crimson') and until(lambda: save() == 'B'), scene(), save())


def broken():
    fresh()
    start()
    shows('teal')
    palette()
    stop()
    arrived()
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
    until(lambda: shell(f'stat -c %s {SAVES}/Isle.ml9 2>/dev/null || true') > '15' and not waiting())
    time.sleep(1)
    close()
    shell(f'cp {SAVES}/Isle.ml9 {PLACE}')
    start()
    check('a state of another game: the game starts from the beginning', shows('teal'))
    close()

    shell(f'rm {PLACE}; mkdir {PLACE}; cp {SAVES}/good.state {PLACE}/')  # a folder in the way
    start()
    shows('teal')
    palette()
    check('a folder that does not take the place: Stop works', shows('crimson') and stop() and waiting())
    start()
    check('and the game goes on all the same', shows('crimson'))
    shell(f'rm -r {PLACE}')
    check('the next place arrives there', stop() and arrived())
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


def crash():
    fresh()
    start()
    shows('teal')
    palette()
    stop()
    arrived()
    before = place()

    def right_after_the_start(happens):
        start()
        noted = until(watched, 4)
        happens()
        return noted
    ended = right_after_the_start(close)
    start()
    check('an app that is ended right after the start is no reason to ask', ended and shows('crimson'))
    check('the note is gone once the game runs', until(lambda: not watched()))
    close()

    def asks():
        return until(lambda: Screen().has('The app crashed the last time', 'CONTINUE', 'START OVER'))
    crashed = right_after_the_start(break_down)
    start()
    check('a crash right after the start is one', crashed and asks())
    press(4)
    check('Back leaves everything as it is', until(lambda: not running()) and place() == before)
    start()
    check('so the next start asks again', asks())
    gamepad(*PAD_A, *PAD_A)
    check('a pad starts on Continue, and the game goes on', shows('crimson') and until(lambda: not watched()))
    palette()
    check('and it is not frozen', shows('gold'))
    close()
    right_after_the_start(break_down)
    start()
    asks()
    Screen().tap('START OVER')
    check('Start over starts from the beginning', shows('teal') and not watched())
    palette()
    check('and the place from then on counts', stop() and saved_after(before))
    start()
    check('without another question', shows('crimson'))
    shell('logcat -c')  # both crashes are part of the test


def kill():
    """Ends the app hard at many moments while it saves. Neither the new place nor the one before may be lost."""
    fresh()
    start()
    shows('teal')
    palette()
    stop()
    start()
    now, new, moments = 'crimson', [], (0, .04, .08, .1, .12, .14, .16, .18, .2, .24, .3, .6)
    for moment in moments:
        if not shows(now):
            break
        other = 'gold' if now == 'crimson' else 'crimson'
        for _ in range(1 if other == 'gold' else 2):  # past teal, which would look like a start from the beginning
            palette()
        if not shows(other):
            break
        shell(f'input keyevent {HOME}; sleep {moment}; am force-stop {APP}')
        rest = waiting()
        start()
        until(lambda: scene() in BANNERS)
        found = scene()
        if found == 'teal':
            break
        print(f'      {moment:.2f} s after Home: the {"new" if found == other else "old"} place', *rest)
        new.append(found == other)
        now = found
    check('no place is lost, whenever the app is ended', len(new) == len(moments), new)
    check('and after a moment it is the new one', new[-2:] == [True, True], new)


def timing():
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

    # The app is still there, so the start takes less than a second.
    start(options='', after=f'sleep 0.1; input keyevent {HOME}')
    time.sleep(3)
    quiet = not running() and not has_sound()
    shell(f'am start -W -n {ACTIVITY}')
    check('a game that loads in the background waits there without sound', quiet and shows('crimson'))
    palette()
    check('and it runs afterwards', plays('gold'))
    stop()

    start(options='')
    for _ in range(6):
        shell(f'input keyevent {L3}')
    time.sleep(2)
    if scene() is None:  # The menu is open. Without it, B would reach the game now and then, and that resets the scene.
        press(B)
    palette()
    check('the menu button during the start does not freeze the game', plays('teal'), scene(), has_sound())
    close()

    def left():
        return shell(f'ls {SAVES}/Off.ml9 2>/dev/null || true')
    start('Off')
    until(has_sound)
    time.sleep(.3)  # The game begins a moment after its sound, and before that it has no place to save.
    press(HOME, wait=2)
    before = left()
    shell(f'am start -W -n {ACTIVITY}')
    until(has_sound)
    shell(f'input keyevent --longpress {DS_X}')
    check('a game that switches the DS off ends', before and until(lambda: not running()))
    check('and leaves no place', until(lambda: not left()))

    def ends():
        start('Off')
        until(has_sound)
        time.sleep(.3)
        shell(f'input keyevent --longpress {DS_X}')
        return until(lambda: not running(), 3)
    # The app once missed about every fourth of these messages from the emulator.
    check('it ends every time, eight times in a row', all(ends() for _ in range(8)))


def launcher():
    """Some launchers clear the app before they start a game. Then a new screen opens before the old one is closed."""
    clear = '-W --activity-clear-task'
    fresh()
    start()
    shows('teal')
    palette()
    start('Isle', clear)
    check('a launcher that clears the app: another game replaces the first one', plays('isle'))
    start(options=clear)
    check('and the first one goes on where it was left', plays('crimson'))
    palette()
    start(options=clear)
    check('the same game again goes on, too', plays('gold'))
    palette()
    palette()
    start('Isle', clear, before=f'input keyevent {HOME};')
    check('the other one right after Home', plays('isle'))
    press(HOME, wait=2)
    start(options=clear)
    check('and the first one after a while', plays('crimson'))
    start('Isle', '--activity-clear-task')
    start('Gallery', '--activity-clear-task')
    start('Isle', clear)
    check('several starts in a row end with the last one', plays('isle'))
    start(options=clear)
    check('and lose no place', plays('crimson'))


def main():
    if shell('getprop ro.kernel.qemu') != '1' and shell('getprop ro.boot.qemu') != '1':
        sys.exit('This is not a simulator.')
    for game in GAMES:
        adb('push', str(ROOT / f'tools/panel-test/{game}.nds'), f'{FOLDER}/{game}.nds')
    shell(f"am force-stop {APP}; run-as {APP} sh -c 'echo \"<map></map>\" > shared_prefs/game_profiles.xml'")
    menu_test.write('thor_dual', '<boolean name="enabled" value="true" /><boolean name="oled" value="false" />')
    menu_test.forget_played()
    parts = {'leave': leave, 'save': save_file, 'write': write, 'broken': broken, 'crash': crash, 'kill': kill, 'timing': timing,
             'launcher': launcher}
    try:
        for name in sys.argv[2:] or parts:
            shell('logcat -c')
            parts[name]()
            found = crashes()
            check(f'{name}: no crash', not found, found)
    finally:
        fresh()
        prefer('use_rom_dir')
    print(f'{menu_test.passed} of {menu_test.passed + menu_test.failed} checks passed')
    sys.exit(menu_test.failed > 0)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
