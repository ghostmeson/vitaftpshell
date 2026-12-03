#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prove the D115 font split in the linked binaries.

The app must carry the PVF entry points and no PGF text path or Spleen table;
the host preview must carry the Spleen stand-in. A source glob is not proof:
the app once linked the table it no longer renders.

Usage:
  check_font_link.py --app build/vitaftpshell
  check_font_link.py --preview build/preview/preview
"""

import os
import re
import subprocess
import sys

PVF_SYMBOLS = ("vita2d_load_system_pvf", "vita2d_load_default_pvf",
                "vita2d_pvf_draw_text")
PGF_SYMBOLS = ("vita2d_load_default_pgf", "vita2d_pgf_draw_text")
SPLEEN_SYMBOLS = ("FONT_SPLEEN_GLYPHS", "font_spleen_lookup")


def fail(message: str) -> None:
    raise SystemExit(f"font link: {message}")


def nm_command() -> str:
    vitasdk = os.environ.get("VITASDK")
    if vitasdk:
        candidate = os.path.join(vitasdk, "bin", "arm-vita-eabi-nm")
        if os.path.exists(candidate):
            return candidate
    return "arm-vita-eabi-nm"


def symbols(path: str, command: str) -> str:
    if not os.path.exists(path):
        fail(f"missing binary: {path}")
    try:
        return subprocess.check_output([command, "-g", path], text=True,
                                       stderr=subprocess.STDOUT)
    except FileNotFoundError:
        fail(f"{command} is not on PATH")
    except subprocess.CalledProcessError as error:
        fail(f"{command} failed on {path}: {error.output.strip()}")


def check_app(path: str) -> None:
    text = symbols(path, nm_command())
    for symbol in PVF_SYMBOLS:
        if not re.search(rf"\b[Tt]\s+_?{re.escape(symbol)}\b", text):
            fail(f"app does not define {symbol}")
    for symbol in PGF_SYMBOLS:
        if symbol in text:
            fail(f"app still defines {symbol}")
    for symbol in SPLEEN_SYMBOLS:
        if symbol in text:
            fail(f"app still defines {symbol}")


def check_preview(path: str) -> None:
    text = symbols(path, "nm")
    for symbol in SPLEEN_SYMBOLS:
        if not re.search(rf"\b_?{re.escape(symbol)}\b", text):
            fail(f"preview does not define {symbol}")


def main(argv: list[str]) -> int:
    if len(argv) != 2 or argv[0] not in ("--app", "--preview"):
        fail("usage: check_font_link.py --app <elf> | --preview <binary>")
    if argv[0] == "--app":
        check_app(argv[1])
        print("font link: app has PVF and no PGF or Spleen")
    else:
        check_preview(argv[1])
        print("font link: preview has the Spleen stand-in")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
