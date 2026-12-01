#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Rasterise the vendored icon SVGs into the 16x16 1-bit mask table.

The masks are committed, so this is a one-time (or on-change) authoring step,
not a build dependency. It renders each SVG at 16x16 with resvg and thresholds
the alpha channel at 50 %, then writes src/gfx/file_icons.c.

    python3 -m venv .venv-icons
    .venv-icons/bin/pip install resvg-py
    .venv-icons/bin/python tools/icons/rasterise.py

The host test pins the exact rows of the up arrow and a checksum of all 19
masks, so a hand edit fails the gate. See tools/icons/README.md.
"""

from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "src/gfx/file_icons.c"

GRID = 16
THRESHOLD = 128

# Enum order. The C table is emitted with designated initializers, so the
# names here and in src/core/fileicon.h must agree.
ICONS = [
    ("FILE_ICON_UP", "heroicons/arrow-up.svg"),
    ("FILE_ICON_FOLDER", "heroicons/folder.svg"),
    ("FILE_ICON_TEXT", "heroicons/document-text.svg"),
    ("FILE_ICON_IMAGE", "heroicons/photo.svg"),
    ("FILE_ICON_AUDIO", "heroicons/musical-note.svg"),
    ("FILE_ICON_VIDEO", "heroicons/film.svg"),
    ("FILE_ICON_ARCHIVE", "heroicons/archive-box.svg"),
    ("FILE_ICON_CODE", "heroicons/code-bracket.svg"),
    ("FILE_ICON_BINARY", "heroicons/circle-stack.svg"),
    ("FILE_ICON_PLUGIN", "heroicons/cpu-chip.svg"),
    ("FILE_ICON_PACKAGE", "heroicons/cube.svg"),
    ("FILE_ICON_GAME", "project/gamepad.svg"),
    ("FILE_ICON_DISC", "project/disc.svg"),
    ("FILE_ICON_EXE", "heroicons/window.svg"),
    ("FILE_ICON_GENERIC", "heroicons/document.svg"),
    ("FILE_ICON_UNKNOWN", "heroicons/question-mark-circle.svg"),
    ("FILE_ICON_CARD", "bootstrap/sd-card-fill.svg"),
    ("FILE_ICON_DRIVE", "bootstrap/device-ssd-fill.svg"),
    ("FILE_ICON_GAME_CARD", "project/cartridge.svg"),
]


def fail(message: str) -> None:
    raise SystemExit(f"rasterise: {message}")


def read_png(data: bytes) -> list[list[int]]:
    """Decode a non-interlaced 8-bit RGBA PNG into rows of alpha values."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        fail("resvg did not return a PNG")
    pos = 8
    idat = b""
    width = height = color_type = None
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, depth, color_type, _, _, interlace = struct.unpack(
                ">IIBBBBB", chunk)
            if (width, height, depth, color_type, interlace) != (16, 16, 8, 6, 0):
                fail(f"unexpected PNG shape {width}x{height} depth {depth} "
                     f"type {color_type} interlace {interlace}")
        elif kind == b"IDAT":
            idat += chunk
        elif kind == b"IEND":
            break

    raw = zlib.decompress(idat)
    stride = width * 4
    rows: list[list[int]] = []
    previous = bytearray(stride)
    index = 0
    for _ in range(height):
        filt = raw[index]
        index += 1
        line = bytearray(raw[index:index + stride])
        index += stride
        for x in range(stride):
            a = line[x - 4] if x >= 4 else 0
            b = previous[x]
            c = previous[x - 4] if x >= 4 else 0
            if filt == 1:
                line[x] = (line[x] + a) & 0xFF
            elif filt == 2:
                line[x] = (line[x] + b) & 0xFF
            elif filt == 3:
                line[x] = (line[x] + (a + b) // 2) & 0xFF
            elif filt == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pred) & 0xFF
        rows.append([line[x * 4 + 3] for x in range(width)])
        previous = line
    return rows


