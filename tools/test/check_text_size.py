#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prove the two-zone UI type rule.

The fixed chrome is the 5x7 stencil at the pre-D113 ladder; the reading zone
is the system PVF face at 18 px. This guard checks four things:

- the role table owns each face and size, and the five stencil steps are the
  only fixed-copy sizes;
- ``src/ui`` calls only the role API (or the wordmark/runtime helpers);
- every UI call that supplies a string literal or variable is classified in
  ``text_zone_manifest.txt`` with the role it passes, and the manifest fails
  closed on a new or changed call;
- no text draw carries a numeric px outside the role table, the PVF native
  constant, and the wordmark's ``PX_HERO``, and no fixed-copy literal carries a
  character the 5x7 face cannot draw. The guard checks the full stencil
  alphabet, not only ``?``, ``!``, and ``;``.

Usage:
  check_text_size.py                  scan src/
  check_text_size.py --self-test      prove the scanner first
  check_text_size.py --write-manifest rewrite the manifest from the tree
"""

import pathlib
import re
import sys
from collections import Counter
from dataclasses import dataclass

ROOT = pathlib.Path(__file__).resolve().parents[2]

RETIRED_TOKENS = ("PX_MICRO", "PX_LABEL", "PX_VALUE", "PX_PRIMARY")
ROLES = (
    "TEXT_HERO",
    "TEXT_EMPHASIS",
    "TEXT_TITLE",
    "TEXT_READING",
    "TEXT_LABEL",
    "TEXT_SMALL",
)
# The role table contract. The order is TEXT_HERO..TEXT_SMALL.
EXPECTED_TABLE = (
    ("FONT_STENCIL", 5.0, 5.0),
    ("FONT_STENCIL", 3.0, 3.0),
    ("FONT_STENCIL", 2.0, 2.0),
    ("FONT_SYSTEM", 18.0, 1.5),
    ("FONT_STENCIL", 1.5, 1.5),
    ("FONT_STENCIL", 1.5, 1.5),
)

# The role API. (role argument index, string argument index)
ROLE_CALLS = {
    "font_text_role": (0, 1),
    "font_text_role_right": (0, 1),
    "font_text_role_baseline": (0, 1),
    "font_width_role": (0, 1),
    "font_fit_role": (0, 1),
    "font_fit_role_start": (0, 1),
    "ui_center": (0, 1),
    "ui_legend_right": (0, 1),
    "ui_lines": (0, 1),
    "ui_slab": (0, 5),
}
RUNTIME_CALLS = {
    "font_text_runtime": (0, 1),
    "font_text_runtime_right": (0, 1),
    "font_width_runtime": (0, 1),
    "font_fit_runtime": (0, 1),
    "font_text_runtime_fit": (0, 1),
}
# Calls whose role is owned by the helper. ``ui_keycap`` draws its glyph and
# label on TEXT_SMALL.
FIXED_CALLS = {
    "ui_keycap": ((0, "TEXT_SMALL"), (1, "TEXT_SMALL")),
}
WORDMARK_CALLS = {"font_wordmark"}

DIRECT_BANNED = (
    "draw_text",
    "draw_text_tracked",
)

# Every font entry point src/ui may call. A new gfx text wrapper is refused
# until it is either a role API or an explicit helper here.
UI_FONT_ALLOWED = {
    "font_text_role",
    "font_text_role_right",
    "font_text_role_baseline",
    "font_width_role",
    "font_advance_role",
    "font_height_role",
    "font_ascent_role",
    "font_fit_role",
    "font_fit_role_start",
    "font_wrap_role",
    "font_wordmark",
    "font_wordmark_width",
    "font_text_runtime",
    "font_text_runtime_right",
    "font_text_runtime_fit",
    "font_width_runtime",
    "font_fit_runtime",
}
UI_FONT_CALL = re.compile(r"\b(font_[A-Za-z0-9_]*)\s*\(")

# Text entry points and the argument that carries px, for the numeric guard.
PX_CALLS = {
    "draw_text": 2,
    "draw_text_tracked": 2,
    "font_text": 3,
    "font_text_tracked": 3,
    "font_text_right": 3,
    "font_text_face": 4,
    "font_text_right_face": 4,
    "font_text_face_baseline": 4,
    "font_stencil_text": 3,
    "font_width": 1,
    "font_width_face": 2,
    "font_advance_face": 1,
    "font_fit": 1,
    "font_fit_face": 2,
}

CALL_RE = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(")
STRING_LITERAL_RE = re.compile(r'"(?:\\.|[^"\\])*"')
NUMERIC_RE = re.compile(r"^-?(?:\d+(?:\.\d*)?|\.\d+)[fF]?$")


@dataclass(frozen=True)
class Call:
    path: str
    kind: str
    role: str
    expr: str
    occurrence: int

    def line(self) -> str:
        return "\t".join(
            (self.path, self.kind, self.role, self.expr, str(self.occurrence))
        )


def literal_end(text: str, start: int) -> int:
    quote = text[start]
    i = start + 1
    while i < len(text):
        if text[i] == "\\":
            i += 2
            continue
        if text[i] == quote:
            return i + 1
        i += 1
    return len(text)


def mask_comments(text: str) -> str:
    """Blank comments while preserving newlines and string literals."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == '"' or ch == "'":
            quote = ch
            out.append(ch)
            i += 1
            while i < n:
                out.append(text[i])
                if text[i] == "\\" and i + 1 < n:
                    out.append(text[i + 1])
                    i += 2
                    continue
                if text[i] == quote:
                    i += 1
                    break
                i += 1
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            while i < n and text[i] != "\n":
                out.append(" ")
                i += 1
            continue
        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            out.append(" ")
            out.append(" ")
            i += 2
            while i < n and not (text[i] == "*" and i + 1 < n and text[i + 1] == "/"):
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
            if i < n:
                out.append(" ")
                out.append(" ")
                i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def matching_paren(text: str, start: int) -> int:
    """Return the index after the matching ')' for the '(' at start."""
    depth = 0
    i = start
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == '"' or ch == "'":
            quote = ch
            i += 1
            while i < n:
                if text[i] == "\\":
                    i += 2
                    continue
                if text[i] == quote:
                    i += 1
                    break
                i += 1
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return n


