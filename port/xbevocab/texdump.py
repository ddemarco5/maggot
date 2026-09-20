#!/usr/bin/env python3
"""Dumps textures out of the retail master file as PNG.

    texdump.py <mettlearms_xb.mst> <name> [name ...] [-o outdir]
    texdump.py <mettlearms_xb.mst> --list [substring]

A texture in the master file is an FTexInfo_t header (see Lib/Fang2/ftex.h)
padded to 128 bytes, followed by the image exactly as Direct3D takes it:
uncompressed texels or DXT blocks, largest LOD first. Names are the master
file's entry names ("tehmalogo$.tga"); the "$" ones are the localised set and
a bare name is matched with or without it.

Only the formats retail actually ships are decoded - the DX8 list in ftex.h.
"""

import os
import struct
import sys
import zlib

# FTexFmt_e (FANG_PLATFORM_DX), Lib/Fang2/ftex.h
FMT_A8R8G8B8, FMT_X8R8G8B8, FMT_A4R4G4B4, FMT_A1R5G5B5, FMT_X1R5G5B5, \
    FMT_R5G6B5, FMT_DXT1, FMT_DXT3, FMT_DXT5, FMT_X8L8V8U8 = range(10)

FMT_NAMES = {
    FMT_A8R8G8B8: "A8R8G8B8", FMT_X8R8G8B8: "X8R8G8B8", FMT_A4R4G4B4: "A4R4G4B4",
    FMT_A1R5G5B5: "A1R5G5B5", FMT_X1R5G5B5: "X1R5G5B5", FMT_R5G6B5: "R5G6B5",
    FMT_DXT1: "DXT1", FMT_DXT3: "DXT3", FMT_DXT5: "DXT5", FMT_X8L8V8U8: "X8L8V8U8",
}

_DIR_COUNT_OFFSET = 12      # see docs/retail-data-audit.md
_DIR_FIRST_RECORD = 108
_DIR_RECORD_BYTES = 36
_TEX_HEADER_BYTES = 128


def read_directory(data):
    count = struct.unpack_from("<I", data, _DIR_COUNT_OFFSET)[0]
    entries = []
    for i in range(count):
        off = _DIR_FIRST_RECORD + (i * _DIR_RECORD_BYTES)
        name = data[off:off + 20].split(b"\0")[0].decode("latin-1")
        offset, size = struct.unpack_from("<II", data, off + 20)
        entries.append((name, offset, size))
    return entries


def parse_header(data, offset):
    name = data[offset:offset + 16].split(b"\0")[0].decode("latin-1")
    fmt, pal_fmt, flags, lod_count = struct.unpack_from("<BBBB", data, offset + 20)
    width, height = struct.unpack_from("<HH", data, offset + 28)
    return dict(name=name, fmt=fmt, pal_fmt=pal_fmt, flags=flags,
                lod_count=lod_count, width=width, height=height)


