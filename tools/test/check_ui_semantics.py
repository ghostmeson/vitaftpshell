#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Read the settled row baseline and risk colour out of the docs and the code.

`DESIGN.md` is the layout authority; `workspace.c`, `layout.h`, and the Spleen
header are the implementation. This check fails when one drifts from the other
on the two facts the UI type pass changed: the 22 px name baseline and the red
risk diamond.

    python3 tools/test/check_ui_semantics.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def fail(message: str) -> None:
    raise SystemExit(f"ui semantics: {message}")


def read(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


def require(text: str, needle: str, where: str) -> None:
    if re.sub(r"\s+", " ", needle) not in re.sub(r"\s+", " ", text):
        fail(f"{where} no longer says {needle!r}")


def require_define(text: str, name: str, value: str) -> None:
    pattern = rf"^#define {name} {re.escape(value)}$"
    if re.search(pattern, text, re.MULTILINE) is None:
        fail(f"src/gfx/layout.h: {name} is not {value}")


def main() -> int:
    design = read("docs/DESIGN.md")
    require(design, "22 px baseline", "docs/DESIGN.md")
    require(design, "`y+24.5`", "docs/DESIGN.md")
    require(design, "draw origin 23.0, baseline 36.5", "docs/DESIGN.md")
    require(design, "red risk diamond is 8×8 at `x+31`, `y+4`", "docs/DESIGN.md")
    require(design, "carries filenames, paths, and hosts", "docs/DESIGN.md")
    if "hosts, and site names" in design:
        fail("docs/DESIGN.md still puts site names in the reading face")

    layout = read("src/gfx/layout.h")
    require_define(layout, "LAYOUT_ROW_NAME_X", "42")
    require_define(layout, "LAYOUT_ROW_ICON_X", "14")
    require_define(layout, "LAYOUT_ROW_ICON_Y", "7")
    require_define(layout, "LAYOUT_ROW_MARK_X", "31")
    require_define(layout, "LAYOUT_ROW_MARK_Y", "18")
    require_define(layout, "LAYOUT_ROW_RISK_X", "31")
    require_define(layout, "LAYOUT_ROW_RISK_Y", "4")

    workspace = read("src/ui/workspace.c")
    require(workspace, "#define ROW_NAME_Y 8.5f", "src/ui/workspace.c")
    require(workspace, "row_y + ROW_NAME_Y", "src/ui/workspace.c")
    require(workspace, "risk_diamond(x, y, C_RED);", "src/ui/workspace.c")
    require(workspace, "file_icon_draw(icon,", "src/ui/workspace.c")

    spleen = read("src/gfx/font_spleen.h")
    require(spleen, "#define FONT_SPLEEN_ASCENT 9", "src/gfx/font_spleen.h")
    require(spleen, "#define FONT_SPLEEN_ADVANCE 6", "src/gfx/font_spleen.h")

    print("ui semantics: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
