#!/usr/bin/env python3
"""Builds the PC port's "Quit Game" menu row out of retail's own lettering.

    quitword.py <tehmalogo.png> <out.png> [row.tga]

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
        protruding five rows below the baseline, sitting just right of the
        bowl's centre (the tab spans 46-61% of its width). Its weight is one
        stroke, like every stem in this font - the owner's reference has a
        heavier tab only because that art has thicker strokes throughout.
        The lean is whole-pixel per row, so the stroke keeps its full width
        and crisp edges; the stem's own oblique leans the other way, which
        is what made an unleaned stub look like it tipped backwards.
        Long diagonal tails were tried at length and all of them failed -
        rotated art blurs, sheared art loses its weight, and a hand-drawn
        slant had to push the 'u' out of line to clear it. The stub reads as
        a Q, keeps to the letter's own width so the spacing stays even, and
        is real lettering rather than a drawing.

The tail also has to read as one piece with the bowl rather than as
segments. Where it runs through, the bar's underside and the stub's own top
edge leave dark rows across it, so a row inside the tail's run that is
darker than the rows either side of it takes the colour above instead. Its
own bottom edge survives, since nothing below it is darker.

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

The word is laid exactly ROW_PITCH texels below "MultiPlayer", so the region
the gfh_logo03 mesh samples (its UV rect, U 4-442 / V 256-319) has the same
contents shifted down. With `row.tga` the script writes that shifted region
out as a 32-bit TGA padded to 512x64 - the texture the game draws over the
Quit row, in the rect that mesh's bounding box gives. Its used part is
ROW_W x ROW_H texels, which is where the UVs in wpr_system.cpp come from.
"""

import sys

from PIL import Image

ROW_PITCH = 130                  # texels below "MultiPlayer" - keeps that mesh's layout
DEST_X, DEST_BASELINE = 47, 303 + ROW_PITCH   # exactly where MultiPlayer's word sits, shifted down
ROW_U, ROW_V, ROW_W, ROW_H = 4, 256 + ROW_PITCH, 438, 63   # the gfh_logo03 UV rect, shifted
GLYPH_GAP, WORD_GAP = 3, 31      # as measured between retail's own letters

BOWL_WINDOW = (233, 277, 334, 382)   # x0, x1, y0, y1 - D and its shadow; the 'e' starts at 278
STUB_WINDOW = (130, 144, 286, 307)   # the 'l' stem, ending in its baseline terminal
STUB_AT = (249, 362)                 # through the bowl's bottom: notch in the counter, tab below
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

    # No dark rows cutting the tail into segments. Within each column the tail
    # runs through, a stretch of dark pixels with lettering both above and
    # below it is the bar's underside or the stub's own top edge crossing the
    # tail; it takes the colour above. A dark stretch with nothing lettered
    # below is the tail's own bottom edge, and stays.
    def is_shade_break(px):
        return px[3] >= 200 and px[0] <= 160

    for x in range(x0, x1 + 12):
        run = [y for y in range(y0, y1 + 16) if is_body(stub_px[x, y])]
        if not run:
            continue
        y = run[0] + 1
        while y < run[-1]:
            if is_shade_break(out_px[x, y]):
                end = y
                while end < run[-1] and is_shade_break(out_px[x, end]):
                    end += 1
                if is_body(out_px[x, y - 1]) and is_body(out_px[x, end]):
                    for fill in range(y, end):
                        out_px[x, fill] = out_px[x, y - 1]
                y = end
            y += 1
    return out


def write_row_tga(sheet, path):
    """The row's region as an uncompressed 32-bit TGA, padded to 512x64."""
    row = sheet.crop((ROW_U, ROW_V, ROW_U + ROW_W, ROW_V + ROW_H))
    tex = Image.new("RGBA", (512, 64), (0, 0, 0, 0))
    tex.paste(row, (0, 0))

    header = bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]) +         (512).to_bytes(2, "little") + (64).to_bytes(2, "little") + bytes([32, 32])
    body = bytearray()
    for y in range(64):                      # top-down, BGRA
        for x in range(512):
            r, g, b, a = tex.getpixel((x, y))
            body += bytes((b, g, r, a))
    with open(path, "wb") as f:
        f.write(header + bytes(body))
    print("%s (%ux%u, row %ux%u)" % (path, 512, 64, ROW_W, ROW_H))


def main(argv):
    if len(argv) not in (3, 4):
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
    if len(argv) == 4:
        write_row_tga(out, argv[3])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
