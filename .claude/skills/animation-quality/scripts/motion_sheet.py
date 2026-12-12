#!/usr/bin/env python3
"""A still picture of how an animation moves, for a reviewer who cannot play it.

  python motion_sheet.py walk.png --grid 8x1
  python motion_sheet.py walk.png --json walk.json --out walk_motion.png
  python motion_sheet.py fire.gif --no-loop

Three rows, written to <name>_motion.png:
  1. every frame enlarged, on grey, with one line at the ground (the lowest row any frame reaches);
  2. what changed from the frame before: new pixels green, pixels gone red, pixels that changed
     colour yellow, the rest dim. For a loop the first frame is compared with the last. Frames an
     image model drew anew differ a little in every pixel: that is noticed, and colours within 64
     then count as the same (--tolerance sets it by hand, 0 for exact);
  3. the feet: one bar per frame, top to bottom, white where the figure touches the ground band.
     A planted foot is an upright white band; a foot that slides is a slanted one; a frame in the
     air has an empty bar.
The feet's columns are also printed, frame by frame.

Stdlib only. It measures nothing against a threshold: it is something to look at.
"""
from __future__ import annotations

import argparse
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from anim_qa import slice_frames  # noqa: E402
from imgio import Image, read_any  # noqa: E402

SAME, NEW, GONE, RECOLOURED, EMPTY = "same", "new", "gone", "recoloured", "empty"
COLOURS = {
    SAME: (72, 72, 80, 255),
    NEW: (60, 220, 90, 255),
    GONE: (230, 70, 70, 255),
    RECOLOURED: (240, 210, 60, 255),
}
BACKDROP = (104, 104, 112, 255)
PAPER = (24, 24, 28, 255)
GROUND = (150, 150, 160, 255)
FOOT = (245, 245, 245, 255)
NO_FOOT = (52, 52, 60, 255)
INK = (230, 230, 235, 255)
OPAQUE = 128          # alpha from which a pixel counts as part of the figure
BAND_SHARE = 0.12     # the feet are sought in this share of the figure's height above the ground
REDRAWN_TOLERANCE = 64  # as motion::Clip::redrawn in the core: measured on real redrawn walk frames

DIGITS = {  # 3 x 5, one string per row
    "0": ("111", "101", "101", "101", "111"), "1": ("010", "110", "010", "010", "111"),
    "2": ("111", "001", "111", "100", "111"), "3": ("111", "001", "111", "001", "111"),
    "4": ("101", "101", "111", "001", "001"), "5": ("111", "100", "111", "001", "111"),
    "6": ("111", "100", "111", "101", "111"), "7": ("111", "001", "010", "010", "010"),
    "8": ("111", "101", "111", "101", "111"), "9": ("111", "101", "111", "001", "111"),
}


def write_png(path: str, img: Image) -> None:
    raw = bytearray()
    for y in range(img.h):
        raw.append(0)
        for r, g, b, a in img.px[y * img.w:(y + 1) * img.w]:
            raw += bytes((r, g, b, a))

    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", img.w, img.h, 8, 6, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def _apart(a, b) -> int:
    return max(abs(a[0] - b[0]), abs(a[1] - b[1]), abs(a[2] - b[2]))


def change(before: Image, after: Image, tolerance: int = 0) -> list:
    """For every pixel: SAME, NEW, GONE, RECOLOURED, or EMPTY where neither frame has the figure.
    Colours no further apart than the tolerance, in any channel, are the same."""
    if (before.w, before.h) != (after.w, after.h):
        raise ValueError(f"frames differ in size: {before.w}x{before.h} and {after.w}x{after.h}")
    kinds = []
    for a, b in zip(before.px, after.px):
        was, now = a[3] >= OPAQUE, b[3] >= OPAQUE
        if not was and not now:
            kinds.append(EMPTY)
        elif now and not was:
            kinds.append(NEW)
        elif was and not now:
            kinds.append(GONE)
        else:
            kinds.append(SAME if _apart(a, b) <= tolerance else RECOLOURED)
    return kinds


