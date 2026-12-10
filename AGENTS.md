# AGENTS.md — vitaFTPShell project contract

This is the entry point for agents and contributors working in this repository.
It records the project rules and what is already settled. Read it before changing
anything.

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

Do not start coding from this file alone: the plan is the source of truth for
behavior, sequencing, and verification, and `docs/DESIGN.md` is the layout
authority.

## Read order

1. `STRATEGY.md` — why the product exists, who it serves, boundaries, metrics.
2. `docs/plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md` — the plan: R1-R74, KTD1-KTD25, U1-U28 in six phases, the verification contract.
3. `PROJECTS.md` — current phase and the single next action.
4. `docs/PROJECT.md` — scope, non-goals, roadmap, failure policy.
5. `docs/ARCHITECTURE.md` — planned layers, ports, and allowed platform files.
6. `docs/DESIGN.md` — the settled layout, states, and input; the sheets in `docs/design/`.
7. `docs/DECISIONS.md` — numbered decisions with context and consequences.
8. `docs/FIXES.md` — chronological fix index with hardware status; start here
   before re-debugging a known failure.
9. `docs/THIRD_PARTY.md` — reused code, licenses, and protocol references.
10. `docs/README.md` — the documentation map.

## What this is

One GPLv3 app for a PS Vita on 3.65 Enso: an FTP client, a local file manager,
and an anonymous FTP server in the COCKPIT Cyberpunk HUD. The console is one
side of the transfer, not a remote endpoint. The two live panes are the product
shape; the transfer dock is where work is visible.

## Settled scope — do not reopen without new evidence

- v1 ships all three roles: client, local file manager, and FTP server.
- The local panes list the model-gated mounted volumes — `ux0:`, `ur0:`, `uma0:`,
  `imc0:`, `gro0:`, `grw0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`,
  `tm0:`, `ud0:`, `sd0:`, `xmc0:`, and `host0:` in table order (D125). A mount
  the model does not expose is absent: `imc0:` is PCH-2000 only, and
  `sd0:`/`host0:` are dev-only. The system/dev mounts and `gro0:`/`app0:` are
  read-only; save data stays out. The right pane can become a second local view
  over one FTP session (D97).
- The server is anonymous read-write on the mounted `ux0:`, `ur0:`, and `uma0:`
  volumes, OFF at launch, and accepts up to four clients with one data transfer
  at a time (D86). Its three-mount exposure does not widen with D125.
- VPK installation is local and batch: one confirmation, staged extraction,
  synthesized `head.bin`, and the asynchronous package utility; a remote VPK
  downloads first. ONE install runs at a time, a self-update runs last, the
  source is kept, and the staging tree is server-private (D124). `.pkg` and
  folder installation stay out.
- Every active operation holds the console awake against idle auto-suspend: the
  server, a transfer, a copy/move/delete, an archive job, or an install. The
  hold initializes the SceShellUtil event system, takes the PS-button lock, and
  renews the auto-suspend tick from a dedicated adapter thread; the OLED may
  blank. A manual power-button press is the console's normal standby and is not
  intercepted; the long press is not handled (D126-D129).
- The client is passive FTP only, tries MLSD then LIST, and parses Unix and DOS
  listings.
- Passwords are always remembered and stored unencrypted; they are never logged.
- Multi-select and local recursive folder operations are v1; remote recursive
  transfer is built on the host; its console rows passed in the 2026-12-10 console pass (R22/R23, D100).
- The preview card is D116-D120: one card over both panes, Cross is OPEN,
  transfers are the ACTIONS rows, the decode layer, the tagged payload lane,
  `FsPort.read_at`, and the remote spool with the 5 MB gate. It is verified;
  M39-M44 passed in the 2026-12-10 console pass.
