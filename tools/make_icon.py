#!/usr/bin/env python3
"""Builds the app icons from the same 16x16 pixel design as the window icon
(src/game/main.cpp): assets/windows/52cards.ico (Windows), assets/52cards.icns
(macOS) and assets/icon-256.png (Linux). Every size is a whole-number
enlargement, so the pixels stay crisp. Needs Pillow."""
import sys
from pathlib import Path
from PIL import Image

ROWS = [
    ".....########...",
    "....#bBbBbBbB#..",
    "..#########bb#..",
    ".#ccccccccc#B#..",
    ".#ccccccccc#b#..",
    ".#ccRRcRRcc#B#..",
    ".#cRRRRRRRc#b#..",
    ".#cRRRRRRRc#B#..",
    ".#cRRRRRRRc#b#..",
    ".#ccRRRRRcc#B#..",
    ".#cccRRRccc#b#..",
    ".#ccccRcccc##...",
    ".#ccccccccc#....",
    ".#sssssssss#....",
    "..#########.....",
    "................",
]
COLORS = {
    "#": (0x1F, 0x1B, 0x3A, 255),
    "b": (0x3D, 0x3A, 0x8C, 255),
    "B": (0x5A, 0x56, 0xC0, 255),
    "c": (0xFF, 0xFB, 0xF2, 255),
    "s": (0xE6, 0xDC, 0xC8, 255),
    "R": (0xD5, 0x2F, 0x38, 255),
}

def render(scale):
    img = Image.new("RGBA", (16 * scale, 16 * scale), (0, 0, 0, 0))
    px = img.load()
    for y, row in enumerate(ROWS):
        for x, ch in enumerate(row):
            if ch in COLORS:
                for dy in range(scale):
                    for dx in range(scale):
                        px[x * scale + dx, y * scale + dy] = COLORS[ch]
    return img

root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent
sizes = [16, 32, 48, 64, 128, 256]
images = [render(s // 16) for s in sizes]
images[-1].save(root / "assets" / "windows" / "52cards.ico", sizes=[(s, s) for s in sizes],
                append_images=images[:-1])
images[-1].save(root / "assets" / "icon-256.png")
icns_sizes = [16, 32, 64, 128, 256, 512, 1024]
icns = [render(s // 16) for s in icns_sizes]
icns[-1].save(root / "assets" / "52cards.icns", append_images=icns[:-1])
print("icons written")
