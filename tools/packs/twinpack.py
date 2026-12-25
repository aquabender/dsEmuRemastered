"""Texture identities and pack files for Twinleaf DS. Python 3.10+, standard library only.

The identity functions mirror app/src/main/cpp/renderer/TextureReplacer.cpp. A texture is
named by its DS format, size, texels and the palette colors it actually uses, never by
its address in video memory. See docs/packs/README.md.
"""
import json
import zipfile

MASK = (1 << 64) - 1
P1, P2, P3, P4, P5 = (0x9E3779B185EBCA87, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9,
                      0x85EBCA77C2B2AE63, 0x27D4EB2F165667C5)


def _rotl(x, r):
    return ((x << r) | (x >> (64 - r))) & MASK


def xxh64(data, seed=0):
    n, i = len(data), 0
    if n >= 32:
        lanes = [(seed + P1 + P2) & MASK, (seed + P2) & MASK, seed & MASK, (seed - P1) & MASK]
        while i <= n - 32:
            for j in range(4):
                word = int.from_bytes(data[i:i + 8], 'little')
                lanes[j] = _rotl((lanes[j] + word * P2) & MASK, 31) * P1 & MASK
                i += 8
        h = (_rotl(lanes[0], 1) + _rotl(lanes[1], 7) + _rotl(lanes[2], 12) + _rotl(lanes[3], 18)) & MASK
        for lane in lanes:
            h = ((h ^ (_rotl(lane * P2 & MASK, 31) * P1 & MASK)) * P1 + P4) & MASK
    else:
        h = (seed + P5) & MASK
    h = (h + n) & MASK
    while i <= n - 8:
        word = _rotl(int.from_bytes(data[i:i + 8], 'little') * P2 & MASK, 31) * P1 & MASK
        h = (_rotl(h ^ word, 27) * P1 + P4) & MASK
        i += 8
    if i <= n - 4:
        h = (_rotl(h ^ (int.from_bytes(data[i:i + 4], 'little') * P1 & MASK), 23) * P2 + P3) & MASK
        i += 4
    while i < n:
        h = _rotl(h ^ (data[i] * P5 & MASK), 11) * P1 & MASK
        i += 1
    h ^= h >> 33
    h = h * P2 & MASK
    h ^= h >> 29
    h = h * P3 & MASK
    return h ^ (h >> 32)


assert xxh64(b'') == 0xef46db3751d8e999
assert xxh64(b'abc') == 0x44bc2cf5ad770999
assert xxh64(b'Nobody inspects the spammish repetition') == 0xfbcea83c8a378bf1


def used_colors(fmt, texels, clear0, aux=b''):
    """Palette entries a texture can show, in the order they are hashed."""
    if fmt == 7:
        return []
    if fmt == 5:
        # Each 4x4 block names its own palette offset and one of four color modes.
        entries = []
        for i in range(0, len(aux), 2):
            info = int.from_bytes(aux[i:i + 2], 'little')
            count = (3, 2, 4, 2)[info >> 14]
            entries += [((info & 0x3fff) << 1) + n for n in range(count)]
        return entries
    seen = set()
    for byte in texels:
        if fmt == 1:
            if byte >> 5:
                seen.add(byte & 31)
        elif fmt == 6:
            if byte >> 3:
                seen.add(byte & 7)
        elif fmt == 2:
            seen.update((byte >> shift) & 3 for shift in (0, 2, 4, 6))
        elif fmt == 3:
            seen.update((byte & 15, byte >> 4))
        else:
            seen.add(byte)
    if clear0 and fmt in (2, 3, 4):
        seen.discard(0)
    return sorted(seen)


def identity(fmt, width, height, texels, palette=(), clear0=False, aux=b'', any_palette=False):
    """palette holds 15-bit DS colors, indexed from the texture's palette base."""
    clear0 = clear0 and fmt in (2, 3, 4)
    shape = xxh64(texels)
    if fmt == 5:
        shape = xxh64(aux, shape)
    if fmt == 7:
        colors = 'none'
    elif any_palette:
        colors = 'any'
    else:
        raw = b''.join((palette[i] & 0x7fff).to_bytes(2, 'little') for i in used_colors(fmt, texels, clear0, aux))
        colors = f'{xxh64(raw):016x}'
    return f'f{fmt}{"z" if clear0 else ""}-{width}x{height}-{shape:016x}-{colors}'


def write_pack(path, manifest, files):
    """Writes a reproducible zip. files maps the names used in the manifest to bytes."""
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        entries = {'pack.json': (json.dumps(manifest, indent=2) + '\n').encode(), **files}
        for name, data in entries.items():
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            archive.writestr(info, data)
