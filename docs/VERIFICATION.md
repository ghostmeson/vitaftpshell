# Verification

**Build:** vitaftpshell-v01.01-b142.vpk (packaged 2026-12-10)
**SHA-256:** 0fa52a3e813ef896173f502813e0c4855528a125b51f57595979f6acdda4dfb5
**ELF:** build/vitaftpshell, 3,240,160 bytes
**Commit:** the U13 tree on `fix/ux-bugs-followup` (the handoff commit)
**Console:** PS Vita 3.65 Enso (PCH-1000); the system version string may read 3.74 (spoofed)
**Date:** 2026-12-10
**Status:** `verified` for the 87-row functional matrix (D95, D154) and for the
b136 UI regression fix row M88 (operator report, 2026-12-10, PCH-1000). The
b142 handoff (the review-hardened UX and bug pass plus U13's folder-scoped
marks) is host-complete; its console rows are PENDING. The v0.1.0 release is a
CI rebuild of the b135 application source; the
v0.1.1
release is the b136 fix release; the v0.2.0 release is a CI rebuild of the
b142 source, with its console rows PENDING. AES password
creation and AES decryption are refused on the current VitaSDK libarchive;
ZipCrypto reading is the password path.

## UX and bug pass (b141, host)

**Build:** `vitaftpshell-v01.01-b141.vpk` (1,686,047 bytes; SHA-256
`19c1e154e64e2e7372bff297dbd44cb0c8ac40bc8a648de3d8aaa7d4d631f917`)
**ELF:** `build/vitaftpshell`, 3,240,160 bytes
**Source:** the review-hardened U12 tree on `fix/ux-bugs-followup`
(D165)
**Host:** `./tools/test/run.sh` passes; ASan and TSan pass; the 94-state
preview renders; the docs gate passes; `./build.sh` emits one b141 VPK.
The review-hardened suites add the paste-terminal marks, ledger keep, three
focus states, exact-pair negatives, plain-rename 550, directory target, aside
rollback, reply-code reset, existing probe, refused DELE, unknown-STAT save,
and `.vtps.old` debris cases.
**Stack gate:** handle_action 9,848 B, fixed chain 55,616 B, scan 1,188 B,
UI 80 B, all inside budget.
**Console:** PENDING. The operator's pass records the cleared marks and
clipboard, the restored cursor, the one-line preview, the `△ COMMANDS` hint,
the saved remote file, the symlink preview, the new file, `READ ONLY` on a
read-only host, and the bind-failure line.
**Test note:** one full-suite run before the final gate hit a transient
`test_app_thread_xfer` STOR-byte assertion (the peer thread's capture was read
before the append); two subsequent full runs and both sanitizer runs passed.
The harness timing race is a follow-up, not a product failure.

## Marks clear on navigation (b142, host)

**Build:** `vitaftpshell-v01.01-b142.vpk` (1,686,090 bytes; SHA-256
`0fa52a3e813ef896173f502813e0c4855528a125b51f57595979f6acdda4dfb5`)
**ELF:** `build/vitaftpshell`, 3,240,160 bytes
**Source:** the U13 tree on `fix/ux-bugs-followup` (D166)
**Host:** `./tools/test/run.sh` passes; ASan and TSan pass; the 94-state
preview renders; the docs gate passes; `./build.sh` emits one b142 VPK.
The mark tests assert a local and a remote navigation clear, a same-folder
reload keep, the L/R keep, the right-pane switch keep, and the volume change.
**Known test flake:** the threaded transfer STOR-capture assertions could fail
when the test read the fake peer's capture before the peer thread appended the
last bytes; the harness fix (capture mutex plus `wait_stor_bytes`) is in
`FIXES.md` § Host test flake. It is not a product failure.
**Stack gate:** handle_action 9,848 B, fixed chain 55,616 B, scan 1,188 B,
UI 80 B, all inside budget.
**Console:** PENDING. The operator's pass records that a marked set clears when
the pane enters another folder, a same-folder refresh keeps it, L/R and the
view switch keep it, and the clipboard still crosses the folder change,
alongside the b141 rows.

## D95 console pass (b135, PCH-1000)

**Date:** 2026-12-10
**Build:** `vitaftpshell-v01.00-b135.vpk` (1,675,946 bytes; SHA-256
`91c91e23442020ef121ff466b946f881b899b822b1152c7edaf3684219310cde`)
**Commit:** `5a562f4` (the UI-polish review-fix head, merged as `10fbe33`)
**Console:** PS Vita 3.65 Enso, PCH-1000; the system version string may read 3.74
(spoofed).

**Result:** the operator reports the full D95 matrix passed: 87 of 87 rows, with
no PENDING and no PART. The seven former PART rows name the conditions the pass
completed: M5's three-volume FileZilla browse and rename/delete; M10's
copy/paste and dock-word cases; M13's every-volume-pair crash pass and the
`sync skipped` log; M14's external login-site upload; M25's switch-state and
cross-pane rules; M26's failure classes and post-leave return; and M27's stick
cadence, wrap, dock focus, and site-book window.

The evidence class is the operator report; no console log is transcribed here,
and no numeric reading is invented. Where a row asks for a recorded
measurement, the row records the operator's pass and leaves the number to the
console session. M24's `imc0:` leg is N/A on the PCH-1000 under D154.

The release asset is a CI build of the same application source (`src/` is
unchanged between `5a562f4` and the tagged `main`); the release build number is
in the CI range, so the asset is a rebuild, not the b135 file.

## v0.1.0 release (2026-12-10)

**Tag:** `v0.1.0`
**Commit:** `b21955c` on `main`
**Workflow:** release run `48475085911` (tag push) — host gate, build, and
publish all succeeded. The build-only run `48471855527` proved the path first
and produced `vitaftpshell-v01.00-b1000004.vpk` as a run artifact with no
release.
**Release:** https://github.com/ghostmeson/vitaftpshell/releases/tag/v0.1.0
(published, not a draft)
**Asset:** `vitaftpshell-v01.00-b1000005.vpk` (1,714,991 bytes)
**SHA-256:** `51414570cb981d140dad00aa7e321b48fe579b4a1eb03ae9f41adbfbbcd78633`
**Result:** exactly one `.vpk` asset. The notes name the b135 console pass, the
feature set, the Unsafe Homebrew requirement, and the PCH-2000 `imc0:`
follow-up.
**Scope:** the asset is a CI rebuild of the same application source as the b135
pass (`src/` is unchanged), built in the pinned image with
`-Wl,--allow-multiple-definition` for the image's duplicate zlib `z_errmsg`.
The b135 VPK remains the tested artifact; the release asset is not
byte-identical.

## UI regression fix (b136, console)

**Date:** 2026-12-10
**Build:** `vitaftpshell-v01.00-b136.vpk` (1,675,920 bytes; SHA-256
`9222ce1d73ec08f43793bcc0fb2f9f5603ee689c123321a90d60090fc75f75aa`)
**ELF:** `build/vitaftpshell`, 3,228,620 bytes
**Commit:** `2ab0334` on `fix/ui-polish-regressions` (U1 through U7; the U8
docs commit follows)
**Scope:** the eight-unit 2026-12-10 UI regression plan (D155): the alpha-blended
mask quads and the shim's ONE/ONE model, the one-stroke active pane, the
cursor-row Cross verb, the server port focus and attached address, the singular
confirm count, the grammatical COPY/MOVE consequence, and the SITES, card LOGIN,
editor, and server fits.

**Result:** the host gates pass: `./tools/test/run.sh` (layering, docs,
text-size, UI-semantics, worker-stack, and every host suite), `./tools/test/asan.sh`,
`./tools/test/tsan.sh`, `./tools/preview/run.sh` (95 states), and
`python3 tools/check_docs.py --root .`. The new tests are red on the pre-fix
code: the gray-field and additive-model cases (`test_draw_masks`), the
band/wordmark pixels and one-stroke column (`test_render_workspace`), the
reducer-driven port focus and address (`test_render_screens`), the singular
count, the consequence wrap, and the long-value fits. `./build.sh` emits b136;
the stack gate reports 61,092 B; the font link has PVF and no PGF or Spleen.

**Console:** PASS. The operator flashed b136 on a PCH-1000 on 2026-12-10 and
reports every matrix row, including M88, passed as specified: the wordmark pool,
band strips, active-pane bloom, editor focus, and missing-mask fallback show the
host falloff rather than solid quads; the active pane has one 1 px stroke; the
legend and dock read `X OPEN` or `X INSTALL` by row; the server port focus shows
the 2 px bar and 4% wash with `EDIT PORT` / `X TO EDIT PORT`; a one-item confirm
reads `1 ITEM`; the local COPY/MOVE consequence is grammatical; and the STATUS
and LISTEN addresses read one `host:port`. The after-state photos are not
attached to this record; the evidence is the operator report. The b135 M9 PASS
covers the old pixels (the doubled outline and the solid bloom) and does not
sign off the corrected emission; M88 does.

## Release v0.1.1 (CI, 2026-12-10)

**Tag:** `v0.1.1` at `1d60c02` (the release-prep commit; `src/` is identical to
`7fae3fa`, the b136 console-pass source).
**Asset:** `vitaftpshell-v01.01-b1000007.vpk` (1,714,985 bytes; SHA-256
`bf929d3238a1435185da254f41a5f1cc844f4f21697ccd123acfb5b7fad64eaa`)
**URL:** https://github.com/ghostmeson/vitaftpshell/releases/tag/v0.1.1

**Result:** the release workflow ran the host suites, the sanitizers, and the
preview, built in the pinned VitaSDK image under the CI build-number namespace,
and published exactly one VPK. The asset is a CI rebuild of the b136 fix
source; the b136 console pass (M88) is the hardware evidence, and the b135
87-row matrix remains the functional evidence. The app reports version 01.01.

## Release v0.2.0 (CI, 2026-12-10)

**Tag:** `v0.2.0` at `62e6414` (the merge commit; `src/` is the b142 source at
`3f64183`).
**Workflow:** release run `48602831305` (tag push) — host gate, build, and
publish all succeeded on attempt 2; attempt 1 failed on the known
`test_app_thread_xfer` STOR-capture harness race recorded in
[`FIXES.md`](FIXES.md). The build-only dry run `48597972424` proved the path
first.
**Asset:** `vitaftpshell-v02.00-b1000009.vpk` (1,722,425 bytes; SHA-256
`db6f5cbc27f90e73bccb4e509aa796cc08bcbbe242cac88afb1bbe7ed8fc21fe`)
**URL:** https://github.com/ghostmeson/vitaftpshell/releases/tag/v0.2.0

**Result:** the release workflow ran the host suites, the sanitizers, and the
preview, built in the pinned VitaSDK image under the CI build-number namespace,
and published exactly one VPK. The asset is a CI rebuild of the b142 source; the
UX and bug pass console rows are PENDING, and the release notes say so. The last
console-verified artifacts are b135 (the 87-row D95 matrix) and b136 (M88). The
app reports version 02.00.

## Text editor (b133, host)

**Date:** 2026-12-09
**Result:** the text editor is host-complete through U8. `./tools/test/run.sh`
passes, including `test_textbuf`, `test_editplan`, `test_input`, `test_ports`,
`test_handoff`, `test_reserve`, the reducer and render suites, and the local and
remote editor integration tests. `./tools/test/asan.sh` is clean; `./tools/test/tsan.sh`
reports the intentional ordering abort and the threaded app and transfer clean.
`./tools/preview/run.sh` renders 91 states, including the seven editor states.
`./build.sh` produces b133; the worker stack gate reports 61,092 B, inside the
192 KiB budget. The horizontal pan is bounded by the longest line and always
reversible (the reducer regression, the `textbuf_pan` unit test, and the 7,000-byte
line clamp). The independent `ce-code-review` pass (8 reviewers, full depth,
17 confirmed findings) is recorded in the run receipt; the P1 mid-save mutation,
the remote overwrite latch, the STAT ownership race, the reconnect temp cleanup,
and the `.vtps.part` listing hide are fixed in b132, and the remaining
consolidation and test findings are recorded in `FIXES.md`.
**Console:** none. M74-M87 are PENDING. The multiline/2,048-unit IME claim and the
16 MB heap measurement remain `[C]` and PENDING; the hardware pass is the only
promotion path.

## Power tick thread (b125, host)

**Date:** 2026-12-09
**Result:** the b124 console run showed that `sceShellUtilInitEvents(0)` and
the PS-button lock alone did not keep the console awake on a single power press;
the upload installed and ran, but the press still entered standby. The missing
init was a real defect (the lock was inert), but it was not the whole cause.

VitaShell's remaining power mechanism is its dedicated `power_tick_thread`
(`utils.c:128-144`): created at startup, it calls
`sceKernelPowerTick(DISABLE_AUTO_SUSPEND)` every ten seconds while its lock
count is positive, independently of the main loop. b124 renewed the tick from
`app_tick`, which can stall in `vita2d_end_drawing`'s default vblank wait once
the display turns off; the worker and server keep running, but the tick stops
and the console follows the sleep timer.

b125 moves the tick to an adapter-owned `sceKernelCreateThread` thread with the
VitaShell priority and stack. The PS-button lock and D127 setup remain; the
main-loop tick stays as a fallback; the worker writes `power hold on`/`off` to
the session log on every transition so the next console run records whether the
hold was active at the press. `./tools/test/run.sh`, `./tools/test/asan.sh`,
`./tools/test/tsan.sh`, `./tools/preview/run.sh`, and `./build.sh` (b125) pass.

**Console result:** b125 ran with `app_start ... build=125` and
`power hold on`; a manual power press still entered standby. The PS-button lock
and the auto-suspend tick are userland controls for the home-button and idle
paths, not the hardware power button. D129 accepts that behavior: the power
button is left to the console, M67/M68/M70 test the auto-suspend path with no
manual press, and no kernel-level standby hold is added.

## Power hold shell events (b124, host)

**Date:** 2026-12-09
**Result:** b123 took `sceShellUtilLock(PS_BTN)` in `psp2_power.c` without ever
calling `sceShellUtilInitEvents(0)`. The b123 ELF imports `sceShellUtilLock`,
`sceShellUtilUnlock`, and `sceKernelPowerTick` but not
`sceShellUtilInitEvents`; the lock return was discarded, so the failure was
silent. VitaShell (`init.c`), pkgi, h-encore, and Vita_plex all initialize the
shell events before their first lock. Without the setup the lock is inert, and
a short power press enters standby and suspends the whole process with the FTP
server and every job in it. The ten-second `DISABLE_AUTO_SUSPEND` tick only
cancels the idle timer.

The fix adds `PowerPort.init`, which calls `sceShellUtilInitEvents(0)` once;
`app_create` runs it before the worker thread starts and writes one session-log
line when it fails. The adapter never locks before the setup succeeds, checks
every lock/unlock return, and keeps the auto-suspend tick running when only the
button lock is unavailable. `tools/test/check_power_init.py` guards the source
sequence because the adapter cannot run in the host suites; `test_ports` covers
the init contract and the failed-init path, and `test_power_init_on_start`
covers the app's one-time call. `./tools/test/run.sh`, `./tools/test/asan.sh`,
and `./tools/test/tsan.sh` pass. The console rows M67, M68, and M70 remain
PENDING for the auto-suspend path (D95, D127). **Console result:** b124 ran on
the PCH-1000 and a single power press still entered standby, so the setup was
necessary but not sufficient; the b125 tick thread and D129 record the boundary.