- The text editor is D130-D137: a ninth full-screen surface with a worker-owned
  line-list document, a two-slot window lane, a fourth reserve lane, 2,048-unit
  multiline IME carriers, `.vtps.bkp` pre-edit copies, a server-private remote
  backup leaf, temp-plus-rename remote saves, and a queued open/save cancel. The
  preview stays read-only. It is verified; M74-M87 passed in the 2026-12-10 console pass.
- Local archive extraction and ZIP creation are v1 (D122): whole-archive and
  card-entry extraction into a wrapper, one collision answer, a bounded skip
  report, deflated ZIP creation, and one floating shell for the preview,
  password, and confirm surfaces. AES password creation and AES decryption are
  unavailable on the current VitaSDK libarchive (D123); ZipCrypto reads through
  the one-field prompt, and unprotected creation and extraction continue.
  M45-M56 passed in the 2026-12-10 console pass.
- The clipboard is one origin-tagged set: COPY on either pane arms it, a remote
  set pastes as a download into a local view, the remote pane refuses with
  `SAME SERVER`, a remote clip dies with its session, and the armed order is
  PASTE, COPY, MOVE, CLEAR (D106-D112).
- One network transfer and one local job may run together when their canonical
  paths do not overlap; each lane queues its own items, a collision asks
  WAIT/SKIP/CANCEL, and a server-side transfer uses the network lane and
  answers 450 on a held path (D72).
- Plain FTP only in v1. No FTPS, SFTP, HTTP, or WebDAV.
- No background daemon, taiHEN system plugin, kernel plugin, or boot component.
- No PC-first UI and no VitaShell feature-parity race.
- The visual layout is settled in `docs/DESIGN.md`. Do not invent pane geometry,
  dock height, or screen composition in code. The UI type is D121's two-zone
  split: the fixed chrome draws the 5x7 stencil at the 1.5/2.0/3.0/5.0 ladder
  (the wordmark at 4.0), and the panes, the card body, and user-typed names draw
  PVF 18; runtime replies fall back per string. The 5x7 wordmark and the
  font-failure fallback are the other stencil uses. D114 fixes the CJK box and
  kept-name measurement gates.
- GPLv3. Keep the license and the third-party notices intact.
- One `UNSAFE` eboot. The server and the local panes need the mounted volumes,
  and the safe authid refuses them (D32).
- The local manager and the server may write inside `ur0:tai` and `ux0:tai`;
  the server exposes the app's own data folder. `ur0:tai/boot_config.txt` is
  denied for every role (D87).
- Every started transfer records one cause class, and the release gate is zero
  `app`-class failures plus 95% over attempts that were neither cancelled nor
  network-interrupted (D33).

If evidence contradicts a settled decision, add a superseding entry to
`docs/DECISIONS.md` with the reason. Do not silently rewrite history.

## Architecture rules

The dependency rule applies in full: source dependencies point inward, toward
policy. Policy is compilable and testable on the host without a Vita header.

### Planned layers

| Layer | Path | Holds | May include |
|---|---|---|---|
| Policy | `src/core/` | FTP client/server state machines, listing parsing, path and risk rules, site book, store, log events, transfer queue, file-operation policy, UI state | C standard library only |
| Platform ports | `src/platform/*.h` | Plain-C contracts for net, filesystem, input, text entry, clock, log | no `psp2/` types |
| Platform adapters | `src/platform/psp2_*.c` | SceNet, sceIo, SceCtrl, IME, clock, log, shell lock/power tick, package utility | `psp2/` headers |
| Decode | `src/decode/` | image/text decoders and the libarchive reader behind plain-C contracts | codec headers only here |
| Renderer | `src/gfx/` | theme, font, draw primitives, the one image slot | `vita2d.h` only in `draw.c` |
| Presentation | `src/ui/` | draws `UiState` and maps input to commands | core and gfx headers only |
| Runtime | `src/app/` | frame loop, worker thread, rings, snapshot handoff; constructs nothing | core, ports, decode, ui, gfx headers |
| Composition | `src/main.c` | constructs adapters, starts the runtime, owns the app lifetime | platform and ui headers |

