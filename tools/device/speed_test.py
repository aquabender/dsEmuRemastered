"""Compares builds of the test app on a real device: how much work a game is, how fast it can run, and how warm the device gets.

Usage: python -B tools/device/speed_test.py <adb serial> <places.json> <name>=<app.apk>... [--rounds 2] [--heat <minutes>]
Needs ANDROID_HOME and Pillow. A round takes half a minute for each build and place. With --heat it plays the first place
for so many minutes with each build instead. Say "scenes" instead of a file with places to use this project's own ones.

A place is {"name": ..., "game": <file.nds>, "state": <file or null>, "values": {<fields of a game profile>}}.

"Twinleaf Test" is a second app beside the one that the owner plays with: gradlew :app:assembleGitHubProdDebug -PtestApp.
This script never touches any other app and changes no setting of the device. It ends when another Twinleaf is open or
when the device is locked. Games, states and saves go into the test app's private storage, which is emptied at the end.
"""
import argparse
import hashlib
import html
import json
import os
import re
import statistics
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SDK = Path(os.environ.get('ANDROID_HOME', ''))
APP = 'io.github.aquabender.twinleaf.test'
LOAD, FAST = 132, 133  # Android key codes that no controller has. The test app gets them for loading a state and for fast forward.
SHIFT = 59  # Does nothing by itself, but keeps the display on.
STUDIO = str(ROOT / 'tools/panel-test/Studio.nds')
SCENES = [
    {'name': 'Prism Studio', 'game': STUDIO, 'values': {'scale3d': 4}},
    {'name': 'Prism Studio, everything on', 'game': STUDIO, 'values': {'scale3d': 4, 'textures': 2, 'shadows': 2, 'rim': 2, 'sun': 2}},
]


def adb(*command, **options):
    return subprocess.run([str(SDK / 'platform-tools/adb'), '-s', given.serial, *command], check=True, capture_output=True, **options).stdout


def shell(command, **options):
    return adb('shell', command, text=True, encoding='utf-8', errors='replace', **options).strip()


def own(command):
    """Runs a command in the private storage of the test app."""
    return shell(f"run-as {APP} sh -c '{command}'")


def write(name, content):
    """Puts a file there. "adb shell" would take a byte 26 for the end of it on Windows, and exec-in does not wait for the device."""
    content = content if isinstance(content, bytes) else content.encode()
    digest = hashlib.sha256(content).hexdigest()
    if own(f'mkdir -p $(dirname {name}); sha256sum {name} 2> /dev/null || true')[:64] == digest:
        return
    adb('exec-in', f"run-as {APP} sh -c 'cat > {name}'", input=content)
    for _ in range(40):
        if own(f'sha256sum {name}')[:64] == digest:
            return
        time.sleep(.25)
    sys.exit(f'{name} did not arrive on the device as it is.')


def ready():
    """Ends the script if someone may be using the device."""
    # A closed app can leave a process behind. An open one has a screen, also when another app is in front of it.
    others = set(re.findall(r'ActivityRecord\S* \S+ (io\.github\.aquabender\.twinleaf[\w.]*)/', shell('dumpsys activity activities'))) - {APP}
    if others:
        sys.exit(f'Another Twinleaf is open: {", ".join(others)}. Please close it first.')
    if 'mWakefulness=Awake' not in shell('dumpsys power | grep mWakefulness=') or 'showing=true' in shell("dumpsys window | grep -A1 'KeyguardServiceDelegate' || true"):
        sys.exit('The device is off or locked. Please unlock it.')


