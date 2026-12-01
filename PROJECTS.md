# vitaFTPShell project tracker

The live state of this project. Update it after every job. A job is not finished
until the phase, the last job, and the next action reflect it.

Status values: `planning`, `building`, `built`, `verified`, `blocked`.

`built` means it compiles and packages. `verified` means it has run on the
target console with evidence. Host tests alone cannot promote it.

## Board

| Project | Status | Last job | Next | Notes |
|---|---|---|---|---|
| `vitaFTPShell` | `building` | 2026-12-01 — UI type/assets plan revised against the post-clipboard repo: units U1 through U10 reordered, M36-M38 assigned to the D95 freeze pass, the Spleen table isolated from the art generator, the trace face, workspace path fit, `.vftp.old` icon rule, and per-surface ledger added, and the D105 counts corrected to 18 marks and 9 characters/9 cells; no code, build, or matrix row changed. The remote clipboard remains the last code job (b87, host-tested). | Test the next build on the PCH-1000: the remote clipboard flow (M35) beside the folder copy and move, the report, read-only folders, the nine-row ledger, the phase counts, and the cancel terminal; record M28-M35, with the UI plan's M36-M38 joining the same freeze pass once U9 adds them | GPLv3. One UNSAFE eboot. b87 (303,202 bytes, SHA-256 `a7b25f4e…`) is the current host-tested artifact; the remote clipboard is host-only on `feat/remote-clipboard`, M28-M35 stay PENDING, and no console row is claimed. Two P2 review findings remain open (the folder-runtime extraction and the per-parent name index); `imc0:` is BLOCKED on the PCH-1000, so v1 cannot reach `verified` on this console without a PCH-2000 run or a superseding decision. D105/plan approved; revised 2026-12-01; its units are not started; the D105/live risk-doc corrections are U8; the freeze-pass rows M36-M38 are defined and PENDING. Public repo: https://github.com/ghostmeson/vitaftpshell |

## Phases

| Phase | State | Output |
|---|---|---|
| Strategy | done | `STRATEGY.md` |
| Requirements | done | `docs/plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md` |
| Visual design | done | `docs/design/` sheets and `docs/DESIGN.md` |
| Architecture and implementation plan | done | `docs/ARCHITECTURE.md`, the plan's Planning Contract and U1–U28 |
| 1. Build shape | done | Source tree, `build.sh`, one VPK, the layering guard |
| 2. Contracts, graphics, and shared policy | done | Ports, fakes, gfx, parsers, path table, store, log |
| 3. Protocol engines | done | Client and server machines against scripted peers |
| 4. Operations and state | done | Queue, planner, executor, reducer, handoff |
| 5. Screens and composition | done | Seven surfaces, adapters, runtime, host integration test |
| 6. Hardware verification | in progress | the code is host-complete through the cross-pane transfer and its review remediation; b77 is the latest hardware-observed build; the full 35-row matrix runs once on the code-freeze build (D95), and the UI plan's M36-M38 join it once U9 adds them |

## Current state

- **Design:** complete. The seven surfaces and their states are settled in
  `docs/design/`; `docs/DESIGN.md` carries the geometry, the input map, and the
  state rules.
- **Architecture:** settled. The plan holds the Key Technical Decisions, the
  thread and handoff model, the command table, the implementation units, and the
  six phases. `docs/ARCHITECTURE.md` is the module contract.
- **Build:** Phases 1-5 are done and Phase 6 is host-complete, including the
  cross-pane transfer and its review remediation. `./build.sh` emits one uniquely named VPK with
  the real app linked and keeps the unstripped ELF. `./tools/test/run.sh` runs
  the layering guard, the docs guard, and the host suites;
  `./tools/preview/run.sh` renders the settled screen states;
  `./tools/test/asan.sh` and `./tools/test/tsan.sh` cover the sanitizers.
  `./send.sh <vita-ip>` refuses an artifact whose build number does not match
  `BUILD_NUMBER`.
- **Product shape:** two live panes on the Vita — local files and a saved FTP
  site — with a site manager, transfer dock, local file manager, and an
  anonymous FTP server.
- **Fix history:** `docs/FIXES.md` is the chronological index of every
  Phase 5–6 defect, including the cross-pane review rows, its root cause, its
  evidence, and its `HW`/`HOST`/`PENDING` status. Read it before re-debugging a
  failure.
