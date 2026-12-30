"""The fonts of Prism Letters, packed into files the way DS games do it. Needs Python 3.10+, NumPy and Pillow.

  python letters_art.py    rewrite letters.bin and letters.files, which changes the ROM
"""
import sys
from pathlib import Path
from struct import pack

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'letters'))
import game_fonts as fonts

# Where the files start in the ROM. build.py puts them there.
START = 0x31000


def by_code(cells):
    """The letters in the order of their codes, from the space on. What the font does not have stays empty."""
    empty = [[0] * len(cells[0][0]) for _ in cells[0]]
    known = dict(zip(fonts.CHARACTERS, cells))
    return [known.get(chr(code), empty) for code in range(32, 127)]


def main():
    thin, soft, shadowed = map(by_code, (fonts.thin(), fonts.soft(), fonts.shadowed()))
    own = [fonts.nftr(cells, bits, first=32) for cells, bits in ((thin, 1), (soft, 2), (shadowed, 2))]
    # The program has its own copies, because reading a file from a DS card takes a lot of code.
    places, content = b'', b''
    for data in own:
        places += pack('<I', 4 * len(own) + len(content))
        content += data
    (here / 'letters.bin').write_bytes(places + content)

    files = {'readme.txt': b'Fonts of Prism Letters, an own test program of Twinleaf DS.\n',
             'font/soft.narc': fonts.pack_lz(fonts.archive([own[1]])),
             'font/shadowed.nftr': own[2],
             **{f'font/thin_{name}.bin': data for name, data in fonts.plain(thin, first=32).items()}}
    rom = bytearray(START)
    end = fonts.add_files(rom, files, START)
    # First what the header of the ROM says about them.
    (here / 'letters.files').write_bytes(rom[0x40:0x50] + rom[START:end])
    print('letters.bin', len(places + content), 'bytes, letters.files', end - START, 'bytes')


if __name__ == '__main__':
    main()