### Allowed platform includes

Only these files may include a `psp2/` or `vita2d.h` header:

- `src/platform/psp2_net.c` — sockets, resolver, network state.
- `src/platform/psp2_fs.c` — directory and file calls, free space.
- `src/platform/psp2_input.c` — controller.
- `src/platform/psp2_ime.c` — system text entry.
- `src/platform/psp2_clock.c` — monotonic time and sleep.
- `src/platform/psp2_log.c` — session log writes and rotation.
- `src/gfx/draw.c` — `vita2d` only.

Only `src/decode/*.c` may include a codec header (`png.h`, `jpeglib.h`,
`turbojpeg.h`, `webp/*`, `archive.h`).

A new file that reaches for a platform header is a layering bug. Split the
concern or extend the relevant adapter; do not widen this list without a
decision in `docs/DECISIONS.md`.

### Ports

- `NetPort` — resolve, connect, send, receive, close, listen, accept, and
  non-blocking state. The FTP engine takes this contract, not a socket number.
- `FsPort` — list, stat, open, read, read_at, write, close, mkdir, rmdir,
  rename, remove, and free space. `read_at` takes an absolute offset and may
  move the handle's position; never mix it with `read` on one handle.
- `InputPort` — button edges and stick position.
- `TextInputPort` — open the IME, return UTF-8, report cancellation.
- `ClockPort` — monotonic milliseconds and sleep.
- `LogPort` — append a bounded line to the session log.

The core declares these contracts in its own types. No `Sce*` type, socket
handle, or file handle crosses inward.

### State ownership

One writer per shared state. The eventual owners are expected to be:

- the client session: the FTP client state machine;
- the server state and client slot: the server controller;
- the transfer queue: the transfer controller;
- the site book and settings: the settings store;
- the UI state: the event reducer.

The UI reads state and emits commands. It does not write another owner's state.
A second writer is a design bug, not a shortcut.

### Host tests

Policy and UI state must run on the host against fake `NetPort`, `FsPort`,
`InputPort`, and `ClockPort` implementations. At minimum, test:

- reply parsing, multiline replies, and passive-mode parsing;
- Unix, DOS, and MLSD listing parsing;
- path joining, parent, and the protected-path rules;
- the seventeen-row volume table, the model gate, the read-only refusals, the
  card alias group, and the server's three-mount exposure;
- batch conflict decisions and queue order;
- local recursive folder planning and the copy-into-itself refusal;
- the same-folder duplicate prompt, the mixed batch, and the copy-name rule;
- cancellation and partial-file cleanup decisions;
- server command handling and path denial;
- the input reducer and screen transitions;
- the stick step, list wrapping, the site-book window, and the dock entry;
- the three views, the right-pane switch, and the cross-view reload;
- the transfer slot, the local plan and rollback, and the handoff rings.

A test that only proves a function returns a constant is not a test. A hardware
run is the only evidence that promotes the project to `verified`.

### Errors and unverified platform behaviour

- Check every return value. Degrade, never crash.
- A value the platform cannot report renders `--`, never a guess or a zero.
- An adapter returns a plain error and the core maps it to a user message.
- Any claim about Vita behaviour that has not run on hardware carries a `[C]`
  comment naming the claim and the reason. Keep it in the adapter.

## Safety

1. **Never edit `ur0:tai/boot_config.txt`.** The app must deny writes, renames,
   and deletes to it, including through server mode.
2. **No kernel plugin.** Do not add a `.skprx`, a `*KERNEL` entry, or a boot
   component. v1 has no system-level surface.
3. **Server OFF by default.** Starting it is an explicit action. The ON state,
   the `ACCESS READ-WRITE` readout, and the client count stay visible. The SERVER
   warning panel is removed (D88); the README and project docs still state the
   anonymous exposure and the `ur0:tai/boot_config.txt` denial.
