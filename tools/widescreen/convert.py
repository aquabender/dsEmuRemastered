"""Writes app/src/main/assets/widescreen.txt from the widescreen patches of TWiLight Menu++.

Usage: python -B tools/widescreen/convert.py
Reads one pinned commit from GitHub, about 550 small files. Python 3.10+, no packages.

A published patch is a cheat code. Only codes that check a number and then replace that same
number are converted, so the app never has to run a cheat code. Left out are patches that add
program code, follow pointers or write without checking, and patches for any version of a game.
Some patches also swap the pictures of the two screens, because only the upper one of a 3DS is wide.
They are left out too, since the pen would no longer point at the picture that the game expects.
Every converted patch has to change the same memory as the published one, or nothing is written.
"""
import json
import struct
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

COMMIT = 'f40a056d1af930adbda52850f41ef9fd3f16a059'
REPOSITORY = 'DS-Homebrew/TWiLightMenu'
OUTPUT = Path(__file__).resolve().parents[2] / 'app/src/main/assets/widescreen.txt'
OWN = 'TLRE-621A 02001F18:1555>199A/1C72 0200208C:1555>199A/1C72'
HEADER = f'''\
# Widescreen patches. Each line is one version of one game, named by its game code and the
# checksum in its ROM header, followed by the numbers that hold its 4:3 view ratio:
#   ADDRESS:ORIGINAL>16:10/16:9
# Addresses are in main memory. All values are 16-bit and hexadecimal. Values joined by commas
# are only written together, while every one of them still has a known value. A line without the
# value for 16:9 only supports 16:10.
#
# Converted by tools/widescreen/convert.py from TWiLight Menu++, which is licensed under GPL-3.0:
#   https://github.com/{REPOSITORY}/tree/{COMMIT}/resources/widescreen
# The addresses, the original values and the values for 16:10 are the work of its contributors.
# The values for 16:9 are calculated from them.

# Prism Road, this project's own test scene (tools/panel-test/road.c)
{OWN}

'''


def read(url):
    request = urllib.request.Request(url, headers={'User-Agent': 'widescreen-converter'})
    for attempt in range(3):
        try:
            with urllib.request.urlopen(request, timeout=30) as response:
                return response.read()
        except OSError:
            if attempt == 2:
                raise


def scaled(old, new):
    """The number for 16:9, if the one for 16:10 is the original times or divided by 1.2."""
    if old and abs(new - old * 1.2) <= 2:
        return round(old * 4 / 3)
    if old and abs(new - old / 1.2) <= 2:
        return round(old * 3 / 4)
    return old if old == new else None


def swaps_screens(old):
    """Bit 15 of the register at 0x04000304 says which screen is on top. Games clear it with BIC or this mask."""
    return old in (0x04000304, 0xFFFF7FFF) or old & 0x0FF00FFF == 0x03C00902


