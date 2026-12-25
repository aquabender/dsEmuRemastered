"""Original art for Prism Gallery. Needs Python 3.10+, NumPy and Pillow.

Every texture is drawn once at eight times its DS size. The DS versions in gallery.bin
are reduced from those drawings. The same drawings become the HD pack, so nothing here
is traced or copied from a game.

  python gallery_art.py --bin                 rewrite gallery.bin, which changes the ROM
  python gallery_art.py --pack ROM OUTPUT     build the HD pack for that exact ROM
  python gallery_art.py --preview OUTPUT.png  DS art beside its HD version
"""
import argparse
import hashlib
import io
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import gallery_font

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / 'packs'))
import twinpack  # noqa: E402

HD = 8


def grid(w, h):
    return np.meshgrid((np.arange(w * HD) + .5) / HD, (np.arange(h * HD) + .5) / HD)


def ramp(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    t = np.asarray(t)[..., None]
    return np.asarray(a) * (1 - t) + np.asarray(b) * t


def cell(ix, iy, seed):
    """A repeatable pseudorandom value from 0 to 1 for each integer cell."""
    h = (np.asarray(ix, np.int64) * 374761393 + np.asarray(iy, np.int64) * 668265263 + seed * 1274126177) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return ((h ^ (h >> 16)) & 0xffff) / 65535


def noise(x, y, cx, cy, w, h, seed):
    """Smooth value noise with cells of cx by cy texels. It tiles over w by h."""
    fx, fy = x / cx, y / cy
    ix, iy = np.floor(fx), np.floor(fy)
    tx, ty = fx - ix, fy - iy
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    nx, ny = round(w / cx), round(h / cy)

    def at(a, b):
        return cell((ix + a) % nx, (iy + b) % ny, seed)
    return (at(0, 0) * (1 - tx) + at(1, 0) * tx) * (1 - ty) + (at(0, 1) * (1 - tx) + at(1, 1) * tx) * ty


def rounded(px, py, hx, hy, r):
    """Signed distance to a rounded box centered on the origin."""
    qx, qy = np.abs(px) - (hx - r), np.abs(py) - (hy - r)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def edge(d):
    """Coverage of a signed distance, one HD pixel soft."""
    return np.clip(.5 - d * HD / 1.4, 0, 1)


def solid(rgb, alpha=None):
    a = np.ones(rgb.shape[:2]) if alpha is None else alpha
    return np.dstack([np.clip(rgb, 0, 1), np.clip(a, 0, 1)])


def draw(w, h, paint, over=2):
    """Antialiased vector drawing in texel units."""
    s = HD * over
    image = Image.new('RGBA', (w * s, h * s), (0, 0, 0, 0))
    paint(ImageDraw.Draw(image), lambda pts: [(x * s, y * s) for x, y in pts], s)
    premul = np.asarray(image, float) / 255
    premul[..., :3] *= premul[..., 3:]
    small = premul.reshape(h * HD, over, w * HD, over, 4).mean((1, 3))
    small[..., :3] /= np.maximum(small[..., 3:], 1e-6)
    return small


def brick():
    x, y = grid(64, 64)
    row = np.floor(y / 16)
    bx = (x + 16 * (row % 2)) % 64
    u, v = bx % 32 - 16, y % 16 - 8
    column = np.floor(bx / 32)
    rough = noise(x, y, 1, 1, 64, 64, 5) * .5 + noise(x, y, 4, 4, 64, 64, 6) * .5
    d = rounded(u, v, 15, 7, 2.2) + (rough - .5) * .9
    grain = noise(x, y, .5, .5, 64, 64, 7) * .5 + noise(x, y, 2, 2, 64, 64, 8) * .3 + noise(x, y, 8, 8, 64, 64, 9) * .2
    base = lerp([.50, .20, .17], [.78, .42, .29], cell(column, row, 3))
    bevel = ramp(-2.6, -.2, d)
    light = -(u / 16 * .45 + v / 8) * bevel
    face = base * (.80 + .40 * grain)[..., None] * (1 + .42 * light)[..., None]
    pits = ramp(.70, .82, noise(x, y, 2, 2, 64, 64, 10))
    face = face * (1 - .30 * pits)[..., None]
    joint = np.array([.47, .43, .42]) * (.62 + .45 * noise(x, y, .5, .5, 64, 64, 11))[..., None]
    joint = joint * (1 - .45 * ramp(1.2, 0, d))[..., None]
    return solid(joint + (face - joint) * edge(d)[..., None])


def planks():
    x, y = grid(64, 64)
    n = np.floor(x / 16)
    u = x % 16
    joint = np.array([20., 52., 8., 38.])[n.astype(int)]
    piece = np.where(y > joint, 1, 0)
    tone = cell(n, piece, 21)
    warp = noise(x, y, 8, 32, 64, 64, 22) * 5 + noise(x, y, 4, 16, 64, 64, 23) * 1.6
    rings = .5 + .5 * np.sin((u + warp + tone * 9) * 1.9)
    fine = noise(x, y, .25, 8, 64, 64, 24)
    base = lerp([.40, .235, .125], [.60, .385, .215], tone)
    wood = base * (.80 + .22 * rings + .20 * fine)[..., None]
    gap = np.minimum(np.minimum(u, 16 - u), np.abs(y - joint) * 1.3)
    wood = wood * (1 - .72 * ramp(.95, .15, gap))[..., None]
    wood = wood * (1 + .20 * (ramp(.8, 1.4, u) - ramp(1.4, 2.6, u)))[..., None]
    for nx in (3.5, 12.5):
        for ny in (-3., 3.):
            d = np.hypot(u - nx, y - joint - ny) - .75
            wood = lerp(0, 1, edge(d)) * np.array([.17, .13, .11]) * (1.2 - .5 * (d + .8))[..., None] \
                + wood * (1 - edge(d))[..., None]
    return solid(wood)


def crate():
    x, y = grid(64, 64)

    def boards(px, py, seed):
        n = np.floor(py / 12)
        grain = noise(px, py, 8, 1, 64, 60, seed) * .55 + noise(px, py, 4, .5, 64, 60, seed + 1) * .45
        tone = lerp([.55, .36, .19], [.70, .49, .28], cell(n, 0, seed + 2))
        v = py % 12
        return tone * (.74 + .46 * grain)[..., None] * (1 - .6 * ramp(.9, .1, np.minimum(v, 12 - v)))[..., None]

    face = boards(x, y - 2, 31) * .80
    # A diagonal brace, then the frame. Each casts a short shadow down and right.
    along, across = (x + y) / math.sqrt(2), (x - y) / math.sqrt(2)
    brace = np.abs(across) - 5
    face = face * (1 - .45 * ramp(2.6, 0, np.abs(across + .9) - 5))[..., None]
    wood = np.array([.72, .50, .29]) * (.74 + .42 * noise(along % 64, across % 64, 8, 1, 64, 64, 41))[..., None]
    wood = wood * (1 - .20 * across / 5)[..., None]
    face = face + (wood - face) * edge(brace)[..., None]
    inner = np.maximum(np.abs(x - 32), np.abs(y - 32))
    face = face * (1 - .50 * ramp(-3.0, 0, inner - 23.5))[..., None]
    side = np.abs(x - 32) > np.abs(y - 32)
    length = np.where(side, y, x)
    depth = np.where(side, x, y)
    frame = np.array([.80, .58, .34]) * (.74 + .42 * noise(length, depth, 8, 1, 64, 64, 51))[..., None]
    rim = 32 - inner
    frame = frame * (1 - .5 * ramp(1.0, .1, np.minimum(rim, 8.5 - rim)))[..., None]
    lit = np.where(side, 32 - x, 32 - y) / 32
    frame = frame * (1 + .12 * lit)[..., None]
    miter = np.abs(np.abs(x - 32) - np.abs(y - 32))
    frame = frame * (1 - .42 * ramp(.7, .05, miter))[..., None]
    face = face + (frame - face) * edge(23.5 - inner)[..., None]
    for cx in (4.3, 59.7):
        for cy in (4.3, 59.7):
            d = np.hypot(x - cx, y - cy) - 1.5
            shine = .55 - .22 * ((x - cx) + (y - cy))
            face = face * (1 - .5 * ramp(1.2, 0, d))[..., None]
            face = face + (np.array([.55, .57, .62]) * (shine + .3)[..., None] - face) * edge(d)[..., None]
    return solid(face)


# Field, trim, emblem and shade for each banner palette.
BANNERS = {
    'teal': [(.05, .36, .40), (.93, .78, .42), (.88, .96, .92), (.03, .24, .29)],
    'crimson': [(.58, .10, .16), (.95, .82, .50), (.99, .91, .82), (.40, .05, .11)],
    'gold': [(.80, .57, .13), (.32, .18, .10), (.99, .95, .80), (.64, .42, .07)],
}


def banner_labels():
    """Soft coverage for the four flat colors of the banner."""
    x, y = grid(32, 64)

    def leaf(angle, cx, cy, size):
        a = math.radians(angle)
        px, py = x - cx, y - cy
        along = px * math.cos(a) + py * math.sin(a)
        across = -px * math.sin(a) + py * math.cos(a)
        half, bend = size / 2, size * .27
        radius = (half * half + bend * bend) / (2 * bend)
        lens = np.maximum(np.hypot(along - half, across - (radius - bend)) - radius,
                          np.hypot(along - half, across + (radius - bend)) - radius)
        vein = np.maximum(np.abs(across) - .55, along - size * .80)
        return np.maximum(lens, -vein)

    emblem = np.minimum(leaf(-120, 16, 43, 23), leaf(-60, 16, 43, 23))
    stem = np.maximum(np.abs(x - 16 - .006 * (y - 41) ** 2) - .85, np.maximum(40 - y, y - 53))
    emblem = np.minimum(emblem, stem)
    inset = np.minimum(np.minimum(x, 32 - x), np.minimum(y, 64 - y))
    trim = np.abs(inset - 2) - 1
    fold = np.sin(x / 32 * math.tau * 1.5 + .6)
    shade = ramp(.35, .75, fold)
    weights = np.zeros((*x.shape, 4))
    e, t = edge(emblem), edge(trim)
    weights[..., 2] = e
    weights[..., 1] = t * (1 - e)
    weights[..., 3] = shade * (1 - e) * (1 - t)
    weights[..., 0] = 1 - weights.sum(-1)
    return weights


def banner(colors):
    x, y = grid(32, 64)
    weave = .93 + .10 * noise(x, y, .5, .25, 32, 64, 61) + .05 * np.sin(y * math.pi * 4) * np.sin(x * math.pi * 4)
    return solid((banner_labels() @ np.array(colors)) * weave[..., None])


def fern():
    def paint(pen, pts, s):
        fronds = [(4, 30, .55), (60, 32, .55), (12, 12, .70), (53, 13, .70), (24, 5, .85), (43, 4, .85), (33, 9, 1.)]
        for index, (tx, ty, light) in enumerate(fronds):
            bx, by = 32 + (index % 3 - 1) * 1.5, 63
            mx, my = (bx + tx) / 2, min(by, ty) + 6 if index < 2 else (by + ty) / 2 - 9
            steps = 17
            curve = [((1 - t) ** 2 * bx + 2 * t * (1 - t) * mx + t * t * tx,
                      (1 - t) ** 2 * by + 2 * t * (1 - t) * my + t * t * ty)
                     for t in (i / steps for i in range(steps + 1))]
            dark = tuple(int(255 * c * light) for c in (.16, .42, .20))
            for i in range(3, steps + 1):
                (x0, y0), (x1, y1) = curve[i - 1], curve[i]
                dx, dy = x1 - x0, y1 - y0
                norm = math.hypot(dx, dy)
                dx, dy = dx / norm, dy / norm
                size = 9.5 * math.sin(math.pi * min(1, (i + 1.5) / (steps + 2.5))) ** .7 + 1.4
                for side in (-1, 1):
                    ax, ay = dx * .62 - side * dy * .80, dy * .62 + side * dx * .80
                    nx, ny = -ay, ax
                    tip = (x1 + ax * size, y1 + ay * size)
                    wide = 1.15 + size * .11
                    shape = [(x1, y1)] + [(x1 + ax * size * f + nx * wide * w, y1 + ay * size * f + ny * wide * w)
                                          for f, w in ((.22, .8), (.5, 1.), (.8, .55))] + [tip] + \
                            [(x1 + ax * size * f - nx * wide * w, y1 + ay * size * f - ny * wide * w)
                             for f, w in ((.8, .55), (.5, 1.), (.22, .8))]
                    tone = light * (.92 + .16 * (side > 0) + .22 * i / steps)
                    pen.polygon(pts(shape), fill=tuple(min(255, int(255 * c * tone)) for c in (.30, .62, .25)) + (255,))
                    pen.line(pts([(x1, y1), (x1 + ax * size * .85, y1 + ay * size * .85)]), fill=dark + (255,),
                             width=max(1, int(s * .22)))
            pen.line(pts(curve), fill=dark + (255,), width=int(s * .9), joint='curve')
    return draw(64, 64, paint)


def glass():
    x, y = grid(32, 32)
    a, b = (x + y) / 8, (x - y) / 8
    ia, ib = np.floor(a), np.floor(b)
    near = np.minimum(np.abs(a - np.round(a)), np.abs(b - np.round(b))) * 8 / math.sqrt(2)
    rim = np.minimum(np.minimum(x, 32 - x), np.minimum(y, 32 - y))
    lead = np.minimum(near - .62, rim - 1.6)
    hues = np.array([(.10, .66, .70), (.95, .66, .20), (.86, .24, .36), (.36, .50, .90)])
    pane = hues[((ia % 4) + 2 * (ib % 2)).astype(int) % 4]
    ripple = .82 + .30 * noise(x, y, 4, 4, 32, 32, 71) + .10 * noise(x, y, 1, 1, 32, 32, 72)
    glow = ramp(5, 0, near) * .18
    color = pane * (ripple + glow)[..., None]
    k = edge(lead)
    metal = np.array([.16, .17, .20]) * (1.1 + .9 * ramp(-.6, .1, lead))[..., None]
    return solid(color + (metal - color) * k[..., None], .50 * (1 - k) + k)


def halo():
    x, y = grid(32, 32)
    r = np.hypot(x - 16, y - 16) / 16
    color = lerp([1., .97, .82], [1., .62, .22], ramp(0, .8, r))
    return solid(color, .92 * np.clip(1 - r, 0, 1) ** 1.6)


def painting():
    x, y = grid(64, 64)
    sky = lerp([.16, .26, .52], [.98, .72, .52], ramp(6, 40, y))
    band = noise(x, y, 16, 2, 64, 64, 81) * ramp(6, 14, y) * ramp(34, 24, y)
    sky = sky + (np.array([1., .86, .74]) - sky) * (.55 * ramp(.55, .85, band))[..., None]
    sun = np.hypot(x - 43, y - 25)
    sky = sky + np.array([.50, .30, .10]) * (ramp(20, 5, sun) * .7)[..., None]
    out = sky + (np.array([1., .95, .76]) - sky) * edge(sun - 5.6)[..., None]
    for seed, base, height, color in ((91, 37, 17, (.46, .42, .60)), (92, 40, 11, (.27, .30, .47)),
                                      (93, 43, 7, (.13, .20, .31))):
        ridge = base - height * (noise(x, y * 0, 16, 64, 64, 64, seed) * .65 + noise(x, y * 0, 4, 64, 64, 64, seed) * .27
                                 + noise(x, y * 0, 1, 64, 64, 64, seed) * .08)
        shade = np.array(color) * (1.12 - .30 * noise(x + y * .7, y, 4, 8, 64, 64, seed + 9))[..., None]
        out = out + (shade - out) * edge(ridge - y)[..., None]
    lake = lerp([.86, .60, .50], [.12, .22, .38], ramp(43, 60, y))
    glint = noise(x, y, 8, .5, 64, 64, 95) * ramp(13, 2, np.abs(x - 43)) * ramp(43, 47, y)
    lake = lake + (np.array([1., .90, .70]) - lake) * ramp(.45, .8, glint)[..., None]
    out = out + (lake - out) * edge(43.5 - y)[..., None]
    inner = np.minimum(np.minimum(x, 64 - x), np.minimum(y, 64 - y))
    lit = np.where(np.abs(x - 32) > np.abs(y - 32), 32 - x, 32 - y) / 32
    wave = .5 + .5 * np.cos((inner - .5) * 2.05)
    frame = np.array([.80, .60, .26]) * (.55 + .40 * wave + .30 * lit)[..., None]
    out = out * (1 - .5 * ramp(8, 5.8, inner))[..., None]
    return solid(out + (frame - out) * edge(inner - 6)[..., None])


def tapestry():
    x, y = grid(64, 64)
    u, v = np.abs(x - 32), np.abs(y - 28)
    cream, navy, rust, sage = (np.array(c) for c in ((.93, .87, .73), (.13, .18, .36), (.72, .27, .17), (.40, .56, .42)))
    out = np.broadcast_to(navy, (*x.shape, 3)).copy()

    def lay(color, d):
        nonlocal out
        out = out + (color - out) * edge(d)[..., None]
    diamond = u + v
    for size, color in ((26, rust), (22.5, cream), (20.5, navy), (16, sage), (12.5, cream), (10.5, rust), (4.5, cream)):
        lay(color, (diamond - size) / math.sqrt(2))
    for sx in (0, 1):
        for sy in (0, 1):
            cx, cy = np.abs(u - 23.5), np.abs(v - 19.5)
            lay(cream, (cx + cy - 5.2) / math.sqrt(2))
            lay(rust, (cx + cy - 3) / math.sqrt(2))
    rim = np.minimum(np.minimum(x, 64 - x), np.minimum(y, 56 - y))
    lay(cream, rim - 4)
    zig = np.abs((np.where(np.abs(x - 32) - 32 > np.abs(y - 28) - 28, y, x) % 4) - 2)
    lay(rust, np.maximum(rim - 3.2, .9 - rim + zig * .6))
    thread = .88 + .12 * np.sin(x * math.pi * 2) * np.sin(y * math.pi * 2) + .10 * noise(x, y, .5, .5, 64, 64, 101)
    out = out * thread[..., None]
    alpha = edge(y - 56)
    tassel = np.maximum(np.abs(x % 4 - 2) - (1.15 - .06 * (y - 56)), np.maximum(55.5 - y, y - 63.2))
    k = edge(tassel) * (1 - alpha)
    out = out + (cream * (.75 + .3 * noise(x, y, .5, 4, 64, 64, 102))[..., None] - out) * k[..., None]
    return solid(out, np.maximum(alpha, k))


def plaque():
    """Deliberately left out of the pack, so it must always show the DS art."""
    x, y = grid(64, 16)
    d = rounded(x - 32, y - 8, 31.2, 7.2, 2)
    out = lerp([.86, .70, .36], [.62, .44, .17], y / 16)
    out = lerp(0, 1, edge(d)) * out + (1 - edge(d))[..., None] * np.array([.26, .17, .06])
    out = out * (1 - .45 * ramp(-2.2, 0, d) * (y > 8))[..., None]
    font, text = gallery_font.glyphs(), 'ORIGINAL'
    left = (64 - sum(len(font[c][0]) + 1 for c in text) + 1) // 2
    for char in text:
        for j, line in enumerate(font[char]):
            for i, mark in enumerate(line):
                if mark == '#':
                    out[(j + 5) * HD:(j + 6) * HD, (left + i) * HD:(left + i + 1) * HD] = (.26, .17, .06)
        left += len(font[char][0]) + 1
    return solid(out)


# ---- DS texture encoding ----

def reduce(image):
    """Average each HD block into one DS texel, weighting color by coverage."""
    h, w = image.shape[0] // HD, image.shape[1] // HD
    premul = image.copy()
    premul[..., :3] *= premul[..., 3:]
    small = premul.reshape(h, HD, w, HD, 4).mean((1, 3))
    small[..., :3] /= np.maximum(small[..., 3:], 1e-6)
    return small


def to555(rgb):
    q = np.rint(np.clip(rgb, 0, 1) * 31).astype(int)
    return q[..., 0] | (q[..., 1] << 5) | (q[..., 2] << 10)


def from555(value):
    value = np.asarray(value)
    return np.stack([(value >> shift) & 31 for shift in (0, 5, 10)], -1) / 31


def choose(rgb, count):
    """A small palette for a list of colors, then the closest entry for each."""
    strip = Image.fromarray((np.clip(rgb, 0, 1) * 255).round().astype(np.uint8)[None], 'RGB')
    table = strip.quantize(count, Image.Quantize.MEDIANCUT, kmeans=8, dither=Image.Dither.NONE).getpalette()
    table = np.array(table[:3 * count], float).reshape(-1, 3) / 255
    palette = sorted(set(int(c) for c in np.atleast_1d(to555(table))),
                     key=lambda c: sum(((c >> s) & 31) * k for s, k in ((0, 3), (5, 6), (10, 1))))
    distance = ((rgb[:, None] - from555(palette)[None]) ** 2 * np.array([3, 6, 1])).sum(-1)
    return palette, distance.argmin(1)


def pack4(index):
    flat = index.reshape(-1).astype(np.uint8)
    return bytes(flat[0::2] | (flat[1::2] << 4))


def encode_indexed(fmt, image, clear0=False):
    small = reduce(image)
    rgb, visible = small[..., :3].reshape(-1, 3), small[..., 3].reshape(-1) >= .5
    first = 1 if clear0 else 0
    colors, nearest = choose(rgb[visible], (16 if fmt == 3 else 256) - first)
    index = np.zeros(len(rgb), int)
    index[visible] = nearest + first
    # Magenta in the transparent slot makes a wrong color 0 rule obvious.
    colors = ([0x7c1f] if clear0 else []) + colors
    return pack4(index) if fmt == 3 else bytes(index.astype(np.uint8)), colors


def encode_alpha(image, color_bits):
    small = reduce(image)
    colors, nearest = choose(small[..., :3].reshape(-1, 3), 1 << color_bits)
    levels = (1 << (8 - color_bits)) - 1
    alpha = np.rint(small[..., 3].reshape(-1) * levels).astype(int)
    return bytes((nearest | (alpha << color_bits)).astype(np.uint8)), colors


def encode_blocks(image):
    """The DS 4x4 block format, picking the best of its four color modes per block."""
    small = reduce(image)
    h, w = small.shape[:2]
    palette, texels, aux = [], bytearray(), bytearray()

    def place(colors):
        for start in range(0, len(palette) - len(colors) + 1, 2):
            if palette[start:start + len(colors)] == colors:
                return start
        if len(palette) % 2:
            palette.append(0)
        palette.extend(colors)
        return len(palette) - len(colors)

    for by in range(0, h, 4):
        for bx in range(0, w, 4):
            block = small[by:by + 4, bx:bx + 4].reshape(16, 4)
            visible = block[:, 3] >= .5
            shown = block[visible, :3] if visible.any() else np.zeros((1, 3))
            options = []
            luma = shown @ np.array([3, 6, 1])
            ends = [int(to555(shown[luma.argmin()])), int(to555(shown[luma.argmax()]))]
            low, high = from555(ends[0]), from555(ends[1])
            if visible.all():
                colors = choose(shown, 4)[0]
                options.append((2, colors + [0] * (4 - len(colors)), None))
                options.append((3, ends, [low, high, (low * 5 + high * 3) / 8, (low * 3 + high * 5) / 8]))
            else:
                colors = choose(shown, 3)[0]
                options.append((0, colors + [0] * (3 - len(colors)), None))
                options.append((1, ends, [low, high, (low + high) / 2]))
            best = None
            for mode, colors, table in options:
                table = np.array(table if table is not None else from555(colors))
                error = ((block[:, None, :3] - table[None]) ** 2 * np.array([3, 6, 1])).sum(-1)
                pick = error.argmin(1)
                # Prefer the two-color modes unless four real colors are clearly better.
                total = error.min(1)[visible].sum() + (.02 if mode in (0, 2) else 0)
                if best is None or total < best[0]:
                    best = total, mode, colors, np.where(visible, pick, 3)
            _, mode, colors, pick = best
            start = place(list(colors))
            for y in range(4):
                texels.append(sum(int(pick[y * 4 + x]) << (2 * x) for x in range(4)))
            aux += struct.pack('<H', (mode << 14) | (start >> 1))
    return bytes(texels), palette, bytes(aux)


def build():
    """Returns the DS texture list, and for each palette its HD image or None."""
    labels = banner_labels().reshape(64, HD, 32, HD, 4).mean((1, 3)).argmax(-1).reshape(-1)
    banner_texels = bytes((labels[0::4] | labels[1::4] << 2 | labels[2::4] << 4 | labels[3::4] << 6).astype(np.uint8))
    banner_colors = [int(c) for colors in BANNERS.values() for c in to555(np.array(colors))]
    result = []

    def add(name, fmt, w, h, texels, palette, images, clear0=False, aux=b'', any_palette=False):
        result.append(dict(name=name, fmt=fmt, w=w, h=h, texels=texels, palette=palette, images=images,
                           clear0=clear0, aux=aux, any=any_palette))
    image = brick()
    add('brick', 3, 64, 64, *encode_indexed(3, image), [image])
    image = planks()
    add('planks', 4, 64, 64, *encode_indexed(4, image), [image])
    image = crate()
    add('crate', 3, 64, 64, *encode_indexed(3, image), [image], any_palette=True)
    # Teal and crimson have their own art. Gold has none and must fall back.
    add('banner', 2, 32, 64, banner_texels, banner_colors, [banner(BANNERS['teal']), banner(BANNERS['crimson']), None])
    image = fern()
    add('fern', 3, 64, 64, *encode_indexed(3, image, True), [image], clear0=True)
    image = glass()
    add('glass', 1, 32, 32, *encode_alpha(image, 5), [image])
    image = halo()
    add('halo', 6, 32, 32, *encode_alpha(image, 3), [image])
    image = painting()
    direct = (to555(reduce(image)[..., :3]) | 0x8000).astype('<u2').tobytes()
    add('painting', 7, 64, 64, direct, [], [image])
    image = tapestry()
    texels, palette, aux = encode_blocks(image)
    add('tapestry', 5, 64, 64, texels, palette, [image], aux=aux)
    small = reduce(plaque())
    colors, index = choose(small[..., :3].reshape(-1, 3), 4)
    add('plaque', 2, 64, 16, bytes((index[0::4] | index[1::4] << 2 | index[2::4] << 4 | index[3::4] << 6)
                                   .astype(np.uint8)), colors, [None])
    return result


def data_file(textures):
    """gallery.bin holds a table, sine values, the font and the texture data."""
    table, blob = [], bytearray()
    head = 4 + 20 * len(textures) + 512 + 20 * 95

    def put(data):
        while len(blob) % 4:
            blob.append(0)
        blob.extend(data)
        return head + len(blob) - len(data)
    for t in textures:
        param = (int(math.log2(t['w'] // 8)) << 20) | (int(math.log2(t['h'] // 8)) << 23) | (t['fmt'] << 26) \
            | (t['clear0'] << 29)
        at = put(t['texels'] + t['aux'])
        colors = put(struct.pack(f'<{len(t["palette"])}H', *t['palette']))
        table.append(struct.pack('<IIHHIHH', param, at, len(t['texels']), len(t['aux']), colors, len(t['palette']), 0))
    sine = struct.pack('<256h', *(round(4096 * math.sin(i * math.tau / 256)) for i in range(256)))
    font = gallery_font.glyphs()
    letters = b''
    for code in range(32, 127):
        rows = font.get(chr(code), ['..'] * gallery_font.HEIGHT if code == 32 else [''] * gallery_font.HEIGHT)
        letters += struct.pack('<H9H', len(rows[0]), *(sum(1 << i for i, c in enumerate(r) if c == '#') for r in rows))
    data = struct.pack('<I', len(textures)) + b''.join(table) + sine + letters
    assert len(data) == head and head % 4 == 0
    return data + bytes(blob)


def decode(t, variant=0):
    """An independent decoder, used only for the preview sheet."""
    w, h, fmt = t['w'], t['h'], t['fmt']
    raw = np.frombuffer(t['texels'], np.uint8).astype(int)
    alpha = np.ones(w * h)
    if fmt == 7:
        return np.dstack([from555(np.frombuffer(t['texels'], '<u2').astype(int)).reshape(h, w, 3), alpha.reshape(h, w)])
    if fmt == 5:
        out = np.zeros((h, w, 4))
        for i in range(0, len(t['aux']), 2):
            info = int.from_bytes(t['aux'][i:i + 2], 'little')
            pal = [from555(c) for c in (t['palette'] + [0] * 4)[(info & 0x3fff) * 2:][:4]]
            a, b = pal[0], pal[1]
            table = {0: pal[:3], 1: [a, b, (a + b) / 2], 2: pal, 3: [a, b, (a * 5 + b * 3) / 8, (a * 3 + b * 5) / 8]}[info >> 14]
            bx, by = (i // 2) % (w // 4) * 4, (i // 2) // (w // 4) * 4
            for y in range(4):
                for x in range(4):
                    n = (raw[i * 2 + y] >> (2 * x)) & 3
                    if n < len(table):
                        out[by + y, bx + x] = [*table[n], 1]
        return out
    index = raw
    if fmt == 2:
        index = np.stack([(raw >> s) & 3 for s in (0, 2, 4, 6)], 1).reshape(-1) + 4 * variant
    elif fmt == 3:
        index = np.stack([raw & 15, raw >> 4], 1).reshape(-1)
    elif fmt == 1:
        index, alpha = raw & 31, (raw >> 5) / 7
    elif fmt == 6:
        index, alpha = raw & 7, (raw >> 3) / 31
    if t['clear0']:
        alpha = (index > 0) * 1.
    rgb = from555(np.array(t['palette'] + [0] * 256)[index])
    return np.dstack([rgb.reshape(h, w, 3), alpha.reshape(h, w)])


def redraw(rows, scale, margin=1, radius=.5):
    """Turns pixel art into smooth strokes that follow the same pixels.

    Neighboring pixels are joined center to center by round strokes one pixel wide.
    Diagonals join only where no orthogonal step already connects them. A small blur
    and a cut at half coverage then soften the corners, leaving straight stems alone.
    """
    over, soft = 4, .34
    bits = np.pad(np.array([[c == '#' for c in row] for row in rows]), margin)
    h, w = bits.shape
    n = scale * over
    x, y = np.meshgrid((np.arange(w * n) + .5) / n, (np.arange(h * n) + .5) / n)
    d = np.full(x.shape, 9.)
    for j, i in zip(*np.nonzero(bits)):
        px, py = x - i - .5, y - j - .5
        for dx, dy in ((1, 0), (0, 1), (1, 1), (-1, 1)):
            if not bits[j + dy, i + dx] or (dx and dy and (bits[j, i + dx] or bits[j + dy, i])):
                continue
            t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
            d = np.minimum(d, np.hypot(px - t * dx, py - t * dy) - radius)
        if bits[j, i + 1] and bits[j + 1, i] and bits[j + 1, i + 1]:
            d = np.minimum(d, np.maximum(np.abs(px - .5), np.abs(py - .5)) - .5)
        if bits[j - 1:j + 2, i - 1:i + 2].sum() == 1:
            d = np.minimum(d, np.hypot(px, py) - radius * 1.14)
    kernel = np.exp(-.5 * (np.arange(-n, n + 1) / (soft * n)) ** 2)
    kernel /= kernel.sum()
    cover = np.clip(.5 - d * n, 0, 1)
    for axis in (0, 1):
        cover = np.apply_along_axis(np.convolve, axis, cover, kernel, 'same')
    return (cover >= .5).astype(float).reshape(h * scale, over, w * scale, over).mean((1, 3))


def png(image):
    out = io.BytesIO()
    Image.fromarray((np.clip(image, 0, 1) * 255).round().astype(np.uint8), 'RGBA').save(out, 'PNG', optimize=True)
    return out.getvalue()


def font_sheets(scale, missing='&'):
    """The DS glyphs and their redrawn versions, laid out identically."""
    items, x, y, width = [], 0, 0, 128
    cell_h = gallery_font.HEIGHT + 2
    for char, rows in gallery_font.glyphs().items():
        if char in missing:
            continue
        w = len(rows[0]) + 2
        if x + w > width:
            x, y = 0, y + cell_h
        items.append((char, rows, x, y, w))
        x += w
    height = y + cell_h
    source = np.zeros((height, width, 4))
    smooth = np.ones((height * scale, width * scale, 4))
    smooth[..., 3] = 0
    glyphs = []
    for char, rows, x, y, w in items:
        bits = np.pad(np.array([[c == '#' for c in row] for row in rows], float), 1)
        source[y:y + cell_h, x:x + w] = bits[..., None]
        smooth[y * scale:(y + cell_h) * scale, x * scale:(x + w) * scale, 3] = redraw(rows, scale)
        glyphs.append({'char': char, 'x': x, 'y': y, 'w': w, 'h': cell_h})
    return source, smooth, glyphs


def build_pack(textures, rom, output):
    header = rom[:32]
    code = ''.join(chr(c) if chr(c).isalnum() and chr(c).isupper() or chr(c).isdigit() else '#' for c in header[12:16])
    files, entries = {}, []
    for t in textures:
        for variant, image in enumerate(t['images']):
            if image is None:
                continue
            name = t['name'] + (f'-{list(BANNERS)[variant]}' if len(t['images']) > 1 else '')
            files[f'textures/{name}.png'] = png(image)
            palette = t['palette'][variant * 4:] if t['name'] == 'banner' else t['palette']
            entries.append({
                'id': twinpack.identity(t['fmt'], t['w'], t['h'], t['texels'], palette, t['clear0'], t['aux'], t['any']),
                'file': f'textures/{name}.png',
            })
    source, smooth, glyphs = font_sheets(8)
    files['fonts/gallery-ds.png'] = png(source)
    files['fonts/gallery-hd.png'] = png(smooth)
    manifest = {
        'format': 'twinleaf-pack',
        'version': 1,
        'id': 'prism-gallery-hd',
        'name': 'Prism Gallery HD',
        'author': 'Twinleaf DS',
        'license': 'GPL-3.0-or-later',
        'game': {'code': code, 'region': code[3], 'revision': rom[30], 'sha256': hashlib.sha256(rom).hexdigest()},
        'textures': entries,
        'fonts': [{'id': 'gallery-sans', 'source': 'fonts/gallery-ds.png', 'image': 'fonts/gallery-hd.png',
                   'scale': 8, 'glyphs': glyphs}],
    }
    twinpack.write_pack(output, manifest, files)
    return manifest


def preview(textures, output):
    sheet = Image.new('RGB', (4 * 540, 3 * 290 + 550), (52, 56, 66))
    slot = 0
    for t in textures:
        for variant, image in enumerate(t['images']):
            x, y = slot % 4 * 540 + 8, slot // 4 * 290 + 8
            for k, source in enumerate((decode(t, variant), image)):
                if source is None:
                    continue
                part = Image.fromarray((np.clip(source, 0, 1) * 255).round().astype(np.uint8), 'RGBA')
                factor = min(256 / part.width, 272 / part.height)
                size = (round(part.width * factor), round(part.height * factor))
                part = part.resize(size, Image.Resampling.LANCZOS if k else Image.Resampling.NEAREST)
                sheet.paste(part, (x + k * 264, y), part)
            slot += 1
    source, smooth, _ = font_sheets(8)
    for k, image in enumerate((source, smooth)):
        part = Image.fromarray((image * 255).round().astype(np.uint8), 'RGBA').resize(
            (1024, source.shape[0] * 8), Image.Resampling.LANCZOS if k else Image.Resampling.NEAREST)
        sheet.paste((255, 255, 255), (8 + k * 1060, 3 * 290 + 8), part.crop((0, 0, 1024, 540)))
    sheet.save(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--bin', action='store_true')
    parser.add_argument('--pack', nargs=2, type=Path, metavar=('ROM', 'OUTPUT'))
    parser.add_argument('--preview', type=Path)
    options = parser.parse_args()
    art = build()
    if options.bin:
        data = data_file(art)
        (here / 'gallery.bin').write_bytes(data)
        print('gallery.bin', len(data), 'bytes', hashlib.sha256(data).hexdigest())
    if options.preview:
        preview(art, options.preview)
    if options.pack:
        rom = options.pack[0].read_bytes()
        # The pack describes the art inside the ROM, not whatever this script draws today.
        if data_file(art) not in rom:
            raise SystemExit('gallery.bin in that ROM differs from the art in this script')
        pack = build_pack(art, rom, options.pack[1])
        print(options.pack[1], options.pack[1].stat().st_size, 'bytes,', len(pack['textures']), 'textures')
