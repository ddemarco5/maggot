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
letter's own is lost by cutting there.

A capital Q exists nowhere in the game's textures, so it is built:

  bowl  D, lifted whole. In this squarish face D is already the O - a
        rounded-rectangle ring with the same chamfers - so nothing is
        spliced and there are no seams to mismatch. (Cutting an O out of C
        and D's stem was tried; their corners and bar ends differ by a pixel
        and the join shows.)
  tail  drawn pixel by pixel in the sheet's own palette, sampled from a
        bar's vertical section. Cut from another letter it never sat right:
        rotated it blurred, and sheared it kept a stem's proportions rather
        than a tail's. Each column of the stroke is the font's ramp - a
        thin dark top edge, two bright rows, body, then darkening - stepped
        down per column, with the dark outline and its fade laid in around
        the body afterwards so the edges hug the stroke instead of eating
        into it. The end is one dark column, as the font's own cut ends are.
        The tail goes over the bowl but is masked out of the bowl's body:
        the two are one letter, so the body hides the tail's start while the
        bowl's drop shadow - which would otherwise lie across the tail as a
        dirty band - does not. It drops below the baseline, and the 'u' is
        kerned away to leave it room.

Everything therefore carries retail's outline, gradient and drop shadow, on
the same baseline at the same size as the rows above. The result goes in the
sheet's empty lower half; no retail pixel is touched.
"""

import sys

from PIL import Image

DEST_X, DEST_BASELINE = 48, 436 # left margin of the other rows; free space below them
GLYPH_GAP, WORD_GAP = 3, 31     # as measured between retail's own letters

BOWL_WINDOW = (233, 277, 334, 382)      # x0, x1, y0, y1 - D and its shadow; the 'e' starts at 278
TAIL_AT = (270, 360)                    # where the drawn tail sits behind the bowl
TAIL_LENGTH, TAIL_THICK, TAIL_RISE = 16, 11, 0.85
KERN_AFTER_Q = 14                       # the 'u' clears the tail

# Sampled from a bar's vertical section in the sheet: the ramp down a stroke,
# the outline and shadow under it, and the dark edge fading above it.
RAMP = [(148, 116, 35), (222, 174, 41), (222, 174, 41), (214, 166, 41),
        (214, 166, 41), (214, 166, 41), (197, 146, 25), (156, 113, 0)]
BELOW = [(0, 0, 41, 221), (0, 0, 41, 153), (0, 0, 41, 85), (0, 0, 54, 34)]
ABOVE = [(0, 0, 25, 187), (0, 0, 46, 119), (0, 0, 52, 51), (0, 0, 58, 17)]
CUT_END = (170, 124, 8)                 # last body column, easing into the cut


def lift(atlas, window):
    x0, x1, y0, y1 = window
    return atlas.crop((x0, y0, x1 + 1, y1 + 1))


def draw_tail(length, thick, rise):
    """The Q's tail, drawn a column at a time in the font's own ramp."""
    width = length + 2                                       # body, cut edge, soft edge
    height = thick + len(BELOW) + len(ABOVE) + int(length * rise) + 3
    img = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    px = img.load()
    tops = [int(round(x * rise)) + len(ABOVE) for x in range(length)]

    for x in range(length):                                  # body
        for i in range(thick):
            colour = RAMP[min(len(RAMP) - 1, i * len(RAMP) // thick)]
            if x == length - 1:
                colour = CUT_END
            px[x, tops[x] + i] = colour + (255,)

    for i in range(thick):                                   # the cut end
        px[length, tops[-1] + i] = (0, 4, 33, 200)
        px[length + 1, tops[-1] + i] = (0, 0, 41, 96)

    # Edges last, and only into empty pixels: stamped per column they would
    # land on the body of the column before and eat the stroke away.
    for x in range(width):
        col = min(x, length - 1)
        for i, colour in enumerate(ABOVE):
            y = tops[col] - 1 - i
            if 0 <= y < height and px[x, y][3] == 0:
                px[x, y] = colour
        for i, colour in enumerate(BELOW):
            y = tops[col] + thick + i
            if 0 <= y < height and px[x, y][3] == 0:
                px[x, y] = colour
    return img


def build_q(atlas):
    bowl = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    bowl.alpha_composite(lift(atlas, BOWL_WINDOW), (BOWL_WINDOW[0], BOWL_WINDOW[2]))

    tail = Image.new("RGBA", atlas.size, (0, 0, 0, 0))
    tail.alpha_composite(draw_tail(TAIL_LENGTH, TAIL_THICK, TAIL_RISE), TAIL_AT)

    # The bowl's body covers the tail's start, but its drop shadow must not:
    # tail and bowl are one letter, and the baked shadow laid across the tail
    # reads as a dirty band. So the tail goes on top, minus the body.
    tail_px, bowl_px = tail.load(), bowl.load()
    x0, x1, y0, y1 = BOWL_WINDOW
    for x in range(x0, x1 + TAIL_LENGTH + 8):
        for y in range(y0, y1 + 12):
            if tail_px[x, y][3] and bowl_px[x, y][3] >= 200:
                tail_px[x, y] = (0, 0, 0, 0)

    bowl.alpha_composite(tail)
    return bowl


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)

    atlas = Image.open(argv[1]).convert("RGBA")
    Q = build_q(atlas)

    # (source, window, solid left, advance right, baseline). The windows stop
    # short of the neighbouring letters; advance ignores the Q's tail.
    glyphs = [
        (Q,     (233, 300, 334, 410), 235, 276, 374),       # Q  (advance ignores the tail)
        (atlas, (94, 129, 262, 320),  94, 128, 303),        # u  (the M's stem sits at 91-92)
        (atlas, (177, 194, 262, 320), 180, 193, 303),       # i  (t ends 176, P starts 195)
        (atlas, (146, 179, 262, 320), 146, 176, 303),       # t  (the l's shadow reaches 145)
        (atlas, (48, 207, 331, 382),   51, 204, 374),       # "Game", lifted whole
    ]

    out = atlas.copy()
    pen = DEST_X
    for index, (layer, window, solid_x0, advance_x1, baseline) in enumerate(glyphs):
        out.alpha_composite(lift(layer, window),
                            (pen - (solid_x0 - window[0]),
                             DEST_BASELINE - (baseline - window[2])))
        if index == 0:
            gap = KERN_AFTER_Q
        elif index == 3:
            gap = WORD_GAP
        else:
            gap = GLYPH_GAP
        pen += (advance_x1 - solid_x0 + 1) + gap

    out.save(argv[2])
    print("%s -> %s (word ends at x=%u)" % (argv[1], argv[2], pen))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
