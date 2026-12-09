#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the Vita power adapter's shell-event setup sequence.

`psp2_power.c` is the only file allowed to touch SceShellUtil, and it cannot
run in the host suites because it includes `psp2/` headers. The b123 build
called `sceShellUtilLock(PS_BTN)` without ever calling
`sceShellUtilInitEvents(0)`, so the lock was a silent no-op and the power
button suspended the process with every job in it. This source guard keeps the
event setup ahead of the first lock (D127).

    python3 tools/test/check_power_init.py src/platform/psp2_power.c
    python3 tools/test/check_power_init.py --self-test
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

INIT = "sceShellUtilInitEvents"
LOCK = "sceShellUtilLock"


def strip_comments(text: str) -> str:
    """Remove C comments so a mention in prose cannot satisfy the guard."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def call_offsets(text: str, name: str) -> list[int]:
    return [m.start() for m in re.finditer(rf"\b{name}\s*\(", text)]


def check_source(raw: str) -> str | None:
    """Return the failure reason, or None when the sequence is correct."""
    text = strip_comments(raw)
    inits = call_offsets(text, INIT)
    locks = call_offsets(text, LOCK)

    if not inits:
        return f"missing {INIT}(0): SceShellUtil locks are inert without it"
    if not locks:
        return f"missing {LOCK}(PS_BTN)"
    if inits[0] > locks[0]:
        return f"{INIT} must run before the first {LOCK}"
    if not re.search(rf"\b{INIT}\s*\(\s*0\s*\)", text):
        return f"{INIT} must take 0 as its argument"
    return None


def self_test() -> int:
    good = f"""
static int power_ready(void) {{
    return {INIT}(0) >= 0;
}}
static void power_set_hold(int held) {{
    if (held)
        (void){LOCK}(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
}}
"""
    late = f"""
static void power_set_hold(int held) {{
    if (held)
        (void){LOCK}(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
}}
static int power_ready(void) {{
    return {INIT}(0) >= 0;
}}
"""
    missing = f"""
static void power_set_hold(int held) {{
    if (held)
        (void){LOCK}(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
}}
"""
    wrong_arg = f"""
static int power_ready(void) {{ return {INIT}(1) >= 0; }}
static void power_set_hold(int held) {{
    if (held)
        (void){LOCK}(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN);
}}
"""
    cases = ((good, True), (late, False), (missing, False), (wrong_arg, False))
    for index, (source, want_ok) in enumerate(cases):
        if (check_source(source) is None) != want_ok:
            print(f"power init guard self-test: case {index} failed",
                  file=sys.stderr)
            return 1
    print("power init guard self-test: OK")
    return 0


def main(argv: list[str]) -> int:
    if len(argv) == 2 and argv[1] == "--self-test":
        return self_test()
    if len(argv) != 2:
        print("usage: check_power_init.py <psp2_power.c> | --self-test",
              file=sys.stderr)
        return 2

    path = Path(argv[1])
    try:
        source = path.read_text(encoding="utf-8")
    except OSError as error:
        print(f"power init guard: cannot read {path}: {error}", file=sys.stderr)
        return 1

    failure = check_source(source)
    if failure is not None:
        print(f"power init guard: FAILED in {path}: {failure}", file=sys.stderr)
        return 1
    print("power init guard: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
