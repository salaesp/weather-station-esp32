#!/usr/bin/env python3
"""Decode an e-paper 'screenshot' serial dump into a PNG.

The firmware's `screenshot` CLI command emits:

    SCREENSHOT BEGIN <w> <h>
    <hex bytes, 1 bit/pixel, MSB-first, row-major>
    SCREENSHOT END

This lets you QA the exact 200x200 canvas pixels without a camera.

Usage:
    # capture from the serial monitor into a file, then:
    python3 screenshot_to_png.py capture.txt out.png

    # or pipe directly:
    pio device monitor | python3 screenshot_to_png.py - out.png

Requires Pillow:  pip install pillow
"""
import sys
import re

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is required: pip install pillow")


def read_lines(src):
    if src == "-":
        return sys.stdin
    return open(src, "r", encoding="utf-8", errors="replace")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, out = sys.argv[1], sys.argv[2]

    w = h = None
    hex_parts = []
    capturing = False

    for line in read_lines(src):
        line = line.strip()
        m = re.match(r"SCREENSHOT BEGIN (\d+) (\d+)", line)
        if m:
            w, h = int(m.group(1)), int(m.group(2))
            hex_parts = []
            capturing = True
            continue
        if line == "SCREENSHOT END":
            break
        if capturing and re.fullmatch(r"[0-9a-fA-F]+", line):
            hex_parts.append(line)

    if w is None or not hex_parts:
        sys.exit("no SCREENSHOT block found")

    data = bytes.fromhex("".join(hex_parts))
    expected = (w // 8) * h
    if len(data) < expected:
        sys.exit(f"short data: got {len(data)} bytes, expected {expected}")

    img = Image.new("1", (w, h))
    px = img.load()
    row_bytes = w // 8
    for y in range(h):
        for x in range(w):
            byte = data[y * row_bytes + (x // 8)]
            bit = (byte >> (7 - (x % 8))) & 1
            # canvas bit 1 = ink (black); PIL mode "1": 0 = black.
            px[x, y] = 0 if bit else 255

    img.save(out)
    print(f"wrote {out} ({w}x{h})")


if __name__ == "__main__":
    main()