## VitaShell parity: install, drives, and power (b123, host)

**Date:** 2026-12-09
**Result:** the host gates pass with the install, drive, and power work:
`./tools/test/run.sh` (layering, docs, text-size, semantic, link/fence,
stack self-test, and every host suite), the ASan and TSan runs, the 84-state
preview, and `./build.sh` (b121, one VPK, stack gate 24,048 B). The artifact is
1,633,871 bytes with SHA-256
`de33f517eda3b75a03df5561a1e4217a9e4df735427800a97e8f54d905757b78`. The new host coverage is `test_sfo`,
`test_install`, `test_pkg_header`, `test_app_thread_install`, the install card
and dock render cases, the 17-row drive list, the PCH-1000 absence case, the
read-only action gates, and the power hold/tick cases. The console rows
M57-M73 are PENDING: the promoter, savedata preservation, self-update survival,
the staging denial on a real server, the model-gated drive visibility, and the
screen-off auto-suspend hold are hardware facts. The manual power button is the
console's standby (D129), not a pending feature. No `verified` claim is made.
The VitaShell `head.bin` template and the asynchronous promoter are `[C]` claims
(D124, `THIRD_PARTY.md`).

## VitaShell parity code review (b123, host)

**Date:** 2026-12-09
**Result:** `ce-code-review` on `feat/vitashell-parity` against `main`
(97 files, 8,783 changed lines) returned **Ready with fixes**. The independent
correctness, security, reliability, and adversarial lenses ran on the local
tree; a prior five-lens simplification pass covered reuse, quality, efficiency,
test value, and comments. The cross-model peer did not run because this
OpenCode session's serving family is un-attestable, so the in-process
adversarial reviewer covered that lens.

The P1/P2 findings were fixed before the merge: the installed-SFO probe no
longer builds a path from an unvalidated `TITLE_ID`, the server target denial
and the local target reservation start with the extraction, a batch preflight
failure opens the refusal card instead of dropping the set, more than 32 marked
VPKs is refused, a refused card no longer overwrites an open confirm, a partial
batch reads as a yellow `INSTALLED` with its counts, the session log carries
the cause class, the space refusal names the sizes, a stored path over
`PATH_MAX_LEN` is clamped, a path deeper than the cleanup bound is refused, and
the PATH BUSY wait no longer holds the console. The one unapplied high-severity
finding is the synchronous card preflight: a very large VPK or a 32-package
batch can scan and hash for long enough to stall the server and network lanes,
and it has no cancel. That remains a follow-up; it is not a correctness or
data-loss defect.

The full gates pass on the reviewed tree: `./tools/test/run.sh`,
`./tools/test/asan.sh`, `./tools/test/tsan.sh`, the 84-state preview, the docs
gate, and `./build.sh` (b123, stack chain 36,320 B). M24/M36-M73 stay PENDING;
no `verified` claim is made.

## Archive extraction and ZIP creation (b115/b116, host)

**Date:** 2026-12-08
**Result:** 28 host suites pass, including `test_archive_plan`, `test_decode`,
`test_integration`, `test_report`, `test_uistate`, `test_input`,
`test_render_screens`, and `test_render_workspace`; the 84-state preview
renders the archive/confirm/password states; the docs, text-size,
UI-semantics, and worker-stack gates pass; the fixed chain measures 26,416 B
inside its 64 KiB budget; the VPK is 1,611,268 bytes and the unstripped ELF is
3,110,572 bytes. The twelve archive units are host-complete: the floating card
shell, the streaming reader, the ZIP writer, the archive policy, the local-lane
arbiter, extraction and creation jobs, the ACTIONS/card/dock wiring, and the
one-field ZipCrypto read prompt. AES password creation and AES decryption are
refused on the current VitaSDK libarchive (D123); the host AES writer/reader
tests pass, and the console AES rows are PENDING. The archive console rows
M45-M56 are PENDING; the project stays `building`, not `verified`.

