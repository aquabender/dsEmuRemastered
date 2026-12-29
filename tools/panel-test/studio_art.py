"""Original art for Prism Studio. Needs Python 3.10+, NumPy and Pillow.

The pictures are small and coarse on purpose, like many textures in DS games. They have what
filters for textures often get wrong: curves, letters, single dots, thin lines, gradients,
several pictures on one sheet, and a tree whose trunk ends at the lower edge.

  python studio_art.py --bin                 rewrite studio.bin, which changes the ROM
  python studio_art.py --preview OUTPUT.png  all of them, enlarged
"""
import argparse
import hashlib
import math
from pathlib import Path

import numpy as np
from PIL import Image

import gallery_art as base
import gallery_font

here = Path(__file__).resolve().parent
HD = base.HD


def coarse(image):
    """One color per texel, taken from its middle. So borders become stairs."""
    return np.repeat(np.repeat(image[HD // 2::HD, HD // 2::HD], HD, 0), HD, 1)


def big(small):
    """Art that is drawn texel by texel, in the size that the encoders expect."""
    return np.repeat(np.repeat(np.asarray(small, float), HD, 0), HD, 1)


def eye(open_):
    """Between 1 for wide open and 0 for closed."""
    x, y = base.grid(32, 32)
    skin = base.lerp((.98, .80, .62), (.93, .68, .52), y / 32)
    out = skin
    dx, dy = (x - 16) / 13, (y - 17) / max(9.5 * open_, .8)
    white = dx * dx + dy * dy
    out = np.where((white < 1)[..., None], base.lerp((1, 1, 1), (.80, .86, .95), base.ramp(4, 20, 26 - y)), out)
    iris = np.hypot(x - 17, y - 17)
    ring = base.lerp((.10, .22, .50), (.28, .66, .90), base.ramp(10, 25, y))
    out = np.where(((iris < 7) & (white < 1))[..., None], ring, out)
    out = np.where(((iris < 3.4) & (white < 1))[..., None], np.array((.05, .06, .14)), out)
    out = np.where(((np.hypot(x - 14.2, y - 13.6) < 1.9) & (white < 1))[..., None], np.array((1, 1, 1)), out)
    lash = (np.abs(np.sqrt(np.maximum(white, 0)) - 1.05) < .13) & (y < 18 + 6 * (1 - open_))
    out = np.where(lash[..., None], np.array((.16, .08, .10)), out)
    brow = np.abs(np.hypot((x - 16) / 1.25, y - 20) - 17) < 1.1
    out = np.where((brow & (y < 6))[..., None], np.array((.36, .20, .14)), out)
    return base.solid(out)


def write(canvas, x, y, text, color):
    font = gallery_font.glyphs()
    for char in text:
        if char == ' ':
            x += 4
            continue
        rows = font[char]
        for j, row in enumerate(rows):
            for i, dot in enumerate(row):
                if dot == '#':
                    canvas[y + j, x + i] = color
        x += len(rows[0]) + 1


def sign():
    out = np.zeros((32, 64), int)
    out[2:30, 2:62] = 1
    out[3, 3] = out[3, 60] = out[28, 3] = out[28, 60] = 2
    write(out, 7, 6, 'Studio 7', 2)
    write(out, 7, 18, 'open 9-5!', 3)
    return out, [(.36, .20, .12), (.10, .30, .26), (.96, .97, .90), (1, .80, .26)]


def dots():
    out = np.zeros((32, 32), int)
    for x, y in ((4, 4), (9, 4), (15, 4), (4, 10), (10, 11), (16, 9)):
        out[y, x] = 1
    for i in range(12):
        out[16 + i, 2 + i] = 2          # one texel wide, straight down to the right
        out[18 + i // 2, 14 + i] = 3    # half as steep
        out[29, 16 + i] = 2
        out[24 + i // 6, 18 + i] = 1    # nearly level
    for y in range(12):
        for x in range(10):
            if (x + y) % 2:
                out[y + 1, x + 21] = 4  # a mixed color, as old art likes to make it
    return out, [(.10, .30, .56), (1, .88, .26), (1, 1, 1), (1, .34, .22), (.45, .70, .96)]


def tree():
    x, y = base.grid(64, 64)
    color, alpha = np.zeros((*x.shape, 3)), np.zeros(x.shape)

    def put(where, rgb):
        color[where], alpha[where] = np.broadcast_to(rgb, color.shape)[where], 1
    put((np.abs(x - 32) < 3.2 + base.ramp(52, 64, y) * 3) & (y > 34), base.lerp((.52, .33, .17), (.33, .19, .11), (x - 27) / 10))
    for ax, ay, bx, by in ((32, 48, 50, 38), (32, 52, 14, 43), (50, 38, 56, 40), (14, 43, 8, 46)):
        t = np.clip(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1)
        put(np.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)) < .75, (.42, .26, .14))
    for cx, cy, r in ((32, 24, 15), (19, 28, 10), (45, 27, 11), (25, 14, 10), (40, 13, 9.5), (52, 33, 5.5), (12, 34, 5)):
        inside = np.hypot(x - cx, y - cy) < r
        light = base.ramp(-r, r, (cx - x) * .6 + (cy - y))
        put(inside, base.lerp((.05, .30, .15), (.50, .82, .24), light))
    for cx, cy in ((24, 20), (38, 26), (46, 20), (18, 31), (31, 33), (34, 12)):
        put(np.hypot(x - cx, y - cy) < 1.7, (.93, .24, .20))
    return coarse(np.dstack([color, alpha]))


def sky():
    x, y = base.grid(64, 32)
    out = base.lerp((.16, .36, .74), (.98, .80, .62), base.ramp(0, 30, y))
    out = np.where((np.hypot(x - 45, y - 14) < 6.5)[..., None], np.array((1, .97, .80)), out)
    cloud = np.minimum(np.hypot((x - 16) / 2.2, y - 21), np.hypot((x - 24) / 1.8, y - 18)) < 4
    out = np.where(cloud[..., None], base.lerp((1, 1, 1), (.90, .74, .74), base.ramp(16, 25, y)), out)
    return base.solid(out)


def sheet():
    """Four pictures side by side without any room between them."""
    x, y = base.grid(64, 64)
    px, py = x % 32 - 16, y % 32 - 16
    part = (x >= 32) + 2 * (y >= 32)
    ground = np.array([(.86, .22, .18), (.16, .30, .78), (.96, .95, .90), (.12, .52, .26)])[part.astype(int)]
    ink = np.array([(1, .86, .24), (.96, .97, 1), (.92, .38, .16), (.80, .95, .45)])[part.astype(int)]
    angle = np.arctan2(py, px)
    star = np.hypot(px, py) < 8 + 4 * np.cos(5 * angle + math.pi / 2)
    wave = np.abs(py - 5 * np.sin(px / 32 * math.tau)) < 3
    balls = np.hypot((x % 32) % 16 - 8, (y % 32) % 16 - 8) < 4.6
    ring = np.abs(np.hypot(px, py) - 9) < 2.6
    mark = np.select([part == 0, part == 1, part == 2], [star, wave, balls], ring)
    return coarse(base.solid(np.where(mark[..., None], ink, ground)))


def stones():
    """Cobbles that go on over all four edges."""
    x, y = base.grid(64, 64)
    near, second, tone = np.full(x.shape, 99.), np.full(x.shape, 99.), np.zeros(x.shape)
    for j in range(5):
        for i in range(5):
            cx = (i + .5 + .32 * (base.cell(i, j, 7) - .5) + .5 * (j % 2)) * 12.8
            cy = (j + .5 + .32 * (base.cell(i, j, 9) - .5)) * 12.8
            # The closest of its copies in the tiles around.
            d = np.hypot((x - cx + 32) % 64 - 32, ((y - cy + 32) % 64 - 32) * 1.05)
            closer = d < near
            second = np.where(closer, near, np.minimum(second, d))
            tone = np.where(closer, base.cell(i, j, 3), tone)
            near = np.minimum(near, d)
    top = base.lerp((.55, .53, .56), (.72, .69, .66), tone)
    return base.solid(np.where((second - near < 2.2)[..., None], np.array((.33, .31, .36)), top))


def rug():
    x, y = base.grid(32, 32)
    out = np.where(((x + y) % 16 < 8)[..., None], np.array((.62, .14, .22)), np.array((.78, .24, .26)))
    out = np.where((np.hypot(x, y) < 14)[..., None], np.array((.96, .82, .46)), out)
    out = np.where((np.hypot(x, y) < 10)[..., None], np.array((.18, .24, .46)), out)
    out = np.where(((x > 28) | (y > 28))[..., None], np.array((.96, .82, .46)), out)
    return coarse(base.solid(out))


def glow():
    x, y = base.grid(32, 32)
    r = np.hypot(x - 16, y - 16) / 16
    return base.solid(base.lerp((1, .97, .80), (1, .66, .30), np.clip(r, 0, 1)), np.clip(1 - r, 0, 1) ** 1.6 * .8)


def glass():
    x, y = base.grid(32, 32)
    r = np.hypot(x - 16, y - 16)
    color = np.where((r < 9)[..., None], np.array((1, .72, .26)),
                     np.where(((x < 16) == (y < 16))[..., None], np.array((.22, .56, .92)), np.array((.26, .78, .52))))
    lead = (np.abs(r - 9) < 1) | ((np.abs(x - 16) < .8) & (r > 9)) | ((np.abs(y - 16) < .8) & (r > 9)) \
        | (np.maximum(np.abs(x - 16), np.abs(y - 16)) > 14.5)
    return base.solid(np.where(lead[..., None], np.array((.10, .10, .13)), color), np.where(lead, 1, .5))


def label():
    out = np.zeros((16, 64), int)
    out[0:16, 0:64] = 1
    out[0, [0, 63]] = out[15, [0, 63]] = 0
    write(out, 5, 4, 'Flat 1:1', 2)
    return out, [(1, 0, 1), (.10, .16, .34), (.98, .98, .94)]


def film():
    """The program draws the texels while it runs. Only the colors are here."""
    ramp = [base.lerp((.05, .07, .20), (.98, .62, .28), abs(8 - i) / 8) for i in range(16)]
    return np.zeros((32, 32), int), [tuple(c) for c in ramp]


def lamp():
    x, y = base.grid(16, 16)
    r = np.hypot(x - 8, y - 8)
    index = np.where(r < 3.5, 3, np.where(r < 5.5, 2, np.where(r < 7.6, 1, 0)))
    return index[HD // 2::HD, HD // 2::HD]


def lamp_colors():
    out = []
    for step in range(8):
        light = .35 + .65 * (.5 + .5 * math.cos(step / 8 * math.tau))
        out += [(1, 0, 1), (.30, .20, .18), (.95 * light, .55 * light, .20 * light), (light, .92 * light, .66 * light)]
    return out


def pack2(index):
    flat = index.reshape(-1)
    return bytes((flat[0::4] | flat[1::4] << 2 | flat[2::4] << 4 | flat[3::4] << 6).astype(np.uint8))


def build():
    result = []

    def add(name, fmt, w, h, texels, palette, clear0=False, aux=b''):
        result.append(dict(name=name, fmt=fmt, w=w, h=h, texels=texels, palette=[int(c) for c in palette],
                           clear0=clear0, aux=aux, images=[]))

    def colors(rgb):
        return base.to555(np.array(rgb))
    # The four steps of a blink share their colors.
    texels, palette = base.encode_indexed(3, np.concatenate([eye(o) for o in (1, .62, .28, .06)]))
    for step in range(4):
        add(f'eye{step}', 3, 32, 32, texels[512 * step:512 * (step + 1)], palette)
    index, rgb = sign()
    add('sign', 2, 64, 32, pack2(index), colors(rgb))
    index, rgb = dots()
    add('dots', 3, 32, 32, base.pack4(index), colors(rgb))
    texels, palette = base.encode_indexed(3, tree(), True)
    add('tree', 3, 64, 64, texels, palette, clear0=True)
    add('sky', 7, 64, 32, (base.to555(base.reduce(sky())[..., :3]) | 0x8000).astype('<u2').tobytes(), [])
    add('sheet', 4, 64, 64, *base.encode_indexed(4, sheet()))
    texels, palette, aux = base.encode_blocks(stones())
    add('stones', 5, 64, 64, texels, palette, aux=aux)
    add('rug', 3, 32, 32, *base.encode_indexed(3, rug()))
    add('glow', 6, 32, 32, *base.encode_alpha(glow(), 3))
    add('glass', 1, 32, 32, *base.encode_alpha(glass(), 5))
    index, rgb = label()
    add('label', 2, 64, 16, pack2(index), colors(rgb), clear0=True)
    index, rgb = film()
    add('film', 3, 32, 32, base.pack4(index), colors(rgb))
    add('lamp', 2, 16, 16, pack2(lamp()), colors(lamp_colors()), clear0=True)
    return result


def preview(textures, output):
    sheet_ = Image.new('RGB', (4 * 264 + 8, 4 * 264 + 8), (70, 44, 80))
    for slot, t in enumerate(textures):
        part = Image.fromarray((np.clip(base.decode(t), 0, 1) * 255).round().astype(np.uint8), 'RGBA')
        factor = 256 // max(part.size)
        part = part.resize((part.width * factor, part.height * factor), Image.Resampling.NEAREST)
        sheet_.paste(part, (slot % 4 * 264 + 8, slot // 4 * 264 + 8), part)
    sheet_.save(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--bin', action='store_true')
    parser.add_argument('--preview', type=Path)
    options = parser.parse_args()
    art = build()
    if options.bin:
        data = base.data_file(art)
        (here / 'studio.bin').write_bytes(data)
        print('studio.bin', len(data), 'bytes', hashlib.sha256(data).hexdigest())
        print('enum {', ', '.join(t['name'].upper() for t in art) + ', COUNT };')
    if options.preview:
        preview(art, options.preview)