def _rgb565(value):
    r = (value >> 11) & 0x1F
    g = (value >> 5) & 0x3F
    b = value & 0x1F
    return ((r * 255 + 15) // 31, (g * 255 + 31) // 63, (b * 255 + 15) // 31)


def _decode_dxt(src, width, height, fmt):
    """DXT1/3/5 to RGBA rows. Blocks run left to right, top to bottom."""
    out = bytearray(width * height * 4)
    block_bytes = 8 if fmt == FMT_DXT1 else 16
    pos = 0
    for by in range(0, height, 4):
        for bx in range(0, width, 4):
            block = src[pos:pos + block_bytes]
            pos += block_bytes
            if len(block) < block_bytes:
                return bytes(out)

            alpha = [255] * 16
            if fmt == FMT_DXT3:
                bits = int.from_bytes(block[:8], "little")
                for i in range(16):
                    a = (bits >> (i * 4)) & 0xF
                    alpha[i] = a * 17
                colour = block[8:]
            elif fmt == FMT_DXT5:
                a0, a1 = block[0], block[1]
                bits = int.from_bytes(block[2:8], "little")
                table = [a0, a1]
                if a0 > a1:
                    table += [((7 - i) * a0 + (1 + i) * a1) // 7 for i in range(6)]
                else:
                    table += [((5 - i) * a0 + (1 + i) * a1) // 5 for i in range(4)]
                    table += [0, 255]
                for i in range(16):
                    alpha[i] = table[(bits >> (i * 3)) & 0x7]
                colour = block[8:]
            else:
                colour = block

            c0, c1 = struct.unpack_from("<HH", colour, 0)
            indices = struct.unpack_from("<I", colour, 4)[0]
            rgb0, rgb1 = _rgb565(c0), _rgb565(c1)
            palette = [rgb0, rgb1]
            if fmt != FMT_DXT1 or c0 > c1:
                palette.append(tuple((2 * rgb0[i] + rgb1[i]) // 3 for i in range(3)))
                palette.append(tuple((rgb0[i] + 2 * rgb1[i]) // 3 for i in range(3)))
            else:
                palette.append(tuple((rgb0[i] + rgb1[i]) // 2 for i in range(3)))
                palette.append((0, 0, 0))       # transparent in DXT1

            for py in range(4):
                y = by + py
                if y >= height:
                    break
                for px in range(4):
                    x = bx + px
                    if x >= width:
                        continue
                    i = (py * 4) + px
                    code = (indices >> (i * 2)) & 0x3
                    r, g, b = palette[code]
                    a = alpha[i]
                    if fmt == FMT_DXT1 and c0 <= c1 and code == 3:
                        a = 0
                    o = ((y * width) + x) * 4
                    out[o:o + 4] = bytes((r, g, b, a))
    return bytes(out)


def _decode_plain(src, width, height, fmt):
    out = bytearray(width * height * 4)
    for i in range(width * height):
        o = i * 4
        if fmt in (FMT_A8R8G8B8, FMT_X8R8G8B8, FMT_X8L8V8U8):
            b, g, r, a = src[i * 4:(i * 4) + 4]
            if fmt != FMT_A8R8G8B8:
                a = 255
        else:
            value = struct.unpack_from("<H", src, i * 2)[0]
            if fmt == FMT_A4R4G4B4:
                a = ((value >> 12) & 0xF) * 17
                r = ((value >> 8) & 0xF) * 17
                g = ((value >> 4) & 0xF) * 17
                b = (value & 0xF) * 17
            elif fmt in (FMT_A1R5G5B5, FMT_X1R5G5B5):
                a = 255 if (fmt == FMT_X1R5G5B5 or (value & 0x8000)) else 0
                r = (((value >> 10) & 0x1F) * 255 + 15) // 31
                g = (((value >> 5) & 0x1F) * 255 + 15) // 31
                b = ((value & 0x1F) * 255 + 15) // 31
            else:                                # R5G6B5
                r, g, b = _rgb565(value)
                a = 255
        out[o:o + 4] = bytes((r, g, b, a))
    return bytes(out)


def decode(header, src):
    width, height, fmt = header["width"], header["height"], header["fmt"]
    if fmt in (FMT_DXT1, FMT_DXT3, FMT_DXT5):
        return _decode_dxt(src, width, height, fmt)
    if fmt in FMT_NAMES:
        return _decode_plain(src, width, height, fmt)
    raise ValueError("unsupported texel format %u" % fmt)


def write_png(path, width, height, rgba):
    raw = bytearray()
    stride = width * 4
    for y in range(height):
        raw.append(0)                            # filter: none
        raw += rgba[y * stride:(y + 1) * stride]

    def chunk(tag, payload):
        body = tag + payload
        return (struct.pack(">I", len(payload)) + body
                + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def find(entries, name):
    want = name.lower()
    if not want.endswith(".tga"):
        want += ".tga"
    for entry in entries:
        if entry[0].lower() == want:
            return entry
    stem = want[:-4].rstrip("$")                 # "tehmalogo" also finds "tehmalogo$"
    for entry in entries:
        if entry[0].lower().rstrip(".tga").rstrip("$") == stem:
            return entry
    return None


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)

    mst, args = argv[1], argv[2:]
    out_dir = "."
    if "-o" in args:
        i = args.index("-o")
        out_dir = args[i + 1]
        del args[i:i + 2]

    with open(mst, "rb") as f:
        data = f.read()
    entries = read_directory(data)

    if args[0] == "--list":
        needle = args[1].lower() if len(args) > 1 else ""
        for name, offset, size in entries:
            if name.lower().endswith(".tga") and needle in name.lower():
                header = parse_header(data, offset)
                print("%-24s %4ux%-4u %-9s lods=%u" % (
                    name, header["width"], header["height"],
                    FMT_NAMES.get(header["fmt"], "fmt %u" % header["fmt"]),
                    header["lod_count"]))
        return 0

    os.makedirs(out_dir, exist_ok=True)
    for name in args:
        entry = find(entries, name)
        if not entry:
            print("%s: not in the master file" % name, file=sys.stderr)
            continue
        entry_name, offset, size = entry
        header = parse_header(data, offset)
        image = data[offset + _TEX_HEADER_BYTES:offset + size]
        try:
            rgba = decode(header, image)
        except ValueError as error:
            print("%s: %s" % (entry_name, error), file=sys.stderr)
            continue
        out = os.path.join(out_dir, entry_name.rstrip(".tga").rstrip("$") + ".png")
        write_png(out, header["width"], header["height"], rgba)
        print("%s -> %s (%ux%u %s)" % (
            entry_name, out, header["width"], header["height"],
            FMT_NAMES.get(header["fmt"], "?")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