def split_args(text: str) -> list[str]:
    args = []
    start = 0
    depth = 0
    i = 0
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == '"' or ch == "'":
            quote = ch
            i += 1
            while i < n:
                if text[i] == "\\":
                    i += 2
                    continue
                if text[i] == quote:
                    i += 1
                    break
                i += 1
            continue
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif ch == "," and depth == 0:
            args.append(text[start:i])
            start = i + 1
        i += 1
    if text[start:].strip():
        args.append(text[start:])
    return [normalize_expr(a) for a in args]


def normalize_expr(expr: str) -> str:
    """Collapse whitespace outside string and character literals."""
    out = []
    pending_space = False
    i = 0
    n = len(expr)
    while i < n:
        ch = expr[i]
        if ch == '"' or ch == "'":
            if pending_space and out and out[-1] not in "([{,":
                out.append(" ")
            pending_space = False
            quote = ch
            out.append(ch)
            i += 1
            while i < n:
                out.append(expr[i])
                if expr[i] == "\\" and i + 1 < n:
                    out.append(expr[i + 1])
                    i += 2
                    continue
                if expr[i] == quote:
                    i += 1
                    break
                i += 1
            continue
        if ch.isspace():
            pending_space = True
            i += 1
            continue
        if pending_space and out and out[-1] not in "([{,":
            out.append(" ")
        pending_space = False
        out.append(ch)
        i += 1
    return "".join(out).strip()


def calls_in(text: str):
    """Yield (name, args) for every function call in masked source."""
    masked = mask_comments(text)
    spans = []
    i = 0
    while i < len(masked):
        if masked[i] in "\"'":
            end = literal_end(masked, i)
            spans.append((i, end))
            i = end
        else:
            i += 1
    for match in CALL_RE.finditer(masked):
        if any(start <= match.start() < end for start, end in spans):
            continue
        open_paren = masked.find("(", match.start())
        close = matching_paren(masked, open_paren)
        after = close
        while after < len(masked) and masked[after].isspace():
            after += 1
        if after < len(masked) and masked[after] == "{":
            continue
        inner = masked[open_paren + 1 : close - 1]
        yield match.group(1), split_args(inner)


def collect_calls(path: str, text: str) -> list[Call]:
    raw = []
    for name, args in calls_in(text):
        if name in ROLE_CALLS:
            role_i, expr_i = ROLE_CALLS[name]
            if role_i < len(args) and expr_i < len(args):
                raw.append(("role", args[role_i], args[expr_i]))
        elif name in RUNTIME_CALLS:
            role_i, expr_i = RUNTIME_CALLS[name]
            if role_i < len(args) and expr_i < len(args):
                raw.append(("runtime", args[role_i], args[expr_i]))
        elif name in WORDMARK_CALLS:
            if args:
                raw.append(("wordmark", "WORDMARK", args[0]))
        elif name in FIXED_CALLS:
            for expr_i, role in FIXED_CALLS[name]:
                if expr_i < len(args):
                    raw.append(("role", role, args[expr_i]))

    counts: Counter[tuple[str, str, str]] = Counter()
    calls = []
    for kind, role, expr in raw:
        if expr in ("", "NULL", "0"):
            continue
        key = (kind, role, expr)
        counts[key] += 1
        calls.append(Call(path, kind, role, expr, counts[key]))
    return calls


