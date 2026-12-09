#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only

set -euo pipefail

# Host checks. Never part of the VPK.
#
#   tools/test/run.sh
#
# The run starts with the layering guard, then compiles each tools/test/test_*.c
# against the fakes and the real core, screens, and runtime.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$ROOT/build/test"
CC="${CC:-cc}"

# The decode layer owns the codec include and link flags (U5); the same file
# feeds the sanitizer and preview scripts.
source "$ROOT/tools/test/codec_flags.sh"

# --- Layering guard ---------------------------------------------------------
# Only these files may include a psp2/ or vita2d.h header (AGENTS.md). The scan
# covers every directory under src/, so a violation in src/app or src/ui fails
# just as a violation in src/core does. tools/ is host-only and is deliberately
# outside the guard: its preview stub *is* the software vita2d, not the SDK.
ALLOWED=(
  "src/platform/psp2_net.c"
  "src/platform/psp2_fs.c"
  "src/platform/psp2_input.c"
  "src/platform/psp2_ime.c"
  "src/platform/psp2_clock.c"
  "src/platform/psp2_log.c"
  "src/platform/psp2_power.c"
  "src/platform/psp2_promoter.c"
  "src/gfx/draw.c"
)

violations=0
while IFS= read -r -d '' file; do
  # psp2common/ and psp2kern/ are platform headers too. Matching only psp2/
  # would let a policy file include a Vita type through a sibling prefix.
  while IFS= read -r hit; do
    rel="${file#"$ROOT"/}"
    line="${hit%%:*}"

    permitted=0
    for allowed in "${ALLOWED[@]}"; do
      if [[ "$rel" == "$allowed" ]]; then
        permitted=1
        break
      fi
    done

    if [[ "$permitted" -eq 0 ]]; then
      echo "LAYERING VIOLATION: $rel:$line includes a platform header" >&2
      echo "  Only the seven files named in AGENTS.md may include a platform header." >&2
      violations=$((violations + 1))
    fi
  done < <(grep -nE \
    '^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"](psp2/|psp2common/|psp2kern/|vita2d\.h)' \
    "$file" || true)
done < <(find "$ROOT/src" -type f \( -name '*.c' -o -name '*.h' \) -print0)

if [[ "$violations" -ne 0 ]]; then
  echo "layering guard: FAILED ($violations violation(s))" >&2
  exit 1
fi

echo "layering guard: OK"

# The Vita power adapter cannot run in the host suites, so its shell-event
# sequence is a source gate: `sceShellUtilInitEvents(0)` must run before the
# first `sceShellUtilLock`, or the PS-button lock is inert (D127).
python3 "$ROOT/tools/test/check_power_init.py" --self-test
python3 "$ROOT/tools/test/check_power_init.py" "$ROOT/src/platform/psp2_power.c"

# The stack gate's own parser: a missing or malformed depth must fail, not pass
# vacuously. This needs no Vita toolchain.
python3 "$ROOT/tools/check_worker_stack.py" --self-test

# --- Asset guard ------------------------------------------------------------
# The installer rejects 24-bit truecolor LiveArea art with 0x8010113D; every
# sce_sys PNG must be indexed 8-bit (color type 3, bit depth 8).
"$ROOT/tools/check_assets.sh"

# The art is generated, so a PNG must match the generator that claims to have
# produced it. This catches a hand-edited asset and a script edit without the
# rebuild in the same gate.
python3 "$ROOT/tools/art/build_launcher_art.py" --check

python3 "$ROOT/tools/font/import_spleen.py" --check
python3 "$ROOT/tools/test/check_font_tables.py"
python3 "$ROOT/tools/test/check_icon_sources.py"
# U1's package fixtures are generated; a hand-edit or a generator drift fails
# here before the SFO and install tests read a stale table.
python3 "$ROOT/tools/test/fixtures/install/make_install_fixtures.py" --check
# U2's header table and the independent hashlib expectation are generated too.
python3 "$ROOT/tools/install/import_head_bin.py" --check
python3 "$ROOT/tools/test/fixtures/install/make_head_bin_expected.py" --check

# --- Docs guard -------------------------------------------------------------
# The docs gate owns what the layering and asset guards cannot see: broken
# links, unindexed plans and designs, dead R/U/KTD/D references, build tokens in
# summaries, a divergent status block, and a retired phrase returning to a live
# document. Its baseline may only shrink, so today's drift is measured while
# new drift fails here (DR13).
# The gate ships its own fixtures; run them before the real tree so a broken
# check fails here instead of passing silently.
python3 "$ROOT/tools/check_docs.py" --self-test
python3 "$ROOT/tools/check_docs.py" --root "$ROOT"
python3 "$ROOT/tools/test/check_ui_semantics.py"
python3 "$ROOT/tools/test/check_text_size.py" --self-test
python3 "$ROOT/tools/test/check_text_size.py"