- **Primary user:** the anonymous-first collector pulling homebrew, patches, and
  media from public FTP sites without a PC.
- **Secondary user:** the Vita-as-a-drive user who serves the console's files to
  another machine.
- **v1 scope:** client, manager, and server; multi-select and local recursive
  folder operations; an anonymous server accepting up to four clients with one
  data transfer at a time; remote recursive transfer is built on the host, with its
  console rows PENDING (R22/R23, D100); saved sites with remembered passwords;
  plain passive FTP.
- **Not in v1:** SFTP, FTPS, HTTP, WebDAV, resume, sync, background transfers,
  more than one network transfer or more than one local job at a time, a
  credential vault.
- **License:** GPLv3 by choice, nothing vendored. COCKPIT-derived graphics keep
  their MIT notice.

## Risks

| Risk | Why it matters | Mitigation |
|---|---|---|
| Anonymous read-write server | Anyone on the LAN can change files while it is ON | Off by default, visible ON state, client count, and protected-path denial; system roots and `boot_config.txt` stay excluded (D87, D88) |
| Plaintext passwords | Saved credentials are readable on the card | Say so before the first save; never log them; no false claim of encryption |
| WiFi path evidence | b37 was reported hardware-tested, but the row-level connect/PASV/upload/download/timeout results are not transcribed | Record each observed result and the pulled logs in `docs/VERIFICATION.md` |
| Public FTP decline | The anonymous-first flow depends on public sites | Personal servers keep the product useful; no protocol widening in v1 |
| Controller-only UI | A dense two-pane manager can become unusable | Design phase goes screen by screen before implementation |
| GPLv3 boundary | Copyleft code and notices must stay intact | Keep the license and third-party notices; document provenance |

## Log