def scan_direct(path: str, text: str) -> list[str]:
    if not path.startswith("src/ui/"):
        return []
    masked = mask_comments(text)
    issues = []
    for match in UI_FONT_CALL.finditer(masked):
        name = match.group(1)
        if name not in UI_FONT_ALLOWED:
            issues.append(f"{path}: font draw {name}() outside the allowed role API")
    for name in DIRECT_BANNED:
        if re.search(rf"\b{re.escape(name)}\s*\(", masked):
            issues.append(f"{path}: direct text draw {name}() outside the role API")
    return issues


def scan_punctuation(path: str, text: str, alphabet: set[str]) -> list[str]:
    if not path.startswith("src/ui/"):
        return []
    issues = []
    for name, args in calls_in(text):
        if (
            name not in ROLE_CALLS
            and name not in RUNTIME_CALLS
            and name not in WORDMARK_CALLS
            and name not in FIXED_CALLS
        ):
            continue
        for arg in args:
            for literal in STRING_LITERAL_RE.findall(arg):
                content = literal[1:-1]
                unsupported = sorted(
                    {ch for ch in content if ch != "\\" and ch not in alphabet}
                )
                if unsupported:
                    issues.append(
                        f"{path}: fixed-copy literal {literal} uses "
                        f"stencil-unsupported {unsupported}"
                    )
    return issues


def scan_numeric_px(path: str, text: str) -> list[str]:
    if not path.startswith("src/gfx/"):
        return []
    issues = []
    for name, args in calls_in(text):
        index = PX_CALLS.get(name)
        if index is None or index >= len(args):
            continue
        if NUMERIC_RE.match(args[index]):
            issues.append(
                f"{path}: numeric px {args[index]} in {name}() outside the role table"
            )
    return issues


def check_retired(path: str, text: str) -> list[str]:
    issues = []
    for token in RETIRED_TOKENS:
        if re.search(rf"\b{token}\b", text):
            issues.append(f"{path}: retired size token {token}")
    return issues


def check_table(type_h: str, type_c: str) -> list[str]:
    issues = []

    if not re.search(r"#define\s+TEXT_PX\s+18(?:\.0f|f)\b", type_h):
        issues.append("src/gfx/type.h: TEXT_PX is not 18 px")

    if not re.search(
        r"typedef\s+enum\s*\{[^}]*FONT_STENCIL[^}]*FONT_SYSTEM[^}]*\}\s*FontFace\s*;",
        type_h,
        re.S,
    ):
        issues.append("src/gfx/type.h: FontFace is not declared in type.h")

    spec = re.search(r"typedef\s+struct\s*\{(.*?)\}\s*TypeSpec\s*;", type_h, re.S)
    if spec is None:
        issues.append("src/gfx/type.h: TypeSpec is missing")
    else:
        body = spec.group(1)
        for field in ("FontFace face;", "float px;", "float fallback_px;"):
            if field not in body:
                issues.append(f"src/gfx/type.h: TypeSpec is missing {field}")

    table = re.search(
        r"SPECS\s*\[\s*TEXT_ROLE_COUNT\s*\]\s*=\s*\{(.*?)\}\s*;", type_c, re.S
    )
    if table is None:
        issues.append("src/gfx/type.c: SPECS table is missing")
    else:
        rows = re.findall(
            r"\{\s*(FONT_[A-Z]+)\s*,\s*([0-9.]+)f\s*,\s*([0-9.]+)f\s*\}",
            table.group(1),
        )
        if len(rows) != len(EXPECTED_TABLE):
            issues.append(
                f"src/gfx/type.c: table has {len(rows)} rows, expected {len(EXPECTED_TABLE)}"
            )
        for i, (face, px, fallback) in enumerate(rows):
            if i >= len(EXPECTED_TABLE):
                break
            want_face, want_px, want_fallback = EXPECTED_TABLE[i]
            if (
                face != want_face
                or abs(float(px) - want_px) > 1e-6
                or abs(float(fallback) - want_fallback) > 1e-6
            ):
                issues.append(
                    f"src/gfx/type.c: {ROLES[i]} is {face} {px}/{fallback}, "
                    f"expected {want_face} {want_px}/{want_fallback}"
                )
    return issues


