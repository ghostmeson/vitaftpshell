#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only

set -euo pipefail

# Host preview: renders the shipped screens through a software vita2d shim and
# writes one PNG per settled state. Not part of the app build.
#
#   tools/preview/run.sh [output-dir] [scale]
#
# Scale 2 renders every state at 1920x1088 with each rectangle and line
# doubled; the draw trace keeps the logical 960x544 coordinates.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-$ROOT/build/preview}"
SCALE="${2:-1}"

mkdir -p "$OUT"

CC="${CC:-cc}"

# The preview renders the card's decoded payload, so it links the decode layer
# and the same codec flags as the host suites (U5).
source "$ROOT/tools/test/codec_flags.sh"

"$CC" -std=c99 -O1 -g \
  -Wall -Wextra -pthread \
  -I"$ROOT/tools/preview" \
  -I"$ROOT/src" \
  ${CODEC_CFLAGS[@]+"${CODEC_CFLAGS[@]}"} \
  "$ROOT/tools/preview/preview.c" \
  "$ROOT/tools/preview/vita2d_soft.c" \
  "$ROOT"/src/gfx/*.c "$ROOT"/src/ui/*.c \
  "$ROOT"/src/core/*.c "$ROOT"/src/core/ftp/*.c \
  "$ROOT"/src/decode/*.c \
  -lz -lm ${CODEC_LIBS[@]+"${CODEC_LIBS[@]}"} \
  -o "$OUT/preview"

"$OUT/preview" "$OUT" "$SCALE"
python3 "$ROOT/tools/check_font_link.py" --preview "$OUT/preview"
