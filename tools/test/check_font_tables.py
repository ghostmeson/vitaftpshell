#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the two glyph sources against each other.

The launcher-art generator reads the 5x7 stencil by splitting
src/gfx/font.c at its `GLYPHS[]` marker and regexing the rest of the file.
The Spleen table lives in src/gfx/font_spleen.c for exactly that reason: a
second table inside font.c would be read into the launcher art.

This check runs the art generator's own loader, then re-parses font.c
independently and requires the two glyph sets to match.

    python3 tools/test/check_font_tables.py
"""

from __future__ import annotations

import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "tools/art/build_launcher_art.py"
FONT_C = ROOT / "src/gfx/font.c"
FONT_SPLEEN_C = ROOT / "src/gfx/font_spleen.c"

STENCIL_GLYPHS = 51
MARKER = "static const Glyph GLYPHS[] = {"


def load_art_generator():
    spec = importlib.util.spec_from_file_location("build_launcher_art", ART)
    if spec is None or spec.loader is None:
        raise SystemExit(f"check_font_tables: cannot load {ART}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def parse_stencil(text: str) -> dict[str, list[int]]:
    block = text.split(MARKER, 1)[1]
    glyphs: dict[str, list[int]] = {}
    for ch, rows in re.findall(r"\{'(\\?.)',\s*\{([^}]*)\}\}", block):
        if ch.startswith("\\"):
            ch = {"\\0": " "}.get(ch, ch[-1])
        values = [int(v.strip(), 16) for v in rows.split(",") if v.strip()]
        if len(values) == 7:
            glyphs[ch] = values
    return glyphs


def main() -> int:
    art = load_art_generator()
    glyphs = art.load_glyphs()

    if len(glyphs) != STENCIL_GLYPHS:
        raise SystemExit(
            f"check_font_tables: launcher art reads {len(glyphs)} stencil "
            f"glyphs, expected {STENCIL_GLYPHS}"
        )

    font_c = FONT_C.read_text(encoding="utf-8")
    if font_c.count(MARKER) != 1:
        raise SystemExit(
            "check_font_tables: src/gfx/font.c must hold exactly one stencil "
            "GLYPHS[] table"
        )
    if "FONT_SPLEEN_GLYPHS[" in font_c:
        raise SystemExit(
            "check_font_tables: the Spleen table must live in font_spleen.c"
        )

    parsed = parse_stencil(font_c)
    if parsed != glyphs:
        raise SystemExit(
            "check_font_tables: the art loader and font.c disagree on the "
            "stencil glyphs"
        )

    spleen_c = FONT_SPLEEN_C.read_text(encoding="utf-8")
    if "FONT_SPLEEN_GLYPHS[FONT_SPLEEN_COUNT]" not in spleen_c:
        raise SystemExit(
            "check_font_tables: font_spleen.c does not define the table"
        )

    print(f"font table check: OK ({len(glyphs)} stencil glyphs)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