def install(app):
    """Only a file with the name of the test app, so that this can never replace the one that the owner plays with."""
    tool = sorted((SDK / 'build-tools').iterdir())[-1] / 'aapt2'
    about = subprocess.run([str(tool), 'dump', 'badging', app], check=True, capture_output=True, encoding='utf-8').stdout
    name, version = re.match(r"package: name='([^']+)' versionCode='(\d+)'", about).groups()
    if name != APP:
        sys.exit(f'{app} is {name}, not the test app.')
    shell(f'am force-stop {APP}')
    adb('install', '-r', '-t', '-g', app)
    installed = shell(f'sha256sum $(pm path {APP} | head -1 | cut -d: -f2)')[:64]
    if installed != hashlib.sha256(Path(app).read_bytes()).hexdigest():
        sys.exit(f'{app} is not what is installed now.')
    # Without its version, the app takes these files for old ones and translates them.
    write(f'shared_prefs/{APP}_preferences.xml', f'<map><long name="last_version" value="{version}" /><string name="video_renderer">opengl</string>'
          '<string name="fps_counter_position">top_left</string><string name="fast_forward_speed_multiplier">-1</string><int name="volume" value="0" />'
          f'<set name="sram_dir"><string>file:///data/user/0/{APP}/files/saves</string></set></map>')
    write('files/controller_config.json', json.dumps({'inputMapper': [
        {'input': name, 'assignment': {'type': 'key', 'deviceId': None, 'keyCode': key}} for name, key in (('QUICK_LOAD', LOAD), ('FAST_FORWARD', FAST))]}))


def play(place):
    """Starts the game and goes to the place."""
    data = Path(place['game']).read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    name = f'games/{digest[:8]}.nds'
    shell(f'am force-stop {APP}')
    own('rm -rf files/saves; mkdir -p files/saves')
    write(f'files/{name}', data)
    if place.get('state'):
        write(f'files/saves/{digest[:8]}.ml0', Path(place['state']).read_bytes())
    key = {'code': data[12:16].decode(), 'region': chr(data[15]), 'revision': data[0x1e], 'sha256': digest}
    write('shared_prefs/game_profiles.xml',
          f'<map><string name="{digest}">{html.escape(json.dumps({"version": 2, "game": key, "values": place.get("values", {})}))}</string></map>')
    shell(f'am start -W -a {APP}.LAUNCH_ROM -n {APP}/me.magnum.melonds.ui.emulator.EmulatorActivity --es uri content://{APP}.games/{name} --ei start -1')
    for _ in range(12):
        before = work()
        time.sleep(1)
        if work() - before > 120:  # Even an empty DS needs more than that. A message in the place of the game does not.
            break
    else:
        sys.exit(f'{place["name"]} does not run. Please look at the device.')
    time.sleep(3)
    if place.get('state'):
        press(LOAD)  # At the start, the app would ask first, because the save file in the state is not on the device.
        time.sleep(3)


def press(key):
    """On the first display, whatever the other one is doing."""
    shell(f'input -d 0 keyevent {key}')


def work():
    """Processor time of the test app so far, in ms."""
    fields = shell(f'cat /proc/$(pidof {APP})/stat').rpartition(')')[2].split()
    return (int(fields[11]) + int(fields[12])) * 10


def clocks():
    """How long each group of processor cores has run at which speed so far, or nothing if the device does not tell."""
    groups = shell('for p in /sys/devices/system/cpu/cpufreq/policy*; do echo "= $p"; cat $p/stats/time_in_state 2> /dev/null; done')
    return [[tuple(map(int, row.split())) for row in group.split('\n')[1:] if re.fullmatch(r'\d+ \d+', row.strip())] for group in groups.split('= ')[1:]]


def speeds(before, after):
    """The mean speed of each group of cores in MHz."""
    found = []
    for old, new in zip(before, after):
        spent = [(speed, now - then) for (speed, now), (_, then) in zip(new, old)]
        whole = sum(time for _, time in spent)
        if whole:
            found.append(round(sum(speed * time for speed, time in spent) / whole / 1000))
    return found


def find_sensors():
    """The files with numbers that this device lets us read, by what they are about. Not every device has all of them."""
    found = {}
    zones = shell('for z in /sys/class/thermal/thermal_zone*; do echo "$z/temp $(cat $z/type 2> /dev/null) $(cat $z/temp 2> /dev/null)"; done')
    for path, kind in re.findall(r'^(\S+) (\S+) -?\d+$', zones, re.M):
        for name, start in (('processor', 'cpu-'), ('graphics', 'gpuss-'), ('board', 'xo-therm'), ('battery', 'battery')):
            if kind.startswith(start):
                found.setdefault(name, []).append(path)
    others = {'battery_a': '/sys/class/power_supply/battery/current_now', 'battery_v': '/sys/class/power_supply/battery/voltage_now',
              'usb_a': '/sys/class/power_supply/usb/current_now', 'usb_v': '/sys/class/power_supply/usb/voltage_now',
              'busy': '/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage'}
    for name, path in others.items():
        if re.match(r'-?\d+', shell(f'cat {path} 2> /dev/null || true')):
            found[name] = [path]
    return found


