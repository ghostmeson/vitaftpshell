#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Read the settled row baseline and risk colour out of DESIGN.md.

`DESIGN.md` is the layout authority. The render suites pin the code side; this
check fails when the design's two facts drift from the type pass: the 22 px
name baseline (and the path's 36.5 baseline) and the red 8x8 risk diamond.

    python3 tools/test/check_ui_semantics.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def fail(message: str) -> None:
    raise SystemExit(f"ui semantics: {message}")


def main() -> int:
    design = (ROOT / "docs/DESIGN.md").read_text(encoding="utf-8")
    flat = re.sub(r"\s+", " ", design)

    for needle in (
        "22 px baseline",
        "`y+24.5`",
        "draw origin 23.0, baseline 36.5",
        "red risk diamond is 8×8 at `x+31`, `y+4`",
        "carries filenames, paths, and hosts",
    ):
        if needle not in flat:
            fail(f"docs/DESIGN.md no longer says {needle!r}")

    if "hosts, and site names" in flat:
        fail("docs/DESIGN.md still puts site names in the reading face")

    print("ui semantics: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