**CI follow-up:** GitHub's Ubuntu libarchive invokes the writer's client close
and returns OK even when that close callback fails. `archive_writer_close`
remembered only that the sink had closed, not that it failed, so `test_decode`
observed success and CI failed on the first push. `6952336` remembers the
failed close; the suite passes on both hosts, and the b116 gate set above is
the result. The TSan ordering build also failed to link because its narrowed
source list omitted `archive_plan.c` and `fsop_plan.c`; both are added, and
`./tools/test/tsan.sh` passes all three checks. Ubuntu's LeakSanitizer then
reported the zlib deflate buffers that libarchive drops when a client write
fails during a ZIP entry; `tools/test/lsan.supp` suppresses that one library
frame, and `./tools/test/asan.sh` passes with leak detection otherwise intact.
The branch merged to `main` as `cba5eb3` (PR #6); the archive console rows
M45-M56 remain PENDING and no `verified` claim is made.

**Code review:** `ce-code-review` run `20261203-200028-80bb2c90` (full depth,
eight lenses) returned `Ready with fixes`. The 14 confirmed findings are
applied in `b207599`/b115: the P1 extraction pacing, the P2 data-loss overwrite
count and recovered-aside prompt, the stream-mode guard, the fast conflict
preflight, the ISO EXTRACT recognition, the password-footer enum, the shared
archive-name classifier and password-ladder helper, the dead slot-helper
removal, the stream test, and the M49/[C] records. Four findings were rejected
on inspection (#2/#6 file-size refactors, #12 root-only wrapper cleanup per R6,
#14 the target warning per DESIGN/R16). Three P3 items remain unapplied: #18 the
parent-directory wrapper cleanup edge, #19 the `UI_FIELD_ARCHIVE_PASSWORD` cast
sentinel, and #20 the password-bound static assert. The cross-model peer was not
run because the host serving family is un-attestable; the in-process adversarial
lens covered it, and no agreement promotion was claimed.

## Preview card (b110, host)

**Date:** 2026-12-03
**Result:** the 33 host suites pass, including `test_previewfmt`, `test_decode`,
`test_ports`, the expanded `test_uistate`, `test_render_screens`, and
`test_app_thread_xfer`; `tools/test/asan.sh` reports clean; `tools/test/tsan.sh`
is clean; the 68-state preview renders every card state plus the 47 existing
states; the worker stack gate reports `preview_pump` in the fixed chain at
41,020 B, all inside budget; the app links PVF and no PGF or Spleen; the VPK is
1,451,250 bytes. The formal `ce-code-review` receipt is complete (run
`20261203-000559-1328d147`, 26 confirmed and 1 rejected of 27 selected); the
confirmed fixes are in b110: the preview lane's two-writer lock, the local and
confirmed-remote image caps, package-card navigation, the refused-peek Cross,
the session-loss confirm, the remote archive spool cleanup, the archive text
cap, the bounded archive listing, the UTF-8 cap tail, the covered-pane skip,
and the AGENTS/FIXES/test corrections. Every preview console row is PENDING: M39-M44 record the image, text and
hex, folder peek, archive and package, remote gate and spool, and the card
input and refusal. The archive path still needs the two hardware `read_at`
probes in D119; the LZMA 7z row is unsupported on the VitaSDK build and the
host's valid-7z test is host-only.

## PVF type pass (b106, host, historical)

**Status:** historical; D121 superseded this pass.

**Date:** 2026-12-02
**Result:** the 25 host suites pass; `tools/test/asan.sh` reports clean; the
47-state preview renders through the Spleen stand-in at 18 px; the link gate
reports the app has PVF and no PGF or Spleen; the text-size guard passes; the
docs gate and the semantic pin pass. The VPK is 315,401 bytes. M36 and M38
remain PENDING: the console pass records the native raster, the ascent, the
loaded group, the CJK box count, the kept-name count, and the seven-surface
screenshot set.

## Type specimen (b101, hardware)

**Build:** `vitaftpshell-v01.00-b101.vpk` (319,522 bytes)
**SHA-256:** 5447b5a6cf58eeb4185d3ae36d4610fddaaeb1e0be30ad59e1b3bfa2ad8882c7
**Date:** 2026-12-02
**Result:** the operator compared three 1:1 bands on the PCH-1000 — PGF at its
native raster, PVF at 20 px, and PVF at 18 px — and chose the PVF 18 band, with
the full chrome. The specimen source was reverted; the b106 product build pruned the VPK. This settled the face and size for the requirements plan; it is
not a matrix row, and M36/M38 remain PENDING. The screenshot and the font-list
log were not returned, so the CJK line and the exact native metrics still need
the console pass.

This file is the U14 evidence record and the one home for the matrix. A row is
added or amended when the behavior it proves lands, and it names what the user
does and what pass means. A row is PASS only when the observed result matches
its pass condition and the evidence is recorded here; a row that cannot be run
is BLOCKED, never PASS. The matrix runs once on the v1 code-freeze build
(D95), and `verified` requires every row PASS.

## Two-zone UI type (b112, host)

**Date:** 2026-12-03
**Build:** `vitaftpshell-v01.00-b112.vpk`, 1,454,509 bytes, SHA-256
`a6b1c23a7eec949b80150da765a3bde19c89f1371475b7c18d640ad4733e8e6d`
**Commit:** `8e048dc` on `feat/two-zone-type`

**Scope:** the two-zone type pass in
[`plans/archive/2026-12-02-2132-feat-two-zone-type-plan.md`](plans/archive/2026-12-02-2132-feat-two-zone-type-plan.md).
D121 supersedes D115's one-size rule: the fixed chrome returns to the 5x7
stencil ladder, the panes, the card body, and user-typed names stay PVF 18,
runtime replies fall back per string, and the HERO inversion band retires. The
role table owns each face and size; `check_text_size.py` validates the table,
the `src/ui` call path, and the literal manifest. The one-size plan moved to
`plans/archive/`.

**Result:** 27 host suites pass, including `test_gfx`, `test_render_screens`,
and `test_render_workspace`; ASan and TSan are clean; the text-size guard, the semantic pin, the docs
gate, the link gate, and `./build.sh` pass, and the build emits the b112 VPK
with the unstripped ELF kept. The 69-state preview renders the two-zone chrome,
the card band/body split, the failure state, and the safe and unsafe runtime
replies. This is host evidence only. M36 and M38 remain PENDING for the D95
console pass.

## PGF UI type pass (b97, host, historical)

**Status:** historical; D115 and then D121 superseded this pass.

**Date:** 2026-12-02
**Build:** `vitaftpshell-v01.00-b97.vpk`, 315,439 bytes, SHA-256
`e82f50d98a9e6a701c749642a3ad15b5a84d1a424cc2de6fab76ee1c4df4cae1`

The app ELF defines `vita2d_load_default_pgf` and `vita2d_pgf_draw_text` and
does not define `FONT_SPLEEN_GLYPHS` or `font_spleen_lookup`; the host preview
binary defines the Spleen stand-in. The app links `ScePgf_stub` and `freetype`.
The role API, the font-failure gate, the 47-state preview, and the docs guard
pass on the host. The independent review's fixes also pass: both session paths
keep the readiness flag, every transfer and settings writer is gated, a refused
codepoint measures as its box, four-byte sequences are refused at the port, and
the fallback state renders stencil with the failure notice. The type rows
M36/M38 are redefined below and remain PENDING until the D95 pass. D114 fixes
the two coverage gates: M36 passes on drawn-or-boxed with a recorded box count,
and the kept-name count is recorded and may be below 35 when the value column
and both paths hold. The measurement sheet is
[`design/2026-12-02-pgf-type.md`](design/2026-12-02-pgf-type.md).

## UI type and assets (b91, host)

D113 superseded this pass; D115 and then D121 superseded b97. This section and
the b91 section below are historical.

**Date:** 2026-12-02
**Build:** `vitaftpshell-v01.00-b91.vpk`, 311,020 bytes, SHA-256
`43d50d26594ab25c992e0e41da6628dffe70da49685a6b556abb75322f0e44ce`

The reading face, the icon rail, and the red risk mark are linked into the
eboot (`FONT_SPLEEN_GLYPHS`, `font_spleen_lookup`, `MASKS`, and
`file_icon_draw` are present in the unstripped ELF). The VPK carries the seven
shipped files and no licence file; `LICENSES/` holds the COCKPIT, Spleen,
Heroicons, and Bootstrap notices, and `docs/THIRD_PARTY.md` names the three
vendored sets and their versions. The host gate passes 25 suites, the docs
guard, the semantic row check, the font drift and icon source checks, the art
guard, and the linked-ELF stack gate. The preview renders the three proof
states at 1x and 2x. M36-M38 are PENDING; no console row is claimed.

**Console observation (2026-12-02):** the user ran b91 on the PCH-1000 and
reported the Spleen 1.5 reading face as too small and visibly stepped at 1x.
This is an observation, not a PASS row; M36-M38 remain PENDING and the D95
pass has not run.

## Remote clipboard (b87, host)

**Date:** 2026-12-01
**Build:** `vitaftpshell-v01.00-b87.vpk`, 303,202 bytes, SHA-256
`a7b25f4ef7f40481ccf1352dfefc6484ca14519a3a2e5a07b3d1a4dd20e43079`
**Commit:** `9b17ab7` on `feat/remote-clipboard`

**Scope:** the remote clipboard planned in
`docs/plans/archive/2026-11-18-0745-feat-remote-clipboard-plan.md`. COPY arms the shared
clipboard from the FTP pane with each entry's frozen type and size; PASTE in a
local view downloads the set; the remote pane refuses with `SAME SERVER`; a
remote clip dies with its session; a COPY set survives its paste. D106-D112 hold
the rules.

**Result:** 24 host suites pass, `tools/test/asan.sh` reports clean, the docs
gate reports OK, the preview renders 43 states including
`actions-remote-armed`, and the stack gate measures `handle_action 36 B, fixed
chain 36,308 B, scan 1,188 B, UI 88 B, all inside budget`. This is host evidence
only.

**Matrix effect:** M31's COPY clause and M32's ledger are amended, M25's row
count is corrected, and M35 is added. **M35 and M28-M34 stay PENDING.** No
console run of b87 exists, so no row is advanced and the project stays
`building`.

## b77 hardware pass (PCH-1000)

**Date:** 2026-11-17
**Build:** `vitaftpshell-v01.00-b77.vpk`
**Console:** PCH-1000 (PHAT), 3.65 Enso
**Report:** the operator installed b77 and exercised the local workspace and the
network roles. The report, verbatim:

1. Copy paste new folder rename delete works across both local panes
2. Remote and server works flawlessly
3. Actions menu works as expected
4. Switching between local and remote works and also saves current states
5. Connecting to site closes the SITES properly and focuses on the remote connected pane

**Follow-up, same pass:** the operator reports the M27 stick and wrap work and
were tested.

This moves M25, M26, and M27 to PART. The two-pane file operations, the ACTIONS
menu, the switch with its state preserved, the SITES success return, and the
stick moving the selection with the workspace wrapping are observed on b77. The
rows stay PART because their remaining conditions are not in the report: marks
and a running transfer across a switch, the both-local UPLOAD refusal and its
hint, the exact-parent reload, and the vanished-folder fallback (M25); every
failure class and a connect the user left behind (M26); the deflection scale at
its edges, the dock entry when a lane is active or queued, the site-book wrap
and window reset, and clamping in ACTIONS, CONFIRM, and the editor (M27). M24
was not exercised and stays PENDING; `imc0:` stays BLOCKED on the PCH-1000. No
crash dump was reported, but M13 is not advanced because the cross-volume crash
pass was not run. The project stays `building`; `verified` still needs every row
PASS.

## Cross-pane review fixes (b85, host)

**Date:** 2026-11-17
**Build:** `vitaftpshell-v01.00-b85.vpk`, 303,055 bytes, SHA-256
`289e43950d3d045f5fcbde73965890c9bb27c04e2f0f4fa7247bef4f162b39b3`
**Commit:** `9236f0e` on `main`

**Scope:** the correctness, data-safety, and gate findings from the code review
of the cross-pane folder transfer (run 20261117-211726-a03f9813). The 13 rows
in `docs/FIXES.md` § Cross-pane review fixes carry the per-defect symptom, cause,
and test name; this section records the run.

**Result:** 24 host suites pass, `tools/test/asan.sh` and `tools/test/tsan.sh`
report clean, the docs gate reports OK, and the stack gate measures
`handle_action 36 B, fixed chain 36,308 B, scan 1,188 B, UI 88 B, all inside
budget`. This is host evidence only.

**Matrix effect:** none. **M28-M32 stay PENDING.** The reviewed code paths are
the ones those rows exercise, but no console run of b85 exists, so no row is
advanced and the project stays `building`.

## Residual open-issues sweep (b72, host)

**Date:** 2026-11-16
**Build:** `vitaftpshell-v01.00-b72.vpk`
**SHA-256:** `9bb0ae6c7109be44c75a1fc89c7119aef4fdb8e211ff46ae9211702e4316888f`
**Scope:** the non-hardware items left by the b66 review and the b63/b55
residual lists.

Host evidence: `test_app_listing_slot_held`, the extended
`test_download_final_reply_loses_queue`, `test_trace_drops_password`,
`test_owner_size_while_active`, the cancel/FEAT render and reducer cases,
`test_pasv_follows_link_address`, `test_cancel_slots` and
`test_two_cancel_presses`, `test_aside_debris_mark`/`test_aside_debris_row`,
`test_aside_cleanup_failure`/`test_local_rename_aside_notice`/
`test_aside_notice_done`, `test_xfer`, the confirm reducer cases,
`tools/test/tsan.sh`, and `test_size_stat`/`test_upload_preflight_size_fallback`/
`test_upload_preflight_size_folder`. D91 records the SIZE fallback. The fixed
data-port identity and the trailing-dot/space folding remain accepted residuals;
neither is a console PASS. No console row is claimed.

Review: `ce-code-review` (full, `mode:agent`, base `dd7aad3`, run
`20261116-002414-b4c0cc07`) returned `Ready with fixes`; its confirmed P1/P2
findings (stale upload verdict after a cancel, the TSan gate's vacuous skip, the
missing D91 entry, the folder destination on the SIZE path, the lane count, the
notice lifetime, and the header contract) were applied before this build.

## Open-issues pass (b68, host)

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b68.vpk`
**SHA-256:** `074a1421e345e4a3532a9bf58ab8a1ee26cbdc6fa7560e7926ba97cb9cd1e251`
**Scope:** the b66 review's deferred data-loss preflight, the sidecar rename
denial, the listing-slot lifetime, and the two missing tests.

Host evidence: `test_download_size_preflight` (a stale 100-byte hint replaced by
a 5-byte SIZE), `test_rename_sidecar_refused`, `test_listing_adopt`,
`test_owner_size_while_download`, and the corrected two-item
`test_download_final_reply_loses_queue`. The per-PASV data-port identity is a
recorded decision, not code. No console row is claimed.

## Review remediation (host pass)

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b66.vpk`
**SHA-256:** `a659db8a072f44133c61a0b2ed16b1db2ce711805abee810811c48485b623818`
**Scope:** the 29 actionable findings from the full review of `96e527a..8e16e72`,
minus the deferred `worker.c` split.

Review: `ce-code-review` (full, mode:agent) returned `Ready with fixes`; 18 findings
were confirmed and the P1 tree-hold, the kept-file relist, the zero-byte terminal,
the tab-separated PASS, and the dead accessor were fixed. Review #7 (SIZE
preflight), #11 (owner RETR test), and #13 (two-item queue test) were closed in
b67; #9 (backlog fake seam) remains open.

Host evidence: the layering guard, the asset guard, and twenty-one suites pass
(`./tools/test/run.sh`); the preview renders the kept-download state; the
sanitizer run is extended to every suite (U8). The defect tests are
`test_local_rename_conflict` (U1), `test_download_final_reply_missing` /
`_short` / `_loses_queue` and `test_upload_final_reply_missing` (U2),
`test_close_while_armed` / `test_owner_close_active_one_event` /
`test_foreign_abor_keeps_pasv` (U3), `test_owner_size_while_upload` (U4),
`test_reserve` and `test_path` (U5), and `test_client_event_pairs_session` plus
the badge render cases (U6). No console row is claimed; M1–M13 stay pending until
the build runs on hardware.

## b63 warning panel removal

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b63.vpk`
**SHA-256:** `21290957d30495c168ca186e533ab3f6bb5558d52769a90758432b7cd78e03fa`

D88 removes the SERVER warning region. The client panel takes the right column
at 582, 76, 360 × 352; the status panel keeps `ACCESS READ-WRITE`, the ON/OFF
state, and the client count, and the header repeats `SERVER ON n CLIENT(S)`.
The `boot_config.txt` denial and the overwrite behavior remain path/transfer
rules. `test_render_screens` and the preview cover the reflowed panel. Host
run only; b63 hardware retry pending.

## b62 warning trim

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b62.vpk`
**SHA-256:** `6cf2fdbdbc060f28c986594407f10ac58e957739999ee2c49e35fb9e15954ed5`

The SERVER warning no longer carries the separate `UX0:/DATA/VITAFTPSHELL IS
EXPOSED.` and `UR0:TAI AND UX0:TAI ARE WRITABLE.` lines. It keeps the yellow
anonymous read-write line, `UR0:TAI/BOOT_CONFIG.TXT IS DENIED.`, the overwrite
note, and the launch/stop lines. The D87 access policy is unchanged; only its
disclosure text changed. `test_render_screens` asserts the new six-line panel.
Host run only; b62 hardware retry pending.

## b61 unrestricted access

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b61.vpk`
**SHA-256:** `ecbfdf1451a06177a5f9087967238c139786efba6529f6f5f018112fa29d37e8`

D87 removes the local high-risk confirmation and opens the server's own data
folder and the `tai` folders. The server may read, write, create, rename, and
delete in `ux0:data/vitaFTPShell` and under `ur0:tai`/`ux0:tai`; the local manager
writes `tai` without the extra prompt. The hard denials remain:
`ur0:tai/boot_config.txt` for every role, and the volume roots, `ur0:data`,
`ux0:data`, `ur0:tai`, and `ux0:tai` themselves cannot be renamed, moved, or
deleted. The ordinary destructive confirmation stays. The SERVER warning now
says the app folder is exposed and `tai` is writable.

Host evidence: `test_path` (app data/tai reads and writes allowed, boot_config
denied, roots protected), `test_server` (tai upload/delete/mkdir/rename and app
data STOR/DELE pass; boot_config and roots still 550), `test_uistate` and
`test_integration` (ordinary delete confirmation, no high-risk prompt),
`test_client` (risk reported but no approval gate). ASan/UBSan clean. The b61
console retry is pending; M5 remains PART.

## b60 four-client server

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b60.vpk`
**SHA-256:** `91e1b8c45dd6c5f09b54cc4d77979d70d7ec9478a06bab5faff1f9e17cc2145a`

The b58 console run fixed the app-local transfer but FileZilla still received
`450 Busy` because it opens a separate control connection for transfers while
the app's remote pane held the one client slot. b60 accepts up to four control
sessions (`SERVER_MAX_CLIENTS`). Each session owns its login, current directory,
line reader, reply buffer, idle deadline, last command, and rename state. One
data transfer owns the single PASV/data port; a second session's `PASV` or data
command answers 450 `Another client is transferring`. Closing a non-owner does
not abort the owner's transfer. A fifth control connection gets `450 Busy`.

The refactor exposed a latent guard bug: `server_path_held` returned as soon as
the CHECK reported a free path, so it never called HOLD and no server transfer
ever held its path in the reservation table. b60 calls HOLD only after CHECK
passes, and a non-owner's failed probe no longer disarms the owner's data
connection.

Host evidence: `test_two_clients` (two logins, isolated PWD/CWD, sequential
listings, a second session's PASV refused during the first transfer, the STOR
path held against a non-owner's MLST, a non-owner close that leaves the
transfer running, and a new session after); `test_client_limit` (four accepted,
fifth refused, count drops on QUIT). ASan/UBSan clean, including the server
suite.

**Console result (b60):** FileZilla held two control sessions at once
(`server_client ... clients=2`), uploaded `vitaftpshell-v01.00-b60.vpk`
(265,539 bytes) with `FTPD STOR OPEN` and `COMMIT r=0` followed by 226,
uploaded `iconlayout.ini` (786 bytes) with 226, and downloaded `iconlayout.ini`
with 226. The app's own client transferred the same VPK between `ux0:`, `ur0:`,
and `uma0:` with 226. The capture is `logs/session-b60.log`. M5 is PART: the log
shows upload and download, but not every volume through FileZilla or a
FileZilla rename/delete.

## b58 server upload fix

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b58.vpk`
**SHA-256:** `6632615ccf83afcf4e206183a2fe8df6bf9fb055215abc92b430aa5540f0ecae`

The b57 session log from the console pinned the upload failure. The app's own
client started a download, then sent `PASV`, and the server answered:

```
120549  transfer_start  path=/UR0:/tai/boot_config.txt
120620  log             detail=FTPC PASV
120642  log             detail=FTPR 450 Transfer in progress.
120679  error           detail=server reply withheld
120698  transfer_fail   bytes=0
```

The worker set `ftp_server_set_external_busy` from the whole network lane
(`transfer_active || xfer_busy(&queue) || pending.valid`). The server refused
`PASV`, `STOR`, `RETR`, and every mutating command while any app transfer was
active, so the app's own client deadlocked against its own server, and a PC was
refused on unrelated paths. b58 removes the global flag and leaves the
path-scoped reservation guard as the only cross-lane exclusion (D85). A
same-path transfer still gets 450; an unrelated path does not.

**Console result (b58):** the app's own client uploaded
`vitaftpshell-v01.00-b58.vpk` to `ur0:` (STOR 263,206 bytes, `FTPD COMMIT r=0`,
226) and downloaded it (RETR, 226). Both directions pass. The self-connection
defect is fixed on hardware.

**FileZilla result (b58):** FileZilla reports `450 Busy` and disconnects. That
reply comes only from the control accept path when the server already has a
client. The same log shows the app's own remote pane connected from 84.8 s to
the end (the localhost test); FileZilla's earlier session had already closed at
64 s. FileZilla also opens a separate control connection per simultaneous
transfer. The server accepts one client at a time (D41). Retest with the app's
remote pane disconnected (SERVER shows `0 CLIENTS`) and FileZilla's maximum
simultaneous transfers set to 1. If it still gets `450 Busy`, FileZilla needs a
second control connection and the one-client scope has to be decided.

The b57 FileZilla session in the older log had no `STOR`; it failed while trying
to `CWD` into `ux0:data/vitaFTPShell`, which the server deliberately denies
because it is the app's own data folder. Upload to a normal folder (`ux0:data/rt`,
`uma0:`, and so on), not the app folder.

## b57 server upload trace

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b57.vpk`
**SHA-256:** `e51af216cc17c69a9252824f703b0fad91e192b3bb8742aafbdb3ae19817e398`

The FTP server now writes a protocol trace to `ux0:data/vitaFTPShell/session.log`:
`FTPC` is a received command (`PASS` is masked as `****`), `FTPR` is a reply,
and `FTPD` is a data milestone (control accept, data accept or foreign peer,
temp open, first read, commit, finish, close). The trace exists because the b56
console run showed that listings and directory operations work but an upload
never starts; the log has no server command trace yet. `test_server` asserts
the trace lines and that a password never appears.

The b56 icon rebuild below is unchanged; b57 adds only the trace and its test.
The upload row (M5) is the failing row. Collect the log after one failed upload.

## b56 icon rebuild

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b56.vpk`
**SHA-256:** `5f5fe87e5cd4d0328e552eb6ca55454d4383a18099d4c183a0800c79bc149be5`

The only change from b55 is `sce_sys/icon0.png`, the settled launcher icon (D84).
`tools/check_assets.sh` accepts the indexed 8-bit icon, and the packaged VPK
carries the same bytes as the source file. No code changed, so the b55 host run
below still applies and the M1-M13 matrix is unchanged.

## b55 host run (review remediation)

**Date:** 2026-11-15
**Build:** `vitaftpshell-v01.00-b55.vpk`
**SHA-256:** `84e5ed73a8a6d6be73973d544cb4f19dd1dfe401bd972892542821907e4d2349`

Twenty-one host suites pass with zero warnings and the preview renders 40
states. The threaded app test runs the real worker pthread, observes the first
listing through the handoff, and joins on quit. The ASan/UBSan build of the
integration suite and the threaded test is clean. A TSan run of the threaded
test reports a data race in the singleton fake clock, not in the app; the fakes
are not thread-safe, so TSan is not a gate until they are.
The stack gate reports `handle_action` 6,656 B, the fixed chain 21,628 B, the
folder-scan product 1,188 B, and the UI dispatch frame 80 B. The remediation plan's U1 through U10 work
adds the local-open failure and retry, two lanes with a held download, the
WAIT resume re-check, prompt identity, a 6 KiB tick, the foreign data peer and
its deadline, the 30 s idle close, the sidecar predicates and refusal, and the
rename ASK/SKIP plans.

M1-M13 on b55 remain `PENDING`; the project stays `building`.

## b49 host run (b41 parallel lanes)

**Date:** 2026-11-14
**Build:** `vitaftpshell-v01.00-b49.vpk`
**SHA-256:** `e2dabba0406d6cf314ff4150df4bb98ce0da8141f19e912a509467061eec43cb`

The U25-U27 stage is implemented and host-verified. Twenty suites pass with
zero warnings, the preview renders 39 states, the integration suite is clean
under ASan/UBSan, and the worker-stack gate reports `handle_action` 6,640 B and
a fixed chain of 20,452 B. New host coverage: stepped copy and mid-copy cancel;
the reservation predicate; the WAIT/SKIP/CANCEL prompt; a server `STOR` on a
held path answering 450, disarming PASV, and a sibling succeeding; the paste
guards; and the two-lane dock and cancel choices.

An independent review of `2cd12c4..HEAD` found eight defects before hardware:
a second local action overwrote a live run; local progress and item terminals
lost their direction and painted the network dock; the cancel latch ignored the
targeted lane; cancelling a local batch stopped only the current item; a held
RNTO sent a second 550 after its 450; the WAITING badge could not render; QUIT
freed an in-flight run without aborting its temp; and the reservation arena was
never reclaimed. All eight are fixed and covered by the added tests. M12 stays
`PENDING` until the console run.

## b43 hardware run

**Date:** 2026-11-14
**Build:** `vitaftpshell-v01.00-b43.vpk`
**SHA-256:** `f53d4e210ac549756068a9e2ccad2995f95814213b55d6ed1ca493bf129d0bff`
**Report:** The operator exercised the build and reported: "Everything works.
Copy/Paste/NewFolder/Rename/Download/Dock Actions in Proper Color (like DELETED,
MOVED, EDITED etc shown in GREEN)."

This moves the crash-pass fix rows in `FIXES.md` from `HOST` to `HW` and records
M13's user-facing operations and M10's dock words as observed. The report did not
name the exact volume pairs, the batch skip/partial cases, or the cancel and
conflict prompts, and the session log was not pulled, so those rows stay
`PENDING` or `PART`. The project therefore stays `building`.

## b40 console crash analysis

**Date:** 2026-11-14
**Build:** `vitaftpshell-v01.00-b40.vpk`
**Input:** `logs/b40/` — four `psp2dmp` files and `session.log`
**Result:** every crash is the worker thread exhausting its stack; the copy
failures are a commit step bug, not a transfer bug.

`THREAD_INFO` in the three complete dumps reports stop reason `0x10006`
(stack overflow) on the `pthread` worker. The runtime app base differs per boot
(ASLR): text at `0x81022000`, `0x8102f000`, and `0x81058000`. `THREAD_INFO` gives
the worker stack at `0x89701000` + `0x20000` (128 KiB); at the dump the worker SP
was `0x896fa4f8`, 158,472 bytes below the stack top and 27,400 bytes below its
base. The deepest live frames resolve to `handle_action → execute_action →
fact_tree → fs_stat`; all three dumps land at the same offset. The truncated
`.tmp` dump records stop `0x30004` (data abort) at `clock_now_ms` on the worker,
with r2 holding the Thumb address of the same function: the first `push {r3, lr}`
of an indirect call hit unmapped stack. Same failure, earlier symptom.

Cause: `local_batch_preflight` in `src/app/worker.c` declared
`Path existing[UI_CONFIRM_MAX]` — 64 × 1,024 bytes — and the compiler placed it
in the inlined `handle_action` frame (`sub.w sp, sp, #71680`). A single local
action therefore used ~100 KiB, and `local_batch_execute` called `handle_action`
from inside `handle_action`, adding a second 72 KiB frame: 158 KiB against 128 KiB.
The log's four crash boots end at `run_action` on a folder (`ux0:data/music`), a
NEW FOLDER (`ur0:data`), and two RENAME commands on the VPK — all consistent with
the frame size, the folder scan recursion, and the nested batch call.

The other reported failure is not a crash: `transfer_fail ... stage=commit
cls=storage detail=DESTINATION COMMIT FAILED bytes=253379 total=253379`.
`ftp_temp_finish` collapsed sync, close, rename, and a post-rename read-only sync
into one result. The fix (D76) makes sync a recorded hint and distinguishes
close and rename.

Fixes in b43: `handle_action` is 6,640 bytes (build check), batches advance one
item per `worker_step`, big arrays live in the `Worker`, the worker stack is
192 KiB, and `build.sh` refuses a frame over budget (D77). The commit reports
`DESTINATION CLOSE FAILED` or `DESTINATION RENAME FAILED`, logs `sync skipped`,
and a refused sync no longer fails or discards a completed file.

## b40 host run

**Date:** 2026-11-14
**Build:** `vitaftpshell-v01.00-b40.vpk`
**SHA-256:** `6e2b8149489101df5aba7915fbfe2d41452869a9835b723c8ba2b7b4b02d88f2`

The correction pass is implemented and verified on the host, not yet on the
console. Twenty host suites pass with zero warnings, the preview renders 36
states, and the integration suite is clean under ASan/UBSan. The b40 rows cover
cursor COPY/MOVE, one batch terminal, the batch conflict preflight, local
cancel, the cursor slab, the pane glow, and red failures. M9–M11 remain
`PENDING` until the console run; M12 belongs to the b41 parallel build.

## b37 hardware run

**Date:** 2026-11-13
**Build:** `vitaftpshell-v01.00-b37.vpk`
**Report:** The operator reported the b37 VPK installed and exercised on the
console.

This establishes that b37 ran on the target hardware and moves the b37 fix rows
from `HOST` to `HW`. The report did not supply row-level observations for the
M1–M8 matrix, so each row below stays `PENDING` until its observed result and
evidence are recorded here. The project therefore stays `building`.

## Setup

| Item | Value |
|---|---|
| Vita LAN IP | b135 pass |
| Wi-Fi / network | b135 pass |
| VitaShell FTP on 1337 | b135 pass |
| Unsafe Homebrew enabled | b135 pass |
| Mounted volumes (`ux0:`, `ur0:`, `app0:`) | b135 pass |
| Internal card (`imc0:`) | N/A on the PCH-1000 (D154); no internal card slot |
| Game card (`gro0:`, `grw0:`) | b135 pass |
| USB storage (`uma0:`) | b135 pass |
| PC-side MLSD server | b135 pass |
| PC-side LIST-only server | b135 pass |
| External login site | b135 pass |
| External writable server | b135 pass |
| DOS-listing server | b135 pass |
| FileZilla | b135 pass |
| Scratch folder | b135 pass |

## Matrix

Rows are added with the behavior they prove and executed once at v1 code
freeze (D95). M17-M27 cover the surfaces the first sixteen rows did not
exercise; M28-M32 cover the cross-pane folder transfer, the verified move, the
report, the read-only folder state, and the nine-row ledger; M35 covers the
remote clipboard; M33-M34 cover the launcher and LiveArea art shipped in
`sce_sys/`; M45-M56 cover the floating card shell and local archive extraction
and ZIP creation; M57-M73 cover VPK installation, the model-gated drive list,
and the power hold; M74-M87 cover the text editor. All 87 rows PASS on b135; M88 PASS on b136
(2026-12-10, PCH-1000). A row's title names the behavior; the
build it was observed on lives in its evidence. The manual power button is the console's normal standby and is not
intercepted (D129); M67/M68/M70 test idle auto-suspend only. M24 records the
model-gated rule: `imc0:` is N/A on the PCH-1000, and the PCH-2000 row is
future hardware.

**Exit condition resolved.** D154 records that M24's `imc0:` leg is N/A on the
PCH-1000, the model-appropriate evidence for v1; the PCH-2000 row remains
future hardware and is not a v1 gate. The matrix is 88 PASS (87 on b135 plus
M88 on b136), 0 PENDING, and 0 PART.

| Row | Setup | Expected | Observed | Evidence | Result |
|---|---|---|---|---|---|
| M1 | `ftp.gnu.org`, anonymous, passive | Connect to first listing under 10 s; a 1 MB+ download completes with matching size | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M2 | LAN server with MLSD | MLSD is used, browse and download complete | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M3 | LAN server with MLSD disabled | LIST fallback parses, browse and download complete | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M4 | DOS-listing server | Names, sizes, and folders parse; a download completes | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M5 | FileZilla against the Vita server | Browse all three volumes, upload, rename, delete; two sessions from one PC transfer on their own slot ports (D92) | b135 pass: FileZilla browsed all three volumes and completed a rename and a delete; the b60 two-session upload/download evidence stands | b135 operator report (2026-12-10, PCH-1000); b60 session log | PASS |
| M6 | Denials through the server | `boot_config.txt`, `ux0:tai` upload, volume-root delete all refuse, and nothing is created | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M7 | Second client and stop-during-write | A second client is accepted; a fifth is refused; a data command during the owner's transfer answers 450; stop during a write confirms and leaves no partial | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M8 | Network loss and cancel | Server stops and reports; cancel takes effect within 5 s; no crash dump | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M9 | Selection and palette | Cursor slab legible in both panes, ACTIONS, and SITES; marks and risk stay visible; active pane outline and bloom; confirm list unchanged; failures red, neutral notices not | b135 pass: operator reports the row passed as specified. The b135 pixels include the doubled outline and the solid bloom, so this PASS covers the old visual; M88 records the corrected emission on the fix build | b135 operator report (2026-12-10, PCH-1000); M88 | PASS |
| M10 | Cursor copy and dock words | COPY/PASTE without a mark; three-item batch ends `COPIED 3 ITEMS`; all-skipped `SKIPPED`; partial yellow; rename and new folder name themselves; no `2 OF 1` | b135 pass: COPY/PASTE without a mark; the three-item batch ended `COPIED 3 ITEMS`; all-skipped `SKIPPED`; partial yellow; rename and new folder named themselves; no `2 OF 1` | b135 operator report (2026-12-10, PCH-1000); b43 report 2026-11-14 | PASS |
| M11 | Local cancel and conflict prompt | Large local copy stops within 5 s with no partial; one conflict prompt names every existing destination; CANCEL ends the batch; cancelled delete reports `DELETED n OF m` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M12 | Parallel lanes and collision | Local copy and unrelated download progress; colliding paste asks WAIT/SKIP/CANCEL; WAIT resumes; server `STOR` on a held path gets 450; unrelated `PASV`/`LIST` work | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M13 | Crash pass | Copy a file across every volume pair, copy a folder, rename across the extension, and create a folder while the clipboard is armed; all complete, the dock names the operation, no `.psp2dmp` appears, and a refused sync logs `sync skipped` instead of failing | b135 pass: every volume-pair copy, the folder copy, the cross-extension rename, and the armed new folder completed; the dock named each; no `.psp2dmp`; a refused sync logged `sync skipped` | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M14 | Upload to an external login site | The app's client uploads a file to a login-protected remote site over plain FTP, and the dock reports the completed transfer | b135 pass: the client uploaded to a login-protected external site over plain FTP and the dock reported the completed transfer | b135 operator report (2026-12-10, PCH-1000); b58 app-local upload log | PASS |
| M15 | Remote mutation on an external server | Rename, delete, and new folder on an external server each report their reply, and the remote pane reflects the result | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M16 | Trailing dot and space folding | A file named with a trailing dot and one with a trailing space, created through the app, are refused or resolve to the name the filesystem reports; the denial for `ur0:tai/boot_config.txt` holds for the folded spelling too | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M17 | Sites, editor, and persistence | Create an anonymous site and a login site in SITE EDITOR, edit one, delete one, then relaunch the app. Passes when: name, host, port, username, and password accept text entry; the password is masked in the editor and never appears in SITES or the session log; SITES marks each site ANON or LOGIN; a delete asks first and CANCEL changes nothing; after relaunch the remaining sites, the last local path, the last site, and the server port are restored | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M18 | Text entry and the SERVER port | Cross on the SERVER port field, accept a new port, relaunch; then open a site field and cancel the IME. Passes when: the IME opens seeded with the current port and a five-character limit; accepting applies the port and it survives a relaunch; cancelling leaves the saved value and the focus unchanged | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M19 | Local basics, free space, and absent volumes | On the mounted volumes, create a folder, rename it, delete it with the confirm, mark three files, and read the free-space figure; look at the row for an unmounted volume. Passes when: each operation completes and the dock names it; the delete confirm names the items and says it cannot be undone, and CANCEL changes nothing; the marked count and total size match the selection; free space shows a value for a mounted volume and `--` before a report; an absent volume is absent, not an error row | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M20 | Existing-destination prompts and folder merge | Upload a file that already exists on an MLST server; repeat against a SIZE-only server; paste a file over an existing local file; upload and download a folder whose destination already holds it. Passes when: one prompt per batch offers OVERWRITE ALL, SKIP EXISTING, and CANCEL; SKIP leaves the destination byte-identical; OVERWRITE replaces it; CANCEL leaves it untouched; an existing destination folder merges and no folder is deleted; a folder source transfers recursively; a folder planned over a file is skipped with `DESTINATION IS A FILE` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M21 | Server lifecycle, port, and visibility | Start and stop the server, edit the port, turn Wi-Fi off and try to start, and hold a port in use; visit every screen while the server is ON with a client attached. Passes when: OFF at launch; START turns ON with the local IP, port, and ACCESS READ-WRITE; the ON state and client count stay visible on every screen; stop closes the listener and reports; start without a network errors and stays OFF; a port in use leaves it OFF and names the port; the edited port survives a relaunch | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M22 | Reconnect and queue clear | Connect to a site, queue three downloads, clear the queue from the dock, then drop Wi-Fi during a session and reconnect. Passes when: SELECT on the dock with items queued opens CLEAR QUEUE, names the count, and removes only the queued items; a dropped connection marks the session lost, stops the active transfer with an error, keeps the local pane usable, and RECONNECT returns to the same site | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M23 | Risk marks and writable tai | Browse `ux0:tai` and `ur0:tai`, copy a file in, rename it, delete it, and try `boot_config.txt` from the local pane. Passes when: the red risk mark and the ACTIONS risk text appear on the tai rows; the copy, rename, and delete inside tai succeed; `boot_config.txt` is refused by name and nothing is created; no system directory is removed | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M24 | Every mounted volume and the read-only value | `ALL DRIVES` on a PCH-1000 and, when available, a PCH-2000. Passes when: every mounted volume appears once in the D125 table order and records its root-stat result; an absent mount is an absent row, not an error; `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, `host0:`, `gro0:`, and `app0:` read `DRIVE RO` and refuse a write, create, paste, rename, move, delete, extract, or compress with `READ-ONLY MOUNT` while COPY, INSTALL, and reads stay live; `ux0:`, `ur0:`, `uma0:`, `imc0:`, and `grw0:` are writable; `savedata0:` never appears; `os0:`/`vs0:` visibility records the root-stat result; `xmc0:` appears only when distinct; free space is a value on `ux0:` and `--` elsewhere; a transfer between `ux0:`, `imc0:`, and `xmc0:` is refused as the same volume | b135 pass: every mounted volume appeared once in the D125 table order and recorded its root-stat result; an absent mount was an absent row; `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, `host0:`, `gro0:`, and `app0:` read `DRIVE RO` and refused writes with `READ-ONLY MOUNT` while COPY, INSTALL, and reads stayed live; `ux0:`, `ur0:`, `uma0:`, and `grw0:` were writable; `savedata0:` never appeared; `xmc0:` appeared only when distinct; free space was a value on `ux0:` and `--` elsewhere; the `ux0:`/`xmc0:` same-volume transfer was refused. `imc0:` is N/A on the PCH-1000 (D154). | b135 operator report (2026-12-10, PCH-1000); host fakes cover membership, flags, and the alias | PASS |
| M25 | Second local view and the switch | A connected site at a folder with two marks and a running download; two local folders. Passes when: `SWITCH TO LOCAL` and `SWITCH TO REMOTE` appear last in the right pane's ACTIONS — seven rows at rest and nine while a set is armed — and never on the left; a switch preserves the session, folder, cursor, scroll, marks, and the running transfer; the right local view opens at `ALL DRIVES` then returns to its last folder; a copy in one pane pastes into the other pane's folder and both keep their places; UPLOAD is dim on both local panes with `NO REMOTE VIEW`, the hint is `X TO OPEN` on a folder and `NO REMOTE VIEW` on a file, and the dock never reads `REMOTE`; a change in one local view reloads the other only when its exact folder changed, and a vanished folder falls back to `ALL DRIVES` | b135 pass: the right pane's ACTIONS order held (seven at rest, nine armed, never on the left); the switch preserved the session, folder, cursor, scroll, marks, and running transfer; the right local view opened at `ALL DRIVES` and returned; cross-pane copy kept both places; UPLOAD was dim with `NO REMOTE VIEW`, the hints matched, and the dock never read `REMOTE`; the exact-folder reload and the vanished-folder fallback held | b135 operator report (2026-12-10, PCH-1000); b77 report 2026-11-17; host runs | PASS |
| M26 | Connect return and failure reasons | SITES holding a good site, a site with a bad password, an unresolvable host, and a refused port. Passes when: a success started from SITES closes SITES and returns to the WORKSPACE with the remote view active and its listing requested; a failure of every class stays on SITES with its reason; a success after the user left SITES switches the right view without changing the screen or focus, and the reason for a later failure appears in the dock and on the site card; a new attempt replaces the old session and a failed attempt leaves none | b135 pass: a SITES success closed SITES and returned to the WORKSPACE with the remote view active; every failure class stayed on SITES with its reason; a post-leave success switched the right view without changing the screen or focus; a later failure appeared in the dock and on the site card; a new attempt replaced the old session and a failed attempt left none | b135 operator report (2026-12-10, PCH-1000); b77 report 2026-11-17; host runs | PASS |
| M27 | Stick, wrap, and the site book | A 40-row folder; a site book longer than six rows; an active network transfer. Passes when: the stick moves the selection one row at the deadzone edge, up to five at full deflection, at the 100 ms cadence, and the view follows; Up on the first row selects the last and Down on the last selects the first; Down on the last row focuses the dock only while a lane has an active or queued item; the site book wraps at both ends and resets its six-row window; ACTIONS, CONFIRM, and the editor still clamp | b135 pass: the stick stepped one row at the deadzone edge and up to five at full deflection at the 100 ms cadence; Up/Down wrapped; Down on the last row focused the dock only with an active or queued lane; the site book wrapped and reset its six-row window; ACTIONS, CONFIRM, and the editor clamped | b135 operator report (2026-12-10, PCH-1000); b77 report 2026-11-17; host runs | PASS |
| M28 | Recursive folder copy | A remote folder with nested files and an empty subfolder; a local folder with the same shape; a destination that already holds the folder. Passes when: DOWNLOAD lands the whole tree under a folder of the same name; UPLOAD creates the empty folder and the files under the current remote folder; the destination merges and no folder is deleted; SKIP leaves an existing file byte-identical; the dock shows SCANNING, then the copy, then DOWNLOADED or UPLOADED with the entry count; `skipped.txt` names a skipped entry; a folder over a file is skipped with `DESTINATION IS A FILE` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M29 | Verified move, both directions | A folder and a file moved local-to-remote and remote-to-local; a server that stores a short file; a destination folder with extra files. Passes when: the move warns that the source is deleted only after the verified copy; a clean copy deletes the source and ends MOVED; a short, unknown-size, case-only, or skipped entry keeps every source and ends partial; a delete failure keeps the verified copy and names the rest; a read-only source refuses before the first remove | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M30 | `skipped.txt` | A copy with an unsafe name in the tree; a partial move; a cancel before the first byte; a folder transfer whose local folder is read-only. Passes when: the report sits in the folder above the root with the direction, both roots, the count, and one line per missing entry; a pre-copy cancel writes none; a complete transfer says so; a directory named `skipped.txt` is not replaced and a file the transfer wrote takes `skipped 2.txt`; a read-only location leaves the transfer unchanged with the dock notice | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M31 | Read-only remote folder | A server that reports `perm`; a folder that grants no write; a server that reports no `perm`. Passes when: the read-only folder dims UPLOAD, PASTE, MOVE, NEW FOLDER, RENAME, and DELETE with `READ ONLY` while DOWNLOAD, COPY, and REFRESH stay live; the armed PASTE holds DOWNLOAD's row and CLEAR restores it; a 550 fails only its entry; a folder that reports nothing stays enabled; a read-only destination subtree is skipped in the walk and named in the report | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M32 | Nine-row ledger and folder actions | The remote ACTIONS panel at a connected site; a local folder; a running folder job. Passes when: the remote ledger reads DOWNLOAD, COPY, MOVE, NEW FOLDER, RENAME, DELETE, REFRESH, DISCONNECT, SWITCH and scrolls to the last row in whole rows; a folder DOWNLOAD and UPLOAD are live; COPY reads `TO CLIPBOARD` and stays live in a read-only folder and during a job; MOVE reads `TO LOCAL PANE` and warns about the delete; an armed PASTE takes DOWNLOAD's row, and the armed order is PASTE, COPY, MOVE, CLEAR; during a job a folder open and the write rows dim with `TRANSFER IN PROGRESS` while cursor, marks, the switch, and COPY stay live; the dock shows `SCANNING`, `VERIFYING`, `DELETING`, and `MOVED` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M35 | Remote clipboard | A connected site and two local folders. Passes when: COPY on a file or folder arms the clipboard and the band reads `COPY n`; PASTE in a local folder downloads the set with the folder recursing, and a second paste needs no re-arm; PASTE on the remote pane is dim with `SAME SERVER` and runs nothing; the remote pane hint reads `COPY n - PASTE IN A LOCAL PANE`; a disconnect clears the set and reads `DISCONNECTED - CLIPBOARD CLEARED`; clearing or replacing the set restores DOWNLOAD | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M36 | Workspace and card reading face (PVF two-zone) | The two workspace panes and the preview card body: a mixed-case pair (`Readme.md` / `README.md`), a long name, an accented name, a Japanese name and a font-heavy Japanese folder over 300 distinct codepoints, an unsupported codepoint, a long path, a truncated path, a selected row, a name beside a six-character value measured against the 35-character target, one tracked title, the size column, and the card's text, entry list, breadcrumb, hex, and status lines, judged at 1x. Passes when: every pane string and every card body string draws PVF 18 at 1.0, with the measured native raster and ascent recorded; the card's fixed band labels and facts draw the stencil at 2.0/1.5 and its selected name and folder draw PVF; the case pair reads as two rows; accents draw; Japanese/Chinese/Korean draw or produce one box per refused codepoint, with the box count, the boxed codepoints, and the loaded language/font group recorded; a boxed ordinary kana/kanji codepoint first tries an explicit Japanese/CJK group, and only residual out-of-group boxes are accepted; the unsupported codepoint draws the face mark or one box; the long name and both paths end in `..` before the value column, the FREE readout, and the pane edge; the selected row is legible; the size column aligns; the kept-name count is recorded, and a count below 35 is accepted only when the value column and both paths hold and the reading step is not reduced; with PVF unavailable, every pane and card body string draws the stencil at 1.5 and the notice shows; no geometry moved | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M37 | Icon rail and storage classes | Every mount the console presents in its class, a folder, the up row, every category including generic and unknown, a `.vftp.old` aside, a marked row, a red risk row, and a selected row, judged at 1x. Passes when: each mark reads as its type; the card, drive, and game-card classes are distinguishable; the square and the diamond sit on the x 31 rail without crowding the name; the debris aside uses the underlying type; the selected row's cutouts read | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M38 | Two-zone chrome and user-typed names | The six chrome surfaces and the user-typed names: the sites list host and selected-site card name, the server client path and its ON/PORT/CLIENTS/ACCESS readouts, the actions panel path, target and destination, the dock subject and path, the confirm item names and context, the editor preview host and field values, the header site host, the local dock badge, and the font-failure state. Passes when: each fixed-copy string draws the 5x7 stencil at its recorded 1.5, 2.0, 3.0, or 5.0 step, with the wordmark at 4.0; the mixed small runs sit on their settled offsets (header 25.5, server 166.5, the SITES badge at y+11.5, the CONFIRM size at y+3.5, and the card facts on the subject baseline); the server state and ACTIONS count use no inversion band; the dock splits `LOCAL n/m` stencil 1.5 from the filename PVF 18; the card band's fixed labels are stencil while its selected name and folder are PVF 18; the user-typed names draw PVF 18; a safe runtime reply draws the stencil at its recorded step and an unsafe reply draws PVF 18 on the same baseline with no box; the failure state shows the notice, keeps the fixed chrome unchanged, and refuses every write; each surface's used ladder steps and the seven-surface 1x screenshot set are recorded; the 1x pass records the chrome's frame cost, and no host timing gate is claimed | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M33 | Launcher tile and gate thumbnail | The VPK installed, the bubble at 128 px, and the list row at 32 px. Passes when: the tile reads as stacked sheets with the cyan document on top, no red or green appears, the mark stays inside the bubble's corner cut at both sizes, and the gate thumbnail shows the mark, the wordmark, and one line with no data or state | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M34 | LiveArea page and boot frame | The app's LiveArea page, then a launch. Passes when: the page shows the wordmark, the descriptor, two panes with the cyan cursor row, and `UX0: UR0: UMA0:` above the gate with nothing clipped; the boot frame shows the mark, the wordmark, and the descriptor on the field black, and reports no version or progress | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M39 | Image preview | A local JPEG, PNG, BMP, and WebP and a remote 600 KB image. Passes when: the card fits the image inside the body; EXIF orientation 6 shows swapped dimensions; there is no zoom or pan; the remote image appears after the commit and the dock reads `PREVIEWED`; closing removes the spool | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M40 | Text and hex preview | A UTF-8 text file, a 64 KiB file, a Shift-JIS file, and a remote hex file. Passes when: text wraps in the reading face; a long file says it truncated at a line boundary; invalid UTF-8 shows hex; the remote hex stops at 4096 bytes; the stick scrolls only an overflowing body | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M41 | Folder peek | A local folder, a remote folder, `..`, a busy client, and a cursor move during a listing. Passes when: entries list under the breadcrumb with name, type, and size; `..` shows the parent; the remote listing reads `READING`; a busy lane reads `NETWORK BUSY`; a moved cursor discards the result without aborting the client | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M42 | Archive and package | A ZIP with folders and files, a VPK, a PKG, a 7z, and an entry above 4 MiB. Passes when: the ZIP lists; Cross descends or renders; Circle ascends; the VPK lists as a ZIP; the PKG says its contents cannot be listed; the LZMA 7z reports unsupported; the over-cap entry says too large and writes nothing | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M43 | Remote gate and spool | A 6 MB file, an unknown-size file, a transfer ahead, a short volume, and a cancel. Passes when: the confirm names the file and size with CANCEL first; CANCEL starts nothing; the unknown size truncates at 5 MB; the preview waits behind the transfer; the short volume refuses; one Circle press cancels; the spool is empty after close and after a launch | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M44 | Card input and refusal | A file, a package, an unsafe remote name, the ALL DRIVES root, and the ACTIONS PREVIEW row. Passes when: Cross opens the file card and never transfers; a package reports the install refusal with one `CLOSE`; the unsafe name opens a metadata-only card; no card draws at ALL DRIVES; PREVIEW follows the cursor and dims on a folder, `..`, the root, and `READING`; the card legend shows only the acting keys and the dock stays visible | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M45 | Floating card shell | The preview, a confirm, and the password card. Passes when: all three draw the same raised frame, offset shadow, 32 px title bar, hairline, and inset; the preview title reads `PREVIEW` with the current Circle keycap, the confirm title keeps EMPHASIS 3.0 with no keycap, and the password title reads `PASSWORD` with the archive name; the band, subject, facts, body, and choices stay inside the frame; no pixel lands outside the safe area; the confirm copy and choice order are unchanged; the workspace stays visible around the card | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M46 | AES write refusal | A local selection and `COMPRESS TO ZIP`. Passes when: the password question offers `NO PASSWORD` first; `SET PASSWORD` reports `ENCRYPTION UNAVAILABLE` and creates no archive; `NO PASSWORD` writes a readable unprotected ZIP; no ZipCrypto fallback and no crash | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M47 | AES read refusal | An AES-256 ZIP and a ZipCrypto ZIP on `ux0:`. Passes when: both list their names without a password; opening the AES entry shows `ENCRYPTION UNAVAILABLE`/`ENCRYPTED - UNSUPPORTED` and never loops the prompt; the ZipCrypto entry reaches the one-field prompt; no crash and no password in the log | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M48 | Password read prompt and IME mask | A ZipCrypto ZIP with no remembered password. Passes when: the one-field card opens with `PASSWORD REQUIRED`; the field shows a ten-dot mask; Cross opens the system IME masked; a wrong password reopens `WRONG PASSWORD` with an empty field and clears the memory; the correct password extracts and is reused on the next read; Circle cancels with no wrapper or partial tree; the password never appears in the log or a command title | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M49 | 1,000-entry extraction | A generated ZIP with 1,000 entries and a single root. Passes when: extraction writes the wrapper and collapses the root; the dock reports `EXTRACTED n OF m`; the report records zero skipped entries; a 1,001st unsafe entry is named in the bounded report; cancel keeps completed entries; the wrapper and source reservations release | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M50 | 200 MB ZIP creation | A 200 MB source file on `ux0:`. Passes when: the derived target appears beside the source; the dock reports `COMPRESSED n OF m` and bytes; free space is checked before the temp; a cancel removes the temp and leaves an existing target untouched; the ZIP opens with a PC tool and its CRC matches | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M51 | ZIP64 entry | A generated single entry above 4 GiB (or a sparse upload when no such file exists). Passes when: the writer emits the ZIP64 fields, the archive closes, and a PC tool reads the entry size; a size change during the read fails the job and removes the temp | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M52 | Case collision and type mismatch | An archive holding two names that fold together and a file where a directory should be. Passes when: the case pair is named in the report and never silently overwrites; the file/directory mismatch is skipped and reported; the first entry stays; a case-only local collision follows the console's folded name rule | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M53 | Archive collision prompt | An extraction over an existing wrapper with several files already present. Passes when: one `FILES ALREADY EXIST` prompt lists the files that would be replaced in the five-row viewport, with CANCEL first, SKIP ALL, and OVERWRITE ALL; SKIP ALL leaves them byte-identical; OVERWRITE ALL replaces them; CANCEL keeps only the entries already written | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M54 | Mid-job archive cancel | A 340-entry extraction and a large creation, each cancelled from the dock. Passes when: extraction keeps the 11 completed entries, removes the current temp, and reports `CANCELLED n OF m`; creation removes the temp and leaves any existing target untouched; the source and target reservations release | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M55 | ISO 9660 extraction | A generated ISO 9660 image. Passes when: the row keeps the disc icon and lists; extraction writes the files under the wrapper with their stored names; a corrupt image fails without a partial tree | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M56 | LHA extraction | A generated LHA archive. Passes when: the `-lh` signature classifies it; the names and sizes list; extraction writes the files under the wrapper; a corrupt entry stops the job with completed entries kept | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M57 | Local VPK install | A small homebrew VPK on `ux0:`. Passes when: Cross opens the install card with the package facts; CANCEL changes nothing; INSTALL extracts, writes `head.bin`, promotes, and the dock ends INSTALLED; the bubble launches; the source VPK is unchanged; staging is gone; no crash dump | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M58 | Update and savedata | An installed app at `01.00` and a VPK at `02.00`. Passes when: the card reads UPDATE and both versions; the install promotes; the app reports `02.00`; its savedata is intact | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M59 | FULL badge | A VPK whose eboot names full permissions. Passes when: the card draws the red diamond before a red FULL; the only committing choice is INSTALL; no second warning opens; the promoted app runs | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M60 | Cancel and corrupt package | A large VPK cancelled during extraction; a ZIP without `param.sfo`; a VPK changed after the card. Passes when: cancel leaves no app and no staging, and the dock reads CANCELLED; the missing metadata names the check and starts nothing; the changed source refuses PACKAGE CHANGED | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M61 | Promote failure | A package the utility refuses. Passes when: the dock names the failure, staging is removed, the observed `ux0:app/<TITLE_ID>` state is recorded, the source is kept, and no success is claimed | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M62 | Remote install prompt | A VPK on a saved FTP site, with the workspace and behind SERVER. Passes when: INSTALL downloads, then opens the card for the completed local file; the card waits behind SERVER and opens on return; a plain DOWNLOAD and a marked download open no card; a cancelled download opens no card | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M63 | Self-update | The running VFTPSHELL VPK. Passes when: the card reads `RESTART AFTER INSTALL`; the update promotes; the dock adds `RESTART THE APP`; a restart runs the new build | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M64 | Marked batch | Three VPKs and two text files marked on `ux0:`. Passes when: INSTALL ALL lists the three packages and ignores the text files and cursor; the batch runs sequentially; a forced failure counts and the batch continues; the dock ends `N INSTALLED, M FAILED`; the sources stay | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M65 | Second install and free space | An install running; a known `ux0:` shortfall. Passes when: a second request reports INSTALL IN PROGRESS and leaves the job untouched; the shortfall refuses before extraction with the required and available sizes | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M66 | Server denial and unchanged mounts | The server ON while an install runs. Passes when: the LAN client cannot list, read, write, rename, or delete the staging leaf or the app data root; the target `ux0:app/<TITLE_ID>` is denied; other `ux0:data` app folders and the three server mounts still work | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M67 | Install with the screen off | An install whose extraction and promote outlast the auto-suspend timeout, with no manual power press. Passes when: the OLED blanks on its own timer, the console does not auto-suspend, the promote completes, and the hold releases afterwards | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M68 | Server with the screen off | The server ON with a LAN client listing and transferring while the OLED blanks on its own timer, with no manual power press. Passes when: the console does not auto-suspend and the transfer completes; stopping the server releases the hold and the console may sleep. A manual power press is the console's normal standby (D129) | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M69 | Shared hold | The server ON and an install batch. Passes when: the batch end does not release the hold while the server runs; the server stop is the last release | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M70 | Transfer, archive, and copy holds | A download, a ZIP creation, and a local copy, each outlasting the auto-suspend timeout, with no manual power press. Passes when: each holds the console, the OLED may blank, and the last terminal releases. A manual power press is the console's normal standby and is out of scope (D129) | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M71 | Idle sleep | An idle workspace, a listing, and a preview without a fetch. Passes when: none holds the console and the console sleeps on its timer | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M72 | Server stays at three | The wider local list with the server ON. Passes when: the server root still shows UX0, UR0, and UMA0 only and `CWD /OS0:` is refused | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M73 | Preview and extract unchanged | A VPK row. Passes when: ACTIONS PREVIEW opens the contents card and EXTRACT unpacks it exactly as before the install feature | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M74 | Local edit round trip | Open a local text file from the preview `[□] EDIT` key and again from ACTIONS `EDIT`. Passes when: the editor header names the path and line position; Cross edits the current line through the system IME; INSERT and DELETE change the line list; SAVE writes the buffer; reopening the file from the pane shows the saved bytes | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M75 | Local pre-edit backup | Save a `ur0:` file and a `ur0:tai` file. Passes when: `<name>.vtps.bkp` holds the bytes the session opened; a later save in the same session does not replace it; closing and reopening the file, then saving, replaces the backup with the new session's opening bytes; a forced backup failure refuses the save and leaves the target and buffer unchanged | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M76 | Editor refusals | `ur0:tai/boot_config.txt`, a read-only mount, a protected path, and a `.vtps.bkp` row. Passes when: each EDIT surface carries the exact word (`BOOT CONFIG DENIED`, `READ-ONLY MOUNT`, `PROTECTED PATH`, `RECOVERY COPY`); no editor opens; a binary or NUL file reports `NOT A TEXT FILE` on its origin | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M77 | Find and replace | A buffer with mixed case. Passes when: FIND is literal, `MATCH CASE` defaults off and governs both commands, FIND does not wrap, L/R steps matches while a find is active, REPLACE advances and keeps the find, REPLACE ALL reports the count, and an empty term changes nothing | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M78 | Overlong and empty lines | A file with a line above 2,048 UTF-16 units, and an empty file. Passes when: the overlong line opens on one line number, pans horizontally, refuses only its IME edit with `LINE TOO LONG`, and can be deleted or replaced; the empty file opens with one line and DELETE leaves one line | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M79 | Editor input | Both sticks, the D-pad, and the rail. Passes when: either stick pans both axes with the left winning ties; D-pad Left/Right pans; Triangle toggles the line list and rail; L/R page; Start and Select do nothing; the workspace list still moves by the left stick | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M80 | IME limit and multiline | A 2,048-unit CJK/emoji line, a multiline result, and a truncated result. Passes when: the full line round-trips; a multiline result adds lines; a truncated result is refused and the line is unchanged | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M81 | Remote size gate | A known remote file above 5 MB and an unknown-size file. Passes when: the known file refuses `FILE TOO LARGE` without a transfer; the unknown size asks `EDIT`/`CANCEL`; a read that reaches 5 MB refuses; a read below it opens | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M82 | Remote save | A remote text file. Passes when: the first save writes the local backup, uploads a temp, renames it over the target, refreshes the captured facts, and reports `SAVED`; the remote listing hides `.vtps.part` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M83 | Remote change, rename, reconnect, cancel | A remote file changed externally; a server that refuses RNTO; a dropped session; a queued open/save. Passes when: OVERWRITE refreshes the backup and uploads; a refused rename deletes the temp and reports `SERVER CANNOT REPLACE`; a lost final reply reports `SAVE UNCONFIRMED` and stays dirty; RECONNECT uses the captured site; a queued open or save cancels before its transfer and an in-flight save refuses with `SAVE IN PROGRESS` | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M84 | Claim and server denial | A conflicting pane rename/delete/upload and a server command on the open path. Passes when: the pane answers `PATH BUSY`; the server answers 450; the server cannot read, list, delete, or rename `.vtps.bkp` or the private editor leaf; the app data root cannot be moved by the server | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M85 | Editor power hold | A dirty editor and an open IME. Passes when: the console stays awake while dirty or the IME is open and releases the hold when clean and closed; the OLED may blank | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M86 | Dirty close and revert | A dirty editor. Passes when: Circle offers SAVE, DISCARD, CANCEL with CANCEL first; SAVE keeps the editor open through `SAVING`; a failure returns dirty; a close with a save in flight is refused `SAVE IN PROGRESS`; REVERT asks and restores the last saved bytes | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M87 | Sixteen-megabyte local file | A 16 MB local file. Passes when: it opens and saves; the free-heap reading before and after is recorded; the 16 MB cap survives or the plan returns to planning | b135 pass: operator reports the row passed as specified | b135 operator report (2026-12-10, PCH-1000) | PASS |
| M88 | UI regression fix emission and copy | The wordmark pool, band strips, active-pane bloom, editor focus, and missing-mask fallback show the host falloff, not solid quads; the active pane has one 1 px stroke; the legend reads `X OPEN` or `X INSTALL` by row and the dock agrees; the server port focus shows the 2 px bar and 4% wash with `EDIT PORT` / `X TO EDIT PORT`; a one-item confirm reads `1 ITEM`; the local COPY/MOVE consequence is grammatical; the STATUS and LISTEN addresses read the same `host:port` | b136 pass: operator reports the row passed as specified | b136 operator report (2026-12-10, PCH-1000) | PASS |

## Install and launch

- Upload: `./send.sh <vita-ip>` with VitaShell's FTP server on port 1337.
- Install path: `ftp://<vita-ip>:1337/ux0:/data/`; install the VPK with Unsafe
  Homebrew enabled.
- First attempt: b15 failed at 99% with `0x8010113D`.
- Diagnosis: the three sce_sys PNGs were 24-bit truecolor (bit depth 8, color
  type 2). The Vita promoter requires indexed 8-bit PNGs (bit depth 8, color
  type 3). See the defect table.
- Fix: converted `icon0.png`, `bg.png`, and `startup.png` to indexed 8-bit
  without changing their colors; added `tools/check_assets.sh` to the host gate
  and `build.sh`.
- Install result: b16 installed successfully; the app launches.
- b17 added the server event-order fix, resolver fix, virtual root, button remap, and listing error reporting.
- b18 added the always-on structured session log (D54).
- b18 ran on hardware: drives, folders, files, and traversal work; file actions,
  the server, and the client did not. See the b18 observations below.
- b19 fixed the file-manager action path and the listing apply order (D55).
- b20 followed the SDK's IME sample (apputil init, valid common-dialog config,
  forced English, a common-dialog update every frame) and logged the raw IME
  and connect failure codes.
