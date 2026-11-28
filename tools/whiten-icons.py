"""Turns every icon in resources/icons white, keeping its transparency.

Carbon tints its icons by state (theme colors in src/core/Theme.hpp), which only works on white
images. Lucide's PNG downloads are black, so run this after adding or replacing icons:

    python tools/whiten-icons.py

It needs nothing but Python 3, reads and writes 8-bit RGBA PNGs only, and running it again changes
nothing.
"""

import pathlib
import struct
import sys
import zlib

ICONS = pathlib.Path(__file__).resolve().parent.parent / "resources" / "icons"


def read_png(data):
    width, height, depth, color_type = struct.unpack(">IIBB", data[16:26])
    if depth != 8 or color_type != 6:
        raise ValueError("not an 8-bit RGBA PNG")
    compressed = b""
    pos = 8
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        if data[pos + 4:pos + 8] == b"IDAT":
            compressed += data[pos + 8:pos + 8 + length]
        pos += 12 + length

    raw = zlib.decompress(compressed)
    stride = width * 4
    rows = []
    previous = bytearray(stride)
    pos = 0
    for _ in range(height):
        kind = raw[pos]
        row = bytearray(raw[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        for i in range(stride):
            left = row[i - 4] if i >= 4 else 0
            up = previous[i]
            corner = previous[i - 4] if i >= 4 else 0
            if kind == 1:
                row[i] = (row[i] + left) & 255
            elif kind == 2:
                row[i] = (row[i] + up) & 255
            elif kind == 3:
                row[i] = (row[i] + (left + up) // 2) & 255
            elif kind == 4:
                pa, pb, pc = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                guess = left if pa <= pb and pa <= pc else up if pb <= pc else corner
                row[i] = (row[i] + guess) & 255
        rows.append(row)
        previous = row
    return width, height, rows


def write_png(width, height, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def main():
    failed = False
    for path in sorted(ICONS.glob("*.png")):
        try:
            width, height, rows = read_png(path.read_bytes())
        except ValueError as error:
            print(f"{path.name}: skipped, {error}")
            failed = True
            continue
        for row in rows:
            for x in range(width):
                row[x * 4:x * 4 + 3] = b"\xff\xff\xff"
        path.write_bytes(write_png(width, height, rows))

        # Lucide's drawings fill most of their box. One much smaller was exported at the wrong
        # size into a bigger canvas, and would show tiny in Carbon.
        drawn = [(x, y) for y, row in enumerate(rows) for x in range(width) if row[x * 4 + 3] > 0]
        span = max(max(x for x, _ in drawn) - min(x for x, _ in drawn), max(y for _, y in drawn) - min(y for _, y in drawn)) + 1 if drawn else 0
        note = ""
        if width < 72:
            note = "  (small: export it at 96 px for sharp icons)"
        elif span < width // 2:
            note = f"  (the drawing is only {span} px across: download it again at 96 px)"
        print(f"{path.name}: {width}x{height}, white{note}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
