#!/usr/bin/env python3
"""Builds the PC port's "Quit Game" menu row out of retail's own lettering.

    quitword.py <tehmalogo.png> <out.png>

The main menu is one texture, tehmalogo$ (dump it with
port/xbevocab/texdump.py). It holds the logo, "Campaign", "MultiPlayer" and
an unused "Game Demos" - retail cut that entry's mesh and left the word. The
PC port adds a "Quit Game" row, and drawing it in the game's font never
matched: the menu words are art, not text.

So the word is assembled from the sheet's own pixels. "Game" lifts out whole,
and u / i / t come from "MultiPlayer". Only a capital Q is missing anywhere in
the game's textures, so it is built too: C's bowl, closed on the right with
D's right side (same cap height, same oblique, so the corners and bar ends
line up), and a tail made from the bottom bar's finished terminal turned 40
degrees. Everything therefore carries the original outline, gradient and drop
shadow, and sits on the same baseline at the same size as the other rows.

The result goes in the sheet's empty lower half, leaving every retail pixel
(including "Game Demos") untouched.
"""

import sys

from PIL import Image

# All measured from the retail sheet: solid-pixel extents, alpha >= 200.
CAP_TOP, BASELINE = 193, 229            # "Campaign" row
GLYPH_GAP, WORD_GAP = 3, 31             # as used between retail's own letters
DEST_X, DEST_BASELINE = 48, 436         # left margin of the other rows; free space below them

# Q, built from other letters
C_BOX, C_KEEP = (95, 186, 145, 242), 141        # the C, stopping short of the 'a'
D_BOX, D_KEEP = (260, 334, 282, 380), 277       # D's right side, stopping short of the 'e'
D_OFFSET = (-135, -145)                         # D's cap box onto C's
TAIL_BOX, TAIL_KEEP = (122, 218, 141, 232), 141 # bottom bar + its finished right end
TAIL_ANGLE, TAIL_AT = -40, (126, 213)


def masked(atlas, box, keep_x1):
    """Crop, blanking anything from keep_x1 rightwards - drops the neighbouring letter."""
    img = atlas.crop(box).copy()
    px = img.load()
    for x in range(max(0, keep_x1 - box[0]), img.size[0]):
        for y in range(img.size[1]):
            px[x, y] = (0, 0, 0, 0)
    return img


def build_q(atlas):
    layer = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    layer.alpha_composite(masked(atlas, C_BOX, C_KEEP), (C_BOX[0], C_BOX[1]))
    layer.alpha_composite(masked(atlas, D_BOX, D_KEEP),
                          (D_BOX[0] + D_OFFSET[0], D_BOX[1] + D_OFFSET[1]))
    tail = masked(atlas, TAIL_BOX, TAIL_KEEP).rotate(
        TAIL_ANGLE, resample=Image.BICUBIC, expand=True)
    layer.alpha_composite(tail, TAIL_AT)
    return layer


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)

    atlas = Image.open(argv[1]).convert("RGBA")
    Q = build_q(atlas)

    # (source layer, crop window, solid left, advance right, baseline)
    glyphs = [
        (Q,     (94, 186, 160, 246), 101, 140, BASELINE),   # Q  (advance ignores the tail)
        (atlas, (90, 258, 131, 320),  94, 128, 303),        # u  from MultiPlayer
        (atlas, (176, 258, 196, 320), 180, 193, 303),       # i
        (atlas, (142, 258, 179, 320), 146, 176, 303),       # t
        (atlas, (46, 331, 208, 382),  51, 204, 374),        # "Game", lifted whole
    ]

    out = atlas.copy()
    pen = DEST_X
    for index, (layer, box, solid_x0, advance_x1, baseline) in enumerate(glyphs):
        out.alpha_composite(layer.crop(box),
                            (pen - (solid_x0 - box[0]), DEST_BASELINE - (baseline - box[1])))
        pen += (advance_x1 - solid_x0 + 1) + (WORD_GAP if index == 3 else GLYPH_GAP)

    out.save(argv[2])
    print("%s -> %s (word ends at x=%u)" % (argv[1], argv[2], pen))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