# --- Host tests -------------------------------------------------------------
mkdir -p "$OUT"
shopt -s nullglob

tests=("$ROOT"/tools/test/test_*.c)
if [[ "${#tests[@]}" -eq 0 ]]; then
  echo "host tests: none yet"
  exit 0
fi

fake_sources=("$ROOT"/tools/fake/*.c)
core_sources=("$ROOT"/src/core/*.c "$ROOT"/src/core/ftp/*.c)
decode_sources=("$ROOT"/src/decode/*.c)

for test_src in "${tests[@]}"; do
  name="$(basename "$test_src" .c)"
  echo "host test: $name"

  # The graphics test links the renderer against the software vita2d shim, not
  # the policy core. The render suites link the real ui and core as well.
  if [[ "$name" == "test_integration" || "$name" == "test_app_thread" ||
        "$name" == "test_app_thread_xfer" ||
        "$name" == "test_app_thread_install" ]]; then
    "$CC" -std=c99 -O1 -g -Wall -Wextra -pthread \
      -I"$ROOT/src" -I"$ROOT/tools/fake" -I"$ROOT/tools/preview" \
      ${CODEC_CFLAGS[@]+"${CODEC_CFLAGS[@]}"} \
      "$test_src" "$ROOT"/tools/fake/*.c "$ROOT"/src/core/*.c \
      "$ROOT"/src/core/ftp/*.c "$ROOT"/src/gfx/*.c "$ROOT"/src/ui/*.c \
      "$ROOT"/src/app/*.c "${decode_sources[@]}" \
      "$ROOT/tools/preview/vita2d_soft.c" \
      -lz -lm ${CODEC_LIBS[@]+"${CODEC_LIBS[@]}"} -o "$OUT/$name"
    "$OUT/$name"
    continue
  fi

  if [[ "$name" == "test_render_workspace" || "$name" == "test_render_screens" ]]; then
    "$CC" -std=c99 -O1 -g -Wall -Wextra -pthread \
      -I"$ROOT/src" -I"$ROOT/tools/preview" -I"$ROOT/tools/test" \
      ${CODEC_CFLAGS[@]+"${CODEC_CFLAGS[@]}"} \
      "$test_src" "$ROOT"/src/gfx/*.c "$ROOT"/src/ui/*.c \
      "$ROOT"/src/core/*.c "$ROOT"/src/core/ftp/*.c \
      "${decode_sources[@]}" \
      "$ROOT/tools/preview/vita2d_soft.c" \
      -lz -lm ${CODEC_LIBS[@]+"${CODEC_LIBS[@]}"} -o "$OUT/$name"
    "$OUT/$name"
    continue
  fi

  if [[ "$name" == "test_gfx" || "$name" == "test_draw_masks" ]]; then
    "$CC" -std=c99 -O1 -g -Wall -Wextra -pthread \
      -I"$ROOT/src" -I"$ROOT/tools/preview" \
      ${CODEC_CFLAGS[@]+"${CODEC_CFLAGS[@]}"} \
      "$test_src" "$ROOT"/src/gfx/*.c "${decode_sources[@]}" \
      "$ROOT/tools/preview/vita2d_soft.c" \
      -lz -lm ${CODEC_LIBS[@]+"${CODEC_LIBS[@]}"} -o "$OUT/$name"
    "$OUT/$name"
    continue
  fi

  if [[ "$name" == "test_decode" ]]; then
    "$CC" -std=c99 -O1 -g -Wall -Wextra \
      -I"$ROOT/src" \
      ${CODEC_CFLAGS[@]+"${CODEC_CFLAGS[@]}"} \
      "$test_src" "${decode_sources[@]}" \
      ${CODEC_LIBS[@]+"${CODEC_LIBS[@]}"} -o "$OUT/$name"
    "$OUT/$name"
    continue
  fi

  # Bash 3.2 treats an empty array as unbound under `set -u`.
  "$CC" -std=c99 -O1 -g -Wall -Wextra -pthread \
    -I"$ROOT/src" -I"$ROOT/tools/fake" \
    "$test_src" ${fake_sources[@]+"${fake_sources[@]}"} \
    ${core_sources[@]+"${core_sources[@]}"} \
    -o "$OUT/$name"
  "$OUT/$name"
done

echo "host tests: OK"
