#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Read the settled row baseline, risk colour, and D114 gates out of the docs.

`DESIGN.md` is the layout authority. The render suites pin the code side; this
check fails when the design's facts drift from the type pass: the 22 px
name baseline (and the path's 36.5 baseline), the red 8x8 risk diamond, and
the name-budget rule. It also pins the D114 CJK and kept-name gates in the
M36 row of `VERIFICATION.md`.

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
        "`y+23`",
        "draw origin 23.0, baseline 36.5",
        "red risk diamond is 8×8 at `x+31`, `y+4`",
        "HERO (5.0 px: the server state and ACTIONS count",
        "EMPHASIS (3.0 px: server readouts, the confirm title and warning",
        "TITLE (2.0 px: panel titles, dock words, the header screen name",
        "READING (18 px: names, paths, hosts",
        "LABEL (1.5 px: labels, values, status lines, and dock readouts",
        "SMALL (1.5 px: the legend and header status",
    ):
        if needle not in flat:
            fail(f"docs/DESIGN.md no longer says {needle!r}")

    if "User-typed names stay on PVF 18" not in flat:
        fail("docs/DESIGN.md no longer records the user-typed name exception")

    for needle in (
        "The name column targets 35 kept characters beside a six-character value",
        "a measured shortfall is recorded and accepted",
    ):
        if needle not in flat:
            fail(f"docs/DESIGN.md no longer records the D114 name gate: {needle!r}")

    verification = (ROOT / "docs/VERIFICATION.md").read_text(encoding="utf-8")
    vflat = re.sub(r"\s+", " ", verification)
    for needle in (
        "the box count, the boxed codepoints, and the loaded language/font group recorded",
        "the kept-name count is recorded, and a count below 35 is accepted",
    ):
        if needle not in vflat:
            fail(f"docs/VERIFICATION.md no longer records the D114 gate: {needle!r}")

    print("ui semantics: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
