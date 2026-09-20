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
  tail  a short length of the 'l' stem, hung through the bottom of the bowl:
        a notch inside the counter, and a tab protruding below the baseline.
        Long diagonal tails were tried at length and all of them failed -
        rotated art blurs, sheared art loses its weight, and a hand-drawn
        slant had to push the 'u' out of line to clear it. The stub reads as
        a Q, keeps to the letter's own width so the spacing stays even, and
        is real lettering rather than a drawing.

The tail goes over the bowl but is masked out of the bowl's body: the two are
one letter, so the body hides the stub's middle - leaving the notch and the
tab - while the bowl's drop shadow, which would otherwise lie across the tab
as a dirty band, does not.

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
STUB_AT = (247, 363)                 # through the bowl's bottom: notch in the counter, tab below


def lift(atlas, window):
    x0, x1, y0, y1 = window
    return atlas.crop((x0, y0, x1 + 1, y1 + 1))


def build_q(atlas):
    bowl = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    bowl.alpha_composite(lift(atlas, BOWL_WINDOW), (BOWL_WINDOW[0], BOWL_WINDOW[2]))

    stub = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    stub.alpha_composite(lift(atlas, STUB_WINDOW), STUB_AT)

    # The bowl's body covers the stub's middle, but its drop shadow must not
    # touch the tab: bowl and tail are one letter, and the baked shadow laid
    # over the tab reads as a dirty band. So the stub goes on top, minus body.
    stub_px, bowl_px = stub.load(), bowl.load()
    x0, x1, y0, y1 = BOWL_WINDOW
    for x in range(x0, x1 + 8):
        for y in range(y0, y1 + 16):
            if stub_px[x, y][3] and bowl_px[x, y][3] >= 200:
                stub_px[x, y] = (0, 0, 0, 0)

    bowl.alpha_composite(stub)
    return bowl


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