def redrawn(frames: list) -> bool:
    """Whether the frames were drawn anew, one by one: in the typical pair, most of the pixels both
    frames have differ in colour, and by little."""
    shares = []
    for before, after in zip(frames, frames[1:]):
        both = [(a, b) for a, b in zip(before.px, after.px) if a[3] >= OPAQUE and b[3] >= OPAQUE]
        if both:
            shares.append(sum(1 for a, b in both if 0 < _apart(a, b) <= REDRAWN_TOLERANCE) / len(both))
    shares.sort()
    return bool(shares) and shares[len(shares) // 2] > 0.5


def _rows(frames: list) -> tuple:
    """The first and last row that any frame's figure reaches."""
    top, bottom = None, None
    for f in frames:
        for y in range(f.h):
            if any(p[3] >= OPAQUE for p in f.px[y * f.w:(y + 1) * f.w]):
                top = y if top is None else min(top, y)
                bottom = y if bottom is None else max(bottom, y)
    if top is None:
        raise ValueError("the frames are empty")
    return top, bottom


def ground_row(frames: list) -> int:
    return _rows(frames)[1]


def feet(frames: list) -> list:
    """Per frame, the runs of columns (first, last) where the figure is in the ground band."""
    top, ground = _rows(frames)
    band = max(2, round(BAND_SHARE * (ground - top + 1)))
    out = []
    for f in frames:
        runs, start = [], None
        for x in range(f.w + 1):
            on = x < f.w and any(f.get(x, y)[3] >= OPAQUE for y in range(max(0, ground - band + 1), ground + 1))
            if on and start is None:
                start = x
            elif not on and start is not None:
                runs.append((start, x - 1))
                start = None
        out.append(runs)
    return out


def _fill(img: Image, x0: int, y0: int, w: int, h: int, colour) -> None:
    for y in range(max(0, y0), min(img.h, y0 + h)):
        row = y * img.w
        for x in range(max(0, x0), min(img.w, x0 + w)):
            img.px[row + x] = colour


def _number(img: Image, x: int, y: int, n: int, size: int) -> None:
    for i, ch in enumerate(str(n)):
        for r, bits in enumerate(DIGITS[ch]):
            for c, bit in enumerate(bits):
                if bit == "1":
                    _fill(img, x + (i * 4 + c) * size, y + r * size, size, size, INK)


def render(frames: list, scale: int, loop: bool, tolerance: int = 0) -> tuple:
    """The sheet, and where its parts are: {'frames': [(x, y)], 'changes': [(x, y) or None], 'feet': (x, y, bar)}."""
    if len(frames) < 2:
        raise ValueError("one frame is not an animation: give the sheet's --grid, --frame or --json")
    fw, fh = frames[0].w, frames[0].h
    if any((f.w, f.h) != (fw, fh) for f in frames):
        raise ValueError("the frames differ in size")
    n, gap, margin = len(frames), 4, 6
    cw, ch = fw * scale, fh * scale
    label = max(1, scale // 2)
    label_h = 5 * label + 4
    bar = max(6, 3 * scale)
    width = margin * 2 + n * cw + (n - 1) * gap
    height = margin * 2 + label_h + ch + gap + ch + gap + n * bar
    sheet = Image(width, height, [PAPER] * (width * height))
    ground = ground_row(frames)
    layout = {"frames": [], "changes": [], "feet": None}

    y_frames = margin + label_h
    y_changes = y_frames + ch + gap
    for i, f in enumerate(frames):
        x0 = margin + i * (cw + gap)
        _number(sheet, x0, margin, i, label)
        _fill(sheet, x0, y_frames, cw, ch, BACKDROP)
        _fill(sheet, x0, y_frames + (ground + 1) * scale - 1, cw, 1, GROUND)
        for y in range(fh):
            for x in range(fw):
                p = f.get(x, y)
                if p[3] >= OPAQUE:
                    _fill(sheet, x0 + x * scale, y_frames + y * scale, scale, scale, (p[0], p[1], p[2], 255))
        layout["frames"].append((x0, y_frames))

        before = frames[i - 1] if i > 0 else (frames[-1] if loop else None)
        if before is None:
            layout["changes"].append(None)
            continue
        _fill(sheet, x0, y_changes, cw, ch, PAPER)
        kinds = change(before, f, tolerance)
        for y in range(fh):
            for x in range(fw):
                kind = kinds[y * fw + x]
                if kind != EMPTY:
                    _fill(sheet, x0 + x * scale, y_changes + y * scale, scale, scale, COLOURS[kind])
        layout["changes"].append((x0, y_changes))

    y_feet = y_changes + ch + gap
    for i, runs in enumerate(feet(frames)):
        _fill(sheet, margin, y_feet + i * bar, cw, bar - 1, NO_FOOT)
        for first, last in runs:
            _fill(sheet, margin + first * scale, y_feet + i * bar, (last - first + 1) * scale, bar - 1, FOOT)
    layout["feet"] = (margin, y_feet, bar)
    return sheet, layout


def main(argv=None, print_fn=print) -> int:
    ap = argparse.ArgumentParser(description="A still picture of how an animation moves.")
    ap.add_argument("path")
    ap.add_argument("--grid", help="COLSxROWS")
    ap.add_argument("--frame", help="WxH frame size")
    ap.add_argument("--json", help="Aseprite/Phaser-style frame JSON")
    ap.add_argument("--scale", type=int, help="enlargement (default: as large as keeps the sheet under 1600 px wide, at most 6)")
    ap.add_argument("--tolerance", type=int, help="colours this close count as the same (default: 0, or 64 for frames drawn anew)")
    ap.add_argument("--no-loop", action="store_true", help="the animation plays once: do not compare the first frame with the last")
    ap.add_argument("--out", help="where to write the sheet (default: <name>_motion.png beside the input)")
    args = ap.parse_args(argv)

    frames = read_any(args.path)
    if len(frames) == 1:
        frames = slice_frames(frames[0], args)
    try:
        scale = args.scale or max(1, min(6, 1600 // max(1, len(frames) * frames[0].w)))
        anew = args.tolerance is None and redrawn(frames)
        tolerance = REDRAWN_TOLERANCE if anew else (args.tolerance or 0)
        sheet, _ = render(frames, scale, loop=not args.no_loop, tolerance=tolerance)
    except ValueError as e:
        print_fn(f"error: {e}")
        return 2
    out = args.out or os.path.splitext(args.path)[0] + "_motion.png"
    write_png(out, sheet)

    print_fn(f"{len(frames)} frames of {frames[0].w} x {frames[0].h}, enlarged {scale}x; ground at row {ground_row(frames)}")
    if anew:
        print_fn(f"the frames were drawn anew (their colours differ a little everywhere): colours within {tolerance} count as the same")
    for i, runs in enumerate(feet(frames)):
        before = frames[i - 1] if i > 0 else (None if args.no_loop else frames[-1])
        moved = ""
        if before is not None:   # of the pixels either frame covers
            kinds = [k for k in change(before, frames[i], tolerance) if k != EMPTY]
            moved = f"  changed {100 * sum(1 for k in kinds if k != SAME) / max(1, len(kinds)):.0f}%"
        where = ", ".join(f"{a}-{b}" for a, b in runs) or "none (off the ground)"
        print_fn(f"  F{i}: feet {where}{moved}")
    print_fn(f"wrote {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