| Date | Job | Result |
|---|---|---|
| 2026-11-10 | Phase 6 — hardware bring-up and the file-manager slice (U14) | b16 installed after the indexed-PNG fix. b18 ran: drives, listings, and traversal worked; file actions, the server, and the client did not. Added the always-on structured log (D54) and `tools/logs/pull.sh`. Found and fixed three file-manager defects with host tests: the volume-root action lock that disabled every child row, a run that stayed on ACTIONS with no visible result, and a listing apply race that could erase a populated folder. D55. Build `vitaftpshell-v01.00-b19.vpk`. No M1–M8 row passed. |
| 2026-11-11 | Phase 6 — b18 log and crash evidence; IME fix (U14) | Analyzed the 724-line b18 log: five `open_ime` calls all ended `unavailable`, eight client failures were `stage=connect cls=network`, the server ran 32.6 s with no `server_client`, and the delete confirm was cancelled rather than run. The truncated 2,560-byte core still carried `THREAD_INFO`: `VFTPSHELL`, stop `0x30004`, PC `0x810485dc` in `libvita2d`. Followed the SDK IME sample: apputil init, concrete common-dialog language/enter values, forced English, `vita2d_common_dialog_update` every frame, a NONE grace, and `TextInputPort.last_error`. Added the raw `NetResult` to `connect_fail` and the address/port to `server_start`. D56. Build `vitaftpshell-v01.00-b20.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — b20 core and worker stack fix (U14) | The b20 IME fix opened the dialog and a rename reached the executor; the full core (160,672 B gzip, 5,071,200 B ELF) showed the worker thread `pthread` stop `0x30004` at `fsop_run+0x16`, called from `run_plan`. `fsop_run` reserved `0x4c54` on a `0x4d2c` stack because `run_copy_file`'s 8 KiB buffer was inlined. b21 gives the worker 128 KiB, marks `run_copy_file` noinline, uses 16-bit rollback indices, and cuts `fsop_run` to 5,476 B. D57. Build `vitaftpshell-v01.00-b21.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — no-selection actions (U14) | b21 ran on hardware: rename completed and the worker did not crash. The same run showed that with the cursor on `..` the ledger still targeted the current folder. Added `UiActions.has_selection`: no selection disables copy/move/upload/download/rename/delete with `NO SELECTION`; NEW FOLDER remains and creates in the current folder. Ledger band, target panel, and dock show the state. D58. Host tests cover an empty folder and a no-selection new folder. Build `vitaftpshell-v01.00-b22.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — server address and free-space fix (U14) | The b22 server panel advertised `192.29.168.192` for a console at `192.168.29.192`; `nc` and FileZilla timed out. `psp2_net.c` stored `inet_pton` network order in a host-order `NetAddress`; b23 applies `ntohl`. Matched ftpvitalib's 4 MiB net pool and 128 backlog. Restricted free space to one cached query per volume on `ux0:`; `ur0:`/`uma0:` now render `--`, after repeated devctl on subfolders preceded a memory-card warning. D59. Build `vitaftpshell-v01.00-b23.vpk`. No M1–M8 row passed. FTP works on hardware after b23. |
| 2026-11-12 | Phase 6 — clipboard copy/move and destructive DELETE audit (U14) | COPY/MOVE no longer target the current folder; they freeze the marks on a 64-path clipboard and PASTE runs into the folder the user navigated to. CLEAR discards; same-folder MOVE is disabled. DELETE now prunes removed marks against the listing, shows full source paths, uses one high-risk delete confirmation with the item list, refuses `boot_config.txt` before the dialog, and renders `DELETE` in the dock. VitaShell's copy-list/paste and device-entry patterns were the reference. D60/D61. Build `vitaftpshell-v01.00-b24.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — worker-confirm deferral (U14) | A worker confirmation arriving while a local confirm or IME was open was taken and dropped as `CONFIRM BUSY`, leaving the worker pending and all later actions frozen. The app now leaves the handoff confirm latched until the screen is free and the IME is inactive, then feeds it. Build `vitaftpshell-v01.00-b25.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — FTP-client connect diagnostics (U14) | `ftp.gnu.org:21` works from the Mac (220/230); the b18 Vita failed at the old 3 s connect deadline with no IP or raw result. b26 uses 12 s connect / 5 s greeting / 25 s session, logs the resolved IPv4 and `NetResult`, falls back to `gethostbyname` on a zero resolver result, and shows `CONNECTING` in SITES and the remote pane. D62. Build `vitaftpshell-v01.00-b26.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — CONNECTING lifecycle (U14) | b27 clears the CONNECTING state on a remote error or a failed site event, not on an unrelated successful site-book save, so a failed connect cannot leave the UI saying CONNECTING forever. Build `vitaftpshell-v01.00-b27.vpk`. No M1–M8 row passed. |
| 2026-11-12 | Phase 6 — PASV data connection fix (U14) | The b27 localhost log showed control/login working, then `connect_fail stage=data cls=server`: the server advertised its LAN address, the client's control peer was `127.0.0.1`, and the PASV host mismatch was refused. b28 uses the control peer's address with the reply port, which is FTP-bounce safe and fixes localhost/NAT/round-robin servers; first-listing/command/data windows widened and the data `NetResult` logged. D63. Build `vitaftpshell-v01.00-b28.vpk`. No M1–M8 row passed. |
| 2026-11-13 | Phase 6 — remote pane (U14) | Fixed the remote pane end to end. A CWD completion fired `OPERATION_DONE` while the client slot was held, so the immediate list returned `BUSY` and the pane stuck on `READING`; the worker now defers the refresh to the next step and a remote error clears `READING`. Remote NEW FOLDER/RENAME/DELETE were routed into the local `FsPort` planner and failed as `INVALID PATH`; they now use `ftp_client_mkdir/rename/delete/rmdir` through a worker queue, and a directory delete uses RMD. The remote ledger adds DISCONNECT, a site selection tears down the old session, a 20 s NOOP with a 5 s deadline detects a dead server, the site identity clears on loss, remote marks prune with a remote parent helper, and multi-mark DOWNLOAD/UPLOAD covers every mark. D64. Twenty host suites pass; preview 36 states. Build `vitaftpshell-v01.00-b32.vpk`. No M1–M8 row passed. |
| 2026-11-13 | Phase 6 — remote pane, second pass (U14) | Added the R21 REFRESH action; flagged unsafe remote names (`/`, `\`, `:`, empty, `.`/`..`) with the risk diamond and refused DOWNLOAD/RENAME/DELETE before a local path; carried the listing size through the transfer so the dock shows a download total before the first byte; added the client MLST op and a worker upload preflight with OVERWRITE ALL / SKIP EXISTING / CANCEL; fixed a latent client bug where a listing after a transfer sent the previous `STOR`/`RETR`; CANCEL at a batch conflict now clears the batch. R22/R23 recursion is deferred by the user's choice and a folder source is refused with `FOLDER NOT SUPPORTED`. D65. Twenty host suites pass; preview 36 states. Build `vitaftpshell-v01.00-b36.vpk`. No M1–M8 row passed. |
| 2026-11-13 | Phase 6 — review pass (U14) | Closed the independent review: `pump_queue` iterates instead of recursing (the 64-item SKIP stack overflow); one `reset_remote_session` clears the queue, batch counters, overwrite latch, remote actions, and upload preflight on DISCONNECT, CONNECT, and loss; a 2000-row cap is a truncated success and the `FIRST 2000` flag is applied with its rows; DOWNLOAD at ALL DRIVES reaches the `ux0:data` fallback; a high-risk delete keeps the boot warning; `ftp_client_mlst` reports a lost control write. Added listing-cap, download-conflict, upload-preflight (unsupported/directory/failure), high-risk-warning, ALL DRIVES download, PASV target, MLST send-failure, and stronger CANCEL tests. Updated the plan (R2, R19, R21-R23, R26, R36, R41, M1) and added D66. Nineteen suites pass, zero warnings, ASan/UBSan clean. Build `vitaftpshell-v01.00-b37.vpk`. No M1–M8 row passed. |
| 2026-11-13 | Phase 6 — b37 hardware run (U14) | The operator reported the b37 VPK installed and exercised on the console. The b37 fix rows moved from `HOST` to `HW` in `docs/FIXES.md`; row-level M1–M8 observations are still to be transcribed. No log was pulled with the report. The project remains `building`. |
| 2026-11-13 | Phase 6 — remote volume-root fix (U14) | b38 fixes the b37 regression where the remote pane could not enter its own server's `UX0:`, `UR0:`, or `UMA0:` roots. The unsafe-name guard refused Cross on every row containing `:`, including directories; navigation builds no local path. A directory row now opens, while files still refuse `UNSAFE NAME` and Square still refuses marking. Added reducer and integration `test_remote_volume_root_open`; both were red before the fix. D67. Build `vitaftpshell-v01.00-b38.vpk`; not hardware-tested yet. |
| 2026-11-13 | Phase 6 — visible action errors (U14) | b39 makes a refused or failed action visible in the pane. The error is drawn in the pane band in place of the path, in yellow, and clears on the next workspace key or a successful listing; worker errors (refused CWD, server reply) use the same field. The unsafe refusal and folder-transfer refusal set it explicitly. D68. Build `vitaftpshell-v01.00-b39.vpk`; not hardware-tested yet. |
| 2026-11-14 | Phase 6 — b40 correction pass (U18–U24) | Cursor COPY/MOVE, one batch terminal with past-tense dock words, one conflict prompt per batch, full local cancel, the cyan cursor slab, the active-pane glow, and red failures. `vitaftpshell-v01.00-b40.vpk`; not hardware-tested yet. |
| 2026-11-14 | Phase 6 — b40 crash pass (b43) | Diagnosed four b40 core dumps as worker stack overflow (`Path[64]` in `handle_action` plus a recursive batch call; 158,472 of 128 KiB). Moved big arrays to the Worker, advanced batches from `worker_step`, raised the stack to 192 KiB, added the build-time frame check, made a refused sync a recorded hint, counted refused batch items, and read `FAILED` on a total failure. `vitaftpshell-v01.00-b43.vpk`; hardware-tested (operator report): copy, paste, new folder, rename, and download work, dock words green. |
| 2026-11-14 | Phase 6 — parallel lanes (b49) | Implemented U25–U27: resumable executor and worker interleave; canonical-path reservations with WAIT/SKIP/CANCEL, network claims, and server 450/disarm; two-lane dock with a local badge and KEEP/CANCEL NETWORK/CANCEL LOCAL. `vitaftpshell-v01.00-b49.vpk`; host-tested, M12 pending. |
| 2026-11-15 | Phase 6 — review remediation (b55) | Planned and landed U1 through U12 of the b49 review remediation plan: one failed terminal for a local open failure, the local lane beside the network lane with WAIT on either, prompt identity, the UI dispatch off the stack (80 B), budgeted transfer pumps, the server accept/reply/idle bounds, the single sidecar owner, dead-surface cleanup, the docs truth pass, and the threaded app test plus ASan script. `vitaftpshell-v01.00-b55.vpk`; the full matrix pending. |
| 2026-11-15 | Launcher icon (b56) | Replaced the placeholder icon with the settled centred two-arrow mark: true black field, yellow network arrow over cyan local arrow, mask-safe 70×60 box, indexed 8-bit for the installer guard (D84). `vitaftpshell-v01.00-b56.vpk`; code unchanged from b55, the full matrix pending. |
| 2026-11-15 | Server upload defect (b57) | The b56 console pass found that the anonymous FTP server will not accept an upload: FileZilla queues the file and fails, while listings, MKD, rename, and delete work; the app's client to localhost fails the same way. Added a protocol trace (`FTPC`/`FTPR`/`FTPD`, PASS masked) to the session log and a server test for it. `vitaftpshell-v01.00-b57.vpk`; root cause pending the console log. |
| 2026-11-15 | Server upload fix (b58) | The b57 trace showed the app's own client's `transfer_start` → `PASV` → `450 Transfer in progress`: the worker's legacy global server-busy flag refused every server data command whenever the network lane was active, so the client deadlocked against its own server and unrelated PC paths were refused too. Removed `ftp_server_set_external_busy`; the path guard is the only cross-lane exclusion (D85). `vitaftpshell-v01.00-b58.vpk`; hardware retry pending. |
| 2026-11-15 | Four-client server (b60) | FileZilla's second control connection was refused by the one-client rule. Refactored the server to four sessions with per-session login, cwd, line reader, reply buffer, idle timer, and rename state; one data transfer owns the PASV/data port at a time; a fifth connection gets 450 (D86); fixed the guard HOLD order. `vitaftpshell-v01.00-b60.vpk`; console: FileZilla two sessions, upload/download 226, app-local all volumes. |
| 2026-11-15 | Access policy (b61) | D87 removed the local high-risk confirmation and the server's app-data/`tai` denials. The server may read/write its data folder and `tai`; `ur0:tai/boot_config.txt` and system roots remain hard-denied; ordinary delete confirmation stays. `vitaftpshell-v01.00-b61.vpk`; console retry pending. |
| 2026-11-15 | Warning trim (b62) | Removed the separate app-data/`tai` lines from the SERVER warning; the general anonymous read-write line and `boot_config.txt` denial remain. `vitaftpshell-v01.00-b62.vpk`; hardware retry pending. |
| 2026-11-15 | Warning panel removed (b63) | Removed the SERVER warning region; the client panel takes 582,76,360×352, while STATUS keeps ACCESS READ-WRITE, ON/OFF, and the client count (D88). `vitaftpshell-v01.00-b63.vpk`; hardware retry pending. |
| 2026-11-16 | Residual sweep (b72) | Closed the non-hardware open issues: app listing-slot hold and reconnect tests, dropped-PASS and ACTIVE owner-RETR tests, truthful cancel/FEAT wording, PASV address refresh, per-lane cancel slots, `ASIDE` debris and aside notice, dead queue latches removed, shared confirm resolver, TSan app run, and the SIZE upload fallback (D91). Twenty-one host suites, ASan/UBSan, TSan, preview 40, zero warnings. `vitaftpshell-v01.00-b72.vpk`; console run pending. |
| 2026-11-17 | Phase 6 — b77 hardware pass (U14) | The operator installed b77 on a PCH-1000 and exercised the local workspace and the network roles: copy, paste, new folder, rename, and delete across both local panes; the remote client and the server; the ACTIONS menu; the local/remote switch preserving state; the SITES connect return; and the stick with workspace wrap. M25, M26, and M27 move to PART. No crash dump reported. `vitaftpshell-v01.00-b77.vpk`. |
| 2026-11-17 | Phase 6 — cross-pane folder transfer (b82, host) | Implemented R22/R23: the walk-first recursive plan, the verified move, `skipped.txt`, the per-folder read-only state, and the eight-row remote ledger (D100-D102). Twenty-four host suites, ASan, TSan, the docs gate, and preview pass. `vitaftpshell-v01.00-b82.vpk`; M28-M32 PENDING. |
| 2026-11-17 | Launcher and LiveArea art (b83) | Replaced D84's two-arrow mark with the file-stack icon: three chamfered sheets, cyan front document with `VTPS` vertical in the 5×7 face and four ruled lines, 83×83 centred and mask-safe (D103). Replaced the placeholder LiveArea with composition A — wordmark, descriptor, two ledgers with a cyan cursor row, `UX0: UR0: UMA0:` and `READ-WRITE` above the gate — and added the missing `pic0` boot frame and a gate thumbnail (D104). New `tools/art/build_launcher_art.py` generates all four as indexed 8-bit PNGs; `pic0.png` joins the VPK and the asset guard. `vitaftpshell-v01.00-b83.vpk`; the launcher and LiveArea rows are PENDING on console. |
| 2026-11-17 | Phase 6 — cross-pane review fixes (b85, host) | Applied the code review's 16 correctness, data-safety, and gate findings: report sidecar ownership, queued-action admission, delete-index ordering, zero-byte STOR cleanup, cause classes, verified-move report rows, phase counts, cancel and partial terminals, case-folded conflict scan, capped-scan stop, the stack gate's real chain, and cdir-only perm facts. Merged to `main` as `9236f0e`. Twenty-four host suites, ASan, and TSan pass. `vitaftpshell-v01.00-b85.vpk`; M28-M32 PENDING. |
| 2026-11-18 | Docs truth pass | Recorded b85 as the current artifact and refreshed every document that named a stale fact: the shared status block, the phase table, the traceability citations, the repo map, and this log; named `9236f0e` as the review fixes' home after the feature branch was deleted; and added the M24 `imc0:` exit question to the evidence page. The docs gate and host suites pass; no matrix row changed. |
| 2026-11-18 | README rewrite | Rebuilt the front page around the full product: role-by-role features for the client, local manager, cross-pane folder jobs, server, interface, and reliability; a screenshot gallery and controller map; build and first-run steps; the host-check surface; the architecture; and the honest limits. The shared status block is unchanged and still records `building`, b85 stays the host-tested artifact, and no matrix row changed. The docs gate and 24 host suites pass. |
| 2026-11-18 | UI type and assets plan (D105) | Landed the approved plan and decision for the Spleen 6×12 reading face at 1.5, the 19-mask icon set (14 Heroicons, Bootstrap card/SSD, drawn gamepad/disc/cartridge), three storage classes, a red risk diamond, and the square batch mark. No code, no asset, and no matrix row changed; the plan's units are the implementation. The docs gate and host suites pass. |
| 2026-11-18 | UI type and assets plan review | Ran ce-doc-review with coherence, feasibility, design-lens, and scope-guardian. Applied 10 fixes: the reading-face surfaces and deferred list, the console mounts, the docs/red-risk pass, the icon mapping, the Spleen metrics and width, the gates, the build check, the fallback reference, the absent-mark count, and the truncation function. Two residuals: the unbuilt Spleen 5x8 fallback and the host-only imc0 row. No code, build, or asset changed; b85 remains the host-tested artifact. The docs gate, host suites, and the link check pass. |
| 2026-12-01 | Remote clipboard (b86, host) | COPY on the FTP pane arms the shared clipboard with each entry's type and size; PASTE in either local view downloads the set, a folder recursing and merging. The remote pane refuses with `SAME SERVER`, a remote clip dies with its session, a COPY set survives its paste, and the worker derives direction from the command. D106-D112, the DESIGN ledger, R74, the feature note, and matrix row M35 landed. Twenty-four host suites, ASan, the docs gate, preview 43, and the stack gate pass. `vitaftpshell-v01.00-b87.vpk`; M28-M35 PENDING. |
| 2026-12-01 | UI type and assets plan reassessment | Rechecked the approved plan against b87 and the post-clipboard tree. Reordered units U1 through U10 and folded UTF-8 into the face API; assigned M36-M38 to the D95 freeze pass; isolated the Spleen table in `font_spleen.c`; added the trace face, the workspace path fit, the `.vftp.old` icon rule, and the per-surface ledger; corrected the D105 counts to 18 marks and 9 characters/9 cells; and scoped the live-doc corrections (the yellow risk references, DESIGN's path line and site-name line, the pending note, THIRD_PARTY's "Nothing is vendored", ARCHITECTURE's gfx row, and the FIXES b85/D104 lines). The board's 34-row count is corrected to 35 here; U9 takes it to 38. No code, build, asset, or matrix row changed; the docs gate and host suites pass. |

## Links

- Product direction: `STRATEGY.md`
- v1 requirements: `docs/plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md`
- Documentation map: `docs/README.md`
- Third-party code and licenses: `docs/THIRD_PARTY.md`
- Project contract: `AGENTS.md`
- Public repository: https://github.com/ghostmeson/vitaftpshell
