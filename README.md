<p align="center">
  <img src="sce_sys/icon0.png" width="96" height="96" alt="VTPS launcher icon">
</p>

<h1 align="center">VTPS — vitaFTPShell</h1>

<p align="center">
  <strong>A Vita File Explorer + FTP Client &amp; Server</strong><br>
  One PS Vita app that manages the console's own drives, talks to saved FTP
  sites, installs VPK packages, edits text files, and serves the console to
  a PC — all from two live panes and a transfer dock.
</p>

<p align="center">
  <a href="LICENSE"><img alt="License: GPL-3.0-only" src="https://img.shields.io/badge/license-GPL--3.0--only-blue.svg"></a>
  <a href="https://github.com/ghostmeson/vitaftpshell/actions/workflows/ci.yml"><img alt="Host tests" src="https://github.com/ghostmeson/vitaftpshell/actions/workflows/ci.yml/badge.svg"></a>
  <img alt="Platform: PS Vita 3.65 Enso" src="https://img.shields.io/badge/platform-PS%20Vita%203.65-003791">
  <img alt="Display: 960x544" src="https://img.shields.io/badge/display-960%C3%97544-111111">
  <img alt="Protocol: passive FTP" src="https://img.shields.io/badge/protocol-passive%20FTP-2ea043">
</p>

![Workspace with a transfer running in the dock, both panes live (host render)](docs/design/2026-12-03-readme-workspace-active.png)

*Host render of the workspace. Every screenshot on this page is a host render
from the same draw layer — there are no hardware captures yet. In the renders,
the reading-zone type is the Spleen stand-in, not the shipped PVF raster, so
text looks slightly different on the console.*

## Download