def rasterise(name: str, path: Path) -> list[int]:
    try:
        import resvg_py
    except ImportError:
        fail("resvg-py is not installed; see the recipe in tools/icons/README.md")

    png = resvg_py.svg_to_bytes(svg_string=path.read_text(encoding="utf-8"),
                                width=GRID, height=GRID)
    alpha = read_png(bytes(png))
    mask = []
    for row in alpha:
        bits = 0
        for col, value in enumerate(row):
            if value >= THRESHOLD:
                bits |= 1 << (GRID - 1 - col)
        mask.append(bits)
    if not any(mask):
        fail(f"{name} rendered blank")
    return mask


def ascii_mask(mask: list[int]) -> str:
    return "\n".join("".join("#" if row & (1 << (GRID - 1 - col)) else "."
                             for col in range(GRID)) for row in mask)


def main() -> int:
    masks = []
    for name, rel in ICONS:
        path = ROOT / "tools/icons" / rel
        if not path.exists():
            fail(f"missing source {path.relative_to(ROOT)}")
        mask = rasterise(name, path)
        masks.append((name, mask))
        print(f"{name}:")
        print(ascii_mask(mask))
        print()

    hash_value = 2166136261
    for _, mask in masks:
        for row in mask:
            hash_value = ((hash_value ^ (row & 0xFF)) * 16777619) & 0xFFFFFFFF
            hash_value = ((hash_value ^ (row >> 8)) * 16777619) & 0xFFFFFFFF

    lines = []
    for name, mask in masks:
        values = ", ".join(f"0x{row:04X}" for row in mask)
        lines.append(f"    [{name}] = {{{values}}},")

    source = f"""\
/*
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Generated by tools/icons/rasterise.py from the vendored SVGs.
 * Heroicons 16/solid v2.2.0 (MIT), Bootstrap Icons v1.13.2 (MIT), and the
 * three project masks. See LICENSES/ and docs/THIRD_PARTY.md.
 *
 * Do not edit the masks by hand; regenerate them.
 */
#include "gfx/file_icons.h"

#include <stddef.h>

#include "gfx/draw.h"

#define FILE_ICON_GRID 16
#define FILE_ICON_MAX_RUNS 128

static const uint16_t MASKS[FILE_ICON_COUNT][FILE_ICON_GRID] = {{
{chr(10).join(lines)}
}};

const uint16_t *file_icon_mask(FileIcon icon)
{{
    if ((unsigned)icon >= (unsigned)FILE_ICON_COUNT)
        return NULL;
    return MASKS[icon];
}}

void file_icon_draw(FileIcon icon, float x, float y, uint32_t color)
{{
    const uint16_t *rows = file_icon_mask(icon);
    Rect runs[FILE_ICON_MAX_RUNS];
    int n = 0;

    if (rows == NULL)
        return;

    for (int row = 0; row < FILE_ICON_GRID; ++row) {{
        int col = 0;

        while (col < FILE_ICON_GRID) {{
            if ((rows[row] & (1u << (FILE_ICON_GRID - 1 - col))) == 0) {{
                ++col;
                continue;
            }}

            int start = col;
            while (col < FILE_ICON_GRID &&
                   (rows[row] & (1u << (FILE_ICON_GRID - 1 - col))))
                ++col;

            if (n < FILE_ICON_MAX_RUNS) {{
                runs[n].x = x + (float)start;
                runs[n].y = y + (float)row;
                runs[n].w = (float)(col - start);
                runs[n].h = 1.0f;
            }}
            ++n;
        }}
    }}

    if (n > FILE_ICON_MAX_RUNS)
        n = FILE_ICON_MAX_RUNS;

    draw_rects(runs, n, color);
}}
"""

    OUT.write_text(source, encoding="ascii")
    print(f"wrote {OUT.relative_to(ROOT)}")
    print(f"mask checksum: 0x{hash_value:08X}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