4. **Protected paths.** Volume roots, `ur0:data`, `ux0:data`, `imc0:data`,
   `ur0:tai`, and `ux0:tai` cannot be renamed, moved, or deleted. The server and
   the local manager may read and write inside the app data folder and the `tai`
   folders; `ur0:tai/boot_config.txt` stays denied for every role (D87). The
   local high-risk confirmation is retired; the red risk mark remains a
   warning. Every check uses the canonical path from D42, and a rename checks
   both operands.
5. **Never delete or recreate a system directory.** Every volume root —
   `ur0:`, `ux0:`, `uma0:`, `imc0:`, `gro0:`, `grw0:`, and `app0:` — and
   `ur0:data`, `ux0:data`, `imc0:data`, `ur0:tai`, and `ux0:tai` belong to the
   console. The app creates only its own data folder.
6. **Destructive actions confirm.** The confirmation names the items and says
   delete cannot be undone. Cancel changes nothing.
7. **No secrets in logs.** Passwords never enter the session log or an error
   message.
8. **GPLv3 boundary.** Reused VitaShell code keeps its notices and stays in this
   project. The COCKPIT-derived graphics files keep their MIT notice in
   `LICENSES/COCKPIT-MIT.txt`.

## Build and release

- Target: PS Vita 3.65 Enso, VitaSDK 2026.08, libvita2d.
- `./build.sh` builds one UNSAFE eboot and one VPK; `./tools/test/run.sh` runs
  the layering guard, the docs guard, and the host tests;
  `./tools/preview/run.sh` renders the screens on the host;
  `./send.sh <vita-ip>` uploads the current VPK. The app target links the real
  core, gfx, ui, app, and adapters with libvita2d and the SDK stubs the
  adapters call.
- `build.sh` runs `tools/check_worker_stack.py` against the linked ELF and fails
  before packaging when `handle_action` or the fixed worker chain exceeds its
  stack budget (D77). A stack overflow is a console run and a core dump to find,
  so the build refuses it on the host.
- Every build emits `vitaftpshell-v<version>-b<build>.vpk`.
- `send.sh` refuses an artifact whose build number does not match
  `BUILD_NUMBER`, so a failed build cannot upload the previous VPK.
- `BUILD_NUMBER` lives in the project root, never in `build/`, and every build
  increments it unless the source hash is unchanged. Release builds seed it in
  CI only, in the `999999 + GITHUB_RUN_NUMBER` range, and never write the result
  back (D139); `docs/RELEASING.md` is the procedure.
- `build.sh` prunes superseded VPKs; `build/` keeps exactly one artifact.
- **Known test flake:** `test_app_thread_xfer` can fail its STOR-capture
  assertions (`n == ...` or `memcmp(stored, ...)`) when the test reads the fake
  peer's capture before the peer thread appends the last bytes; it has appeared
  in the TSan step and in a full-suite run. It is a test-harness timing race,
  not a product failure. Re-run the failed job instead of debugging the
  product. The test now waits for the capture and the fake peer guards it with
  a mutex (`docs/FIXES.md` § Host test flake); re-run only if it still appears
  on an older commit.
- Keep the unstripped ELF for any build handed to hardware.
- A fixed filename is an exception recorded in `docs/DECISIONS.md`, never the
  default.
- Upload form: `ftp://<vita-ip>:1337/ux0:/data/` with VitaShell's server running.

## Documentation duties

- Update `PROJECTS.md` after every job. One row, one next action.
- Update the plan when behavior changes; do not leave the truth only in chat.
- Record every fixed defect in `docs/FIXES.md` with its build, evidence, and
  `HW`/`HOST`/`PENDING` status. The detailed evidence stays in
  `docs/VERIFICATION.md`.
- Put feature additions under `docs/features/` with a dated document.
- Put screen mockups and design notes under `docs/design/`.
- Add a numbered entry to `docs/DECISIONS.md` for every product or architecture
  decision that would surprise a future reader.
