# Twinleaf panel test

Set ANDROID_HOME to the SDK containing NDK 28.0.13004108. From the repo root run
`python tools/panel-test/build.py` with Python 3.10 or newer and copy
`tools/panel-test/Twinleaf.nds` to your local games folder. Use direct boot.
The homebrew header intentionally contains no vendor logo. This program targets
melonDS native DS mode and its raw SPI coordinates. No external BIOS is needed.

The blue upper LCD has a moving white tick and a yellow D-pad cursor. Indicators
across the top correspond to A, B, Select, Start, Right, Left, Up, Down, R, L,
X and Y. Drag over the nine lower targets to draw white lines. B clears the grid.
Check that pen-up moves between targets do not draw lines. Save a state with a
distinct drawing, clear and reload. This program has no battery save or audio.