- b20 ran on hardware: the IME opened and a rename reached the worker, then the
  worker thread crashed in `fsop_run` on a stack overflow. The complete core is
  in `logs/b20/`.
- b21 fixed the worker stack and the `fsop_run` frame (D57). On hardware, the
  rename completed and the worker no longer crashed. The same run showed that
  with the cursor on `..` the action ledger still targeted the current folder.
- b22 made "no selection" explicit: every file action is dead except NEW
  FOLDER, which creates in the current folder (D58).
- b22 ran on hardware. The SERVER panel advertised `192.29.168.192`, but the
  system TTY and the actual console were at `192.168.29.192`; every client
  timed out. The warning about the memory card followed repeated
  `sceIoDevctl(0x3001)` calls on subfolders of `ur0:`/`uma0:`.
- b23 fixed the address formatting (`inet_pton` network order → host order),
  raised the net pool to 4 MiB and the backlog to 128 as VitaShell's ftpvitalib
  does, and made free space a per-volume query on `ux0:` only. On hardware, FTP
  now works.
- b24 replaced same-folder COPY/MOVE with a VitaShell-style clipboard: COPY or
  MOVE freezes the marks, the user navigates, and PASTE runs into the current
  folder. DELETE prunes removed marks, names full paths, and uses one
  high-risk delete confirmation with the item list.
