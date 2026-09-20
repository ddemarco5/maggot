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

  bowl  D, lifted whole. In this squarish face D is already the O - a
        rounded-rectangle ring with the same chamfers - so nothing is
        spliced and there are no seams to mismatch. (Cutting an O out of C
        and D's stem was tried; their corners and bar ends differ by a pixel
        and the join shows.)
  tail  a short length of the 'l' stem, sheared one row at a time so each
        row keeps its own pixels and only slides sideways (a fractional
        shift interpolated horizontally). Taking it from a stem rather than
        a bar gives the diagonal the same weight as the letters' strokes,
        and shearing rather than rotating keeps it crisp with its shading
        upright. It leaves the bowl at the lower-right corner and drops
        below the baseline, passing under the 'u' as a Q tail should.

Everything therefore carries retail's outline, gradient and drop shadow, on
the same baseline at the same size as the rows above. The result goes in the
sheet's empty lower half; no retail pixel is touched.
"""

import sys

from PIL import Image

DEST_X, DEST_BASELINE = 48, 436 # left margin of the other rows; free space below them
GLYPH_GAP, WORD_GAP = 3, 31     # as measured between retail's own letters

BOWL_WINDOW = (233, 279, 334, 382)      # x0, x1, y0, y1 - D and its shadow, clear of the 'e'
TAIL_WINDOW = (130, 144, 291, 303)      # a length of the 'l' stem, ending at its terminal
TAIL_SLOPE, TAIL_AT = 1.2, (261, 371)


def lift(atlas, window):
    x0, x1, y0, y1 = window
    return atlas.crop((x0, y0, x1 + 1, y1 + 1))


def shear_right(src, slope):
    """Slide row y right by slope*y, interpolating horizontally only."""
    width, height = src.size
    pad = int(abs(slope) * height) + 2
    out = Image.new("RGBA", (width + pad, height), (0, 0, 0, 0))
    src_px, out_px = src.load(), out.load()
    for y in range(height):
        shift = slope * y
        whole, frac = int(shift), shift - int(shift)
        for x in range(width):
            here = src_px[x, y]
            left = src_px[x - 1, y] if x > 0 else (0, 0, 0, 0)
            px = tuple(int(round(here[c] * (1 - frac) + left[c] * frac)) for c in range(4))
            if px[3]:
                out_px[min(width + pad - 1, x + whole), y] = px
    return out


def build_q(atlas):
    # Tail first, bowl over it: the tail then emerges from behind the bowl's
    # corner. Laid on top instead, its own outline cuts a seam across that
    # corner and its cut end shows inside the stroke.
    layer = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    layer.alpha_composite(shear_right(lift(atlas, TAIL_WINDOW), TAIL_SLOPE), TAIL_AT)
    layer.alpha_composite(lift(atlas, BOWL_WINDOW), (BOWL_WINDOW[0], BOWL_WINDOW[2]))
    return layer


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)

    atlas = Image.open(argv[1]).convert("RGBA")
    Q = build_q(atlas)

    # (source, window, solid left, advance right, baseline). The windows stop
    # short of the neighbouring letters; advance ignores the Q's tail.
    glyphs = [
        (Q,     (233, 305, 334, 400), 235, 276, 374),       # Q  (advance ignores the tail)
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