def check_headers(root: pathlib.Path) -> list[str]:
    issues = []
    type_h = (root / "src/gfx/type.h").read_text(errors="replace")
    type_c = (root / "src/gfx/type.c").read_text(errors="replace")
    font_h = (root / "src/gfx/font.h").read_text(errors="replace")
    font_c = (root / "src/gfx/font.c").read_text(errors="replace")
    theme_h = (root / "src/gfx/theme.h").read_text(errors="replace")

    issues.extend(check_table(type_h, type_c))

    if re.search(r"typedef\s+enum\s*\{[^}]*FONT_STENCIL", font_h, re.S):
        issues.append("src/gfx/font.h: FontFace is still declared in font.h")
    if '#include "gfx/type.h"' not in font_h:
        issues.append("src/gfx/font.h: does not include gfx/type.h")

    if not re.search(r"#define\s+PX_HERO\s+4(?:\.0f|f)\b", theme_h):
        issues.append("src/gfx/theme.h: PX_HERO is not 4.0")

    wordmark = re.search(
        r"void\s+font_wordmark\s*\([^)]*\)\s*\{(.*?)\}", font_c, re.S
    )
    if wordmark is None:
        issues.append("src/gfx/font.c: font_wordmark is missing")
    else:
        body = wordmark.group(1)
        if "PX_HERO" not in body or "font_stencil_text" not in body:
            issues.append(
                "src/gfx/font.c: font_wordmark does not use PX_HERO and font_stencil_text"
            )

    return issues


def read_manifest(path: pathlib.Path) -> list[Call]:
    calls = []
    try:
        raw_text = path.read_text(errors="replace")
    except FileNotFoundError:
        return calls
    for raw in raw_text.splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) != 5:
            raise SystemExit(f"manifest: malformed line {raw!r}")
        path_s, kind, role, expr, occurrence = parts
        calls.append(Call(path_s, kind, role, expr, int(occurrence)))
    return calls


def compare_manifest(calls: list[Call], manifest: list[Call]) -> list[str]:
    issues = []
    have = Counter(c.line() for c in calls)
    want = Counter(c.line() for c in manifest)
    for line, count in sorted((have - want).items()):
        issues.append(f"manifest: unclassified UI text call: {line.replace(chr(9), ' | ')}")
    for line, count in sorted((want - have).items()):
        issues.append(f"manifest: stale UI text call: {line.replace(chr(9), ' | ')}")
    return issues


def stencil_alphabet(root: pathlib.Path) -> set[str]:
    font_c = (root / "src/gfx/font.c").read_text(errors="replace")
    return set(re.findall(r"\{'(.)',\s*\{", font_c)) | {" "}


def scan_tree(root: pathlib.Path) -> list[str]:
    issues = check_headers(root)
    calls: list[Call] = []
    alphabet = stencil_alphabet(root)

    for path in sorted((root / "src").rglob("*.c")):
        rel = path.relative_to(root).as_posix()
        text = path.read_text(errors="replace")
        issues.extend(scan_direct(rel, text))
        issues.extend(scan_punctuation(rel, text, alphabet))
        issues.extend(scan_numeric_px(rel, text))
        issues.extend(check_retired(rel, text))
        if rel.startswith("src/ui/"):
            calls.extend(collect_calls(rel, text))

    manifest = read_manifest(root / "tools/test/text_zone_manifest.txt")
    issues.extend(compare_manifest(calls, manifest))
    return issues


def write_manifest(root: pathlib.Path) -> None:
    calls: list[Call] = []
    for path in sorted((root / "src").rglob("*.c")):
        rel = path.relative_to(root).as_posix()
        if rel.startswith("src/ui/"):
            calls.extend(collect_calls(rel, path.read_text(errors="replace")))
    lines = [
        "# Every src/ui call that supplies a string literal or variable.",
        "# Format: path<TAB>kind<TAB>role<TAB>expression<TAB>occurrence",
        "# Regenerate with: python3 tools/test/check_text_size.py --write-manifest",
    ]
    lines.extend(c.line() for c in sorted(calls, key=lambda c: c.line()))
    (root / "tools/test/text_zone_manifest.txt").write_text("\n".join(lines) + "\n")
    print(f"text size guard: wrote {len(calls)} manifest entries")