def read():
    """What the sensors say now: degrees, the power that the whole device uses in W, and how busy the graphics chip is in percent."""
    if not sensors:
        return {}
    values = [float(line.split()[0]) for line in shell('cat ' + ' '.join(path for paths in sensors.values() for path in paths)).split('\n')]
    raw, at = {}, 0
    for name, paths in sensors.items():
        raw[name], at = statistics.mean(values[at:at + len(paths)]), at + len(paths)
    now = {name: raw[name] / 1000 for name in ('processor', 'graphics', 'board', 'battery') if name in raw}
    if all(name in raw for name in ('battery_a', 'battery_v', 'usb_a', 'usb_v')):
        # What comes through the cable, without what goes into the battery. If the device needs more than that, the battery gives the rest.
        now['power'] = (raw['usb_a'] * raw['usb_v'] - raw['battery_a'] * raw['battery_v']) / 1e12
    if 'busy' in raw:
        now['busy'] = raw['busy']
    return now


def told(seen):
    """The mean of several readings, as text."""
    names = {'power': '{:.2f} W', 'busy': 'graphics {:.0f} % busy', 'processor': 'processor {:.1f} °C', 'graphics': 'graphics {:.1f} °C',
             'board': 'board {:.1f} °C', 'battery': 'battery {:.1f} °C'}
    return ', '.join(text.format(statistics.mean(one[name] for one in seen)) for name, text in names.items() if seen and name in seen[0])


def pictures(seconds):
    """The times between two pictures on the display, in ms, and what the sensors said meanwhile."""
    layer = next(line for line in shell('dumpsys SurfaceFlinger --list').splitlines() if line.startswith('SurfaceView') and '(BLAST)' in line and APP in line)
    shell('dumpsys SurfaceFlinger --latency-clear')
    stamps, seen, end = set(), [], time.monotonic() + seconds
    while time.monotonic() < end:
        time.sleep(.8)  # Android keeps the last 128 pictures.
        rows = re.findall(r'^\d+\t(\d+)\t\d+$', shell(f"dumpsys SurfaceFlinger --latency '{layer}'"), re.M)
        stamps.update(int(shown) for shown in rows if 0 < int(shown) < 2 ** 62)
        seen.append(read())
    ordered = sorted(stamps)
    return [(b - a) / 1e6 for a, b in zip(ordered, ordered[1:])], seen


def displays():
    return re.findall(r'^Display (\d+)', shell('dumpsys SurfaceFlinger --display-id'), re.M)


def picture(display):
    raw = adb('exec-out', f'screencap -d {display} 2> /dev/null')
    width, height = struct.unpack_from('<II', raw)
    return Image.frombuffer('RGBA', (width, height), raw[len(raw) - width * height * 4:], 'raw', 'RGBA', 0, 1).convert('RGB')