- Record Vita platform facts with their evidence and the `[V]`/`[C]`/`[L]` tag;
  do not present community lore as verified.
- Keep the doc map in `docs/README.md` current.

## Definition of done

A job is finished when:

- it matches the requirements plan, or the plan is updated with the change;
- host tests pass for policy and UI state;
- the build produces one uniquely named VPK;
- `PROJECTS.md` reflects the phase and next action;
- `docs/` reflects the change, including a decision when one was made;
- the fix is indexed in `docs/FIXES.md` with its hardware status;
- no new `[C]` claim escaped the adapter;
- the documentation gate and the workspace link and code-fence check report no
  issues;
- `verified` is not claimed without hardware evidence.

## What not to do

- Do not invent screen geometry outside `docs/DESIGN.md`.
- Do not add SFTP, FTPS, HTTP, WebDAV, or SMB in v1.
- Do not add a background transfer daemon or a boot-time server.
- Do not write to `ur0:tai/boot_config.txt`; the `tai` contents and the app data folder are writable by design (D87).
- Do not render a number the platform cannot report.
- Do not hide the server's ON state or its anonymous access.
- Do not remove the COCKPIT MIT notice from the derived graphics files.
- Do not promote the project to `verified` without a hardware run.
- Do not let a new finding live only in chat.

## Open decisions

None at the product or architecture level. The planning session resolved authid,
passive ports, threading, listing caps, the site and log formats, MLSD, the server
foundation, the local `tai` policy, and the five deferred product choices; the
answers are D30-D43 and the plan's KTDs; D44-D47 record the standalone
repository and the Phase 4 implementation shapes; D48-D52 record the Phase 5
composition, UI evidence, and safety backstops; D53-D63 record the Phase 6
all-drives root, always-on log, action feedback, IME sequence, worker stack,
the no-selection rule, the server address/free-space policy, the clipboard, the
destructive-confirmation rules, the FTP-client connect/PASV diagnostics, the
remote-pane session/action rules, and the remote refresh/name/upload/folder
rules; D85-D91 record the server sessions, access policy, warning removal, kept
download, owner metadata, and the SIZE upload fallback; D92-D94 record the
per-session data ports, the one-fact-one-home rule, and the documentation gate;
D95 records the one-pass verification sequencing; D96-D99 record the volume
scope, the right-pane view model, the same-folder prompt, and the `app0:` alias.
D100-D102 record the one folder job and the nine-row ledger, the verified move
and the `skipped.txt` report, and the per-folder read-only state with the
free-space preflight. D103 and D104 record the launcher mark and the LiveArea
composition with its boot frame. D105 records the reading face and the icon
set. D106-D112 record the remote clipboard: the origin-tagged set, COPY versus
MOVE, the download paste, the Copy/Move lifecycle, the session-owned clip, the
armed order, and the silent replace. D121 records the two-zone split, the
runtime per-string fallback, the band retirement, and the user-typed name
exception; D115 records the superseded one-size PVF face; D114 keeps its CJK
box and kept-name gates. D116-D120 record the preview card, the decode layer,
the payload lane, the random-access port member, and the remote preview lane.
D122 records the floating card shell and local archive extraction and ZIP
creation; D123 records the AES stop condition, the ZipCrypto read prompt, and
the refused AES creation and decryption. D124 records VPK installation; D125
records the model-gated drive list and supersedes D96/M24's old visibility rule;
D126 records the shared power hold; D127 records the shell-event setup that
makes the PS-button lock effective; D128 records the dedicated tick thread that
keeps the tick alive while the display-off main loop is stalled; D129 records
that the hardware power button remains the console's normal standby and is not
intercepted. D130-D137 record the text editor: the worker-owned document and
window lane, the editor job and reserve lane, the 6 KiB IME carriers, the
`.vtps.bkp` sidecar and private leaf, the save directions and metric, the ninth
screen and either-stick pan, the save/close/checkpoint and unconfirmed-save
rules, and the queued open/save cancel. D138 records the mid-save mutation
refusal and the generation-based save baseline that keeps unwritten edits
dirty. D139 records the CI-only release build-number namespace; D140-D153
record the UI polish; D154 records the PCH-1000 N/A leg for M24. The PVF,
preview, archive, install, drive, power, text-editor, and UI-polish console
rows passed in the 2026-12-10 console pass.

