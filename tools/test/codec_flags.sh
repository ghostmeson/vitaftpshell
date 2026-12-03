# SPDX-License-Identifier: GPL-3.0-only

# Codec flags shared by the host test and preview scripts (U5).
#
# Sourced, never executed: it sets CODEC_CFLAGS and CODEC_LIBS for the caller.
# macOS keeps libarchive in its own keg and has no archive.h in the SDK, so the
# keg include and lib directories are added only when the keg is present. The
# Vita build gets the same libraries from VitaSDK.

CODEC_CFLAGS=()
CODEC_LIBS=()

case "$(uname -s)" in
Darwin)
    CODEC_CFLAGS+=(-I/opt/homebrew/include)
    CODEC_LIBS+=(-L/opt/homebrew/lib -lpng16)
    if [[ -d /opt/homebrew/opt/libarchive ]]; then
        CODEC_CFLAGS+=(-I/opt/homebrew/opt/libarchive/include)
        CODEC_LIBS+=(-L/opt/homebrew/opt/libarchive/lib)
    fi
    ;;
*)
    CODEC_LIBS+=(-lpng)
    ;;
esac

CODEC_LIBS+=(-ljpeg -lturbojpeg -lwebp -larchive -lz)
