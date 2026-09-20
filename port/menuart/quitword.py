#!/usr/bin/env python3
"""Builds the PC port's "Quit Game" menu row out of retail's own lettering.

    quitword.py <tehmalogo.png> <out.png>

The main menu is one texture, tehmalogo$ (dump it with
port/xbevocab/texdump.py). It holds the logo, "Campaign", "MultiPlayer" and
an unused "Game Demos" - retail cut that entry's mesh and left the word. The
PC port adds a "Quit Game" row, and drawing it in the game's font never
matched: the menu words are art, not text.

So the word is assembled from the sheet's own pixels. "Game" lifts out whole
and u / i / t come from "MultiPlayer". The letters touch through their drop
shadows, so each window starts at the letter's own solid edge: a column
further left is the previous letter's stem or shadow, and pasting it drops a
sliver beside the new word. The shadow falls down and right, so nothing of a
letter's own is lost by cutting there. The same trap sits on the right - the
'e' of "Demos" begins two columns after D ends.

A capital Q exists nowhere in the game's textures, so it is built:

  bowl  D, lifted whole. In this squarish face D is already the O - a
        rounded-rectangle ring with the same chamfers - so nothing is
        spliced and there are no seams to mismatch.
  tail  a short length of the 'l' stem, leaned to the right and hung through
        the bottom of the bowl: a notch inside the counter, and a tab
        protruding five rows below the baseline. Position is measured off
        the owner's reference: the tab spans 30-57% of the bowl's width,
        centred at 44%, and the notch sits at the counter's left. Its tab is
        proportionally heavier than ours because that art has thicker
        strokes; ours is one stroke wide, as this font's strokes are.
        The lean is whole-pixel per row, so the stroke keeps its full width
        and crisp edges; the stem's own oblique leans the other way, which
        is what made an unleaned stub look like it tipped backwards.
        Long diagonal tails were tried at length and all of them failed -
        rotated art blurs, sheared art loses its weight, and a hand-drawn
        slant had to push the 'u' out of line to clear it. The stub reads as
        a Q, keeps to the letter's own width so the spacing stays even, and
        is real lettering rather than a drawing.

Bowl and tail have to read as one object, so the merge is by pixel class,
not by layer order: the bowl's body keeps its own shading, the stub's body
covers the bowl's outline and drop shadow (otherwise a dark band sits
between bowl and tab, and the tab looks like a separate piece behind the
letter), and the stub's own outline is drawn only in open space. Its soft
shadow is kept only below the letter - the stub is lifted from a standalone
stem and carries that stem's shadow, which otherwise smudges the inside of
the counter, since a letter's own tail casts nothing onto it.

Everything therefore carries retail's outline, gradient and drop shadow, on
the same baseline at the same size as the rows above. The result goes in the
sheet's empty lower half; no retail pixel is touched.
"""

import sys

from PIL import Image

DEST_X, DEST_BASELINE = 48, 436  # left margin of the other rows; free space below them
GLYPH_GAP, WORD_GAP = 3, 31      # as measured between retail's own letters

BOWL_WINDOW = (233, 277, 334, 382)   # x0, x1, y0, y1 - D and its shadow; the 'e' starts at 278
STUB_WINDOW = (130, 144, 286, 307)   # the 'l' stem, ending in its baseline terminal
STUB_AT = (245, 362)                 # through the bowl's bottom: notch in the counter, tab below
STUB_LEAN = 0.3                      # rows slide right as it descends, in whole pixels
BOWL_BASELINE = 374                  # D's baseline row in the sheet


def lift(atlas, window):
    x0, x1, y0, y1 = window
    return atlas.crop((x0, y0, x1 + 1, y1 + 1))


def lean_right(src, slope):
    """Slide row y right by slope*y, in whole pixels so nothing is resampled."""
    width, height = src.size
    pad = int(abs(slope) * height) + 2
    out = Image.new("RGBA", (width + pad, height), (0, 0, 0, 0))
    src_px, out_px = src.load(), out.load()
    for y in range(height):
        shift = int(round(slope * y))
        for x in range(width):
            if src_px[x, y][3]:
                out_px[min(width + pad - 1, x + shift), y] = src_px[x, y]
    return out


def build_q(atlas):
    bowl = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    bowl.alpha_composite(lift(atlas, BOWL_WINDOW), (BOWL_WINDOW[0], BOWL_WINDOW[2]))

    stub = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    stub.alpha_composite(lean_right(lift(atlas, STUB_WINDOW), STUB_LEAN), STUB_AT)

    # "Body" has to mean lettering, not merely opaque: the outline around each
    # stroke is opaque too (alpha 221), and testing alpha alone leaves it lying
    # between bowl and tab as a dark seam - the tab then reads as a separate
    # piece behind the letter instead of part of it.
    def is_body(px):
        return px[3] >= 200 and px[0] > 100        # opaque and gold, not outline

    out = bowl.copy()
    out_px, bowl_px, stub_px = out.load(), bowl.load(), stub.load()
    x0, x1, y0, y1 = BOWL_WINDOW
    for x in range(x0, x1 + 12):
        for y in range(y0, y1 + 16):
            pixel = stub_px[x, y]
            if not pixel[3] or is_body(bowl_px[x, y]):
                continue                      # the bowl's own lettering keeps its shading
            if pixel[3] >= 200:
                out_px[x, y] = pixel          # lettering and outline cover the bowl's shadow
            elif bowl_px[x, y][3] == 0 and y > BOWL_BASELINE:
                out_px[x, y] = pixel          # soft shadow only below the letter
    return out


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)

    atlas = Image.open(argv[1]).convert("RGBA")
    Q = build_q(atlas)

    # (source, window, solid left, advance right, baseline). Every window
    # starts at the letter's own solid edge - see the note up top.
    glyphs = [
        (Q,     (233, 290, 334, 396), 235, 276, 374),       # Q  (the tab is inside its width)
        (atlas, (94, 129, 262, 320),   94, 128, 303),       # u  (the M's stem sits at 91-92)
        (atlas, (177, 194, 262, 320), 180, 193, 303),       # i  (nothing to its left)
        (atlas, (146, 179, 262, 320), 146, 176, 303),       # t  (the l's shadow reaches 145)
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