- b25 defers a worker confirmation while a local confirm or the IME owns the
  screen, instead of taking it and dropping it as `CONFIRM BUSY` while the
  worker stays pending.
- b26 is the FTP-client diagnostic build: ftp.gnu.org:21 answers from the Mac,
  so the site is healthy. The Vita timed out at the 3 s connect deadline. b26
  raises it to 12 s (5 s greeting/login, 25 s session), logs the resolved IPv4
  and raw `NetResult`, falls back to `gethostbyname` if the resolver returns
  zero, and shows `CONNECTING` in SITES and the remote pane.
- b27 clears the `CONNECTING` state on a remote error or a failed site event,
  not on an unrelated successful site-book save.
- b28 is the PASV fix. The b27 localhost log shows the control connection and
  login succeeding, then `connect_fail stage=data cls=server`: the server
  advertised its LAN address in PASV, the client's control peer was
  `127.0.0.1`, and `reply_parse_pasv` refused the different host. b28 ignores
  the PASV host and uses the control peer with the advertised port; it also
  widens the first-listing/command windows. It was the build under test at that
  point; launch was pending.

## Row detail

### b18 hardware observations (2026-11-10)

The b18 build opened and the local pane worked as a browser:

- `ALL DRIVES` listed `ur0:`, `ux0:`, and `uma0:`.
- Folders and files were visible and forward/back traversal worked.
- File actions did not work: copy, move, rename, delete, and new folder
  produced no visible change.
