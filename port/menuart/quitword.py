#!/usr/bin/env python3
"""Builds the PC port's "Quit Game" menu row out of retail's own lettering.

    quitword.py <tehmalogo.png> <out.png>

The main menu is one texture, tehmalogo$ (dump it with
port/xbevocab/texdump.py). It holds the logo, "Campaign", "MultiPlayer" and
an unused "Game Demos" - retail cut that entry's mesh and left the word. The
PC port adds a "Quit Game" row, and drawing it in the game's font never
matched: the menu words are art, not text.

So the word is assembled from the sheet's own pixels. "Game" lifts out whole
and u / i / t come from "MultiPlayer" - each from a window that stops short
of its neighbours, since the letters touch through their drop shadows and a
loose window drags in slivers of the letter next door.

A capital Q exists nowhere in the game's textures, so it is built:

  bowl  C, cut at x=132 - well before its bar terminals - with D's right
        side (stem and both corners) supplying everything from there right.
        Same cap height and oblique, so bars and corners line up, and
        cutting before C's terminals keeps their dark edges from doubling
        up against D's.
  tail  the bottom bar's end, including its finished terminal, sheared one
        column at a time. Each column keeps its own pixels and only slides
        down (a fractional shift interpolated vertically), so the stroke
        stays crisp horizontally, its light-top/dark-bottom gradient stays
        upright as the font has it, and the diagonal edge comes out smooth.
        Rotating the bar instead blurs it and tips the gradient over.

Everything therefore carries retail's outline, gradient and drop shadow, on
the same baseline at the same size as the rows above. The result goes in the
sheet's empty lower half; no retail pixel is touched.
"""

import sys

from PIL import Image

BASELINE = 229                  # "Campaign" row, and so C's and the tail's
DEST_X, DEST_BASELINE = 48, 436 # left margin of the other rows; free space below them
GLYPH_GAP, WORD_GAP = 3, 31     # as measured between retail's own letters

C_WINDOW = (95, 132, 186, 242)          # x0, x1, y0, y1 - C, cut before its terminals
D_WINDOW = (261, 277, 334, 380)         # D's right side, stopping short of the 'e'
D_OFFSET = (-135, -145)                 # D's cap box onto C's
TAIL_WINDOW = (119, 134, 216, 234)      # bottom bar end + terminal
TAIL_SLOPE, TAIL_AT = 0.75, (128, 218)


def lift(atlas, window):
    x0, x1, y0, y1 = window
    return atlas.crop((x0, y0, x1 + 1, y1 + 1))


def shear_down(src, slope):
    """Slide column x down by slope*x, interpolating vertically only."""
    width, height = src.size
    pad = int(abs(slope) * width) + 2
    out = Image.new("RGBA", (width, height + pad), (0, 0, 0, 0))
    src_px, out_px = src.load(), out.load()
    for x in range(width):
        shift = slope * x
        whole, frac = int(shift), shift - int(shift)
        for y in range(height):
            here = src_px[x, y]
            above = src_px[x, y - 1] if y > 0 else (0, 0, 0, 0)
            px = tuple(int(round(here[c] * (1 - frac) + above[c] * frac)) for c in range(4))
            if px[3]:
                out_px[x, min(height + pad - 1, y + whole)] = px
    return out


def build_q(atlas):
    layer = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    layer.alpha_composite(lift(atlas, C_WINDOW), (C_WINDOW[0], C_WINDOW[2]))
    layer.alpha_composite(lift(atlas, D_WINDOW),
                          (D_WINDOW[0] + D_OFFSET[0], D_WINDOW[2] + D_OFFSET[1]))
    layer.alpha_composite(shear_down(lift(atlas, TAIL_WINDOW), TAIL_SLOPE), TAIL_AT)
    return layer


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)

    atlas = Image.open(argv[1]).convert("RGBA")
    Q = build_q(atlas)

    # (source, window, solid left, advance right, baseline). The windows stop
    # short of the neighbouring letters; advance ignores the Q's tail.
    glyphs = [
        (Q,     (95, 160, 186, 246), 101, 140, BASELINE),   # Q
        (atlas, (91, 129, 262, 320),  94, 128, 303),        # u  (M ends 92, l starts 130)
        (atlas, (177, 194, 262, 320), 180, 193, 303),       # i  (t ends 176, P starts 195)
        (atlas, (145, 179, 262, 320), 146, 176, 303),       # t  (l ends 144, i starts 180)
        (atlas, (48, 207, 331, 382),   51, 204, 374),       # "Game", lifted whole
    ]

    out = atlas.copy()
    pen = DEST_X
    for index, (layer, window, solid_x0, advance_x1, baseline) in enumerate(glyphs):
        out.alpha_composite(lift(layer, window),
                            (pen - (solid_x0 - window[0]),
                             DEST_BASELINE - (baseline - window[2])))
        pen += (advance_x1 - solid_x0 + 1) + (WORD_GAP if index == 3 else GLYPH_GAP)

    out.save(argv[2])
    print("%s -> %s (word ends at x=%u)" % (argv[1], argv[2], pen))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
