#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the vendored icon sources and their notices.

The masks are committed in src/gfx/file_icons.c; this check proves the sources
they came from are present, are 16x16, and carry the right provenance. The C
test pins the rendered rows and the mask checksum.

    python3 tools/test/check_icon_sources.py
"""

from __future__ import annotations

import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ICONS = ROOT / "tools/icons"
THIRD_PARTY = ROOT / "docs/THIRD_PARTY.md"

EXPECTED = {"heroicons": 14, "bootstrap": 2, "project": 3}


def load_rasteriser():
    spec = importlib.util.spec_from_file_location(
        "rasterise", ICONS / "rasterise.py")
    if spec is None or spec.loader is None:
        raise SystemExit("check_icon_sources: cannot load tools/icons/rasterise.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main() -> int:
    rasteriser = load_rasteriser()
    seen: dict[str, int] = {key: 0 for key in EXPECTED}

    for name, rel in rasteriser.ICONS:
        path = ICONS / rel
        family = rel.split("/", 1)[0]
        if family not in seen:
            raise SystemExit(f"check_icon_sources: {rel} has an unknown family")
        if not path.exists():
            raise SystemExit(f"check_icon_sources: missing {rel}")
        source = path.read_text(encoding="utf-8")
        if 'viewBox="0 0 16 16"' not in source:
            raise SystemExit(f"check_icon_sources: {rel} is not a 16x16 SVG")
        if family == "project" and "SPDX-License-Identifier: GPL-3.0-only" not in source:
            raise SystemExit(f"check_icon_sources: {rel} has no project SPDX line")
        seen[family] += 1

    for family, count in EXPECTED.items():
        if seen[family] != count:
            raise SystemExit(f"check_icon_sources: {family} holds {seen[family]} "
                             f"icons, expected {count}")

    for notice in ("HEROICONS-MIT.txt", "BOOTSTRAP-MIT.txt"):
        if not (ROOT / "LICENSES" / notice).exists():
            raise SystemExit(f"check_icon_sources: LICENSES/{notice} is missing")

    third_party = THIRD_PARTY.read_text(encoding="utf-8")
    for token in ("Heroicons", "2.2.0", "Bootstrap Icons", "1.13.2",
                  "HEROICONS-MIT.txt", "BOOTSTRAP-MIT.txt"):
        if token not in third_party:
            raise SystemExit(f"check_icon_sources: THIRD_PARTY.md does not name "
                             f"{token}")

    print(f"icon source check: OK ({sum(seen.values())} icons)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