Get the VPK from the
[latest GitHub release](https://github.com/ghostmeson/vitaftpshell/releases/latest):
one `vitaftpshell-v<version>-b<build>.vpk` per release, for a **PS Vita on
3.65 Enso**. Installing the app requires **Enable Unsafe Homebrew** in
VitaShell — the local manager and the FTP server need the mounted volumes,
which the safe authid refuses.

No release available, or you would rather build it yourself? See
[Build from source](#build-from-source); `./build.sh` produces the same
single VPK.

## File Explorer

The left pane is the console itself: a local file manager over the mounted
volumes, with marks, one origin-tagged clipboard, whole-tree local folder
operations, and a second local view available in the right pane. One network
transfer and one local job can run together in the dock.

![Two-pane workspace with both transfer lanes running (host render)](docs/design/2026-12-03-readme-workspace-two-lanes.png)

![Workspace with a second local view in the right pane (host render)](docs/design/2026-12-03-readme-workspace-local-local.png)

### Every mounted drive, model-gated

`ALL DRIVES` lists seventeen table rows in this order — `ux0:`, `ur0:`,
`uma0:`, `imc0:`, `gro0:`, `grw0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`,
`vd0:`, `tm0:`, `ud0:`, `sd0:`, `xmc0:`, `host0:` — and shows only the mounts
the console actually exposes. A row the model does not mount is absent, never
an empty placeholder: `imc0:` is PCH-2000-only, and `sd0:`/`host0:` appear
only on development consoles.

![ALL DRIVES listing the mounted volumes with DRIVE RO marks (host render)](docs/design/2026-12-03-readme-workspace-drives-full.png)

- **Writable:** `ux0:`, `ur0:`, `uma0:`, `imc0:`, `grw0:`, `xmc0:`.
- **Read-only** (draw `DRIVE RO` and refuse writes with `READ-ONLY MOUNT`):
  `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, `host0:`,
  `gro0:`, `app0:`.
- `savedata0:` stays out of the list entirely. `imc0:`, `xmc0:`, and `ux0:`
  are one alias group for same-volume refusals.
- Free space is reported on `ux0:` only; every other volume renders `--`
  rather than a guess.
- The FTP server still exposes only `ux0:`, `ur0:`, and `uma0:` — the wider
  local list does not widen the server.

### Preview before you transfer

Cross on a file opens one floating card over both panes: text, images, and
archive listings decode locally; a remote file previews through a bounded
spool with a confirmation past 5 MB. Cross is OPEN; actual transfers live in
the ACTIONS ledger, and the card's own keys follow what its state accepts.

![Preview card showing a text file over the workspace (host render)](docs/design/2026-12-03-readme-preview-text.png)

![Folder-transfer conflict prompt over the workspace (host render)](docs/design/2026-12-03-readme-confirm-conflict.png)

### Install VPKs from the file explorer

Cross on a local `.vpk`, or the ACTIONS `INSTALL` row, opens **one**
confirmation: app name, title ID, version, category, unpacked size,
permission class (`FULL` carries the red diamond and red value), install or
update state — an update names both the installed and the package version —
and the source path. Confirming stages the extraction on `ux0:`, hands the
package to the Vita package utility, and reports `INSTALL`, `PROMOTING`, and
`INSTALLED`/`UPDATED` in the dock. **The source VPK is kept**: success,
failure, and cancel all leave it unchanged.

![Single-package install confirmation with the FULL permission mark (host render)](docs/design/2026-12-03-readme-confirm-install.png)

More than one marked `.vpk` uses `INSTALL ALL`: one confirmation, up to
sixteen names listed, capped at 32 packages, non-VPK marks and the cursor
ignored, running sequentially with failures counted, and a self-update of
VTPS itself always runs last with a restart notice. A remote `.vpk` downloads
first and only then prompts — a plain download never opens the install card.

![Batch install confirmation for two marked packages (host render)](docs/design/2026-12-03-readme-confirm-install-batch.png)

![Install dock in its PROMOTING state (host render)](docs/design/2026-12-03-readme-dock-promoting.png)

`.pkg` files and folders are not installable (`.pkg` keeps its narrower
unsupported refusal), and uninstall and app management are out of scope.
Whether an update preserves save data, and whether a self-update survives,
are console-only facts the hardware pass still has to prove — this page does
not claim them.

### Archives, on the console

Archives extract locally into a wrapper folder — whole archives or a single
card entry — with one collision answer and a bounded skip report. Recognised
families: the ZIP family, TAR, single gzip/bzip2/zstd streams, RAR, ISO 9660,
and LHA, with encrypted RAR/7z refused as unsupported. A `.vpk` lists,
extracts as a ZIP, and installs through the package utility above; a `.pkg`
does not install. Creation compresses a marked set (or the cursor item) to
one deflated, unprotected ZIP.

![ACTIONS ledger offering COMPRESS TO ZIP for a marked set (host render)](docs/design/2026-12-03-readme-actions-local-compress.png)

![Preview card in its EXTRACT state over an archive listing (host render)](docs/design/2026-12-03-readme-preview-archive-root.png)

ZipCrypto-encrypted ZIPs read through the one-field password prompt. **AES
password creation and AES decryption are refused on the current VitaSDK
libarchive**, and 7z/XZ stay unsupported without LZMA. Those limits are
stated, not hidden: unprotected extraction and creation still work.

### Edit text files, with a backup

The preview card's `[□] EDIT` and the ACTIONS `EDIT` row open one full-screen
editor for a local or remote UTF-8 text file. The preview card itself stays
read-only; the editor is reached from it, not inside it. The six-command rail
is FIND, REPLACE, SAVE, REVERT, INSERT, DELETE: find and replace are literal
with a `MATCH CASE` toggle, insert and delete work on whole lines, and Cross
opens the system IME on the current line.

![Text editor with an edited local file, command rail, and dirty marker (host render)](docs/design/2026-12-03-readme-text-editor-dirty.png)

- The **first save of a session writes a `<name>.vtps.bkp` pre-edit copy** for
  a local `ur0:` file or a `tai` file. A remote original is kept in a
  server-private backup leaf the anonymous server cannot read, write, list,
  or delete.
- Every save is a temp plus rename that leaves the original intact on
  failure. Local files cap at 16 MB, remote files at 5 MB.
- An overlong line refuses its IME edit with `LINE TOO LONG` while staying
  visible and pannable; an open file answers `PATH BUSY` to anything that
  would claim it.
- The editor keys: Up/Down moves, Cross edits or runs the rail row, Triangle
  switches between the line list and the rail, L/R pages (or steps matches
  while a find is active), and either stick pans.

### Keeping the console awake

While the server is on, a transfer runs, a copy/move/delete is in flight, an
archive job runs, a package installs, or the text editor is dirty with the
system text-entry dialog open, VTPS holds the console awake against idle
auto-suspend. The OLED may blank. A manual power-button press remains the
console's normal standby and is not intercepted; the console sleeps after the
last operation ends. The hold is process-scoped — no daemon, no plugin — and
the long press is not handled.

## FTP Client

Saved sites (anonymous or username/password, with a seeded `ftp.gnu.org`
example) live in a six-row book that wraps at both ends; a site editor covers
name, host, port, anonymous mode, username, and a masked password. The client
is passive FTP only: MLSD first, then LIST, parsing Unix and DOS listings,
with multiline replies, PASV negotiation, and timeouts in one engine.

Remote browsing, upload, create-folder, rename, and delete all work from the
right pane, each with its consequence named before it runs. Folders transfer
as one walked job (SCANNING, then item by item, with a verified move and a
`skipped.txt` report for anything incomplete). COPY on the remote pane arms
the same clipboard the local panes use; pasting that set into a local view
downloads it, and the remote pane refuses a server-to-server paste with
`SAME SERVER`.

![ACTIONS ledger on the remote pane with an armed clipboard (host render)](docs/design/2026-12-03-readme-actions-remote-armed.png)

Passwords are always remembered and stored unencrypted on the console, and
never enter the session log. A size or free-space figure the server cannot
report renders `--`, never a guess.

## FTP Server

Start opens the server panel; starting it is an explicit action, it is **OFF
at launch**, and while it runs its ON state, `ACCESS READ-WRITE` readout, and
client count stay visible. It is anonymous and read-write by design — anyone
on the LAN who can reach it can change files — exposing `ux0:`, `ur0:`, and
`uma0:` under a virtual `/`, with up to four clients and one data transfer at
a time. The passive port is editable (default 1337).

![FTP server on, with a connected client (host render)](docs/design/2026-12-03-readme-server-on-client.png)

`ur0:tai/boot_config.txt` is denied to every role, including the server; the
`tai` contents and the app's own data folder remain writable by design. See
the safety note below.

## Controls

| Input | Action |
|---|---|
| D-pad Up / Down | Move the selection one row; lists wrap at both ends |
| Left stick | Move by deflection, one row at the edge to five at full tilt, repeating every 100 ms |
| Cross | Open a folder, preview a file, run the focused row, or confirm |
| Circle | Go to the parent folder, or cancel the current surface |
| Square | Mark an item; in SITES, edit the selected site; in the preview card, open the editor or extract |
| Triangle | Open ACTIONS; in SITES, add a site; in the text editor, switch list/rail focus |
| Start | Open SERVER |
| Select | Open SITES |
| L / R | Switch the active pane (in the text editor: page, or step find matches) |
| Down at the last row | Enter the transfer dock while a lane is active or queued |
| Left / Right in CONFIRM | Choose an option |

## Install the app

1. Download the VPK from the
   [latest release](https://github.com/ghostmeson/vitaftpshell/releases/latest),
   or build it below.
2. Make sure **Enable Unsafe Homebrew** is on in VitaShell's settings.
3. Get the VPK onto the console — for example copy it to `ux0:data/` over
   VitaShell's FTP server — and open it there to install.
4. Launch VTPS. The server is OFF; the left pane opens at `ux0:data`. Press
   Select for SITES, or Start to serve the console to a PC.

This works from any machine with no checkout. (A release VPK carries a
CI-range build number, so the developer `send.sh` helper refuses it — copy
the release file manually as above; see `docs/RELEASING.md`.)

## Build from source

Requirements: **VitaSDK 2026.08** (including `libvita2d`), CMake 3.16+, and
a PS Vita on 3.65 Enso for the target. PSTV is out of scope; the spoofed
3.74 system string is expected and changes nothing.

```sh
export VITASDK=/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
./build.sh
```

`build.sh` emits exactly one `vitaftpshell-v<version>-b<build>.vpk` in
`build/` plus the unstripped ELF. `BUILD_NUMBER` is committed and monotonic:
unchanged packaged inputs reuse the number, a change increments it, and
`build/` is pruned to one artifact. Before packaging, the build checks the
linked ELF's worker-thread stack budget and refuses an overrun on the host
instead of crashing on the console.

Host checks run without VitaSDK — policy, UI state, and rendering against
fake ports:

```sh
./tools/test/run.sh      # layering, docs, and host suites
./tools/test/asan.sh     # the suites under AddressSanitizer
./tools/test/tsan.sh     # the threaded app under ThreadSanitizer
./tools/preview/run.sh   # renders the settled screen states
```

## Under the hood

Source dependencies point inward, toward policy: `src/core/` (FTP engines,
listing parsing, path rules, store, planners) compiles and tests on the host
with the C standard library only; plain-C ports in `src/platform/*.h` carry
the net, filesystem, input, IME, clock, and log contracts; the eight
`psp2_*` adapters own every SDK call; `src/gfx/` owns the renderer and type;
`src/ui/` draws state and emits commands; `src/app/` runs the frame loop and
the one worker thread that owns network and filesystem work. One writer owns
each piece of shared state.

Diagnostics stay on the console: a typed, rotating session log at
`ux0:data/vitaFTPShell/session.log` (passwords are never a field), atomic
site/settings saves, and every started transfer recording one cause class.
The [architecture record](docs/ARCHITECTURE.md),
[design authority](docs/DESIGN.md), [numbered decisions](docs/DECISIONS.md),
and [verification matrix](docs/VERIFICATION.md) hold the deep material.

## Limits

- **Plain passive FTP only.** No FTPS, SFTP, HTTP, WebDAV, or SMB.
- **No background work.** No daemon, boot-time server, resume, or sync; a
  transfer stops when the app closes. One network transfer and one local job
  at a time; no remote-to-remote relay.
- **Bounded work.** Listings cap at 2,000 rows (`FIRST 2000`), a whole-tree
  plan refuses past 4,096 entries before the first byte, and an editor
  document above 16 MB local or 5 MB remote is refused (`FILE TOO LARGE`)
  rather than truncated.
- **Known refusals, stated plainly:** AES archive creation/decryption
  unavailable and 7z/XZ unsupported without LZMA (archive section above);
  `.pkg` and folder installation refused; no uninstall or app management;
  a move verifies only when the server reported sizes.
- **Passwords are stored unencrypted** (never logged, never in errors).
- **The console matrix passed.** The project is `verified`: the D95 pass ran on
  a PCH-1000 on 2026-12-10 against the UI-polish review-fix source (commit `5a562f4`), and all 87
  rows pass, including the seven former PART rows; the UI regression fix row
  M88 passed the same day. M24's `imc0:` leg is N/A on
  a PCH-1000 (D154); the PCH-2000 row is future hardware. The v0.1.0 release is
  a CI rebuild of the polished source, v0.1.1 is a CI rebuild of the fix source,
  and v0.2.0 is a CI rebuild of the UX and bug pass source with its console rows
  PENDING.

## Safety note

These are enforced product rules, not conventions:

- The server is **OFF at launch**; its ON state, anonymous read-write access,
  and client count stay visible whenever it runs.
- **`ur0:tai/boot_config.txt` is denied to every role** — never written,
  renamed, or deleted, including through server mode. The `tai` contents and
  the app data folder are writable by design.
- Volume roots, `ur0:data`, `ux0:data`, `ur0:tai`, and `ux0:tai` cannot be
  renamed, moved, or deleted; the app creates only its own data folder.
- Destructive actions confirm, naming the items and saying delete cannot be
  undone; cancel changes nothing. Read-only mounts refuse writes before
  anything changes.
- No secrets in logs, and no kernel component: no taiHEN plugin, no
  boot-time code. A failed transfer never leaves a partial file looking
  complete.

## Documentation

| Document | Contents |
|---|---|
| [`PROJECTS.md`](PROJECTS.md) | The board: current phase, next action, and the job log |
| [`docs/VERIFICATION.md`](docs/VERIFICATION.md) | Console matrix, build evidence, and the per-build test record |
| [`docs/RELEASING.md`](docs/RELEASING.md) | How releases are built, tagged, verified, and recovered |
| [`docs/DESIGN.md`](docs/DESIGN.md) | The settled layout, states, and input |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Layers, ports, threading, and module rules |
| [`docs/DECISIONS.md`](docs/DECISIONS.md) | Numbered decisions with context and consequences |
| [`docs/FIXES.md`](docs/FIXES.md) | Chronological fix index with evidence and hardware status |
| [`docs/THIRD_PARTY.md`](docs/THIRD_PARTY.md) | Reused code, licenses, and protocol references |
| [`STRATEGY.md`](STRATEGY.md) | Why the product exists, who it serves, and its boundaries |
| [`AGENTS.md`](AGENTS.md) | The project contract for contributors and agents |

## Credits

- [VitaShell](https://github.com/TheOfficialFloW/VitaShell) — the inspiration
  for the file-manager and server behaviour, and the source of the vendored
  package-header template (with its SHA-1/HMAC construction) the installer
  reproduces under GPLv3; see `docs/THIRD_PARTY.md`.
- [libftpvita](https://github.com/xerpi/libftpvita) — FTP server behaviour
  reference. [FileZilla](https://filezilla-project.org/) — the desktop client
  the server interoperates with.
- [VitaSDK](https://vitasdk.org/) and libvita2d for the toolchain and
  renderer; libarchive for archive reads and ZIP creation; the codec
  libraries (zlib, libpng, turbojpeg/libjpeg, libwebp, bzip2, zstd) the
  preview and archive paths link.
- The graphics under `src/gfx/` adapt COCKPIT (MIT notice retained); the
  host preview's Spleen stand-in face, Heroicons row marks, and Bootstrap
  storage icons are vendored under their own licences in `LICENSES/`.
- [RFC 959](https://www.rfc-editor.org/rfc/rfc959),
  [RFC 3659](https://www.rfc-editor.org/rfc/rfc3659), and
  [RFC 2428](https://www.rfc-editor.org/rfc/rfc2428) for the protocol.

## License

vitaFTPShell is free software under the **GNU General Public License,
version 3.0 only**. See [`LICENSE`](LICENSE). The COCKPIT-derived graphics
keep their MIT notice in `LICENSES/COCKPIT-MIT.txt`, and the vendored
VitaShell package-header template keeps its GPLv3 notice; full details are
in [`docs/THIRD_PARTY.md`](docs/THIRD_PARTY.md).

## Status

<!-- status:begin -->
`verified`. vitaFTPShell is one PS Vita app with three roles: a passive FTP
client, a local file manager over the model-gated mounted volumes, and an
anonymous read-write FTP server on `ux0:`, `ur0:`, and `uma0:`. The nine
screens, the app/worker runtime, and the eight Vita adapters are implemented,
and the host suites pass. The local workspace, the cross-pane folder transfer,
the remote clipboard, the two-zone UI type pass (D121), the preview card
(D116-D120), local archive extraction and ZIP creation (D122/D123), VPK
installation (D124), the 17-row model-gated drive list (D125), the shared
power hold (D126), the text editor (D130-D137), the UI polish pass
(D140-D153), and the UI regression fix (D155) are shipped. The UX and bug pass
(D156-D166, including the code review's hardening and the folder-scoped
marks) is host-complete and built; its console rows are PENDING.
The power hold initializes the shell-event system before the first PS-button
lock (D127) and renews the auto-suspend tick from a dedicated adapter thread
(D128); a manual power press remains the console's normal standby and is not
intercepted (D129).
The D95 console pass ran on a PCH-1000 on 2026-12-10 against the UI-polish
review-fix source (commit `5a562f4`): all 87 matrix rows pass, including the
seven former PART rows (M5, M10, M13, M14, M25, M26, M27). The UI
regression fix passed its corrected-emission row (M88) on the fix build
(2026-12-10, PCH-1000): the emission falls off, the active pane has one
stroke, the legend and dock name OPEN/INSTALL by row, the port focus shows
EDIT PORT, a one-item confirm reads 1 ITEM, and the addresses match. The
build number and artifact hash are in the evidence record. M24's `imc0:` leg is
N/A on the PCH-1000 (D154); the PCH-2000 row is future hardware. The v0.1.0
release is a CI rebuild of the polished source; the v0.1.1 release is a CI
rebuild of the fix source; the v0.2.0 release is a CI rebuild of the UX and bug pass
source, with its console rows PENDING. The handoff build is the next console
pass; its rows are recorded before the next release. AES password creation
and AES decryption are refused on the current VitaSDK libarchive; ZipCrypto
reading is the password path.

The live state and the single next action are on [the board](PROJECTS.md); the
hardware evidence is in [the evidence record](docs/VERIFICATION.md).
<!-- status:end -->

Built it, flashed it, broke something? Hardware results are welcome — open an
issue with your console model, what you did, and what the screen or dock said
(the session log helps; passwords never appear in it).
