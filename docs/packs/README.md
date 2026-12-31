# HD packs

An HD pack replaces a game's textures and bitmap letters with sharper versions. It is a zip with PNG images and one `pack.json`. It holds pictures only: no scripts, shaders or memory addresses. The ROM is never changed.

To use one, open the menu in the game, or the tabs of the game in the library. Go to **Packs** and choose the zip under **Import a pack**. It is in use at once. A pack works with one exact ROM, and it needs OpenGL ES 3.1 or newer. Original in the Graphics tab shows the game without the pack at any time. In builds up to Milestone 5, the packs are under Graphics → HD pack.

The Graphics tab counts the textures and letters the pack is replacing right now. Whatever a pack leaves out keeps its original look, unless **Textures** or **Letters** in the Graphics tab draw it again. A pack always comes before both.

## pack.json

```json
{
  "format": "twinleaf-pack",
  "version": 1,
  "id": "prism-gallery-hd",
  "name": "Prism Gallery HD",
  "author": "Twinleaf DS",
  "license": "GPL-3.0-or-later",
  "game": { "code": "TLTE", "region": "E", "revision": 0, "sha256": "88ef3ddf…" },
  "textures": [
    { "id": "f3-64x64-fcef6b06ba426f84-3fad723e165474db", "file": "textures/brick.png" }
  ],
  "fonts": [
    {
      "id": "gallery-sans",
      "source": "fonts/gallery-ds.png",
      "image": "fonts/gallery-hd.png",
      "scale": 8,
      "glyphs": [{ "char": "A", "x": 0, "y": 0, "w": 7, "h": 11 }]
    }
  ]
}
```

`game` is the same block a [game profile](../profiles/README.md) uses. `author`, `license`, `textures` and `fonts` are optional, but a pack needs at least one texture or font. Unknown fields are refused.

## Textures

A texture's `id` describes its content, so it stays the same wherever the game loads it:

`f<format>[z]-<width>x<height>-<texels>-<colors>`

| Part | Meaning |
| --- | --- |
| format | The DS texture format, 1 to 7 |
| z | Color 0 is transparent. Only for formats 2, 3 and 4 |
| width, height | The DS size. Each side is a power of two from 8 to 1024 |
| texels | XXH64 of the texel bytes, as 16 lowercase hex digits |
| colors | XXH64 of the palette colors the texels use, or `any`, or `none` for format 7 |

Hashes start from seed 0. In compressed textures (format 5) the texel hash becomes the seed for a second hash, over the two bytes of palette data each block has.

The colors are hashed as 16-bit little-endian values with the top bit cleared, once each, in palette order. Color 0 is left out if it is transparent. In formats 1 and 6, texels with zero alpha do not count. Format 5 goes block by block instead and adds 3, 2, 4 or 2 colors for block modes 0 to 3.

Use exact colors when a game draws one texture in several palettes and each needs its own image. Use `any` when one image fits them all. An exact match wins over `any`.

| Rule | Detail |
| --- | --- |
| Size | Any size up to 4096 pixels a side. The image covers the same area as the DS texture, and repeats and mirrors like it |
| `filter` | `smooth` is the default. `pixel` keeps hard pixel edges when the image is enlarged |
| Transparency | On solid polygons, anything under half alpha is cut out and the rest is solid. Translucent polygons and decals use the image's alpha as it is |
| Shading | The game's lighting, tints and fog still apply |
| Loading | An image loads when the game first shows it, so the original can appear for a moment |
| Memory | The app holds up to 512 MB of images. When that is full, it drops ones the game has not shown for two seconds. If there is still no room, the original art stays |

## Fonts

A font is two sheets with the same layout:

- `source` holds the game's own glyphs at DS size. Ink is white, a shadow is black, and everything else is transparent.
- `image` is that sheet redrawn `scale` times larger, from 2 to 16. Soft edges are fine. Letters take their ink and shadow color from the game.

Each entry in `glyphs` marks one cell on the source sheet, in DS pixels. `char` is only a label. Cells can be up to 64 pixels a side with ink up to 31 pixels wide. The redrawn letter can use the whole cell but nothing outside it.

The app looks for these glyphs on the finished 2D picture and swaps them in place, so spacing and line breaks stay as the game made them. It is strict, to keep other graphics safe:

- Every pixel of the glyph must match, with all ink in one color. A shadow must be one other color.
- No other pixel of the ink color may touch the glyph. Letters that touch each other stay original.
- Small marks such as periods and dashes count only beside letters on the same line.
- Faded or see-through text stays original, and so do letters cut off by the screen edge.
- Letters need a 3D resolution of 2× or more. At 1× there is no room for the extra detail.

Text that is part of a 3D texture is replaced as a texture.

## Import limits

| Item | Limit |
| --- | --- |
| Zip | 512 MB, or 1 GB unpacked |
| `pack.json` | 8 MB, 16,384 textures, 8 fonts, 8,192 glyphs per font |
| Image | PNG only, 32 MB, 4096 pixels a side |
| File names | Up to 4 folders and 160 characters, ending in `.png`. Each part starts with a letter or digit and uses only letters, digits, spaces, `.`, `_` and `-` |

The app copies only `pack.json` and the files it names, and one extra folder around them is fine. It checks every image before it installs anything, so a damaged pack is refused as a whole. Packs live in the app's private storage. Uninstalling the app deletes them.

## Making a pack

### Start from the textures of a game

The app can save the textures of a game as a pack that works at once. You only paint over what you want to change. This works with every game that has 3D graphics.

1. Start the game, open the menu with **L3** and choose **Enhanced** and a 3D resolution under **Graphics**.
2. Walk through the places whose textures you want. The app collects every texture that the 3D scene shows, until the game ends.
3. Go to **Textures** in the menu, press **Save file** and choose a place for the zip.
4. Unpack the zip on a PC. The folder `textures` has every texture four times as large, and `originals` has them as the game does. The app ignores the originals.
5. Paint over the images in `textures` and keep their names. They can have any size up to 4096 pixels a side.
6. Take out what you do not want to replace: delete the image and its entry in `pack.json`. Such a texture keeps its original look, or **Graphics → Textures** draws it.
7. Give the pack its own `id` and `name` in `pack.json`. The app calls every pack that it saves `my-textures`, so an import would take the place of the one before.
8. Zip everything again and import it under **Packs**.

The tab shows the id of a texture when you choose it. If the colors of a texture change, it is in the pack once for every set of colors. When one image fits them all, keep one entry, put `any` in the place of the last part of its id, and delete the others.

Textures come from the 3D scene only. Backgrounds and figures of the 2D screens and their letters are not among them, and films are left out. More about the tab is in the [plan](../MILESTONE-8.md#textures-tab).

The pictures belong to the makers of the game. Keep a pack that has them to yourself, and only share art that you have drawn yourself or have the right to share.

### With the tools

[twinpack.py](../../tools/packs/twinpack.py) computes ids from texture data and writes the zip. [gallery_art.py](../../tools/panel-test/gallery_art.py) uses it to build a complete pack for the [Prism Gallery](../../tools/panel-test/README.md#prism-gallery) test scene:

```
python tools/panel-test/gallery_art.py --pack tools/panel-test/Gallery.nds prism-gallery-hd.zip
```

To check a font against text drawn the way DS games draw it, connect a device and run `python -B tools/packs/test_glyphs.py PACK.zip`.