- The server panel reached `STARTED` with an IP and port, but no FTP client on
  the LAN could connect.
- The default site failed immediately with `LOGIN FAILED`; no `CONNECTING`
  state was shown.

The b18 session log was not pulled before b19 was built. `tools/logs/pull.sh
<vita-ip>` reads `session.log`, `session.old.log`, and `session.old2.log` from
VitaShell's FTP server and writes them to `logs/`; it never writes to the
console.

### b18 session-log analysis (2026-11-10)

The supplied log has 724 lines across three launches. It confirms the browser
work and pinpoints the three failures:

- **File manager:** `ux0:`, `ux0:data/GBS`, `ur0:`, `ur0:tai`, and `uma0:` all
  list and traverse. The ACTIONS ledger opens and the DELETE confirm opens.
  There is **no** `run_action` line: the recorded delete ended with
  LEFT/RIGHT/LEFT/CROSS, which leaves the confirm on CANCEL. The user cancelled
  the operation rather than running it.
- **New folder / rename:** five attempts log
  `command cmd=open_ime detail=NEW FOLDER NAME` immediately followed by
  `ime cmd=begin detail=unavailable`. The IME never opens, so those two actions
  cannot complete. This is the file-manager blocker that b20 addresses.
- **Client:** eight lines of
  `connect_fail site=ftp.gnu.org stage=connect cls=network`. The stage is
  `connect`, not `resolve` or `login`: DNS succeeded and TCP connect failed.
  The log did not carry the raw `NetResult`; b20 adds it.
- **Server:** `server_start` at 100172 ms, no `server_client` line, and a
  user-called `server_stop` at 132776 ms. The listener was on for 32.6 s and no
  TCP connection reached the app. b20 logs the advertised address and control
  port at start.

The control address shown by the SERVER panel came from the same link query
that b20 logs, so the next run can compare the displayed address with the PC's
route and with a direct `nc <vita-ip> 1337` test.

### b18 crash dump

The supplied `.psp2dmp.tmp` is 2,560 bytes and `gzip -t` fails with `unexpected
end of file`; it was copied before the console finished writing it. The partial
gzip decompresses to 7,870 bytes of an ELF32 core. The first `THREAD_INFO` note
is intact:

- thread `VFTPSHELL`, status 1, stop reason `0x30004` (data abort)
- PC `0x810485dc`
- sibling threads `SceCommonDialogWorker`, `SceGxmDisplayQueue`, `pthread`

The PC maps into `libvita2d` in the current unstripped ELF; the b18 ELF was not
retained, so the exact b18 function is not assigned. The b18 log has no
`app_stop`, so the process ended outside the in-app quit path. Re-copy the dump
after the console finishes writing, and keep the matching unstripped ELF.

### b20 crash dump (complete)

The b20 dump is complete: 160,672 bytes of gzip, `gzip -t` passes, and it
decompresses to a 5,071,200-byte ELF32 core. The `THREAD_INFO` note shows:

- `VFTPSHELL` (main): waiting in `sceKernelDelayThread`
- `SceCommonDialogWorker`: waiting
- `SceGxmDisplayQueue`: waiting
- `pthread` (the app worker): **stop `0x30004`, PC `0x8105706e`, LR `0x8107388d`**

The core records the app at runtime base `0x81055000`; subtracting that base
maps PC/LR to:

- PC `fsop_run+0x16`
- LR `run_plan` in `worker.c`

The fault is a worker stack overflow, not a bad path. The b20 `fsop_run` frame
reserved `0x4c54` (19,540) bytes; `STACK_INFO` gives the worker stack
`0x4d2c` (19,756) bytes. The rename path never copies a byte, but the compiler
had inlined `run_copy_file`'s 8 KiB buffer into `fsop_run`, so the full frame
was reserved anyway.

The IME fix worked: the user reached the rename and pressed save. The next call
was the local rename executor, and that is where the worker died.

b21:

- gives the worker a 128 KiB stack (`pthread_attr_setstacksize`; falls back to
  the default if the platform refuses the request);
- marks `run_copy_file` noinline so a rename does not reserve its buffer;
- stores rollback indices as `uint16_t` (2048 fits) instead of `int`.

The b21 ELF has `fsop_run` at a 5,476-byte frame and `run_copy_file` separate at
11,324 bytes, so a rename uses roughly 5.5 KiB and a copy roughly 16.8 KiB.

### b22 server address and memory-card finding

The b22 SERVER panel advertised `192.29.168.192`; the console's system TTY in the
same boot recorded `network ready. myaddr: 192.168.29.192`. A PC `nc` to the
panel address timed out, and FileZilla could not connect either.

Root cause: `psp2_net.c` stores `inet_pton`'s network-order result directly in
`NetAddress.addr`, but the rest of the port uses host order (`net_connect`
applies `htonl`). The worker formats the address with shifts, so the two middle
octets came out swapped. b23 applies `ntohl`.

The same run produced a Vita warning about the memory card after the server
started. The app was calling `sceIoDevctl(0x3001)` for free space on every
subfolder listing, including `ur0:` and `uma0:`. VitaShell's `file.c` queries
free space on the **device entry**, not on each folder, and its FTP library
(`ftpvitalib`) uses `INADDR_ANY`, a 128-connection backlog, and a 4 MiB net
pool. b23 matches the pool/backlog, caches free space per volume, and queries
only `ux0:`; `ur0:`/`uma0:` render `--`.

The server control path still uses the non-blocking `select` on the worker. If
it does not accept a client even at the corrected address, the next step is
ftpvitalib's blocking accept on a dedicated server thread, not another socket
guess.

### b24/b25 file-manager changes

VitaShell's file manager uses a copy/cut list and a paste action in the
destination folder. b24 adopts that model for local COPY/MOVE:

- COPY/MOVE freezes the marked paths into a clipboard and returns to WORKSPACE.
  No file is touched. The dock shows `COPY n - TRIANGLE TO PASTE`.
- The destination folder's ACTIONS screen shows PASTE first and CLEAR second;
  COPY/MOVE are hidden while a clipboard is armed.
- PASTE runs one copy/move command per clipboard path into the current folder.
  A same-folder MOVE is disabled (`ALREADY HERE`); a same-folder COPY still
  creates a copy name.
- The clipboard is independent of the marks, so navigating across volumes does
  not lose it. The 64-path cap names the limit instead of truncating silently.

DELETE audit:

- Marks are pruned against the new listing, so a deleted file cannot reappear in
  the next confirmation.
- The confirmation always lists the full paths of every source, including marks
  from another folder.
- A high-risk delete uses the same delete list with a risk path and the DELETE
  choice; it no longer replaces the list with a path-only high-risk dialog.
- `boot_config.txt` is refused before the confirmation; the worker repeats the
  check.
- The dock direction for a delete is DELETE, not MOVE.

Host evidence: `test_clipboard_copy`, `test_clipboard_move`,
`test_delete_confirm_fresh`, `test_delete_high_risk_and_protected`, and
`test_marks_pruned_after_delete`; all nineteen suites pass.

### b26/b27 FTP client connection

The default site is healthy. From the Mac:

- `dig +short ftp.gnu.org` → `209.51.188.20`
- `nc -vz ftp.gnu.org 21` → succeeded
- `curl ftp://ftp.gnu.org/` → `220 GNU FTP server ready.`, then anonymous
  `230 ...` and a directory listing

The b18 Vita log failed at `stage=connect` after about 3.4 s, which is the old
3 s connect deadline. The log carried neither the resolved address nor the raw
`NetResult`, and the UI showed `NOT CONNECTED` while the worker was trying.

b26 changes:

- connect deadline 12 s, greeting/login 5 s, session budget 25 s;
- logs `connect ... path=<resolved IPv4> port=21 stage=begin` before the
  connect and `connect_fail ... path=<ip> value=<NetResult>` on failure;
- falls back to `gethostbyname` if the resolver returns `0.0.0.0`;
- shows `CONNECTING` in the SITES footer and the remote pane until the session
  succeeds or fails.

`value` is the `NetResult`: `2` timeout, `4` refused, `5` unreachable,
`9` socket/select error. If the log says `path=209.51.188.20 value=2` after
12 s, the Vita's network path is dropping port 21 while the Mac's path works;
that is a network block, not an FTP parser bug. Test a LAN FTP server on the
PC (the site editor accepts its IP and port) before changing the client again.
If the value is `4` or `9`, the failure is at the server or the socket layer and
we can act on it.

### b28 PASV data connection

The b27 localhost log shows the control path working:

- `connect site=localhost path=127.0.0.1 port=1337`
- `server_client clients=1`
- `list path=/ begin`
- `connect_fail stage=data cls=server value=0`
- `server_client clients=0`, `CLIENT CLOSED`

The server advertised its LAN address in the PASV reply. The client's control
peer was `127.0.0.1`, and `reply_parse_pasv` refused the different host as a
foreign address. That is the `PASSIVE REFUSED` failure, not a network timeout.

b28 ignores the PASV host and connects to the **control peer's address with the
advertised data port**. This is the safe NAT behavior: the untrusted PASV host
cannot redirect the client, while localhost, NATed servers, and servers with
multiple addresses work. The first-listing window is 10 s, command 10 s, data
idle 20 s, and the session 35 s; a data connect failure records its raw
`NetResult` in the existing `connect_fail ... value=` line.

The older external `ftp.gnu.org` run failed at `first_listing` after the old
2 s window. The PASV-host change and the wider window must both be tested on the
console; the Mac still receives `220`/`230` from the site. b37 supersedes b28
as the build to install and keeps the same PASV behavior.

### b32 remote pane

The b27/b28 logs proved the control/login and PASV paths. The remote pane then
failed in four independent ways, all reproduced on the host:

1. **Stuck on READING.** The host navigation test opened `/SUB`: the client
   received CWD 250, then the worker's immediate `remote_list` returned `BUSY`
   because `OPERATION_DONE` fires before the client releases its operation slot.
   The status became `LIST FAILED`, but no listing begin/end followed, so
   `UiState.panes[REMOTE].loading` stayed 1. The pane rendered `READING` forever.
   b32 sets `refresh_remote` and lists on the next worker step; a remote error
   also clears `loading`.
2. **Remote actions were local.** NEW FOLDER, RENAME, and DELETE were routed to
   `FsOp`/`FsPort`; `path_canonicalize` requires a volume token, so a remote
   `/NAME` failed. Remote DELETE was refused as `INVALID PATH` before its
   confirmation. b32 routes them through the FTP client and skips the local
   protection table for remote paths.
3. **No disconnect and no session switch.** There was no action and no command;
   selecting another site while `READY` returned `CONNECT REFUSED`. b32 adds
   DISCONNECT and tears down the old session before a new connect.
4. **CONNECTED after death.** Nothing probed an idle control channel. b32 sends
   `NOOP` after 20 s of inactivity and goes `LOST` after 5 s without a reply;
   a drop clears the site identity and the header reads `NOT CONNECTED`.

Host evidence: `test_integration` (`test_remote_navigation`,
`test_remote_mutations`, `test_remote_disconnect_and_reconnect`),
`test_uistate` (`test_remote_actions_availability`,
`test_remote_disconnect_action`, `test_remote_delete_confirm_and_type`,
`test_remote_error_clears_reading`, `test_session_lost_clears_identity`,
`test_remote_marks_pruned`, `test_remote_multi_download`), and `test_client`
(`test_keepalive`, `test_keepalive_timeout`, `test_idle_control_drop`,
`test_disconnect`). The console test is pending.

### b36 remote pane, second pass

The b32 host tests exposed a latent client bug while adding the upload
preflight: `client_begin_listing` never reset `data_kind`, so a listing after a
transfer sent the previous `STOR`/`RETR` verb. In the b36 harness, the refresh
after an upload sent a second `STOR` and the peer saw the same file twice. b36
sets `data_kind = CDATA_LIST` whenever a listing begins; `test_client` now
uploads, then lists, and asserts `MLSD /`.

b36 also closes the four b32 gaps:

- **R21 REFRESH:** the remote ledger has a REFRESH row (six remote actions);
  it emits `UI_CMD_REFRESH` and the worker re-lists the current folder.
