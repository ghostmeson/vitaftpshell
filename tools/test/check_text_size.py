#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prove the one-size UI type rule (D115).

The UI may not ask for a second size or a second face:

- no retired stencil px ladder outside the wordmark;
- no direct text draw in ``src/ui`` (every string goes through the role API);
- no numeric px literal in a system-face draw call;
- ``type.h`` names one ``TEXT_PX`` and the role spec carries no size field.

Usage:
  check_text_size.py              scan src/
  check_text_size.py --self-test  prove the scanner first
"""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
FORBIDDEN = ("PX_MICRO", "PX_LABEL", "PX_VALUE", "PX_PRIMARY")
DIRECT_DRAW = re.compile(r"\bdraw_text(_tracked)?\s*\(")
NUMERIC_PX = re.compile(r"\bdraw_text(_tracked)?\s*\([^;]*?\b\d+(?:\.\d+)?f\b")


def scan_text(rel: str, text: str) -> list[str]:
    issues = []
    for token in FORBIDDEN:
        if token in text:
            issues.append(f"{rel}: retired size token {token}")
    if rel.startswith("src/ui/") and DIRECT_DRAW.search(text):
        issues.append(f"{rel}: direct text draw outside the role API")
    if rel.startswith("src/gfx/") and NUMERIC_PX.search(text):
        issues.append(f"{rel}: numeric px in a system-face draw call")
    return issues


def scan_tree(root: pathlib.Path) -> list[str]:
    issues = []
    for path in sorted((root / "src").rglob("*.c")):
        rel = path.relative_to(root).as_posix()
        issues.extend(scan_text(rel, path.read_text(errors="replace")))
    type_h = (root / "src/gfx/type.h").read_text(errors="replace")
    if not re.search(r"#define\s+TEXT_PX\s+18(?:\.0f|f)\b", type_h):
        issues.append("src/gfx/type.h: TEXT_PX is not the one 18 px size")
    if re.search(r"float\s+start_px\s*;", type_h):
        issues.append("src/gfx/type.h: TypeSpec still carries start_px")
    return issues


def self_test() -> None:
    if not scan_text("src/ui/x.c", "draw_text(0, 0, 20.0f, C_WHITE, s)"):
        raise SystemExit("self-test: a direct UI draw was not refused")
    if not scan_text("src/ui/x.c", "PX_LABEL"):
        raise SystemExit("self-test: a retired size token was not refused")
    if not scan_text("src/gfx/x.c", "draw_text(0, 0, 20.0f, C_WHITE, s)"):
        raise SystemExit("self-test: a numeric px draw was not refused")
    if scan_text("src/gfx/font.c", "draw_text(pen, baseline, TEXT_PX, c, buf)"):
        raise SystemExit("self-test: a clean role draw was refused")
    print("text size guard: self-test OK")


def main(argv: list[str]) -> int:
    if argv == ["--self-test"]:
        self_test()
        return 0
    if argv:
        raise SystemExit("usage: check_text_size.py [--self-test]")
    issues = scan_tree(ROOT)
    if issues:
        for issue in issues:
            print(f"text size guard: {issue}", file=sys.stderr)
        return 1
    print("text size guard: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
