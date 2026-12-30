"""Writes our own letters in the formats that DS games use for their fonts, so that the tests need no game.

A font here is a list of cells of the same size. A cell is a list of rows, and a row is a list of shades, 0 for clear.
"""
import random
import sys
from pathlib import Path
from struct import pack

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/panel-test'))
import gallery_art
import gallery_font

CHARACTERS = ''.join(gallery_font.glyphs())


# Three fonts, all from Gallery Sans

def boxed(cells, width, height):
    """Puts cells of any size into boxes of the same one, at the top left."""
    boxes = []
    for cell in cells:
        box = np.zeros((height, width), int)
        rows = np.asarray(cell, int)
        assert rows.shape[0] <= height and rows.shape[1] <= width, rows.shape
        box[:rows.shape[0], :rows.shape[1]] = rows
        boxes.append(box.tolist())
    return boxes


def thin():
    """Strokes of one pixel, in one color."""
    return boxed([[[int(c == '#') for c in row] for row in rows] for rows in gallery_font.glyphs().values()], 8, 9)


def soft(levels=3):
    """Half as large again, with soft edges in as many shades. The largest number is full ink."""
    cells = []
    for rows in gallery_font.glyphs().values():
        # Six dots for a pixel become four for one of the smaller pixels. Each dot already is the mean of 16.
        smooth = gallery_art.redraw(rows, 6)
        w, h = (-(-side // 4) * 4 for side in smooth.shape[::-1])
        smooth = np.pad(smooth, ((0, h - smooth.shape[0]), (0, w - smooth.shape[1])))
        cover = smooth.reshape(h // 4, 4, w // 4, 4).mean((1, 3))
        # The makers of a font see to it that even a dot has full ink somewhere.
        cells.append(np.floor(cover / max(cover.max(), .01) * levels + .5).astype(int))
    return boxed(cells, max(c.shape[1] for c in cells), max(c.shape[0] for c in cells))


def shadowed():
    """The thin font with a shadow to the lower right, in a color of its own."""
    cells = []
    for cell in thin():
        ink = np.pad(np.asarray(cell), ((0, 1), (0, 1)))
        moved = np.pad(np.asarray(cell), ((1, 0), (1, 0)))
        cells.append(np.where(ink > 0, 1, np.where(moved > 0, 2, 0)))
    return boxed(cells, 9, 10)


# The formats

def pictures(cells, bits):
    """The shades of each cell without gaps, the first pixel in the highest bits. Each cell starts with a new byte."""
    out = b''
    for cell in cells:
        text = ''.join(format(shade, f'0{bits}b') for row in cell for shade in row)
        text += '0' * (-len(text) % 8)
        out += int(text, 2).to_bytes(len(text) // 8, 'big')
    return out


def width_of(cell):
    return max((x + 1 for row in cell for x, shade in enumerate(row) if shade), default=0)


def nftr(cells, bits, turn=0, first=None):
    """The font format of Nintendo's own tools."""
    height, width = len(cells[0]), len(cells[0][0])
    data = pictures(cells, bits)
    size = len(data) // len(cells)

    def block(name, content):
        content += bytes(-len(content) % 4)
        return name + pack('<I', len(content) + 8) + content

    letters = block(b'PLGC', pack('<BBHbBBB', width, height, size, height - 2, width, bits, turn) + data)
    widths = block(b'HDWC', pack('<HHI', 0, len(cells) - 1, 0) + b''.join(pack('<bBb', 0, width_of(c), width_of(c) + 1) for c in cells))
    if first is None:
        # Which character has which cell, as pairs.
        pairs = b''.join(pack('<HH', ord(c), i) for i, c in enumerate(CHARACTERS[:len(cells)]))
        codes = block(b'PAMC', pack('<HHHHIH', 0, 0xFFFF, 2, 0, 0, len(cells)) + pairs + bytes(2))
    else:
        # The characters have the cells in a row.
        codes = block(b'PAMC', pack('<HHHHI', first, first + len(cells) - 1, 0, 0, 0) + pack('<HH', 0, 0))
    start = 16 + 28
    facts = block(b'FNIF', pack('<BBHbBBBIII', 0, height, 0, 0, width, width, 1, start + 8, start + len(letters) + 8,
                                start + len(letters) + len(widths) + 8))
    body = facts + letters + widths + codes
    return b'RTFN' + pack('<HHIHH', 0xFEFF, 0x0101, 16 + len(body), 16, 4) + body


def plain(cells, first=None):
    """The three files of a simpler format: the size, the widths and the pictures, in one bit for each pixel."""
    height, width = len(cells[0]), len(cells[0][0])
    head = pack('<4H', len(cells), 0, width, height)
    characters = map(ord, CHARACTERS) if first is None else range(first, first + len(cells))
    widths = b''.join(pack('<HBB', character, width_of(cell), 0) for character, cell in zip(characters, cells))
    return {'head': head, 'attr': b'LZ77' + pack_lz(widths), 'img': b'LZ77' + pack_lz(pictures(cells, 1))}


def pack_lz(data, longer=False):
    """The packing that the DS can undo by itself, or the other kind that knows longer repeats."""
    out = bytearray(pack('<I', len(data) << 8 | (0x11 if longer else 0x10)))
    most = 0x1000 if longer else 18
    latest = {}
    at = 0
    while at < len(data):
        flags, items = 0, b''
        for bit in range(8):
            if at >= len(data):
                break
            start = latest.get(data[at:at + 3])
            length = 0
            if start is not None and at - start <= 0x1000 and len(data) - at >= 3:
                while length < most and at + length < len(data) and data[start + length] == data[at + length]:
                    length += 1
            step = max(length, 1)
            if length >= 3:
                back = at - start - 1
                flags |= 0x80 >> bit
                if not longer:
                    items += bytes([length - 3 << 4 | back >> 8, back & 255])
                elif length <= 0x10:
                    items += bytes([length - 1 << 4 | back >> 8, back & 255])
                elif length <= 0x110:
                    items += bytes([length - 0x11 >> 4, (length - 0x11 & 15) << 4 | back >> 8, back & 255])
                else:
                    n = length - 0x111
                    items += bytes([0x10 | n >> 12, n >> 4 & 255, (n & 15) << 4 | back >> 8, back & 255])
            else:
                items += data[at:at + 1]
            for i in range(at, at + step):
                latest[data[i:i + 3]] = i
            at += step
        out += bytes([flags]) + items
    return bytes(out)


def archive(files):
    """Several files in one, without their names."""
    table, content = b'', b''
    for data in files:
        table += pack('<II', len(content), len(content) + len(data))
        content += data + b'\xFF' * (-len(data) % 4)
    blocks = b'BTAF' + pack('<IHH', 12 + len(table), len(files), 0) + table
    blocks += b'BTNF' + pack('<IIHH', 16, 4, 0, 1)
    blocks += b'GMIF' + pack('<I', 8 + len(content)) + content
    return b'NARC' + pack('<HHIHH', 0xFFFE, 0x0100, 16 + len(blocks), 16, 3) + blocks


def add_files(rom, files, start):
    """Writes the files of a game and the two lists that its header points to. Names can have one folder."""
    folders = {'': []}
    for name in files:
        folder, _, leaf = name.rpartition('/')
        folders.setdefault(folder, []).append((leaf, files[name]))
    order = [''] + sorted(f for f in folders if f)
    main, names, contents = b'', b'', []
    for number, folder in enumerate(order):
        main += pack('<IHH', len(order) * 8 + len(names), len(contents), len(order) if number == 0 else 0xF000)
        for leaf, data in folders[folder]:
            names += bytes([len(leaf)]) + leaf.encode('ascii')
            contents.append(data)
        if number == 0:
            for i, other in enumerate(order[1:], 1):
                names += bytes([0x80 | len(other)]) + other.encode('ascii') + pack('<H', 0xF000 + i)
        names += b'\0'
    list_at = start
    table_at = -(-(list_at + len(main) + len(names)) // 4) * 4
    at = -(-(table_at + len(contents) * 8) // 512) * 512
    table = b''
    for data in contents:
        table += pack('<II', at, at + len(data))
        if len(rom) < at + len(data):
            rom += bytes(at + len(data) - len(rom))
        rom[at:at + len(data)] = data
        at = -(-(at + len(data)) // 512) * 512
    rom[list_at:list_at + len(main) + len(names)] = main + names
    rom[table_at:table_at + len(table)] = table
    rom[0x40:0x50] = pack('<IIII', list_at, len(main) + len(names), table_at, len(table))
    return at


def noise(size, seed):
    return bytes(random.Random(seed).randrange(256) for _ in range(size))