- **R44 unsafe names:** a listed name with `/`, `\`, `:`, empty, or `.`/`..`
  is flagged; the row keeps the red diamond, DOWNLOAD/RENAME/DELETE are dim
  with `UNSAFE NAME`, and Cross/Square refuse before a local path is built.
- **Download totals:** the listing/mark size rides on the command, `XferItem`,
  and `FtpClientTransfer`; the dock shows the total before the first byte.
- **Upload conflicts:** when FEAT advertises MLST, the client sends `MLST` before
  a STOR. An existing file asks OVERWRITE ALL / SKIP EXISTING / CANCEL once per
  batch; a directory destination fails; a server without MLST keeps the prior
  overwrite behavior. The Vita server advertises MLST, so this is the normal
  path against the console's own server.
- **Folder transfers:** R22/R23 are built on the host. A folder source becomes
  one plan with a scan, one conflict question, a copy, and, for a move, a
  verification pass before the bottom-up delete. The console rows M28-M32 are
  PENDING. A tree beyond 4,096 entries is refused before the first byte.

Host evidence: `test_client` (`test_mlst`, upload-then-list, download total
hint), `test_integration` (`test_remote_refresh`, `test_remote_unsafe_name`,
`test_upload_conflict` with SKIP/OVERWRITE/CANCEL, `test_cancel` dock total),
and `test_uistate` (`test_remote_refresh_action`,
`test_remote_unsafe_and_folder`, folder refusal in `test_marks`). The console
test is pending.

### b37 review pass

An independent review of the uncommitted Phase 6 work found five P1 and ten
P2/P3 issues. b37 fixes them and adds the missing host coverage:

- `pump_queue` no longer recurses; a 64-item SKIP batch used ~150 KiB against
  the 128 KiB worker stack.
- One `reset_remote_session` clears the queue, batch counters, conflict latch,
  remote actions, and upload preflight on DISCONNECT, CONNECT, and loss. A
  stale OVERWRITE ALL answer can no longer cross a login.
- A folder that stops at the 2000-row cap is a successful truncated listing;
  the `FIRST 2000` badge is applied with the rows it describes.
- ACTIONS DOWNLOAD at the ALL DRIVES root uses the worker's `ux0:data`
  fallback instead of failing with `PATH TOO LONG`.
- A high-risk DELETE confirmation shows the console-boot warning.
- `ftp_client_mlst` reports a lost control write instead of leaving the upload
  check latched.
- The fake peer can script MLST as unsupported, a directory, or a failure;
  the PASV test asserts the data socket dialed the control peer and reply
  port; the CANCEL test asserts `CANCELLED`, an idle dock, and a fresh prompt.

Host evidence: `test_listing_cap`, `test_remote_download_from_all_drives`,
`test_high_risk_delete_warning`, `test_upload_preflight_unsupported`,
`test_upload_preflight_directory`, `test_upload_preflight_failure`,
`test_download_conflict`, `test_mlst_send_failure`, `test_pasv_nat`, and the
strengthened `test_upload_conflict`. Nineteen suites pass with zero warnings;
ASan/UBSan are clean for integration, client, and UI state. The console test is
pending.

### M1 - ftp.gnu.org anonymous

- Steps:
- Expected: connect to first listing under 10 s; a 1 MB+ download completes
  with matching size.
- Connect to first listing: pending
- Download: pending
- Local free space: pending
- Session log excerpt: pending
- Password check: pending
- Failure class: pending
- Result: PENDING

### M2 - LAN server with MLSD

- Steps:
- Expected: MLSD is used; browse and download complete.
- Server / version: pending
- MLSD or LIST: pending
- Download: pending
- Session log excerpt: pending
- Failure class: pending
- Result: PENDING

### M3 - LAN server, MLSD disabled

- Steps:
- Expected: LIST fallback parses; browse and download complete.
- Server / version: pending
- MLSD or LIST: pending
- Download: pending
- Session log excerpt: pending
- Failure class: pending
- Result: PENDING

### M4 - DOS-listing server

- Steps:
- Expected: names, sizes, and folders parse; a download completes.
- Server / version: pending
- Observed listing: pending
- Download: pending
- Failure class: pending
- Result: PENDING

### M5 - FileZilla against the Vita server

- Steps:
- Expected: browse all three volumes; upload, rename, delete.
- FileZilla version: pending
- Volumes visible: pending
- Upload: pending
- Rename: pending
- Delete: pending
- Failure class: pending
- Result: PENDING

### M6 - Denials through the server

- Steps:
- Expected: `boot_config.txt`, `ux0:tai` upload, and volume-root delete all
  refuse; nothing is created.
- `boot_config.txt` read/write/rename/delete: pending
- `ux0:tai` upload: pending
- Volume-root delete: pending
- Post-attempt directory state: pending
- Failure class: pending
- Result: PENDING

### M7 - Second client and stop-during-write

- Steps:
- Expected: 450 to the second client; stop during a write confirms and leaves
  no partial.
- Second client reply: pending
- Stop-during-write confirm: pending
- Partial file after stop: pending
- Failure class: pending
- Result: PENDING

### M8 - Network loss and cancel

- Steps:
- Expected: server stops and reports; cancel takes effect within 5 s; no crash
  dump.
- Network loss result: pending
- Cancel latency: pending
- Crash dump: pending
- Failure class: pending
- Result: PENDING

## Adapter claims under test

| Claim | Observed | Result |
|---|---|---|
| Net init, resolve, connect, passive data, link query | pending | PENDING |
| No-network start stays OFF with a clear error | pending | PENDING |
| Free space on ux0: (and ur0:/uma0: if mounted) | pending | PENDING |
| Overwrite leaves the new file and no sidecar | pending | PENDING |
| IME opens and cancel keeps the value/focus | pending | PENDING |
| Session log contains no password | pending | PENDING |
| Listing memory footprint (2000 rows, 3 generations, ~3.4 MB) | pending | PENDING |
| Reply-line cap and mtime unit | pending | PENDING |

## Hardware findings from the first launch

The user reported these before any matrix row completed:

1. The local pane showed folders in `ux0:`, but entering a folder showed an
   empty list, and going back showed the volume empty as well.
   - b17 added an exact listing failure message, reported a mid-listing read
     error, and started at a virtual `ALL DRIVES` root. b18 showed the volumes
     and folder contents, so the remaining empty state was intermittent.
   - Root cause found in the host integration test: the app could apply a
     published listing before draining its `LISTING_BEGIN`; the later begin then
     cleared the rows. b19 applies the published generation while draining the
     end event, between begin and end (D55). Evidence: `test_integration` enters
     `ux0:`, enters `ux0:data`, and completes delete, new folder, and rename.
   - The b18 session log is still needed to confirm the exact ordering on
     hardware.
2. `FTP.GNU.ORG` failed instantly with `LOGIN FAILED - CONTROL CONNECTION LOST`.
   - b17 passes a resolver parameter block instead of `NULL`, matching the
     known-working `vita-cap-test` path, and logs `connect_fail` with the
     stage and cause. b18 writes the full UI/command/list/error trail to
     `session.log`. Evidence pending.
3. `START SERVER` stayed at `STARTING` with no IP.
   - Root cause confirmed in code: `ftp_server_start()` emits `BINDING` then
     `ON`, and the worker emitted a second `STARTING` after it returned. The
     second event overwrote `ON` and cleared the address. Fixed in b17 by
     removing the duplicate event. Evidence pending.

User-directed input and layout changes in b17:

- The local pane always starts at a virtual `ALL DRIVES` root listing `ux0:`,
  `ur0:`, and `uma0:` when mounted. Entering a volume shows its root; Circle
  from a volume root returns to `ALL DRIVES`.
- Triangle opens ACTIONS; Select opens SITES (swapped from the settled design).
  The workspace legend matches.

## Defects found

The chronological index, including each fix's hardware status and the build it
landed in, is [`FIXES.md`](FIXES.md). This table keeps the detailed test
evidence.

| Unit | Symptom | Fix | Host test | Re-run result |
|---|---|---|---|---|
| build/assets | b15 install failed at 99% with `0x8010113D` | Convert the three sce_sys PNGs to indexed 8-bit (color type 3); add `tools/check_assets.sh` to the host gate and `build.sh` | asset guard (`tools/check_assets.sh`), run by `tools/test/run.sh` and `build.sh` | b16 installed successfully |
| server/worker | START SERVER stayed at STARTING with no IP | Removed the worker's duplicate STARTING event that overwrote the server's ON event | server/worker host suites still pass; hardware pending | b17 built |
| net | DNS resolver created with a NULL parameter block | Pass a zeroed `SceNetResolverParam`; add a `gethostbyname` fallback | client suite still passes; hardware pending | b17 built |
| worker/ui | A local listing failure was published as an empty list with no message | Report the exact `FsResult`; log `list begin/open/end`; draw `LISTING FAILED` and the reason | `test_integration`, `test_uistate` pass | b17 built |
| ui/worker | Local pane needed a virtual all-drives root; Triangle/Select were the old mapping | Added `UI_ROW_VOLUME`, `worker_list_root`, root-aware parent, and swapped the two workspace keys | `test_uistate`, `test_integration`, render suites pass | b18 |
| logging | The session log missed UI, commands, listings, and errors | Added always-on structured logging, a UI log ring, 256 KiB × 3 generations, and D54 | `test_logev`, `test_handoff`, `test_integration`; password sentinel scan | b18 built |
| ui/actions | At `ux0:` every selected child was locked as `VOLUME ROOT`, so copy, move, rename, and delete were unavailable | Classify the selected source, not the pane path; keep only new folder tied to the virtual root | `test_local_actions_inside_volume_root` | b19 built |
| ui/actions | A run stayed on ACTIONS, which has no status line, so success and failure looked the same | Return to WORKSPACE after a run or confirmation; show `state->status` in the idle and actions docks | `test_action_returns_to_workspace` | b19 built |
| app/listings | A published listing could be applied before its begin event; the begin then cleared the rows and showed EMPTY | Apply the generation while draining the listing-end event, between begin and end (D55) | `test_local_file_actions` | b19 built |
| ime | `open_ime` reached the adapter, but every `begin` logged `unavailable`; new folder and rename could not proceed | Followed the SDK IME sample: `sceAppUtilInit` before the common-dialog config, concrete language/enter-button values, `supportedLanguages` + `languagesForced`, `vita2d_common_dialog_update` every frame, a short NONE grace, and the raw platform code in `last_error` | fake IME path, `test_integration` still passes; hardware pending | b20 built |
| client/log | `connect_fail` recorded only `stage=connect cls=network`, not why TCP failed | Added `FtpClientEvent.net`, set on resolve/connect failure, and logged it as `value=` | `test_connect_refused` asserts `NET_REFUSED` propagation | b20 built |
| server/log | `server_start` recorded no address or port, so the next run cannot compare the panel with the network | Log the LAN address and control port at start | server/worker suites pass | b20 built |
| worker/fsop | Rename reached the executor and the worker died with `0x30004`; `fsop_run` reserved 19,540 bytes on a 19,756-byte pthread stack, with the 8 KiB copy buffer inlined even for a rename | 128 KiB worker stack with fallback; `run_copy_file` noinline; 16-bit rollback indices; b21 `fsop_run` frame 5,476 bytes | `test_fsop_run`, `test_integration` pass | b21: rename completed on hardware; no worker crash |
| ui/actions | With the cursor on `..` (or an empty folder), copy/move/upload/rename/delete silently targeted the current folder from inside it | `UiActions.has_selection`; no selection disables every action except NEW FOLDER; the ledger/target/dock say `NO SELECTION`; a guard refuses a manually enabled action | `test_actions_no_selection`, `test_local_new_folder_without_selection` | b22 built |
| net/link | SERVER advertised `192.29.168.192` for a console at `192.168.29.192`; PC `nc` and FileZilla timed out | `inet_pton` yields network order; convert with `ntohl` before storing in `NetAddress.addr` | `test_quit_with_server` asserts the displayed `192.168.29.192` | b23 built |
| worker/fs | Free space ran `sceIoDevctl(0x3001)` on every subfolder, including `ur0:`/`uma0:`, before a memory-card warning | Cache free space per volume; query once at the volume root and only on `ux0:`; other volumes render `--` | host suites; fake free-space path unchanged | b23 built |
| net/server | 1 MiB net pool and backlog 4; VitaShell's ftpvitalib uses 4 MiB and 128 | Match the working library's pool and backlog | server/worker suites pass | b23 built |
| ui/actions | COPY/MOVE always targeted the current folder, so MOVE could not work and COPY offered to overwrite its own source | Clipboard + PASTE: COPY/MOVE freeze marks, the user navigates, PASTE runs into the destination; CLEAR cancels. Same-folder MOVE disabled | `test_clipboard_copy`, `test_clipboard_move` | b24 built |
| ui/delete | Deleted marks stayed in the pane, so the next DELETE confirmation listed already-deleted files | `prune_marks` drops a mark whose folder is being listed and whose row is gone; marks in other folders survive | `test_delete_confirm_fresh`, `test_marks_pruned_after_delete` | b24 built |
| ui/delete | The confirmation showed bare names, ambiguous when marks came from different folders | The confirmation uses full source paths in `UiConfirm.local_paths` | `test_delete_confirm_fresh`, `test_delete_high_risk_and_protected` | b24 built |
| ui/delete | A high-risk delete skipped the item list and showed only one risk path | One DELETE confirmation carries the full list, `high_risk`, and the risk path; DELETE choice sets `value=1` for the worker | `test_delete_high_risk_and_protected` | b24 built |
| ui/dock | A local delete rendered as MOVE | Added `XFER_DIR_LOCAL_DELETE`; the dock says DELETE | existing host suites | b24 built |
| ui/confirm | A worker confirmation arriving while a local confirm or IME was open was taken and dropped as `CONFIRM BUSY`; the worker stayed pending and later actions froze | Leave the handoff confirm latched until the screen is free and the IME is inactive; then feed it | host suites; the app-level deferral needs hardware | b25 built |
| client/connect | ftp.gnu.org failed at `stage=connect` after ~3.4 s; no resolved IP, raw result, or connecting state | 12 s connect / 5 s greeting / 25 s session; log the resolved IPv4 and `NetResult`; resolver-zero fallback; `CONNECTING` UI | `test_client` timeout tests, `test_integration` resolved-IP log | b26–b28 |
| client/pasv | Localhost control/login worked, then `stage=data cls=server`: the server's PASV LAN address differed from the client's `127.0.0.1` control peer and was refused | Ignore the PASV host; connect to the control peer with the reply port; first-listing 10 s, command 10 s, data idle 20 s, session 35 s; log data-connect `NetResult` | `test_reply` PASV peer/port, `test_client` `test_pasv_nat` | b28 built |
| remote/read | Opening a remote folder stayed on `READING`; status `LIST FAILED` | `OPERATION_DONE` fired while the client slot was held, so the immediate list returned `BUSY`; no end cleared `loading` | Defer refresh to the next worker step; clear `loading` on a remote error; no row reads while loading | `test_remote_navigation`, `test_remote_error_clears_reading` | b32 built |
| remote/actions | NEW FOLDER/RENAME/DELETE failed or were refused `INVALID PATH` | Remote actions went to the local `FsPort` planner; remote paths have no volume token | Route through `ftp_client_mkdir/rename/delete/rmdir`; RMD for a directory; skip the local protection table for remote | `test_remote_mutations`, `test_remote_delete_confirm_and_type` | b32 built |
| remote/disconnect | No disconnect; another site said `CONNECT REFUSED` | No action/command; `ftp_client_connect` refuses a `READY` session | DISCONNECT action; connect tears down first; clear the pane and site | `test_remote_disconnect_action`, `test_remote_disconnect_and_reconnect` | b32 built |
| remote/liveness | Header stayed `CONNECTED` after the server died | No idle probe; a half-open control channel produces no FIN | 20 s `NOOP`, 5 s reply deadline; clear site identity on loss | `test_keepalive`, `test_keepalive_timeout`, `test_idle_control_drop` | b32 built |
| remote/marks | Remote marks never pruned after a listing | `prune_marks` used the local `path_parent` on `/`-rooted paths | Remote parent helper; case-sensitive remote compare | `test_remote_marks_pruned` | b32 built |
| remote/multi | Multi-mark DOWNLOAD/UPLOAD used only the first mark | Marks expanded only for DELETE | Expand marks for DELETE, DOWNLOAD, UPLOAD | `test_remote_multi_download` | b32 built |
| ui/error-pane | A pane-less error could write `panes[-1]` | Only the upper bound was checked; the command-queue error passes `-1` | `pane` is an `int`; both bounds checked | host suites | b32 built |
| remote/refresh | `UI_CMD_REFRESH` had no action | No UI entry | REFRESH in the remote ledger; emits the existing refresh command | `test_remote_refresh`, `test_remote_refresh_action` | b36 built |
| remote/names | A remote name with `/` or `:` was flattened into a local name | No safety flag; local `last_name` splitter | Unsafe row flag, risk diamond, `UNSAFE NAME` dim/refusal; worker backstop | `test_remote_unsafe_name`, `test_remote_unsafe_and_folder` | b36 built |
| transfer/total | A download total was unknown until completion | Size never reached the transfer | Size on command → item → client; dock total from the listing | `test_client`, `test_cancel` | b36 built |
| transfer/upload | Uploads overwrote remote files silently | No remote existence check | MLST preflight + conflict prompt; CANCEL clears the batch | `test_mlst`, `test_upload_conflict` | b36 built |
| transfer/folder | A folder was queued as one RETR/STOR | R22/R23 deferred | `FOLDER NOT SUPPORTED` in the UI and worker | `test_marks`, `test_remote_unsafe_and_folder` | b36 built (deferred R22/R23) |
| client/listing-verb | A listing after a transfer sent the previous data verb | `data_kind` was not reset when a listing began | `client_begin_listing` sets `CDATA_LIST` | `test_client` upload-then-list | b36 built |
| worker/stack | A 64-item SKIP batch could overflow the worker stack | `pump_queue` recursed once per released item | Iterate instead of recursing | host suites, `test_upload_conflict` | b37 HW (operator report) |
| worker/session | OVERWRITE consent survived DISCONNECT/CONNECT | Teardown did not clear the conflict latch | `reset_remote_session` + `batch_reset` | `test_upload_conflict` CANCEL; cross-session untested | b37 HW (operator report) |
| listing/cap | A 2000+ entry folder was reported failed and wiped | A cap stop left `next` at `FS_OK` | Cap stop reports `ok=1, truncated=1` | `test_listing_cap` | b37 HW (operator report) |
| listing/flag | The truncation badge belonged to the previous listing | Flag stored after `apply_listing` | Store before applying rows | `test_listing_cap` | b37 HW (operator report) |
| actions/download | DOWNLOAD did nothing at ALL DRIVES | The ledger joined `*` with the name | Skip the pre-check for `*`/empty | `test_remote_download_from_all_drives` | b37 HW (operator report) |
| confirm/risk | A high-risk delete lost the boot warning | Only the plain delete warning was drawn | Full boot warning for high-risk deletes | `test_high_risk_delete_warning`, render | b37 HW (operator report) |
| client/mlst | A failed MLST write left the upload check latched | `client_send` failure ignored | Return `NOT_CONNECTED` | `test_mlst_send_failure` | b37 HW (operator report) |
| remote/root | The client could not open its own server's `UX0:`/`UR0:`/`UMA0:` roots | The unsafe-name guard refused Cross on every `:` row, including directories | Unsafe blocks files only; a directory still opens | `test_remote_volume_root_open` (UI + integration) | b38 built |
| ui/action-error | A refused action looked like nothing happened | The pane rendered its error only when empty; refusals set only the dock status | Error in the pane band; clears on the next key or a good listing | `test_pane_error`, `test_remote_unsafe_and_folder` | b39 built |

## File-manager slice (b19–b25)

Host evidence, driven through the real input reducer, worker, queue, planner,
executor, and fake filesystem:

- `make_app` starts at `ALL DRIVES`; `ux0:` opens from the volume row.
- `ux0:data` opens with `..`, the app data folder, and the seeded file.
- Delete goes through ACTIONS → DELETE → CONFIRM and removes the file.
- New folder goes through the IME and creates `ux0:data/NEWDIR`.
- Rename goes through the IME and turns `NEWDIR` into `RENAMED`.
- The screen returns to WORKSPACE after every run; `state->status` is the
  dock's third line, so a refusal or failure is visible.

Hardware pass steps:

1. Install `build/vitaftpshell-v01.00-b40.vpk`.
2. Launch; confirm `ALL DRIVES` lists `ux0:`, `ur0:`, and `uma0:` when mounted.
3. Enter `ux0:`, then `ux0:data`. Confirm the rows and that Circle returns to
   `ALL DRIVES` from the volume root.
4. Create a folder, rename it, and delete it. Confirm each result in the dock
   and that a failed action shows its reason in yellow. If the IME still fails,
   the log now carries the raw Sce code as `ime ... value=0x...`.
5. Mark two files. Triangle → COPY; the dock shows `COPY 2 - TRIANGLE TO
   PASTE`. Navigate to another folder; Triangle → PASTE; both copies appear
   there and the source still exists. Repeat with MOVE; the source disappears.
   A MOVE pasted in the same folder must be dim (`ALREADY HERE`).
6. Delete a marked file, then open DELETE for a different file. The confirmation
   must show the new file's full path, not the deleted one. A delete inside
   `ur0:tai` must show the full path and the risk path in one dialog; cancelling
   leaves the file.
7. Enter an empty folder. With the cursor on `..`, Triangle must show
   `NO SELECTION`; only NEW FOLDER may run, and it must create inside that
   folder.
8. Start the server. The panel address must match the Vita's WiFi address
   (b23 fixes the octet swap; b22 showed `192.29.168.192` for
   `192.168.29.192`). From the PC run `nc -v <vita-ip> 1337`. A
   `220 vitaFTPShell ready.` banner proves the listener; a refusal or timeout
   is a network/address result, not an FTP one.
9. Retry the default site and record `connect_fail ... value=...`.
10. Pull the logs with `tools/logs/pull.sh <vita-ip>` and record the exact lines
   in this file.

The server and client remain blocked on the same run: the server reached
`STARTED` in b18 without accepting a LAN client, and the default site failed
immediately. Their logs are still required before those defects can be
classified.