def convert(code):
    """Returns groups of {address: (old, 16:10, 16:9 or None)} in 16-bit units, or raises ValueError."""
    words = struct.unpack(f'<{len(code) // 4}I', code)
    checks, groups, current = [], [], None
    for command, value in zip(words[0::2], words[1::2]):
        kind, address = command >> 28, command & 0x0FFFFFFF
        if command in (0xD0000000, 0xD2000000):
            checks = checks[:-1] if command == 0xD0000000 else []
            current = None
        elif kind == 5 or (kind == 9 and value < 0x10000):
            checks.append((address, 4 if kind == 5 else 2, value))
            current = None
        elif kind in (0, 1):
            size = 4 if kind == 0 else 2
            known = {at: (width, number) for at, width, number in checks}
            if known.get(address, (0, 0))[0] != size:
                raise ValueError('writes a number it did not check')
            if current is None:
                # Every check counts, also of numbers that stay the same.
                current = {}
                for at, (width, number) in known.items():
                    for part in range(width // 2):
                        half = number >> 16 * part & 0xFFFF
                        current[at + 2 * part] = (half, half, half)
                groups.append(current)
            old, new = known[address][1], value if size == 4 else value & 0xFFFF
            if size == 4 and swaps_screens(old):
                raise ValueError('swaps the screens')
            full = scaled(old, new)
            for part in range(size // 2):
                shift = 16 * part
                current[address + 2 * part] = (old >> shift & 0xFFFF, new >> shift & 0xFFFF,
                                               None if full is None else full >> shift & 0xFFFF)
        else:
            raise ValueError('needs more than checking and replacing numbers')
    if not groups or any(not 0x02000000 <= at < 0x02400000 or at % 2 for group in groups for at in group):
        raise ValueError('is empty or leaves main memory')
    known = {}
    for group in groups:
        for at, (old, new, _) in group.items():
            if known.setdefault(at, (old, new)) != (old, new):
                raise ValueError('uses an address twice')
    return groups


def run(code, memory):
    """What a cheat engine does with a published patch. The memory maps addresses to 16-bit numbers."""
    words = struct.unpack(f'<{len(code) // 4}I', code)
    checks = [True]
    for command, value in zip(words[0::2], words[1::2]):
        kind, address = command >> 28, command & 0x0FFFFFFF
        if command == 0xD0000000:
            checks = checks[:-1] or [True]
        elif command == 0xD2000000:
            checks = [True]
        elif kind == 5:
            checks.append(checks[-1] and memory[address] | memory[address + 2] << 16 == value)
        elif kind == 9:
            checks.append(checks[-1] and memory[address] == value)
        elif checks[-1]:
            memory[address] = value & 0xFFFF
            if kind == 0:
                memory[address + 2] = value >> 16


def verify(name, code, groups):
    """Compares both on the game's own numbers, with each of them damaged, and on patched numbers."""
    before = {at: old for group in groups for at, (old, _, _) in group.items()}
    after = {at: new for group in groups for at, (_, new, _) in group.items()}
    for start in [before, after, *({**before, at: before[at] ^ 0x0808} for at in before)]:
        published, converted = dict(start), dict(start)
        run(code, published)
        for group in groups:
            if all(converted[at] in (old, new) for at, (old, new, _) in group.items()):
                converted.update({at: new for at, (_, new, _) in group.items()})
        assert published == converted, f'{name} does not do the same as the published patch'
        assert start is not before or converted == after != before, f'{name} changes nothing'


def line(version, groups):
    hasFull = all(full is not None for group in groups for _, _, full in group.values())
    return version + ' ' + ' '.join(','.join(
        f'{at:08X}:{old:04X}>{new:04X}' + (f'/{full:04X}' if hasFull else '')
        for at, (old, new, full) in sorted(group.items())) for group in groups)


def main():
    tree = json.loads(read(f'https://api.github.com/repos/{REPOSITORY}/git/trees/{COMMIT}?recursive=1'))
    assert not tree['truncated']
    names = [Path(entry['path']).stem for entry in tree['tree']
             if entry['path'].startswith('resources/widescreen/') and entry['path'].endswith('.bin') and entry['size']]
    base = f'https://raw.githubusercontent.com/{REPOSITORY}/{COMMIT}/resources/widescreen/'
    with ThreadPoolExecutor(8) as pool:
        codes = dict(zip(names, pool.map(lambda name: read(f'{base}{name}.bin'), names)))

    lines, left_out = [], {}
    for name in sorted(names):
        code, checksum = name.split('-')
        try:
            if int(checksum, 16) == 0xFFFF:
                raise ValueError('is for any version')
            groups = convert(codes[name])
            verify(name, codes[name], groups)
            lines.append(line(f'{code}-{int(checksum, 16):04X}', groups))
        except ValueError as reason:
            left_out.setdefault(str(reason), []).append(name)
    OUTPUT.write_text(HEADER + '\n'.join(lines) + '\n', encoding='utf-8', newline='\n')

    games = len({entry[:3] for entry in lines})
    full = [entry for entry in lines if '/' in entry]
    print(f'{len(codes)} patches read. {len(lines)} versions of {games} games written, {len(full)} of them with 16:9.')
    for reason, versions in left_out.items():
        print(f'Left out because it {reason}: {len(versions)}')


if __name__ == '__main__':
    main()