def corner(display, density):
    """The app's own number of pictures per second, in the upper left corner."""
    return picture(display).crop((0, 0, 300 * density // 260, 64 * density // 260)).resize((300, 64))


def look(place, name):
    """Keeps a picture of every display, to see that the right place was measured."""
    seen = [picture(display) for display in displays()]
    sheet = Image.new('RGB', (sum(x.width for x in seen), max(x.height for x in seen)))
    for index, one in enumerate(seen):
        sheet.paste(one, (sum(x.width for x in seen[:index]), 0))
    sheet.resize((sheet.width // 2, sheet.height // 2)).save(given.pictures / f'{re.sub("[^a-z0-9]+", "_", place["name"].lower())}_{name}.png')


def normal(seconds=10):
    speed, spent, began = clocks(), work(), time.monotonic()
    times, seen = pictures(seconds)
    share = (work() - spent) / (time.monotonic() - began)
    return (f'{1000 / statistics.mean(times):5.1f} pictures a second, 95 % within {statistics.quantiles(times, n=20)[18]:5.1f} ms, '
            f'processor {share:4.0f} ms a second, cores at {speeds(speed, clocks()) or "?"} MHz, {told(seen)}')


def fast(readings=9):
    density = int(re.findall(r'density: (\d+)', shell('wm density'))[-1])
    press(FAST)
    time.sleep(2)
    seen = []
    for _ in range(readings):
        seen.append(corner(displays()[0], density))
        time.sleep(.6)
    press(FAST)
    return seen


def compare(places, builds):
    for turn in range(given.rounds):
        # Forth and back, so that a device that gets warmer is the same for all of them.
        for name, app in builds if turn % 2 == 0 else builds[::-1]:
            install(app)
            rows = []
            for place in places:
                play(place)
                print(f'{turn + 1} {name:8} {place["name"]:34} {normal()}', flush=True)
                look(place, f'{name}_{turn + 1}')
                rows.append(fast())
            sheet = Image.new('RGB', (300 * len(rows[0]), 64 * len(rows)))
            for y, row in enumerate(rows):
                for x, seen in enumerate(row):
                    sheet.paste(seen, (300 * x, 64 * y))
            sheet.save(given.pictures / f'fast_{name}_{turn + 1}.png')


def wait_at_home(seconds):
    for _ in range(seconds // 10):
        press(SHIFT)
        time.sleep(10)


def settle():
    """Waits until the device does not get cooler any more, but not forever."""
    before = read()
    for _ in range(8):
        wait_at_home(60)
        now = read()
        if all(now[name] > before[name] - .5 for name in ('board', 'processor') if name in now):
            return
        before = now


def cool(goal):
    """Waits until the device is as cool as it was, but not forever, because the cable charges it and that warms it too."""
    end = time.monotonic() + 15 * 60
    while time.monotonic() < end:
        now = read()
        if all(now[name] <= goal[name] + more for name, more in (('battery', .3), ('board', .7), ('processor', 2)) if name in goal):
            return
        wait_at_home(30)
    print(f'  It did not get as cool as before: {told([read()])} instead of {told([goal])}', flush=True)


def heat(place, builds):
    """Plays the same place for a while with each build, and begins at the same warmth."""
    goal = None
    for name, app in builds:
        install(app)
        shell('input keyevent HOME')
        cool(goal) if goal else settle()
        first = read()
        goal = goal or first
        play(place)
        look(place, f'heat_{name}')
        speed, spent, began, seen = clocks(), work(), time.monotonic(), []
        while time.monotonic() - began < given.heat * 60:
            time.sleep(4)
            seen.append(read())
        look(place, f'heat_{name}_end')
        share = (work() - spent) / (time.monotonic() - began)
        minute = len(seen) // max(1, round(given.heat))
        print(f'{name:8} {place["name"]}, {given.heat} minutes: processor {share:4.0f} ms a second, cores at {speeds(speed, clocks()) or "?"} MHz\n'
              f'         before:          {told([first])}\n         the whole time:  {told(seen)}\n         the last minute: {told(seen[-minute:])}', flush=True)
        (given.pictures / f'heat_{name}.json').write_text(json.dumps(seen), 'utf-8')


def main():
    builds = [build.split('=', 1) for build in given.builds]
    places = SCENES if given.places == 'scenes' else json.loads(Path(given.places).read_text('utf-8'))
    global sensors
    ready()
    sensors = find_sensors()
    print('Pictures go to', given.pictures, '| at the start:', told([read()]))
    try:
        if given.heat:
            heat(places[0], builds)
        else:
            compare(places, builds)
    finally:
        shell(f'am force-stop {APP}; input keyevent HOME')
        print('The test app is empty again:', shell(f'pm clear {APP}') == 'Success' and not own('ls files/games files/saves 2> /dev/null || true'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('serial')
    parser.add_argument('places')
    parser.add_argument('builds', nargs='+')
    parser.add_argument('--rounds', type=int, default=2)
    parser.add_argument('--heat', type=float, default=0)
    parser.add_argument('--pictures', type=Path, help='a folder outside of the repository, because it shows the games')
    given = parser.parse_args()
    given.pictures = given.pictures or Path(tempfile.mkdtemp(prefix='twinleaf_speed_'))
    main()