These remain open by design and belong to implementation, not to an agent's
judgment call:

- the exact listing-arena size, after a memory measurement on hardware;
- the reply-line cap, nominally 4096 bytes, against real servers;
- whether `sceIoRename` replaces an existing target; the adapter reports 0, so
  the aside fallback is always used (D48);
- the `FsEntry.mtime` unit (the server assumes Unix seconds); the adapter
  reports unknown and the UI renders `--` (D48);
- directory sync after a rename: `FsPort` has no call for it, so power-loss
  durability needs a port extension or a confirmed platform guarantee;
- the mksfoex flags this SDK build needs.

One verification-exit question is not an implementation call: M24's `imc0:` leg
is BLOCKED on a PCH-1000, and `verified` requires every row PASS, so v1 needs
either a PCH-2000 run or a decision that supersedes D95 for that leg.

## Directory map

```text
vitaFTPShell/
  AGENTS.md            this contract
  STRATEGY.md          product direction
  PROJECTS.md          project tracker
  README.md            project overview
  CMakeLists.txt       Vita toolchain, UNSAFE self, VPK
  BUILD_NUMBER         committed build identifier
  build.sh             hash-stamped build and one-artifact pruning
  send.sh              uploads the current VPK, refusing a stale number
  LICENSES/            third-party notices (COCKPIT, Spleen, Heroicons,
                       Bootstrap)
  .github/workflows/   host-test CI
  src/
    main.c             composition root; constructs adapters, starts the app
    core/              policy: parsers, path, store, log, queue, planner,
                       executor, archive plan, input/UI state, handoff,
                       file-icon mapping
    core/ftp/          passive FTP client and server state machines
    decode/            the codec layer: image/text decode, the archive reader,
                       and the ZIP writer; the only files that include a codec
                       header
    gfx/               theme, the stencil and Spleen faces, the icon masks,
                       draw primitives; draw.c owns vita2d
    ui/                the nine screens, the floating card, dock, legends,
                       shared parts, render
    app/               app frame loop, the one worker, and the heap archive jobs
    platform/          port headers and the eight psp2_* adapters
  sce_sys/             launcher icon, LiveArea art, and boot frame (D103, D104)
  tools/
    art/               launcher and LiveArea art generator (indexed PNG out)
    font/              the vendored Spleen BDF and its table generator
    icons/             the vendored icon SVGs, the project masks, and the
                       rasterise recipe
    check_worker_stack.py  linked-ELF worker stack budget check (build gate)
    test/run.sh        layering, power-init, and host test runner
    fake/              NetPort, FsPort, input, IME, clock, log, and FTP peers
    preview/           software vita2d shim and the 960x544 renderer (2x mode)
  build/               one VPK and the unstripped ELF; ignored
  docs/
    README.md          documentation map
    PROJECT.md         scope, non-goals, roadmap, failure policy
    ARCHITECTURE.md    layers, ports, allowed platform files
    DESIGN.md          the settled layout, states, and input
    DECISIONS.md       numbered decisions, D1-D166
    FIXES.md           chronological fix index with HW/HOST/PENDING status
    VERIFICATION.md    hardware matrix, build evidence, and the test record
    THIRD_PARTY.md     reused code, licenses, protocol references
    plans/             the v1 plan and the active implementation plans
    features/          future feature documents
    design/            the settled screen sheets and renders
```
