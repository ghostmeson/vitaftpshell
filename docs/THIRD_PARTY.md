# Third-party code and references

A typeface and two icon sets are vendored. The FTP engine, the file-operation
policy, and the UI are written in this project. Two open-source projects shaped
it, and one graphics layer is adapted rather than invented.

## Code

| Project | License | Use | Status |
|---|---|---|---|
| COCKPIT — Copyright (c) 2026 ghostmeson | MIT | `src/gfx/` is adapted from its `draw`, `font`, and `theme` | Adapted, with the notice in [`LICENSES/COCKPIT-MIT.txt`](../LICENSES/COCKPIT-MIT.txt) |
| [VitaShell](https://github.com/TheOfficialFloW/VitaShell) | GPLv3 | Behavioral reference for the file manager and server commands; the 1,072-byte package-header template and its HMAC construction drive the installer; the line-list text editor and the multiline IME call are the text-editor behavioral reference | Template vendored as `tools/install/head.bin`; `src/core/head_bin.c` is generated from it and `src/core/pkg_header.c` reproduces the construction. The editor is new policy code; no VitaShell text or IME code is copied. The rest remains reference only |
| [libftpvita](https://github.com/xerpi/libftpvita) | MIT | Behavioral reference for server commands | Reference only; not used |

The FTP server is written in `src/core/ftp/` so that both roles share one path
table, one reply parser, and one transfer planner (D40). VitaShell's copy engine
is bound to its own UI and would bypass this project's templed writes, risk table,
and rollback, so reusing it would cost more than it saves. The installer is the
one template exception: the Vita promoter accepts a fixed package-header layout,
so `tools/install/head.bin` is vendored and the HMAC is reproduced; the SHA-1
implementation under `src/core/sha1.c` is this project's FIPS 180-1 code.

## Codec libraries

The preview card links the console's image and archive libraries rather than
vendoring a decoder. They are part of VitaSDK 2026.08 for the VPK and come from
Homebrew on the host; no codec source is copied into this repository.

| Project | License | Use | Status |
|---|---|---|---|
| libpng 1.6.58 | libpng-2.0 | PNG decode, via the simplified API | Linked from VitaSDK (`libpng16.a`); host Homebrew |
| libjpeg-turbo (TurboJPEG) | IJG and BSD-3-Clause | JPEG decode and the scaled decode | Linked from VitaSDK (`libjpeg.a`, `libturbojpeg.a`); host Homebrew |
| libwebp | BSD-3-Clause | WebP decode | Linked from VitaSDK (`libwebp.a`); host Homebrew |
| libarchive 3.x | BSD-2-Clause | ZIP, RAR, 7z, tar, compressed-tar, ISO 9660, and LHA reads; deflated ZIP writes; ZipCrypto reads | Linked from VitaSDK (`libarchive.a`); host libarchive 3.8.11. The VitaSDK build has no LZMA backend, so an LZMA 7z entry is reported unsupported; the host has LZMA, so the valid-7z test is host-only. The VitaSDK 3.8.9 library also carries a stub AES cryptor (`pbkdf2_sha1`/`aes_ctr_*` return -1), so AES creation and decryption are refused; ZipCrypto's traditional PKWARE path is separate and host-tested (D123) |
| zlib, bzip2, zstd | zlib, BSD-like, BSD-3-Clause/GPLv2 | The compression backends libpng and libarchive call | Linked by the Vita build (`z`, `bz2`, `zstd`) and present on the host |

The codec headers are included only in `src/decode/` (D117). A library message
never reaches the UI or the log; the decode layer maps each failure to a short
reason and the worker records one cause and one stage.

## Typefaces

| Project | License | Use | Status |
|---|---|---|---|
| [Spleen](https://github.com/fcambus/spleen) 6x12 2.3.0 — Copyright (c) 2018-2026, Frederic Cambus | BSD-2-Clause | The former reading face: `tools/font/spleen-6x12.bdf` generates `src/gfx/font_spleen.c` and `src/gfx/font_spleen.h` | Vendored, with the notice in [`LICENSES/SPLEEN-BSD-2.txt`](../LICENSES/SPLEEN-BSD-2.txt). D113 retired this face from the app; D121 keeps it host-only as the preview stand-in for PVF |

The BDF is the source. `tools/font/import_spleen.py` regenerates the C table,
and the host gate fails when the two drift apart. The 5x7 display face stays
this project's own; D121 keeps it for the fixed chrome, the wordmark, and the
PVF-failure fallback. The Spleen table stays host-only for the preview and is
not linked into the app. The PVF system face adds no third-party font asset to
the VPK.

## Icons

| Project | License | Use | Status |
|---|---|---|---|
| [Heroicons](https://github.com/tailwindlabs/heroicons) 16/solid v2.2.0 — Copyright (c) Tailwind Labs, Inc. | MIT | Navigation and content row marks: `arrow-up`, `folder`, `document`, `document-text`, `photo`, `musical-note`, `film`, `archive-box`, `code-bracket`, `circle-stack`, `cpu-chip`, `cube`, `window`, `question-mark-circle` | Vendored as SVG sources under `tools/icons/heroicons/`, with the notice in [`LICENSES/HEROICONS-MIT.txt`](../LICENSES/HEROICONS-MIT.txt) |
| [Bootstrap Icons](https://github.com/twbs/icons) v1.13.2 — Copyright (c) 2019-2024 The Bootstrap Authors | MIT | The storage pair: `sd-card-fill`, `device-ssd-fill` | Vendored under `tools/icons/bootstrap/`, with the notice in [`LICENSES/BOOTSTRAP-MIT.txt`](../LICENSES/BOOTSTRAP-MIT.txt) |
| Project masks | GPLv3 | The gamepad, the disc, and the game-card cartridge, drawn on the same 16x16 grid | `tools/icons/project/` |

The SVGs are rasterised once at 16x16 with a 50 % alpha threshold into
`src/gfx/file_icons.c`; `tools/icons/rasterise.py` is the recipe. The host test
pins the exact up-arrow rows and a checksum of all 19 masks.

## When code is adapted

- record the upstream repository and commit, or the source project and decision;
- list the files and the modifications;
- keep the copyright and license notices;
- confirm the license is compatible with GPLv3.

The project stays GPLv3 by choice (D40), which keeps the door open to reuse
VitaShell code later without a relicense.

## Protocol references

| Document | Use |
|---|---|
| [RFC 959](https://www.rfc-editor.org/rfc/rfc959) | Commands, replies, and data connections |
| [RFC 3659](https://www.rfc-editor.org/rfc/rfc3659) | MLSD, MLST, SIZE, MDTM, REST |
| [RFC 2428](https://www.rfc-editor.org/rfc/rfc2428) | EPSV and EPRT; v1 answers 502 |

## Product references

- COCKPIT — Copyright (c) 2026 ghostmeson — the design system that shapes
  the palette, type, spacing, and restraint rules. vitaFTPShell restates the
  rules it uses in [`DESIGN.md`](DESIGN.md); the derived graphics code keeps its
  MIT notice in [`LICENSES/COCKPIT-MIT.txt`](../LICENSES/COCKPIT-MIT.txt).
- [FileZilla](https://filezilla-project.org/) — behavior reference for saved
  sites and two-pane transfers; no code is reused.