def self_test() -> None:
    good_h = """
    #define TEXT_PX 18.0f
    typedef enum { FONT_STENCIL = 0, FONT_SYSTEM = 1 } FontFace;
    typedef struct { FontFace face; float px; float fallback_px; } TypeSpec;
    """
    good_table = """
    static const TypeSpec SPECS[TEXT_ROLE_COUNT] = {
        {FONT_STENCIL, 5.0f, 5.0f},
        {FONT_STENCIL, 3.0f, 3.0f},
        {FONT_STENCIL, 2.0f, 2.0f},
        {FONT_SYSTEM, 18.0f, 1.5f},
        {FONT_STENCIL, 1.5f, 1.5f},
        {FONT_STENCIL, 1.5f, 1.5f}
    };
    """
    if check_table(good_h, good_table):
        raise SystemExit("self-test: the good table was refused")

    bad_table = good_table.replace(
        "{FONT_SYSTEM, 18.0f, 1.5f}", "{FONT_SYSTEM, 1.5f, 1.5f}"
    )
    if not check_table(good_h, bad_table):
        raise SystemExit("self-test: a bad READING row was accepted")

    bad_px = good_h.replace("#define TEXT_PX 18.0f", "#define TEXT_PX 17.0f")
    if not check_table(bad_px, good_table):
        raise SystemExit("self-test: a bad TEXT_PX was accepted")

    calls = collect_calls(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "LOCAL", 0, 0, C_WHITE, 0); }',
    )
    if len(calls) != 1 or calls[0].role != "TEXT_TITLE":
        raise SystemExit("self-test: a role call did not parse")
    if not compare_manifest(calls, []):
        raise SystemExit("self-test: an unclassified call was accepted")

    literal = collect_calls(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "A // B  C", 0, 0, C_WHITE, 0); }',
    )
    if len(literal) != 1 or literal[0].expr != '"A // B  C"':
        raise SystemExit("self-test: a literal inside a comment was changed")

    wrong = [Call("src/ui/x.c", "role", "TEXT_READING", '"LOCAL"', 1)]
    if not compare_manifest(calls, wrong):
        raise SystemExit("self-test: a role mismatch was accepted")

    direct = scan_direct(
        "src/ui/x.c",
        'void f(void) { font_stencil_text("X", 0, 0, 1, C_WHITE); }',
    )
    if not direct:
        raise SystemExit("self-test: a direct stencil call was accepted")
    if scan_direct(
        "src/ui/x.c", 'void f(void) { font_wordmark("X", 0, 0, C_WHITE); }'
    ):
        raise SystemExit("self-test: the wordmark wrapper was refused")

    runtime = collect_calls(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_LABEL, "NO SUCH FILE", 0, 0, C_WHITE, 0); }',
    )
    runtime_manifest = [
        Call("src/ui/x.c", "runtime", "TEXT_LABEL", '"NO SUCH FILE"', 1)
    ]
    if not compare_manifest(runtime, runtime_manifest):
        raise SystemExit("self-test: a direct role call passed as runtime")

    if not scan_numeric_px(
        "src/gfx/font.c",
        'void f(void) { font_text("A", 0, 0, 20.0f, C_WHITE); }',
    ):
        raise SystemExit("self-test: a numeric px draw was accepted")

    alphabet = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 :.%/-+,&[]<>_|")
    if not scan_punctuation(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "WHY?", 0, 0, C_WHITE, 0); }',
        alphabet,
    ):
        raise SystemExit("self-test: a ? in fixed copy was accepted")
    if not scan_punctuation(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "WHY#", 0, 0, C_WHITE, 0); }',
        alphabet,
    ):
        raise SystemExit("self-test: a # in fixed copy was accepted")
    if not scan_punctuation(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "A (B", 0, 0, C_WHITE, 0); }',
        alphabet,
    ):
        raise SystemExit("self-test: a ( in fixed copy was accepted")
    if scan_punctuation(
        "src/ui/x.c",
        'void f(void) { font_text_role(TEXT_TITLE, "ANONYMOUS", 0, 0, C_WHITE, 0); }',
        alphabet,
    ):
        raise SystemExit("self-test: a drawable literal was refused")

    print("text size guard: self-test OK")


def main(argv: list[str]) -> int:
    if argv == ["--self-test"]:
        self_test()
        return 0
    if argv == ["--write-manifest"]:
        write_manifest(ROOT)
        return 0
    if argv:
        raise SystemExit(
            "usage: check_text_size.py [--self-test|--write-manifest]"
        )
    issues = scan_tree(ROOT)
    if issues:
        for issue in issues:
            print(f"text size guard: {issue}", file=sys.stderr)
        return 1
    print("text size guard: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
