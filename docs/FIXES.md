# Fix log

Chronological index of the defects fixed during Phase 5 and Phase 6. Future
sessions start here, then open the linked authoritative document.

This file is an **index**, not the full evidence record:

- [`VERIFICATION.md`](VERIFICATION.md) owns the hardware matrix, the logs, the
  core-dump analysis, and the host-test evidence.
- [`DECISIONS.md`](DECISIONS.md) owns the numbered product and architecture
  choices (D53–D166 for this period).
- [`ARCHITECTURE.md`](ARCHITECTURE.md) owns the layering and port rules.
- [`DESIGN.md`](DESIGN.md) owns the settled layout, states, and input.

## Status legend

| Tag | Meaning |
|---|---|
| `HW` | The result was observed on the console in the named build. |
| `HOST` | Host suites pass; the Vita result is not yet proven. |
| `PENDING` | Built but not yet run on hardware. |
| `PART` | One part is hardware-observed; the named remainder is not. |

Do not promote a `HOST` or `PENDING` row to `HW` without a console observation
recorded in `VERIFICATION.md`. The project stays `building` until the full matrix
passes.

## Current state

- **UX and bug pass:** the thirteen implementation units of the 2026-12-10 UX
  and bug plan (including U13's folder-scoped marks) are implemented and
  host-tested (D156-D166). The handoff build is
  `vitaftpshell-v01.01-b142.vpk`, 1,686,090 bytes, SHA-256
  `0fa52a3e813ef896173f502813e0c4855528a125b51f57595979f6acdda4dfb5`; the
  stack gate passes (fixed chain 55,616 B), the host suites, ASan, TSan, and
  the 94-state preview pass, and every console row is PENDING.
- **Current product artifact:** `vitaftpshell-v02.00-b1000009.vpk`,
  1,722,425 bytes, SHA-256
  `db6f5cbc27f90e73bccb4e509aa796cc08bcbbe242cac88afb1bbe7ed8fc21fe`.
  It is the v0.2.0 CI asset published from tag `v0.2.0` at `62e6414`, a rebuild
  of the b142 source. It adds the UX and bug pass (D156-D166): the terminal
  clears, the lost-session reconnect, absolute pane keys and cursor memory, the
  one-row stick, the one-line preview band, the rail hint, direct ZIP creation,
  the server rename and symlink fixes, the new-text-file flow, the lazy
  read-only probe, the bind-failure line, and the folder-scoped marks (D166).
  The host gates and the stack gate passed; the console rows are PENDING.
  https://github.com/ghostmeson/vitaftpshell/releases/tag/v0.2.0
- **Previous handoff:** `vitaftpshell-v01.01-b141.vpk`, 1,686,047 bytes,
  SHA-256
  `19c1e154e64e2e7372bff297dbd44cb0c8ac40bc8a648de3d8aaa7d4d631f917`;
  the review-hardened UX pass before U13. Its console rows are PENDING.
- **Last console-verified artifact:** `vitaftpshell-v01.00-b136.vpk`, 1,675,920
  bytes, SHA-256
  `9222ce1d73ec08f43793bcc0fb2f9f5603ee689c123321a90d60090fc75f75aa`.
  It adds the UI regression fix (D155): alpha-blended masks, the one-stroke
  active pane, the cursor-row Cross verb, the server port focus and attached
  address, the singular confirm count, the grammatical COPY/MOVE consequence,
  and the SITES/card/editor/server fits. M88 passed on a PCH-1000 on
  2026-12-10, so the fix carries `HW` evidence. The v0.1.1 release is the
  b1000007 CI rebuild of this source.
- **Verified matrix artifact:** `vitaftpshell-v01.00-b135.vpk`, 1,675,946
  bytes, SHA-256
  `91c91e23442020ef121ff466b946f881b899b822b1152c7edaf3684219310cde`.
  It adds the UI polish (D140-D153) and its review fixes on the b133 editor;
  the D95 console pass on 2026-12-10 made all 87 matrix rows PASS, so the
  project is `verified` for that matrix (D154 records M24's PCH-1000 `imc0:`
  leg as N/A).
- **Previous product artifact:** `vitaftpshell-v01.00-b132.vpk`, 1,674,445
  bytes, SHA-256
  `1f61e4ab5de9e1443170cb2ef7b69f12ecde8b2cbbc51db8a617431b0aed1b16`;
  it added the code-review fixes.
- **Earlier editor artifact:** `vitaftpshell-v01.00-b131.vpk`, 1,673,916
  bytes, SHA-256
  `a656ddf64a61be8ee1b03d3df6ce20330f9b678c999fb19f6504253102b5331e`;
  it added the text editor and the simplification pass.
- **Earlier editor artifact:** `vitaftpshell-v01.00-b130.vpk`, 1,674,165
  bytes, SHA-256
  `ed55e25e6da5cb76cb4c83510bf47572247d069cc3098da6403eb2f52ee8dfea`;
  it added the text editor before the simplification pass.
- **Earlier power artifact:** `vitaftpshell-v01.00-b125.vpk`, 1,634,552 bytes,
  SHA-256
  `5a03b1a05a7cbf0798946797f5302fa04b934c2e16c5ba31a287cf0c4418be0c`;
  it added the dedicated auto-suspend tick thread (D128), whose console rows are
  PENDING.
- **Earlier power artifact:** `vitaftpshell-v01.00-b124.vpk`, 1,634,145 bytes,
  SHA-256 `88dc2696ee2519b87f88ac55f0acceb3d149a4d9e79481c412ea93d840a77c6c`;
  it added the shell-event setup (D127), but the power button still slept.
- **Earlier archive builds:** b123 (1,633,871 bytes, SHA-256
  `de33f517eda3b75a03df5561a1e4217a9e4df735427800a97e8f54d905757b78`), b115
  (1,611,127 bytes, SHA-256
  `4d245b3ab91b01566e55a5e376898936f2c13c88657072f4abd85b91e9723a07`), b114
  (1,611,077 bytes,
  `50387111f1703c488ae20bcc1fd1efcd7c09b600cae703628f593d20dee28610`), the
  b116 CI build that pruned b115 from `build/`, b113 (superseded by b114), and
  b112 (the earlier two-zone build). The source and hashes stay recorded.
- **Specimen:** the b101 three-band face/size VPK was pruned by the b106
  product build. Its source was reverted; `BUILD_NUMBER` is 133.
- **Power-button boundary:** D129 records that a manual power press is the
  console's normal standby and is not intercepted. The b133 artifact and the
  power hold remain; M67/M68/M70 test idle auto-suspend only.
- **Latest hardware-observed build:** b77 (operator report, 2026-11-17,
  PCH-1000): copy, paste, new folder, rename, and delete work across both local
  panes; the remote client and the server work; the ACTIONS menu works; the
  local/remote switch preserves state; a successful SITES connect closes SITES
  and focuses the remote pane; the stick moves the selection and the workspace
  wraps. M25, M26, and M27 are PART.
- **Previous hardware-observed build:** b60 (operator report, 2026-11-15):
  FileZilla upload and download work with two sessions; the app-local client
  transfers on all three volumes. The session log is `logs/session-b60.log`.
  b43 (2026-11-14) is the last row-level operator report: copy, paste, new
  folder, rename, and download work and the dock words read correctly. b49
  added the parallel lanes; b40 crashed (four core dumps analysed in
  `VERIFICATION.md`). b28, b32, b36, b38, and b39 were not separately tested.
- **Latest hardware evidence:** the b77 operator report (M25/M26 PART) in
  `VERIFICATION.md`; `logs/session-b60.log` (FileZilla two sessions;
  STOR 265,539 and 786 bytes, RETR 786 bytes, all 226; app-local transfers on
  `ux0:`, `ur0:`, and `uma0:`); `logs/session-b57.log` (the old global-busy
  failure); `logs/b20/` (worker-stack core); `logs/b18/` (first diagnostic log).
  The `logs/` tree is local and git-ignored; copy it with
  `tools/logs/pull.sh <vita-ip>`.
- **Matrix:** the b58 self-connection upload and download pass on hardware.
  b60 accepts up to four clients with one data transfer at a time (D86);
  FileZilla's browse and transfer connections both connect, and its upload and
  download pass. b77 ran on a PCH-1000 on 2026-11-17 and moves M25, M26, and M27
  to PART; its report does not exercise M24's mount and read-only surface, and
  M27's site-book wrap, dock entry, and clamping remain unobserved. The feature
  rows M28-M32 (b85), the clipboard row M35, and the type rows M36-M38 (b112
  host) are PENDING. The launcher and LiveArea rows M33-M34 are PENDING; the
  art has not been seen on a console. M5 remained
  PART only for a FileZilla rename/delete and the full three-volume browse;
  M10, M13, M14, M25, M26, and M27 were partly observed. The b135 pass on
  2026-12-10 completed them and every other row: 87 PASS, 0 PENDING, 0 PART,
  with M24's `imc0:` leg N/A on the PCH-1000 (D154).

## UX and bug pass (host)

The 2026-12-10 UX and bug plan's eleven implementation units: the cleared state
after a job, absolute pane keys and folder memory, the one-row stick, the
one-line preview band, the rail hint, direct ZIP creation, the remote save and
symlink fixes, the new-text-file flow, read-only detection, and the server bind
failure. The rows are `HOST`; the handoff build is
`vitaftpshell-v01.01-b141.vpk` (1,686,047 bytes; SHA-256
`19c1e154e64e2e7372bff297dbd44cb0c8ac40bc8a648de3d8aaa7d4d631f917`). Every
console row is `PENDING`; the operator's pass records those rows in
[`VERIFICATION.md`](VERIFICATION.md).

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| host | Copy, delete, install, extract, and compress left both panes' marks armed, and a paste left its clipboard set armed → the batch terminals never cleared either (D18, D109) | Record the mark-consuming operation id and the paste's clipboard generation; clear marks at the local batch or last per-item terminal only on a match, consume the paste's set, and leave a single-row operation untouched (D156) | `test_uistate` batch and per-lane terminals, cancelled paste, newer COPY, single-row exception; `test_integration` copy-paste and remote download-paste | `HOST` (console PENDING) |
| host | A lost remote kept its listing and a stale file selected, and ACTIONS offered no reconnect → `UI_EVT_SESSION_LOST` left the rows and selection and the remote order had no reconnect row | Clear `rows`, `row_count`, `selected`, `scroll`, and the cursor memory; keep the dim last path and `NOT CONNECTED`; add `RECONNECT` and switch-to-local to the lost ACTIONS | `test_uistate` lost event, reconnect command, path restore; `test_render_screens` lost view | `HOST` (console PENDING) |
| host | L/R toggled slots rather than naming a pane, the d-pad could not enter or leave folders, and a folder forgot its row → toggle semantics and one remembered cursor name | Absolute L1/R1 with a repeated-key no-op in every handler including the preview card; Left/Right parent/enter; an eight-entry per-pane LRU `{path, name}` table cleared on session loss, volume-root change, and view switch (D157) | `test_uistate` absolute keys, preview no-op, file-row no-op, eight-folder eviction; `test_render_workspace` round trip | `HOST` (console PENDING) |
| host | A full stick tilt jumped up to five rows and the list wrapped past the user's place → the step scaled with deflection and wrapped | One row per tilt with a 140 ms repeat falling to 50 ms after 600 ms held; clamp the workspace and site-book selection (`wrap = 0`) while the d-pad keeps wrapping; leave the preview scroll and editor pan on their magnitude (D158) | `test_input` one-row step and acceleration; `test_uistate` clamp, d-pad wrap, site book, editor pan, card scroll | `HOST` (console PENDING) |
| host | The preview named the pane and folder on two lines and spent a row on `ROW n OF m` → a two-line band with a counter and no size beside the path | One `LOCAL:`/`REMOTE:` line with a white label, dim leading-`..` path, size/type at the right, the archive path plus entry size/type, the entry name in the crumb, and red `CLOSE` only; the band height and the worker's text window follow (D159) | `test_render_screens` leading fit, colours, archive binding, red CLOSE, right local view, absent counter | `HOST` (console PENDING) |
| host | The editor rail gave no cue that Triangle opens `COMMANDS` → the header drew the title alone | Draw a bare white `△` before `COMMANDS`, keeping the legend and the Triangle toggle unchanged | `test_render_screens` rail header and legend | `HOST` (console PENDING) |
| host | COMPRESS opened a password card whose `SET PASSWORD` answer was always refused → the D123 creation stage stayed wired to the console | Delete the creation password stages, the prompt and apply helpers, the `SET PASSWORD` choice, and the card; go from the target answer to preflight; keep the host-only `passphrase` hook for tests (D164) | `test_integration` direct creation and existing target; `test_uistate` absent card | `HOST` (console PENDING) |
| host | Editing a file on the app's own server failed at the commit with `450 Path busy`, and a symlink preview failed as `FILE LARGER THAN CONFIRMED` → the server saw the editor's own target hold, `RNTO` called the replace-unknown rename directly, and a symlink row used the link text length as its size | Exempt the editor's own commit from the target hold; give `server_handle_rnto` the `.vtps.old` aside fallback and report `SERVER CANNOT REPLACE` with no direct overwrite; keep the `.vftp.part` source denial; set `size_known = 0` for `LISTING_OTHER` so the preflight resolves the real size (D160) | `test_integration` remote save reaches `SAVED`; `test_server` aside swap; `test_path` part denial; `test_app_thread_xfer` symlink size | `HOST` (console PENDING) |
| host | There was no way to start a text file on the console → no `NEW TEXT FILE` row and no untitled editor state | Add the row after `NEW FOLDER` with its gating; open an `UNTITLED` buffer; ask the name on save, append `.txt`, and confirm an existing name; create the file only through the atomic save, keeping the buffer and name on failure and creating nothing from an untouched Back (D161) | `test_uistate` row order and gating; `test_integration` name normalization, overwrite confirm, failed save, Back close | `HOST` (console PENDING) |
| host | A read-only remote was discovered only when a write failed, and one blanket `READ ONLY` dimmed six rows → no per-folder permissions and no badge | Probe lazily on ACTIONS open (`MKD`/`RMD` plus `STOR`/`DELE` on `.vtps.probe`), stamp only a 550-class first refusal, gate each row by its own bit, show no badge when unknown, and draw `READ ONLY` in red in the band's value slot without hiding the name (D162) | `test_uistate` observed, unknown, and leftover bits plus re-prepare; `test_render_screens` badge and disabled rows; `test_integration` probe and early editor refusal | `HOST` (console PENDING) |
| host | A busy port reported a transient dock status and left START focused → the bind failure carried no screen error or port focus | Carry the error and a port-focus flag on the server-state event; draw the red error line, focus the port row, keep START available, and clear the line on a successful start or a port change (D163) | `test_uistate` bind and no-network focus plus clear; `test_integration` failed listener and retry | `HOST` (console PENDING) |
| host | Copy-then-paste left the copied marks armed, and the review found the commit exemption keyed on a client-supplied filename, an aside that could displace a directory, a probe that could adopt a pre-existing `.vtps.probe`, a carried 55x on a transport failure, a new remote file replacing an unconfirmed name, and a permission refresh resetting the ledger cursor | Make the paste terminal consume the marks its set came from; record the editor's exact commit pair and consume it one-shot; scope the aside to that commit and refuse a directory target; stat the probe path first and report/retry every leftover; report a reply code only for a server cause; prompt on an unknown new-file existence answer; preserve the selected ledger row across a re-prepare; split the server focus into KEEP/START/PORT (D165) | `test_uistate` paste terminal, ledger keep, bind focus; `test_server` exact-pair, plain-rename, directory-target, rollback; `test_client` reply-code reset; `test_integration` existing probe, refused DELE, unknown-STAT save; `test_fileicon` `.vtps.old` debris | `HOST` (console PENDING) |
| host | Marks stayed armed after the pane moved to another folder, so the band reported `n MARKED` for rows the user could not see and a later action used an invisible set → `UI_EVT_LISTING_BEGIN` cleared marks only on a volume or session change, and `prune_marks` kept a set whose rows were in another folder | Clear the pane's marks when the listing reports a different path; a same-folder reload, L/R, and a right-pane switch keep them, and the clipboard still carries a set across folders (D166) | `test_uistate` local and remote navigation clear, same-folder reload keep, L/R keep, volume change | `HOST` (console PENDING) |

## UI regression fix (b136, host)

**Symptom:** the UI polish emission drew solid quads on the console: the band
strips were white bars, the wordmark a yellow rectangle, and the pane and
editor blooms solid bars, while the host previews showed the falloff. The
console's additive blend is ONE/ONE and discards both the mask alpha and the
tint alpha; the host shim scaled additive by source alpha, so the preview and
the host tests agreed with each other and not with the hardware. The same
screens showed a doubled active-pane stroke, `SEND` on a file the reducer
opens, an invisible port focus, `1 ITEMS`, an orphaned `PASTE.`, and long
values touching or leaving their columns.

**Fix:** U1 through U7 of the 2026-12-10 UI regression plan: alpha-blend the glow, fade,
and flat wash; model ONE/ONE in the shim and trace the blend; keep one 1 px
pane stroke; derive the Cross verb from the cursor row (`OPEN`/`INSTALL`) in
the legend and dock; derive the server port focus from `!focus_start` and
attach the address port; singularize the count through `fmt_count`; rewrite
the local COPY/MOVE consequence; and fit the SITES name, card LOGIN, editor
user values, and server client address.

**Evidence:** `./tools/test/run.sh`, `./tools/test/asan.sh`,
`./tools/test/tsan.sh`, `./tools/preview/run.sh` (95 states), the docs gate,
and `./build.sh` pass. The new tests are red on the pre-fix code: the
gray-field and additive-model cases (`test_draw_masks`), the band/wordmark
pixels and one-stroke column (`test_render_workspace`), the reducer-driven
port focus and address (`test_render_screens`), the singular count, the
consequence wrap, and the long-value fits. The build emits b136; the stack
gate reports 61,092 B; the font link has PVF and no PGF or Spleen.

**Console:** PASS. The operator flashed b136 on a PCH-1000 on 2026-12-10 and
reports every matrix row, including M88, passed as specified: the falloff at the
wordmark, band strips, active pane, and editor focus; one pane stroke; `X OPEN`
or `X INSTALL` by row; the port focus with `EDIT PORT`; `1 ITEM`; the corrected
consequence; and one `host:port` format. The b135 M9 PASS covers the old
pixels and does not sign off the corrected emission; M88 does.

**Review:** the focused review (correctness plus a local adversarial read; the
cross-model peer is prohibited by the workspace model rule) returned Ready to
merge. The one plan-scoped finding is the bind-failure preview focus, already
recorded in the plan's Scope Boundaries as a separate signal job; the `.pkg`
legend wording was corrected in `docs/DESIGN.md`. The review's non-blocking
notes: `pane_outline`'s offset parameter is now always 0 (cleanup), and the
client-address fit is limited by the 32-byte field.

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b136 | Solid band strips, wordmark pool, pane bloom, and editor bloom → the console's ONE/ONE additive blend discards the mask and tint alphas; the shim scaled by alpha | Alpha-blend `draw_glow`/`draw_fade`/`draw_flat_wash`; model ONE/ONE for textures and rectangles in the shim; add the trace `additive` flag | `test_draw_masks` gray-field, additive-model, and degraded cases; `test_render_workspace` band/wordmark pixels | HW |
| b136 | Active pane drew two yellow strokes → `pane_outline` ran at offset 0 and offset 1 | Keep the 0-offset stroke only | `test_active_pane` line and pixel-column assertions | HW |
| b136 | Legend read `SEND` on files and marked sets; dock read `X TO SEND` → the verb ignored the reducer's Cross | `ui_state_row_is_vpk`; `OPEN`/`INSTALL` from the cursor row; both dock hints | `test_open_verb` plus the reducer command assertion | HW |
| b136 | Port focus never drew and the legend never said `EDIT PORT` → `port_focus` had no production writer | Derive from `!focus_start`; legend and dock name `EDIT PORT`; attach the address port | `test_server` focus through the reducer; `test_server_port_editor` `STOP THE SERVER FIRST` | HW |
| b136 | Confirm count read `1 ITEMS` → no singular branch | `fmt_count` in the known and unknown branches | `test_confirm` one-directory, one-file, and three-item cases | HW |
| b136 | COPY/MOVE consequence ungrammatical and orphaned `PASTE.` → the old string | `COPIES`/`MOVES` the marks or this item to the clipboard; wrap asserted | `test_actions` | HW |
| b136 | Long SITES name touched the host; long card LOGIN, editor, and server values left their regions → missing or wrong fits | 256 px SITES name; label-aware LOGIN and editor fits; runtime-fit client address | `test_sites`, `test_editor`, `test_server` long fixtures | HW |

## Host test flake (b135, host)

**Symptom:** `test_app_thread_xfer` failed at the preview-queue case under the
full ASan run (`preview.state == UI_PREVIEW_TEXT`) while passing standalone.
The test stopped at the first state that was neither `QUEUED` nor `DECODING`,
which can be `READING` or `FETCHING_TEXT`, then asserted `TEXT` immediately.

**Fix:** wait for `UI_PREVIEW_TEXT` through the existing `wait_preview_state`
helper instead of the first non-queued state. Test-only; no app behavior
change. Host suite, ASan, and TSan pass.

## Host test flake (b142, host)

**Symptom:** `test_app_thread_xfer` failed its STOR-capture assertions
(`n == 5` / `memcmp(stored, "hello", 5)` in `test_remote_editor_new`, and the
same shape in the editor-save case) under the TSan step on CI, while the host
suites, ASan, the preview, and the TSan negative control passed.

**Cause:** a test-harness timing race. The test reads the fake peer's
`stor_capture` after `wait_editor_saved`, but the peer thread can still be
between the data drain and the capture append, and the read had no lock to
order it with the append. It is not a product failure.

**Fix:** guard the fake peer's STOR capture with a mutex and add
`wait_stor_bytes` to the two editor-save assertions, so the test waits for the
expected capture length. Test-only; the host suite and TSan pass. Re-run the
job only if the flake still appears on an older commit.

## Release pipeline (2026-12-10, host)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| release dry run 48463176928 | The build job failed at setup: `actions/upload-artifact@v8` does not exist (the latest is v7.0.2) | Use `upload-artifact@v7` in the build job; `download-artifact@v8` is valid | The next dispatch reached the build | `HOST` |
| release dry run 48466012359 | The static link failed on a duplicate `z_errmsg` between the image's `libz.a` and `libturbojpeg.a`; `LDFLAGS` did not reach the CMake link line | Add `target_link_options(vitaftpshell PRIVATE -Wl,--allow-multiple-definition)` | The next dispatch passed the build; the tag run published | `HOST` |

## Text editor (b133, host)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b133 | The horizontal pan scrolled without bound and, once the text was out of frame, could not be brought back: the step was measured from the already-sliced visible window, so it became zero at the end, and the offset was never clamped | Move the pan math to `textbuf_pan` over the longest line with a byte clamp; `UI_CMD_TEXTEDIT_PAN` carries a signed column delta and the worker publishes the clamped offset | `./tools/test/run.sh` (reducer regression with sliced republishes, `textbuf_pan` unit test, 7,000-byte line clamp), `./tools/test/asan.sh`, `./tools/test/tsan.sh`, `./tools/preview/run.sh` (91 states), `./build.sh` b133, stack gate 61,092 B | `HOST b133 (M74-M87 PENDING; no console claim)` |
| b132 | The code review found that a text change applied while a local save streamed could tear the write and be marked saved; a remote OVERWRITE answer silenced later REMOTE CHANGED prompts; a pane STAT could be consumed as the editor's; a reconnect never deleted a leftover `.vtps.part` and the remote listing showed it | Refuse the mutating commands while the local save streams and mark saved at the generation captured at stream start (D138); split the open-size and save-overwrite acceptances and clear the save latch at every terminal; claim a STAT only when the editor started it; delete the remembered temp on reconnect with `TEMP LEFT AS <name>` on failure; hide `.vtps.part` rows; add the multiline IME `[C]`; fold the spool spellings and drop the two pass-through helpers | `./tools/test/run.sh` (mid-save refusal, second REMOTE CHANGED prompt, temp-name match, shrunken-writer bound, reducer guards, card render), `./tools/test/asan.sh`, `./tools/test/tsan.sh`, `./tools/preview/run.sh` (91 states), `./build.sh` b132, stack gate 61,092 B | `HOST b132 (M74-M87 PENDING; no console claim)` |
| b131 | Text could be previewed but not edited; system-path edits had no recovery copy, and a remote edit had no safe temp-plus-rename path | Add the worker-owned line-list document and window lane, the editor job and fourth reserve lane, the 2,048-unit multiline IME carriers, the `.vtps.bkp` pre-edit copy and server-private remote leaf, the local and remote saves, the ninth screen and rail, and the queued cancel | `./tools/test/run.sh`, `./tools/test/asan.sh`, `./tools/test/tsan.sh`, `./tools/preview/run.sh` (91 states), `./build.sh` b131, stack gate 61,100 B | `HOST b131 (M74-M87 PENDING; no console claim)` |

### Review pass (b132): finding disposition

The independent `ce-code-review` pass (run `20261209-205552-369e44f9`, eight
reviewers, full depth, verdict `Ready with fixes`) confirmed 17 findings against
the editor branch. This table records where each one went; nothing was dropped
silently.

| # | Finding | Disposition |
|---|---|---|
| 1 | Editor commands mutate the document mid-save | Fixed: the mutating commands are refused while the local save streams, the save marks the generation captured at stream start, and the writer stops at the end of the line list (D138) |
| 2 | Editor job adds 2,100 lines to `worker.c` | Deferred: a mechanical extraction of the job behind an opaque handle; it changes no behavior and is safer after the console pass |
| 3 | One shared `remote_unknown_ok` latches the staleness prompts | Fixed: the open-size and save-overwrite acceptances are separate fields and the save-side latch clears at every terminal |
| 4 | Backup-failed transition copy-pasted four times | Deferred: a consolidation that needs new coverage for the four failure branches |
| 5 | Reconnect never deletes a leftover remote temp or reports `TEMP LEFT AS` | Fixed: the temp path is remembered and deleted on reconnect; a refused delete reports `TEMP LEFT AS <name>` |
| 6 | Editor save steals the pane's in-flight STAT | Fixed: a STAT is claimed only when the editor started it, so the pane probe keeps its answer |
| 7 | Remote session-loss and reconnect paths untested | Deferred: needs a peer-drop harness; recorded as a test gap in the review and below |
| 8 | Find next/previous policy lives in `worker.c` and is untested | Deferred: move to `textbuf_find_step` with forward/backward/wrap cases |
| 9 | Remote save-stage sets duplicated between CLOSE and CANCEL_SAVE | Deferred: stage predicates; behavior-preserving consolidation |
| 10 | Remote `.vtps.part` temp never hidden from the listing | Fixed: `editplan_remote_temp_is` skips it before the row is collected (R27, M82) |
| 11 | `queued_save` duplicated through four structs | Deferred: derive it from `save == UI_TEXTEDITOR_SAVE_QUEUED`; touches three structs |
| 12 | Line-terminator rule reimplemented four times | Deferred: one `term_bytes` helper; the current copies agree and the change touches the serialization core |
| 13 | Find/replace card body has no render test | Fixed: `test_texteditor_cards` renders the find, replace, and close cards |
| 14 | `save.bin` spool path built by eight ad-hoc calls | Fixed: `PATH_EDITOR_SPOOL_OPEN/REFRESH/SAVE` in `path.h` |
| 15 | `te_path_reason` is a pass-through | Fixed: deleted; `path_result_reason` is called directly |
| 16 | `editplan_save_local` only forwards to `stream_to_temp` | Fixed: the public name is the implementation |
| 19 | IME multiline option carries no `[C]` marker | Fixed: the adapter names the claim and M80 as the console check |

The deferred items stay open as editor follow-ups; none of them is a
correctness, safety, or requirement gap.

## UI polish (host)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| host | The CONFIRM option row and its 4 px focus ring drew 6 px outside the card body: the 300 px card still carried the 32 px bar and the old insets, so the 40 px slabs at body `+209` crossed the body's bottom edge | Grow the safe area to 600 × 320 at y 112, move the body to `{202, 155, 556, 255}`, keep the option row at body `+209`, and assert body containment in `test_render_screens` (D144) | `test_render_screens` (`check_confirm_body_containment`, the editor cards), `./tools/test/run.sh`, the 91-state preview sheet | `HOST` |
| host | The ACTIONS target rule was inset 14 px on its left and 26 px on its right, so it did not match the panel's shared right edge | Draw the rule through `ui_hair` from 596, 332 px wide, ending at 928; every screen's right edge now reads `LAYOUT_RIGHT` (D140) | `test_render_screens` (`trace_has_line`/rule checks), the host sweep for literal 928, `./tools/test/run.sh` | `HOST` |

## Power tick thread (b125)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b125 | b124 initialized the shell events, but the auto-suspend tick was renewed by the main loop, which can stall in `vita2d_end_drawing`'s vblank wait once the display turns off | Move the tick to an adapter-owned 10-second `sceKernelCreateThread` thread, as VitaShell's `power_tick_thread`; keep the main-loop tick as a fallback and log each `power hold on`/`off` transition | `psp2_power.c` thread, the b125 ELF imports `sceKernelCreateThread`/`StartThread`/`DelayThread`, `./tools/test/run.sh`, the `power hold` log line; console: `build=125`, `power hold on`, a manual press still enters standby, accepted by D129 | `HW b125 (hold active; the manual power button is D129; auto-suspend rows PENDING)` |

**Console result:** b125 ran with `app_start ... build=125` and
`power hold on`; a manual power press still entered standby. D129 accepts that
as the console's behavior and rewrites M67/M68/M70 to test the auto-suspend
path with no manual press. The hold, the log line, and the dedicated tick
remain.

## Power hold shell events (b124)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b124 | Pressing the power button once during the server or any job blanked the screen and suspended the console, so the server and transfers stopped | `psp2_power.c` took `sceShellUtilLock(PS_BTN)` without `sceShellUtilInitEvents(0)`, so the lock was inert; the return was discarded and the ten-second tick only covers idle auto-suspend | Add the one-time event setup to `PowerPort.init`, call it from `app_create` before the worker thread, check the lock/tick returns, keep the tick when the lock fails, log a failed setup, and add the `check_power_init.py` host guard | `check_power_init.py`, `test_ports`, `test_integration` (`test_power_init_on_start`, `test_power_hold_server`), `./tools/test/run.sh`; the b123 ELF imports no `sceShellUtilInitEvents`; b124 console: the press still slept | `HW b124 (init fixed the inert lock; the manual power button is D129)` |

## Two-zone UI type (b112, host)

The two-zone pass lands in units U1 through U5 of the
[two-zone type plan](plans/archive/2026-12-02-2132-feat-two-zone-type-plan.md). It
supersedes D115's one-size rule with D121; the b106 row below records the
superseded pass. The host suites pass; M36/M38 run in the D95 freeze pass.

| Build | Symptom | Cause | Fix | Evidence | Status |
|---|---|---|---|---|---|
| b112 | **The one-size UI flattened the fixed chrome.** | D115 put every string on PVF 18; the server `ON` no longer dominated its readouts, the dock state word no longer separated from its subject, and the confirm title and item list looked alike. | D121 splits the type by role: the fixed chrome returns to the 5x7 stencil at the 5.0/3.0/2.0/1.5/1.5 ladder with the wordmark at 4.0; the panes, the card body, and user-typed names stay PVF 18; runtime replies fall back per string; the HERO inversion band retires; the role table owns face and size; the literal manifest guard fails closed and checks the full stencil alphabet. | 27 host suites, ASan, TSan, the 69-state preview, the text-size guard, the semantic pin, the docs gate, the link gate, and the b112 build; the ce-code-review receipt (6 primary findings: 4 applied, 1 rejected, 1 plan-pinned and unapplied); host run | `HOST b112` |

## Archive extraction and ZIP creation (b114, host)

The local archive pass lands in the twelve units of the
[archive plan](plans/archive/2026-12-03-0915-feat-archive-extract-zip-create-plan.md).
D122 records the feature; D123 records the AES stop condition. The archive
console rows M45-M56 are PENDING; the project stays `building`.

| Build | Symptom | Cause | Fix | Evidence | Status |
|---|---|---|---|---|---|
| b114 | **The 3.0 confirm warning touched the choice focus outline.** | The shell body put the choices at 360 while the warning kept its 336 row. | Move the 40 px choice row to 366 in the frame's bottom inset; keep CANCEL first and every label unchanged. | `test_render_screens`, the 84-state preview | `HOST b114` |
| b114 | **A held sidecar could be hidden by the archive target claim.** | `reserve_claim_target` checked only the target, then added both sidecars without a conflict test. | Check the target and both sidecars before adding any claim; release leaves none of a refused claim. | `test_reserve` | `HOST b114` |
| b114 | **A 10-line preview lost its last line.** | `app.c` still computed `scroll_max` from the old 11-line window after the shell body became nine lines (eight with the footer). | Use nine lines, eight when the truncated footer takes a row, and share the body-derived window. | `test_render_screens`, `test_uistate`, preview | `HOST b114` |
| b114 | **Single-file gzip/bzip2/zstd extraction was refused.** | `archive_scan_open` never enabled libarchive's raw format. | Enable raw for the scan only; the card stays strict; the stream writes the stem file and no report. | `test_decode`, `test_integration` | `HOST b114` |
| b114 | **A raw stream was skipped at the wrapper parent, and a plain file looked like a raw entry.** | The write pass required every target's parent under the wrapper; the raw scan accepted any file as one `data` entry. | Skip the parent ensure for a stream; refuse a lone raw `data` entry for a non-archive name (`NOT AN ARCHIVE`), and call a compressed tar fallback `CORRUPT ARCHIVE`. | `test_integration` | `HOST b114` |
| b114 | **AES password creation and decryption do not work on the console.** | VitaSDK 3.8.9's `archive_cryptor` stubs `pbkdf2_sha1`/`aes_ctr_*`; no mbedcrypto is linked. | D123: `SET PASSWORD` refuses `ENCRYPTION UNAVAILABLE`; the one-field prompt serves ZipCrypto; AES reads fail visibly. The host AES writer/reader tests still pass. | host AES tests; static libarchive disassembly; console rows M46-M47, M49-M50 PENDING | `HOST b114` / console PENDING |

## Code review fixes (b115, host)

The full eight-lens `ce-code-review` run `20261203-200028-80bb2c90` returned
`Ready with fixes`. The confirmed findings are applied in `b207599`/b115; the
four rejected findings and the three unapplied P3 items are recorded in
[`VERIFICATION.md`](VERIFICATION.md) and the review artifact.

| Build | Symptom | Cause | Fix | Evidence | Status |
|---|---|---|---|---|---|
| b115 | **Extraction ran at about 1 MiB/s.** | The archive step budget was one 8 KiB chunk and the worker slept 8 ms after every step. | Raise the archive step budget to 64 KiB, keep the 8 KiB read chunk and per-chunk cancel, and grow the cancel fixture/fake cap so a mid-entry temp is still proven. | `test_integration` cancel test; stack gate; host | `HOST b115` |
| b115 | **The overwrite prompt under-reported a large replacement.** | The true total was copied from the 16-name prompt list; free space summed only those 16. | Keep the true `replace_count`/`replace_bytes`, render `N OF M FILES WOULD BE REPLACED`, and use the true bytes in the preflight. | >16-collision test; `test_render_screens`; host | `HOST b115` |
| b115 | **A recovered `.vftp.old` was replaced without TARGET EXISTS.** | The target preflight stat'd only the target; `ftp_temp_open` recovered the aside later. | Treat a lone aside beside a missing target as an existing target so the confirm is asked; CANCEL leaves the aside. | `test_integration` recovered-aside test; host | `HOST b115` |
| b115 | **A multi-entry archive renamed `.gz` was treated as a stream and ended success.** | Stream mode was chosen from the filename; the lone-raw-entry guard was skipped for streams. | Accept STREAM only for exactly one raw `data` FILE with unknown size; otherwise refuse before the wrapper. | `test_integration` multi-entry `.gz` refusal; genuine `.gz`/`.bz2`; host | `HOST b115` |
| b115 | **EXTRACT refused an ISO the card extracts.** | `row_is_archive` accepted the archive icon and non-pkg package, not `FILE_ICON_DISC`. | Accept `FILE_ICON_DISC` for ISO; `.pkg` stays out. | `test_uistate` `.iso`/`.pkg`; host | `HOST b115` |
| b115 | **Password footer color keyed off the rendered string.** | `strcmp(error, "PASSWORD REQUIRED")`. | Add `UiPasswordError` and switch on it; keep the same colors and strings. | `test_uistate`/`test_render_screens` footer states; host | `HOST b115` |
| b115 | **Archive extension and password-stop knowledge was duplicated.** | Three private suffix loops and four copies of the password ladder. | One `archive_name_classify` suffix helper and one archive password-outcome helper. | `test_archive_plan`/`test_integration`; host | `HOST b115` |
| b115 | **The stream test skipped exactly the failure it should catch.** | It returned success on `NOT AN ARCHIVE`. | Remove both skip branches and assert the stem output unconditionally. | `test_integration`; host | `HOST b115` |
| b115 | **Dead slot-policy helpers and an untagged Vita locale claim.** | `archive_wrapper_slot`/`archive_creation_slot` had no caller; the writer's "C" locale sentence lacked `[C]`. | Delete the helpers and `test_slots`; tag the claim and list it. | `test_archive_plan`; docs gate; host | `HOST b115` |

**Unapplied P3 (recorded, not fixed):** #18 the created-wrapper cleanup when a
cancel leaves an implicit parent directory; #19 the `UI_FIELD_ARCHIVE_PASSWORD`
cast sentinel; #20 the `UI_PASSWORD_MAX`/`WORKER_PASSWORD_MAX` static assert.
The console rows M45-M56 remain PENDING and `verified` is not claimed.

## CI fix (b116, host)

| Build | Symptom | Cause | Fix | Evidence | Status |
|---|---|---|---|---|---|
| b116 | **A failing sink close reported a successful archive on Ubuntu CI.** | libarchive may invoke the client close itself and still return OK; `close_sink` remembered only that the sink had closed, not that it failed. | Remember the failed close and return it from later `close_sink` calls; keep the existing `test_decode` failing-sink case as the regression. | `test_decode` on macOS and the GitHub Ubuntu run; host | `HOST b116` |
| b116 | **The TSan ordering build failed to link.** | The narrowed handoff build listed `uistate.c` but not the `archive_plan.c`/`fsop_plan.c` sources its new archive calls need. | Add both policy sources to that build; the negative ordering check, the threaded app, and the threaded transfer then pass. | `./tools/test/tsan.sh`; host | `HOST b116` |
| b116 | **Ubuntu's LeakSanitizer reported 268 KB from a failed ZIP data write.** | libarchive frees its zlib deflate state only in `archive_write_zip_finish_entry`; a client write failure turns the archive fatal and `archive_write_zip_free` never calls `deflateEnd`. | Add a one-frame `deflateInit2_` suppression, with the library defect and the reachability argument recorded in the file; leak detection stays on for every other allocation. | `./tools/test/asan.sh`; host | `HOST b116` |

## UI type and assets (b106, host)

**Status:** historical; D121 superseded this pass.

The one-size PVF type pass lands in units U1 through U8 of the
[PVF type plan](plans/archive/2026-12-02-1442-feat-pvf-one-size-type-plan.md). The b106
row records the D115 replacement; the b97 PGF and b91 Spleen rows are the
passes it superseded. The host suites pass; M36-M38 run in the D95 freeze pass.

| Build | Symptom | Cause | Fix | Evidence | Status |
|---|---|---|---|---|---|
| b110 | **The formal review found preview defects the host suite did not.** | The first full review confirmed a UI/worker lane race, local images over 4 MiB refused, a confirmed remote image clipped to 5 MB, a package card whose OPEN did nothing, a refused peek whose OPEN did nothing, a spool left after a failed remote archive entry, an unbounded decompression on archive listing, a 64 KiB CJK boundary falling to hex, and a lost-session prompt left on screen. | Fixed the two-writer lane with one lock and a safe snapshot-live check; added PREVIEW_IMAGE_FILE_MAX for local and confirmed remote images; routed package-card OPEN through PREVIEW_ENTRY and the refused peek through the folder-open path; dropped the spool on failure; bounded the archive listing by entries and decompressed bytes; trimmed an incomplete UTF-8 tail at the cap; dismissed the size prompt on session loss; skipped the covered panes; corrected AGENTS.md and the tests. | 33 host suites, ASan, TSan, the 68-state preview, the worker stack gate (41,020 B), the PVF link gate, the docs/semantic/size gates; the ce-code-review receipt `20261203-000559-1328d147` (26 confirmed, 1 rejected); host run | `HOST b110` |
| b109 | **A file could only be identified by transferring it.** | The workspace showed a name, size, and icon; checking whether a download was the right file meant transferring and deleting it, and an archive could not be inspected at all. | D116-D120 add the preview card: Cross is OPEN, the ACTIONS PREVIEW row, the card's own input and legends, a codec layer, `FsPort.read_at`, the tagged payload lane, a remote spool with the 5 MB gate and PREVIEW/PREVIEWED words, and the archive/folder peek. | 33 host suites, ASan, TSan, the 68-state preview, the worker stack gate, the PVF link gate, the docs and semantic gates; host run | `HOST b109` |
| b106 | **The UI type read as several fonts at once.** | The six-size PGF ramp resampled one baked bitmap; small text lost anti-aliasing and large text went soft, with cramped spacing. | D115 moves every UI string to the native PVF 18 px raster at 1.0, one size, with a Japanese + Latin, Japanese-only, default load ladder, a measured ascent, the HERO inversion band, and the size and link gates. | 25 host suites, ASan, the 47-state preview, the PVF link gate, the text-size guard, the docs and semantic gates; host run | `HOST b106` |
| b97 | **The reading face was too small and stepped on the Vita.** | The Spleen 6x12 reading face at 1.5 was a 9 px x-height bitmap at a fractional scale. | D113 moves every UI string to the PGF system face through the role API; the pixel wordmark and the font-failure fallback stay stencil; the app links no Spleen table. The review fixes gate every transfer/settings writer, measure a refused codepoint as its box, refuse four-byte sequences at the port, and draw the editor preview host in TITLE. | `test_gfx`, `test_render_workspace`, `test_render_screens`, `test_uistate`, the link gate, the 47-state preview; host run | `HOST b97` |
| b91 | **Filenames folded case and dropped marks.** | The 5x7 stencil upper-cases every letter and carries 51 glyphs, so `README.md` and `readme.md` were one row and eighteen marks advanced silently; a CJK name drew nothing. | Rows, paths, and hosts use Spleen 6x12 at 1.5 with a UTF-8 decoder and one tofu box per unsupported codepoint; icons join the row on a shared rail and the risk diamond is red. | `test_gfx`, `test_fileicon`, `test_render_workspace`, `test_render_screens`; host run | `HOST b91` |

## Cross-pane review fixes (b85, host)

The code review of `feat-cross-pane-transfer` (run 20261117-211726-a03f9813)
returned 19 primary findings. The correctness, data-safety, and gate fixes
below are applied in `9236f0e` on `main`; b85 was the host-tested artifact
for that pass. The new rows M28-M32 stay PENDING and no console row is claimed.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b85 | **The report deleted a file the transfer had just copied.** | `choose_target` checked only the base name, so a transferred `skipped.txt.tmp`/`.old` was consumed as the report's own sidecar. A candidate is now rejected when the plan owns the name or either sidecar. | `test_report` (`test_sidecar_owned_by_transfer`); host run | `HOST b85` |
| b85 | **A queued remote action ran after a folder job.** | `worker_folder_begin` admitted a job with `remote_action_count` nonzero; the queue then drained after the job against a changed path. The job now refuses while a remote action is queued. | `test_integration`; host run | `HOST b85` |
| b85 | **A busy client could lose one delete and still report MOVED.** | `folder_job_delete_pump` consumed `delete_index` before the `ftp_client_busy` guard. The index now advances only when the remove is issued. | `test_integration`; host run | `HOST b85` |
| b85 | **A zero-byte failed upload left a remote partial.** | `store_started` was set only after payload bytes; a STOR accepted then failed at zero bytes escaped cleanup. The 150/125 progress event now marks acceptance. | `test_integration`; host run | `HOST b85` |
| b85 | **Every folder failure counted as an app failure.** | `folder_job_transfer_failed` hardcoded `OP_CAUSE_APP`. It now carries the operation's cause and stage, so D33's app-failure gate stays truthful. | `test_integration`; host run | `HOST b85` |
| b85 | **A move cancelled after verification wrote `missing: 0`.** | `request.deleted` was `-1` whenever the delete phase had not started. A verified move now lists every kept source under `NOT DELETED`. | `test_report`, `test_integration`; host run | `HOST b85` |
| b85 | **Folder phases printed entry counts as bytes.** | SCAN and DELETE put counts in the byte fields, so the dock read `42 B OF --`. A `phase_count` field now flows worker -> handoff -> uistate -> dock and renders `n FOLDERS` / `n SOURCES`; the byte line stays `--`. | `test_render_workspace`; host run | `HOST b85` |
| b85 | **A cancel cleared the dock and dropped the phase.** | The app copied only the direction and the reducer reset the lane to IDLE. The cancel now keeps `CANCELLED n OF m` with the job's reason. | `test_render_workspace`, `test_integration`, `test_app_thread_xfer`; host run | `HOST b85` |
| b85 | **A skip ended green and a partial read FAILED / NO PARTIAL KEPT.** | The folder terminal never set the batch counts, and `notice` was set only when no detail existed. The terminal now carries `n SKIPPED` and the batch flags; a partial keeps its verb in yellow. | `test_render_workspace`; host run | `HOST b85` |
| b85 | **A case-only destination skipped the conflict question.** | `folder_child_named` compared with `strcmp` while verification folded case. It now folds, so `foo.txt` over `Foo.txt` asks the one question. | `test_integration`; host run | `HOST b85` |
| b85 | **A capped local scan drained the whole directory.** | Every row past the 2,000-row cap was read and discarded. The scan now stops and closes at the first extra row. | `test_integration`; host run | `HOST b85` |
| b85 | **The stack gate measured a 128-byte dispatcher.** | `FIXED_CHAIN` named only `folder_job_pump`. The chain now includes its measured callees, so the gate reports 36,308 B for the folder path instead of 16,020 B. | `./build.sh` gate output; host run | `HOST b85` |
| b85 | **A pdir row could supply the folder's write mask.** | `listing_parse_mlsd` collapsed cdir and pdir into one skip. The row's role is now recorded and only cdir marks the folder. | `test_listing`, `test_client`; host run | `HOST b85` |

## Cross-pane folder transfer (b82, host)

The v1 plan's R22/R23 and the cross-pane copy and move model. The artifact is
`vitaftpshell-v01.00-b82.vpk` (296,331 bytes, SHA-256 `dde3c491…`). The new
matrix rows M28-M32 are PENDING; no console observation yet.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b82 | **A folder could not cross the FTP boundary, and a move could not verify a copy.** | R22/R23 were unbuilt and the folder actions were refused. One heap job now scans a folder tree, asks one conflict question, copies, verifies by re-listing, and deletes a move's sources bottom-up (D100, D101); `skipped.txt` records every missing entry (D101). | `test_integration`, `test_xfer_plan`, `test_report`, `test_uistate`; host run | `HOST b82` |
| b82 | **A file-only MOVE paste took the plain upload queue and never deleted the source.** | The batch bridge routed only a folder-containing set or a remote MOVE to the job. A local MOVE clipboard with files now takes the same verify-then-delete job (R11, K4). | `test_integration`; host run | `HOST b82` |
| b82 | **A first listing whose data connection failed left the client `READY`.** | The CSTEP_PASV connect failure went through `client_command_fail` even for the session's first listing, so the worker could declare a session connected after its first listing never opened. The first listing now enters the terminal (R8). | `test_client`; host run | `HOST b82` |
| b82 | **A destination folder with extra files could never verify a move.** | The verification collector treated unmatched destination rows as truncation and kept every source. Rows now stream-match the planned names and extra rows are ignored; only a genuinely unreadable or overflowed listing falls back to MLST/SIZE (R13, D101). | `test_xfer_plan`, `test_integration`; host run | `HOST b82` |

## Local workspace (b76, host)

The volume table, the seven-mount `ALL DRIVES`, the right pane's local view, the
connect return, the stick and wrap, the same-folder prompt, and the cross-view
reload. The artifact is `vitaftpshell-v01.00-b76.vpk` (269,775 bytes, SHA-256 `00ec61bb…`). The
same-folder prompt is a superseding decision (D98), not a defect; the three rows
below are defects this pass fixed.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b76 | **The stick scrolled the view while the cursor stayed behind.** | The input layer reduced the stick to a sign and the reducer moved only the scroll, so the next D-pad press jumped the view back to the cursor. The input now carries a signed 1-5 step computed from the deflection, the reducer moves the selection and scrolls to keep it visible, and the workspace and the site book wrap at both ends (D97). | `test_input`, `test_uistate`, `test_integration`; host run | `HOST b76` |
| b76 | **A same-folder paste never reached the duplicate question, and the copy-name rule lived in two places.** | The preflight compared the source's parent with the destination by `strcmp`, so a same-folder item was treated as a non-replacement and skipped before the prompt; the planner also built `A copy.TXT` from a private rule that could disagree with the worker's candidate list. The preflight now uses the canonical same-path identity, one exported copy-name function serves the prompt, the preflight, and the plan, and a self-copy step is never planned (D98). | `test_fsop_plan`, `test_integration`, `test_uistate`; host run | `HOST b76` |
| b76 | **A lost remote view swallowed the keys that reach the switch.** | The session-lost interception ran before the screen keys, so ACTIONS, Select, and Start were consumed and the right pane's `SWITCH TO LOCAL` row could not be reached from a lost session. The screen keys now run first (D97). | `test_uistate`, `test_integration`; host run | `HOST b76` |

## Code review (b77, host)

The seven-reviewer pass over `8233329..4c92b0c` and its confirmed findings. The
artifact is `vitaftpshell-v01.00-b77.vpk` (269,901 bytes, SHA-256 `a173b76b…`).
The review rejected three findings as a pre-existing discard, an unreachable
alias move, and a refactoring preference; the rows below are the confirmed or
actionable fixes.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b77 | **A completed reconnect left the keyboard and ACTIONS on the hidden local view.** | `UI_EVT_SESSION_OK` switched `right_view` to remote but re-homed `active_pane` only when SITES was in front, so a reconnect that finished while the right pane showed the local view left every list key editing an invisible pane. The reducer now moves `active_pane` off `UI_PANE_LOCAL_RIGHT` whenever the remote view replaces it (KTD1). | `test_uistate`; host run | `HOST b77` |
| b77 | **The diff's only new `[C]` claim lived in core policy.** | `PATH_APP0_ALIAS` was compiled into `src/core/path.c`, against the rule that unverified Vita facts stay in an adapter. The value now lives in `psp2_fs.c` and reaches policy through `path_set_install_alias` from the composition root; with no value supplied, the alias fails closed (D99). | `test_path`, `test_fsop_plan`; host run | `HOST b77` |
| b77 | **A download to a read-only mount queued first and reported `TRANSFER REFUSED`.** | Only the ACTIONS DOWNLOAD row checked the destination; Cross and a marked set reached the queue directly. `enqueue_transfer` now checks the joined destination and refuses with `READ-ONLY MOUNT` before an item exists (R2). | `test_integration`; host run | `HOST b77` |
| b77 | **A cancel or a lost session left `dock.queued` stale, so Down entered a dead dock.** | The cancel terminal cleared `active` but not `queued`, and a terminal after SESSION_LOST recomputed the depth from the dropped queue. The cancel now clears the depth, and a terminal on a disconnected session keeps it at zero (R24). | `test_uistate`; host run | `HOST b77` |
| b77 | **The PATH BUSY prompt always carried the left pane.** | `request_path_busy` pushed the confirm by value before assigning `request.pane`, so the routing line was a dead store. The pane is assigned before the push. | `test_uistate`, `test_integration`; host run | `HOST b77` |
| b77 | **The seven-mount listing and `DRIVE RO` had no assertion.** | The only ALL DRIVES check was `row_count > 0`. The integration suite now seeds all seven mounts and asserts their table order and read-only flags; the render suite asserts `DRIVE RO`. | `test_integration`, `test_render_workspace`; host run | `HOST b77` |
| b77 | **Review cleanups: duplicated local-view loops, two same-folder predicates, two named-path records, a pass-through wrapper, a magic token length.** | One `FsOpNamedPaths` record serves both prompt kinds; `local_view_count`/`local_view_at` own the view iteration; the preflight uses `source_in_folder`; the dead wrapper is deleted and the `app0:` token length is named. | `test_fsop_plan`, `test_integration`, `test_uistate`; host run | `HOST b77` |

## Network closure (b73-b74, host)

The per-session data ports, the SIZE preflight refresh, the threaded transfer
suite, the reachable SERVER port editor, and the shared test peer; the artifact
is `vitaftpshell-v01.00-b74.vpk`.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b73 | **The server could not tell two sessions on one host apart.** | One passive listener on `control+1` with an address-only peer check. Each session slot now owns `control+1+slot`, bound on its first PASV and held until stop, so the arrival port identifies the owner (D92); a data-port bind failure answers 425 and leaves the server ON. | `test_slot_ports_two_sessions`, `test_data_port_bind_failure`, `test_slot_listener_binds_once`, `test_rearm_drains_stale_peer`, `test_control_port_ceiling`, `test_wait_set_stays_within_cap`; host run | `HOST b73` |
| b74 | **The SERVER port field could not open text entry, so the control port could not be changed from the screen.** | Pressing Cross re-sent the edit command with the current value. It now opens the IME seeded with the live port and a five-character bound, and the answer returns as an edit command while the SERVER screen owns the prompt. | `test_server_port_editor`, `test_server_actions`; host run | `HOST b74` |
## Residual open-issues sweep (b72)

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b72 | **Nothing proved the app held the listing the UI rendered.** | The handoff adopt mechanism had a unit test but no app-level one. `test_app_listing_slot_held` drives the real App: an idle frame keeps the slot held, and a REFRESH publishes a newer generation that is adopted while the old slot is released. | `test_app_listing_slot_held`; host run | `HOST b72` |
| b72 | **The queue lane stopped at the lost-reply terminal.** | `test_download_final_reply_loses_queue` now reconnects the saved site after the kept terminal and downloads one more file, asserting the RETR, the arrival, and a done dock. | `test_download_final_reply_loses_queue`; host run | `HOST b72` |
| b72 | **The reply-backlog PASS mask rested on inspection.** | `fake_net_block_sends` wedges a control socket so the server's 16 KiB reply buffer fills. `test_trace_drops_password` drops `PASS`, `pass`, `PASS<TAB>`, and bare `PASS`: every spelling traces `DROPPED PASS ****`, no argument reaches the trace, and a dropped NOOP proves the branch ran. The multiline raw-append paths now enter the same backlog state. | `test_trace_drops_password`; host run | `HOST b72` |
| b72 | **The owner RETR exemption was proven only while the data accept was pending.** | The fake filesystem now holds 16 KiB, so a RETR stays ACTIVE with the data socket undrained. `test_owner_size_while_active` reads SIZE mid-transfer: the owner gets 213 with the real size, the other session 450. | `test_owner_size_while_active`; host run | `HOST b72` |
| b72 | **The cancel dialog called a complete download partial.** | The single-lane cancel says the transferred file is removed and that KEEP leaves it running; the two-lane cancel says cancelled transfers remove their files. An explicit cancel still discards (D89). | `test_render_screens`, `test_uistate`; host run | `HOST b72` |
| b72 | **`FEAT` advertised a `perm` fact MLST never emitted.** | The feature list is now `MLST type*;size*;modify*;`; `test_feat_matches_mlst` compares it with the MLST body. | `test_feat_matches_mlst`; host run | `HOST b72` |
| b72 | **A DHCP change left a stale `227` endpoint.** | The one-second link check adopts a known, non-zero address when it changes; an unknown address keeps the last usable one. The listener stays wildcard-bound and the data port stays fixed (D59). | `test_pasv_follows_link_address`; host run | `HOST b72` |
| b72 | **A second cancel could overwrite the first before the worker read it.** | Each lane has its own critical slot plus a single-lane slot; the oldest press pops first. The local executor consumes the press it peeked, and a lane never takes the single-lane answer while the other lane has its own cancel. | `test_cancel_slots`, `test_two_cancel_presses`; host run | `HOST b72` |
| b72 | **A kept `.vftp.old` was visible but unmarked.** | `UiRow.debris` is set from the sidecar kind in both panes and draws `ASIDE` in yellow in the value column; the `.part` stays unlisted (D81). | `test_aside_debris_mark`, `test_aside_debris_row`; host run | `HOST b72` |
| b72 | **A successful rename with a failed aside cleanup reported a failed commit.** | `FsOpProgress.notice` records `ASIDE CLEANUP FAILED - OLD COPY KEPT AS ...`; the step counts as done, the worker carries the notice on the done event, and the dock keeps the green word and shows the notice on line three. | `test_aside_cleanup_failure`, `test_local_rename_aside_notice`, `test_aside_notice_done`; host run | `HOST b72` |
| b72 | **The queue's terminal and conflict latches had no production reader.** | Remove `xfer_take_terminal`, `xfer_set_conflict`, `xfer_conflict`, their fields, and the dead outcome arguments. The worker owns the batch conflict and logs each terminal. | `test_xfer`; host run | `HOST b72` |
| b72 | **The confirm answer was resolved twice.** | One `resolve_confirm_answer` serves Cross and Circle, preserving the prompt-id echo, the KEEP close, and the PATH BUSY waiting effects. | `test_uistate`; host run | `HOST b72` |
| b72 | **TSan reported a race in the fake clock, not the app.** | The fake clock's shared time is atomic. `tools/test/tsan.sh` probes TSan, keeps the negative handoff ordering check, and runs the real app thread with the fakes included; a source failure now fails the gate. | `tools/test/tsan.sh`; host run | `HOST b72` |
| b72 | **An upload to a server without MLST kept the stale-overwrite behavior.** | The preflight prefers MLST and falls back to SIZE (213 exists, 550 missing, 5xx unsupported). A destination the current remote listing shows as a folder is still refused; a stale probe answer is discarded when its item is gone. D91 supersedes D65 section 4. | `test_size_stat`, `test_upload_preflight_size_fallback`, `test_upload_preflight_size_folder`; host run | `HOST b72` |


**Accepted residuals.** `path_canonicalize` still does not fold trailing dots
or spaces; the Vita filesystem's own folding remains `[C]` and needs the
console. A SIZE-only probe cannot report a type for a destination outside the
current remote listing; the server's STOR refusal is the remaining signal, and
the parent refresh closes the stale-listing half.

## Review remediation (b72)

The full review of the residual sweep (`ce-code-review`, base `dd7aad3`, run
`20261116-002414-b4c0cc07`) returned `Ready with fixes`. The validator confirmed
14 findings, rejected two, and left one unresolved; the confirmed items that
needed code are below.

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b72 | **A cancelled upload preflight could apply its verdict to the next item.** | `upload_stat_ready` held one destination's answer while a cancel could drop that item. The result now carries its destination, a mismatch is discarded, and a cancel, clear, or batch end clears the latch. | Code path; host suite | `HOST b72` |
| b72 | **The TSan gate skipped itself when the app test failed to build.** | Any compile failure exited 0. The script now probes TSan once with a trivial program and treats a later source failure as a hard error; the app run must print its OK line. | `tools/test/tsan.sh`; host run | `HOST b72` |
| b72 | **A SIZE-only upload could not see a folder destination.** | SIZE reports no type. The worker now checks the current remote listing's row for the destination and keeps the `DESTINATION IS A FOLDER` refusal. | `test_upload_preflight_size_folder` | `HOST b72` |
| b72 | **A lane could peek the other lane's single-lane cancel; a notice survived a failure; the lane count and header contract were loose; the queue call still took dead outcome arguments.** | The peek and consume now share the other-lane guard; the local executor consumes the press it saw; a failure clears the notice; `HANDOFF_CANCEL_LANE_COUNT` names the two slots; the SIZE/MLST headers name 500/501/502/504; `xfer_release`/`xfer_cancel_active` take only the queue and next item. | `test_cancel_slots`, `test_uistate`, `test_client`, `test_xfer`; host run | `HOST b72` |

**Validator outcomes.** #14 (the adopt/writer claim race) was rejected as
pre-existing: the b67 change that introduced adopt is in the base and this pass
only tests it. #19 (`FEAT` `modify*`) was rejected because the server does emit
`modify=` when the filesystem reports an mtime; the Vita adapter's unknown mtime
is the recorded D48 limit, not a false capability. #9 (a stale single-lane
cancel replayed against another lane) was unresolved; the peek/consume guard and
consume-at-peek change above remove the mechanism, but no test drives the exact
cross-thread interleaving. The PASV review item was not a defect: the adapter
binds the listener to `INADDR_ANY` (the wildcard keeps it valid across a link
change), so only the advertised `227` address needed the refresh.

## Open-issues pass (b68)

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b67 | **A download whose size changed after the listing was deleted as a partial when the final reply was lost.** | The keep rule trusts the caller's listing hint. Ask `SIZE` before PASV and use a 213 reply as the transfer's own size; 500/502/550 keep the listing hint (U1, R1, D89). | `test_download_size_preflight`; host run | `HOST b68` |
| b67 | **A rename could create a `.vftp.part`/`.vftp.old` name.** | `path_check_rename` did not apply the sidecar denial to its destination. Reject the destination in the shared path rule; the source stays allowed so an aside can be repaired (U2, R2). | `test_sidecar_names`, `test_rename_sidecar_refused`; host run | `HOST b68` |
| b67 | **The UI released its listing slot after every frame while it kept rendering the rows.** | The handoff held the slot only for the frame. `handoff_listing_adopt` keeps the held generation or releases it and acquires the newest; the app holds each pane until shutdown (U3, R3). | `test_listing_adopt`; host run | `HOST b68` |
| b67 | **The owner's own RETR metadata read and the two-item queue terminal had no tests.** | Add a pending-RETR owner test with a guard that refuses the foreign session, and mark both queue items so the terminal names the cancelled remainder (U5, R5). | `test_owner_size_while_download`, `test_download_final_reply_loses_queue`; host run | `HOST b68` |

**Data-connection identity (U4).** Resolved by one data port per session slot (D92): slot *n* owns the port one above the control port for its slot, bound on its first PASV, so a data connection is attributed by the port it arrives on. Two sessions from one host can no longer be confused. The earlier decision to keep one fixed port is history in D39 and D59.

## Review remediation (b66)

| Build | Symptom | Cause and fix | Evidence | Status |
|---|---|---|---|---|
| b66 | **A rename onto an existing name opened the conflict prompt, and the answer ran nothing.** | The single-item conflict producer survived while its answer branch was deleted; the prompt frees the plan, so the answer must re-plan. Restore the branch, count a refused re-plan as failed, and key the prompt kind on an enum (U1, R1). | `test_local_rename_conflict`; host run | `HOST b66` |
| b66 | **A download that received every byte then waited forever for the final 226.** | No deadline covered the draining state; the stage deadline had been cleared and the data deadline removed. Arm a final-reply deadline, keep a known-complete download, remove a short one, end the session, and name the remaining queue (U2, R2, D89). | `test_download_final_reply_missing`, `test_download_final_reply_short`, `test_upload_final_reply_missing`, `test_download_final_reply_loses_queue`, render kept case; host run | `HOST b66` |
| b66 | **A client that dropped between PASV and its data command kept the only data slot; every other client got 450.** | The close test counted only an active transfer or a pending accept. Release any non-idle slot the closing session owns, emit an event only for an active transfer, and delegate the control-failed path to the close path (U3, R3). | `test_close_while_armed`, `test_owner_close_active_one_event`; host run | `HOST b66` |
| b66 | **A foreign ABOR disarmed the owner's armed PASV.** | The third ABOR branch disarmed any session's slot. Only the owner may disarm it (U3, R4). | `test_foreign_abor_keeps_pasv`; host run | `HOST b66` |
| b66 | **The server answered 450 for the file the same session was uploading.** | The guard could not exclude one session. Let the owner read metadata for its own transfer path; an upload destination answers 550, never the old size; other sessions stay guarded (U4, R5, D90). | `test_owner_size_while_upload`; host run | `HOST b66` |
| b66 | **A dropped PASS command wrote its argument to the session log.** | The drop path traced the raw line before the mask. Mask by a case-insensitive first token before the backlog branch (U4, R6). | `test_trace_masks_password` (accepted path), `test_trace_drops_password` (all four spellings against a wedged reply buffer); host run | `HOST b66` |
| b66 | **The local terminal badge vanished while the network lane ran.** | The inline badge predicate accepted only active or waiting. Share one predicate and name the terminal words (U6, R8). | `test_render_workspace`; host run | `HOST b66` |
| b66 | **The CLIENT panel paired one peer with another session's command.** | The panel read server-global peer and command fields. Carry the session index, peer, masked verb, and path on the event; fall back to the live session on close (U6, R8). | `test_client_event_pairs_session`; host run | `HOST b66` |
| b66 | **Reservation logic duplicated the path module's case folding and ancestry, and the header exposed its 288 KiB layout.** | Export `path_ci_equal`/`path_is_ancestor`; make `Reserve` opaque with create/destroy; state the lane-blind contract (U5, R7). | `test_reserve`, `test_path`; host run | `HOST b66` |
| b66 | **The stack gate copied the worker recursion depth; the sanitizer covered 3 of 21 suites and nothing ran it.** | Read the depth from one header and fail closed; run every suite under ASan/UBSan and add a CI step (U8, R11). | `test_asan`; gate self-test; host run | `HOST b66` |

**Still open from the b65 review, recorded rather than built:**

- The data-connection accept cannot distinguish two sessions on one host; the fixed port is kept and the limitation is accepted for v1 (U4).

**Still open from the b63 review, recorded rather than built** (U7):

- The data-connection accept cannot distinguish two sessions on one host; the fixed port is kept and the limitation is accepted (U4).
- `path_canonicalize` does not fold trailing dots or spaces; the Vita filesystem's own folding is unverified `[C]` and needs a console test.

## Upload defect (b57 → b58)

| Build | Symptom | Evidence | Status |
|---|---|---|---|
| b57 | **FTP server uploads never start.** FileZilla queues a file until it fails; MKD, rename, delete, and listings work, and the app's own client to localhost fails the same way. | The server traces every command, reply, data accept, temp open, first read, commit, and close to `ux0:data/vitaFTPShell/session.log`; `PASS` is masked. The log showed `transfer_start` → `FTPC PASV` → `FTPR 450 Transfer in progress` on the app's own client. | `HW b57` |
| b58 | The server refused every data and mutating command while the app's network lane was active, because the worker set the legacy global `external_busy` flag. The app's client therefore deadlocked against its own server, and a PC was refused on unrelated paths. | Remove `ftp_server_set_external_busy` and the global gate; the path guard still answers 450 on a held path (D85). | `test_held_path`; b57 trace; b58 console: app-local upload of the 263,206-byte VPK and download both 226 | `HW b58` |
| b58 | **FileZilla `450 Busy`.** The server already had a client (the app's remote pane), and FileZilla's extra control connection was refused. | The server accepted one client at a time (D41). | b58 session log: app client connected while FileZilla got 450 Busy | `HW b58` |
| b63 | **The SERVER warning panel remained after the warning text was trimmed.** | Remove the warning region from the layout; the client panel takes the full right column at 582,76,360×352 (D88). The status panel keeps `ACCESS READ-WRITE`, ON/OFF, and the client count; the header repeats the server state. | `test_render_screens`; preview; host run | `PENDING b63` |
| b62 | **The SERVER warning named the app data folder and the writable `tai` folders.** | Remove those two dim lines; keep the general anonymous read-write line, the `boot_config.txt` denial, the overwrite note, and the lifecycle. | `test_render_screens`; host run | `PENDING b62` |
| b61 | **The server refused its own app data and `tai` writes, and the local high-risk prompt blocked routine edits.** | The path policy denied server reads/writes in `ux0:data/vitaFTPShell` and writes under `tai`; the reducer/worker opened a second confirmation for high-risk paths. b61 removes those gates (D87) and keeps `ur0:tai/boot_config.txt` plus the system roots. | `test_path`, `test_server`, `test_uistate`, `test_integration`, `test_client`, ASan/UBSan; b61 hardware retry pending | `PENDING b61` |
| b60 | **FileZilla cannot hold its browse and transfer control connections at the same time.** | Accept up to four sessions, each with its own login, cwd, line reader, reply buffer, idle deadline, and rename state; one data transfer owns the PASV/data port at a time; a fifth connection gets 450; closing a non-owner does not abort the transfer (D86). Also fix the guard order: a free path returned before the HOLD, so no server transfer ever held its path (D86). | `test_two_clients`, `test_client_limit`, ASan/UBSan; b60 console: FileZilla `clients=2`, STOR 265,539 and 786 bytes, RETR 786 bytes, all 226; app-local all volumes | `HW b60` |

## Build and install

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b15 → b16 | Install failed at 99 % with `0x8010113D`; the three `sce_sys` PNGs were 24-bit truecolor (color type 2) | Convert `icon0.png`, `bg.png`, and `startup.png` to indexed 8-bit (color type 3); add `tools/check_assets.sh` to the host gate and `build.sh` | Asset guard; b16 installed | `HW b16` |

## Local pane, listings, and input

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b17 | A local listing failure looked like an empty folder | Report the exact `FsResult`; log `list begin/open/end`; draw `LISTING FAILED` and the reason | `test_integration`, `test_uistate`; b18/b27 listings | `HW b18/b27` |
| b17 → b18 | Local pane started inside `ux0:data`; Triangle/Select were the wrong way for the user's hands | Start at virtual `ALL DRIVES` (`*`) listing mounted volumes; swap Triangle = ACTIONS, Select = SITES; Circle from a volume root returns to `ALL DRIVES` | `test_uistate`, `test_integration`; user confirmed drives/traversal | `HW b18` |
| b19 | A published listing could be applied before its `LISTING_BEGIN`, then the begin cleared the rows and showed `EMPTY` | Apply the published generation while draining `LISTING_END`, between begin and end (D55) | `test_local_file_actions`; b27 listings | `PART` race is host-tested; ordinary listings observed |

## UI actions, clipboard, and DELETE

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b19 | At `ux0:`, every selected child inherited `VOLUME ROOT`, so copy/move/rename/delete were dead | Classify the selected source, not the pane path; only the root itself is locked | `test_local_actions_inside_volume_root` | `HOST b66` |
| b19 | A run stayed on ACTIONS, which has no status line, so success and failure looked identical | Return to WORKSPACE after a run/confirm; show `state->status` in the idle and ACTIONS docks | `test_action_returns_to_workspace` | `HOST b66` |
| b22 | With the cursor on `..` or an empty folder, actions silently targeted the current folder from inside it | `UiActions.has_selection`; no selection disables every action except NEW FOLDER; ledger/target/dock say `NO SELECTION`; a guard refuses a manually enabled action | `test_actions_no_selection`, `test_local_new_folder_without_selection` | `HOST b66` |
| b24 | COPY/MOVE always used the current folder as destination; MOVE could not work and COPY offered to overwrite its own source | VitaShell-style clipboard: COPY/MOVE freeze the marks, the user navigates, PASTE runs into the new folder; CLEAR discards; same-folder MOVE is disabled | `test_clipboard_copy`, `test_clipboard_move` | `HOST b66` |
| b24 | Deleted marks stayed in the pane, so the next DELETE confirmation listed already-deleted files | `prune_marks` drops a mark whose folder is being listed and whose row is gone; marks in other folders survive | `test_delete_confirm_fresh`, `test_marks_pruned_after_delete` | `HOST b66` |
| b24 | DELETE showed bare names, ambiguous when marks came from different folders | Confirmation lists the full path of every source (`UiConfirm.local_paths`) | `test_delete_confirm_fresh`, `test_delete_high_risk_and_protected` | `HOST b66` |
| b24 | A high-risk delete skipped the item list and showed only one risk path | One DELETE dialog carries the full list, `high_risk`, and the risk path; the DELETE choice sets `value=1` for the worker | `test_delete_high_risk_and_protected` | `HOST b66` |
| b24 | `boot_config.txt` and protected paths needed a single gate before the dialog | Refuse before the confirmation; the worker repeats the plan-time check | `test_delete_high_risk_and_protected` | `HOST b66` |
| b24 | A local delete rendered as `MOVE` in the dock | Add `XFER_DIR_LOCAL_DELETE`; the dock says `DELETE` | host suites | `HOST b66` |
| b24 | Basic local rename/delete after the fix | Same actions, no stale state | b27 log: IME rename and DELETE confirm/run completed with `transfer_done` | `HW b27` basic path |
| b25 | A worker confirmation arriving while a local confirm or IME was open was taken and dropped as `CONFIRM BUSY`; the worker stayed pending and all later actions froze | Leave the handoff confirm latched until the screen is free and the IME is inactive; then feed it | host suites | `HOST b66` |

## IME

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b20 | Every `open_ime` logged `begin unavailable`; new folder and rename could not proceed | Follow the SDK IME sample: `sceAppUtilInit` before the common-dialog config, concrete English/CROSS values, `supportedLanguages` + `languagesForced`, `vita2d_common_dialog_update` every frame, a short NONE grace, raw platform code in `TextInputPort.last_error` | Fake IME path; b20 opened the dialog and reached a rename | `HW b20` |

## Runtime and worker

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b21 | Rename reached `fsop_run` and the worker died with `0x30004`; `fsop_run` reserved 19,540 bytes on a 19,756-byte pthread stack because the 8 KiB copy buffer was inlined | 128 KiB worker stack with fallback; `run_copy_file` noinline; 16-bit rollback indices; b21 `fsop_run` frame 5,476 bytes | Complete b20 core; b21 rename completed; `test_fsop_run` | `HW b21` |

## Network and FTP server

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b17 | START SERVER stuck at `STARTING` with no IP; `ftp_server_start` emitted `BINDING` then `ON`, and the worker emitted a second `STARTING` that overwrote it | Remove the worker's duplicate event | b23 FTP works | `HW b23` |
| b17 | Resolver was created with a `NULL` parameter block | Pass a zeroed `SceNetResolverParam`; add a `gethostbyname` fallback | b18 reached `stage=connect` (DNS worked); b27 localhost | `HW b18/b27` |
| b23 | SERVER advertised `192.29.168.192` for a console at `192.168.29.192`; every client timed out | `inet_pton` yields network order; convert with `ntohl` before storing in `NetAddress.addr` | b27 `server_start host=192.168.29.192`; FTP works | `HW b23/b27` |
| b23 | Free space ran `sceIoDevctl(0x3001)` on every subfolder, including `ur0:`/`uma0:`, before a memory-card warning | Cache free space per volume; query once at the volume root and only on `ux0:`; other volumes render `--` | host suites; b23 run | `PENDING` watch the card warning |
| b23 | 1 MiB net pool and backlog 4; VitaShell's `ftpvitalib` uses 4 MiB and 128 | Match the working library's pool and backlog | b23 FTP works | `HW b23` |

## FTP client

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b20 | `connect_fail` recorded only `stage=connect cls=network`, not why TCP failed | Add `FtpClientEvent.net` and log it as `value=` | `test_connect_refused` | `HOST b66` |
| b26 | External site failed at the old 3 s connect deadline; no resolved IP, raw result, or connecting UI | 12 s connect, 5 s greeting/login, session budget; log resolved IPv4/port and raw `NetResult`; resolver-zero fallback; `CONNECTING` in SITES and remote pane | b27 `connect path=127.0.0.1`; control/login worked | `HW b27` control path |
| b27 | `CONNECTING` could stick after a remote error or an unrelated site-book save | Clear on remote error/session loss/login failure; not on a successful site-book save | host suites | `HOST b66` |
| b28 | Localhost control/login worked, then `stage=data cls=server`: the server's PASV LAN address differed from the client's `127.0.0.1` control peer and was refused | Ignore the PASV host; connect to the control peer with the reply port; first listing 10 s, command 10 s, data idle 20 s, session 35 s; log the data `NetResult` | `test_reply` PASV peer/port, `test_client` `test_pasv_nat` | `PENDING b28` |

## Remote pane

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b32 | Opening a remote folder left the pane on `READING`; the status said `LIST FAILED` | The client's CWD completion fired `OPERATION_DONE` while its operation slot was still held; the worker's immediate `remote_list` returned `BUSY`, and no listing end cleared the eager `loading` flag | Defer the refresh to the next worker step; clear `loading` on a remote error; do not read the row arena while loading | `test_remote_navigation`, `test_remote_error_clears_reading` | `PENDING b32` |
| b32 | `REMOTE ACTIONS` offered NEW FOLDER, RENAME, and DELETE, but they failed or were refused as `INVALID PATH` | The worker routed remote actions into the local `FsPort` planner; a remote path has no volume token. Remote DELETE never reached its confirmation | Route remote NEW FOLDER/RENAME/DELETE through `ftp_client_mkdir/rename/delete/rmdir`; use RMD for a marked/selected directory; skip the local protection table for remote paths; disable row actions while disconnected or reading | `test_remote_mutations`, `test_remote_delete_confirm_and_type` | `PENDING b32` |
| b32 | No way to disconnect; selecting another site said `CONNECT REFUSED` | No action or command; `ftp_client_connect` refuses a `READY` session | Add DISCONNECT (closes both sockets immediately, clears the queue/pane/site, returns `DISCONNECTED`); a site selection tears the old session down first | `test_remote_disconnect_action`, `test_remote_disconnect_and_reconnect` | `PENDING b32` |
| b32 | The header stayed `CONNECTED` after the server died | Nothing probed an idle control channel; a half-open flow never produces a FIN; the site identity was never cleared | `NOOP` after 20 s idle with a 5 s reply deadline; clear the site identity on loss; the header reads `NOT CONNECTED` | `test_keepalive`, `test_keepalive_timeout`, `test_idle_control_drop` | `PENDING b32` |
| b32 | Remote marks survived a listing that no longer contained them | `prune_marks` used the local `path_parent`, which rejects `/`-rooted remote paths; the old mark was always kept | Remote parent helper; case-sensitive remote comparison | `test_remote_marks_pruned` | `PENDING b32` |
| b32 | Multi-mark DOWNLOAD/UPLOAD handled only the first mark | The source list expanded marks only for DELETE | Expand marks for DELETE, DOWNLOAD, and UPLOAD | `test_remote_multi_download` | `PENDING b32` |
| b32 | A pane-less error could write `panes[-1]` | `UI_EVT_ERROR` checked only the upper bound; the command-queue error passes `-1` | `UiStateEvent.pane` is an `int`; all pane accesses check both bounds | host suites | `PENDING b32` |
| b32 | A selected row could be read while the listing arena was being written | The reducer read `rows[selected]` even when `loading` | Row access returns `NULL` while loading; Cross/Square are refused | `test_remote_actions_availability` | `PENDING b32` |




## b49 review pass

| Build | Defect | Fix | Evidence | Status |
|---|---|---|---|---|
| b49 | A second local action overwrote the live run, leaking its temp and handle | Refuse a local action while a run or a WAIT item owns the lane; `run_plan_begin` refuses a non-empty lane | `test_local_batch_refused_item`, integration suite | `HOST b49` |
| b49 | Local progress and item terminals painted the network dock | Carry the direction on local progress and on the done/failed event; route by lane | `test_two_lane_dock` | `HOST b49` |
| b49 | CANCEL NETWORK could cancel the local run, and a peeked cancel could be swallowed | The cancel slot reports its command type; only a local cancel stops the local run; consume only a local one | reducer and worker suites | `HOST b49` |
| b49 | Cancelling a local batch stopped only the current item | A cancel request ends the batch once the current item rolls back | `test_cancel_copy`, `test_local_batch_terminal` | `HOST b49` |
| b49 | A held RNTO sent 450 then 550 | Return after the guard's 450 and clear RNFR | `test_held_rename` | `HOST b49` |
| b49 | The WAITING badge never rendered | Show it before the first byte and clear it on the next lane event | render suite, waiting case | `HOST b49` |
| b49 | QUIT freed an in-flight run without aborting its temp | `fsop_run_abort` closes the source and removes the temp before destroy | executor suite | `HOST b49` |
| b49 | The reservation arena was never reclaimed | Compact the surviving paths on release | `test_release_reclaims_arena` | `HOST b49` |


## b55 deferred review items

These are review findings that the b55 pass did not close. They are recorded
here so they do not live only in a review report.

| Item | Why it waited | Status |
|---|---|---|
| The `UiState` row pointer can outlive a released listing generation | Fixed in b67: the app holds the slot and adopts a newer generation in one step | `test_app_listing_slot_held`; `HOST b68` |
| A kept `.vftp.old` is visible but not marked as debris | Fixed in b72: `UiRow.debris` and the yellow `ASIDE` token (D81) | `test_aside_debris_mark`, `test_aside_debris_row`; `HOST b72` |
| A failed aside cleanup still reports a failed commit | Fixed in b72: `FsOpProgress.notice` and the yellow dock notice | `test_aside_cleanup_failure`, `test_local_rename_aside_notice`; `HOST b72` |
| The queue's terminal and conflict latches have no production reader | Fixed in b72: the latches and dead outcome arguments are removed | `test_xfer`; `HOST b72` |
| Confirm resolution is duplicated across the two key branches | Fixed in b72: one `resolve_confirm_answer` serves both keys | `test_uistate`; `HOST b72` |
| TSan over the threaded app test | Fixed in b72: the fake clock is atomic and the script runs the app with the fakes included | `tools/test/tsan.sh`; `HOST b72` |
| M1-M13 on b55 | Superseded by the b66 console run | `PENDING` |

## b55 review remediation

| Build | Change | Evidence | Status |
|---|---|---|---|
| b55 | A local open failure returns a distinct client result; the worker owns one failed terminal and the post-call latch guard | `test_download_destination_failure`, `test_client` | `HOST b55` |
| b55 | The local lane starts beside a network transfer; lane-scoped cancel; both lanes render WAITING | `test_two_lanes_progress`, `test_wait_resume_rechecks`, reducer and render cases | `HOST b55` |
| b55 | Worker prompts carry a sequence; a mismatched answer leaves the deferred prompt latched | reducer id echo; `test_wait_resume_rechecks` | `HOST b55` |
| b55 | The UI command buffer lives in App; the dispatch frame is 80 B and the gate checks it | gate reports 80 B; D79 | `HOST b55` |
| b55 | The client and server pumps consume a per-tick budget and the wait is bounded by the local lane | `test_download_budget`, server suite | `HOST b55` |
| b55 | CONNECT/REFRESH refuse or defer while the server is busy | code path; server suite | `HOST b55` |
| b55 | The server drains foreign data peers, reports a reply backlog, checks its 450, and closes a 30 s idle session | `test_peer_check`, `test_peer_check_recovers`, `test_control_idle` | `HOST b55` |
| b55 | The transfer sidecar has one owner; a failed restore names the kept copy; `.part` is hidden | `test_path`, `test_reserve`, `test_fsop_run` | `HOST b55` |
| b55 | Dead exports removed, sites seeded by events, protected-root flag, action context, rename SKIP and capacity wording | suites; `test_fsop_plan` | `HOST b55` |
| b55 | The real worker pthread is exercised on the host: listing through the handoff, quit, join, ASan/UBSan clean | `test_app_thread`, `tools/test/asan.sh` | `HOST b55` |
| b55 | TSan reports a race in the singleton fake clock, not the app | `test_app_thread` under TSan after the atomic clock; `tools/test/tsan.sh` | `HOST b72` |

## b41 parallel lanes (b49)

| Build | Change | Evidence | Status |
|---|---|---|---|
| b49 | The local executor is resumable: a heap-owned run state and `fsop_run_step` advance by a byte budget, the worker interleaves a local slice between client/server/queue ticks, and `fsop_run` remains the blocking wrapper (U25) | `test_stepped_copy`, `test_stepped_cancel`, the existing executor suite | `HOST b49` |
| b49 | Canonical-path reservations: a local plan reserves every step, a download its destination, an upload its source; equal paths conflict unless both read, tree operations conflict with ancestors/descendants, sidecars are covered, and the containing directory is not locked (U26, D72) | `test_reserve` | `HOST b49` |
| b49 | A collision asks WAIT / SKIP / CANCEL; WAIT is head-of-line and retries. A server data or mutating command on a held path answers 450, disarms PASV, and holds the path until the transfer ends (U26) | `test_held_path`, `test_path_busy_prompt` | `HOST b49` |
| b49 | A paste with duplicate destination names is refused and a move source inside another is skipped before any command (U26) | `test_paste_guards` | `HOST b49` |
| b49 | The dock has a network and a local lane: the network stays full, the local lane is a badge, the local lane alone takes the dock, and the focused cancel offers KEEP / CANCEL NETWORK / CANCEL LOCAL (U27, D78) | `test_two_lane_dock`, the two-lane cases in `test_render_workspace`, preview 39 states | `HOST b49` |

## b40 crash pass (b41/b43)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b41 | Local folder copy, a clipboard batch, NEW FOLDER, and RENAME crashed the app | `local_batch_preflight`'s `Path[64]` made `handle_action` reserve 71,680 bytes; `local_batch_execute` called `handle_action` recursively; the worker used 158,472 of 128 KiB (stop `0x10006`) | Big arrays moved to the `Worker`; batches advance one item per `worker_step`; stack raised to 192 KiB; `tools/check_worker_stack.py` fails a frame over budget in `build.sh` | core analysis in `VERIFICATION.md`, `test_local_batch_terminal`, `test_local_batch_preflight`; b43 operator report: copy/paste/new folder/rename all complete | `HW b43` |
| b43 | Every local copy ended `DESTINATION COMMIT FAILED` after all bytes moved; the dock said `COPIED` in red | `ftp_temp_finish` treated both syncs, close, and rename as one commit condition | Sync is a recorded durability hint; close and rename decide the commit; the message names `CLOSE` or `RENAME`; `sync skipped` is logged | `test_sync_is_best_effort`, `test_rename_failures`; b43 operator report: copies and downloads complete | `HW b43` |
| b43 | A batch with a refused item could end green | Refused items never reached `run_plan`, so they were never counted | `local_batch_advance` counts an item that neither ran nor raised a prompt as failed | `test_local_batch_refused_item` | `HOST b43` |
| b43 | A total failure read `COPIED` in red | `done_dock` always used the past-tense operation word | Nothing succeeded reads `FAILED` in red; a partial batch keeps the word in yellow | `test_render_workspace` (done/failed dock) | `HOST b43` |

## b40 correction pass

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b40 | With nothing marked, COPY and MOVE were unavailable | The local action gate required `mark_count > 0`; DELETE, UPLOAD, and DOWNLOAD already fell back to the cursor | Use the marked set when present, otherwise the cursor row; keep the root and protected refusals | `test_cursor_copy_folder`, `test_clipboard_copy`, reducer suite | `HOST b40` |
| b40 | The dock always said `DONE`; RENAME and NEW FOLDER reported as COPY | `done_dock` hard-coded the word and `run_plan` defaulted to the copy direction | Past-tense word per operation, one terminal per batch, skipped and cancelled counts, partial yellow, failure red | `test_render_workspace`, `test_local_batch_terminal`, `test_local_batch_preflight` | `HOST b40` |
| b40 | A local batch showed `1 OF 1` per item and could end green after a failed item | The worker had one shared network counter and no local batch | Batch id, index, total, and last flag on every command; a worker-owned local batch with one terminal; one pane refresh | `test_local_batch_terminal`, `test_local_batch_preflight` | `HOST b40` |
| b40 | The local conflict prompt named blank rows and its CANCEL continued the batch | The planner cleared its step table before the prompt read it, and the confirm had no batch branch | Store the existing destinations on the plan; prompt once for the whole batch with the real paths; CANCEL ends the batch | `test_local_conflict_prompt`, `test_local_batch_preflight` | `HOST b40` |
| b40 | CANCEL could not stop a local copy | The worker passed `NULL` as the executor callback; the confirm emitted a normal command the blocked worker could not read | Dedicated cancel slot, a callback that peeks it at every chunk, a one-shot consume, and a between-item cancel | `test_cancel_copy`, reducer cancel test | `HOST b40` |
| b40 | The cursor row was a thin bar over a faint wash | The selection was a 2 px bar and 6 % wash | Cyan slab with near-black text in the workspace, ACTIONS, and SITES; yellow glyphs behind a dark keyline; inactive bar unchanged | `test_active_pane`, render suites, preview | `HOST b40` |
| b40 | The active pane was only a 2 px yellow left edge | The design allowed a glow only on the wordmark | Full yellow outline following the chamfer plus a static additive bloom; the lost pane loses the bloom | `test_active_pane`, render suite, preview | `HOST b40` |
| b40 | Failures and refusals were yellow, like selection and risk | `C_RED` was defined but unused | Red for the pane band, listing failure, dock failed word, editor, SERVER, SITES, and text entry; risk warnings stay yellow | `test_pane_error`, render suites, preview | `HOST b40` |
| b40 | A one-item transfer ended as `2 OF 1` | The terminal index was `batch_done + 1` after the increment | Use the incremented 1-based count; omit the count for a single item | integration suite | `HOST b40` |

## Visible action errors (b39)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b39 | A refused action looked like a software bug: the pane kept its rows and only the small dock line changed | A failed action set `pane->error` but the pane only renders it when empty; the unsafe refusal set only the dock status | Draw the error in the pane band in place of the path; set it for refusals and worker errors; clear it on the next key or a successful listing | `test_pane_error`, `test_remote_unsafe_and_folder` | `HOST b39` |

## Remote volume-root regression (b38)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b38 | The remote pane could not open `UX0:`, `UR0:`, or `UMA0:` on localhost; FileZilla could | The b36/b37 unsafe-name guard refused Cross on every row containing `:`, including directories; navigation builds no local path | Let a directory row open; files still refuse `UNSAFE NAME`; add a reducer test and an integration CWD test | `test_remote_volume_root_open` (UI + integration) | `HOST b38` |

## Review pass (b37)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b37 | A 64-item SKIP batch could overflow the 128 KiB worker stack | `pump_queue` called itself once per released item; its frame is 2.4 KiB | Iterate in `pump_queue` and `continue` to the next item | host suites; `test_upload_conflict` SKIP/CANCEL | `HW b37` |
| b37 | OVERWRITE consent survived DISCONNECT and CONNECT | The teardown paths cleared the queue and counters but not the conflict latch; `batch_finish` could not clear it after the counters were zeroed | One `reset_remote_session` drops the queue, batch counters, conflict answer, remote actions, and upload preflight; `batch_reset` owns the fields | `test_upload_conflict` CANCEL; code path | `HW b37`; cross-session scenario untested |
| b37 | A 2000+ entry local folder was reported failed and wiped | The cap break left `next` at `FS_OK`, so `ok = next == FS_END` was false | A cap stop is a successful truncated listing; only a real read error fails | `test_listing_cap` | `HW b37` |
| b37 | The `FIRST 2000` badge belonged to the previous listing | `apply_listing` ran before the flag was stored from the same end event | Store the truncation flag before applying the rows | `test_listing_cap` | `HW b37` |
| b37 | ACTIONS DOWNLOAD did nothing at ALL DRIVES | The ledger joined the virtual root `*` with the file name and mapped the failure to `PATH TOO LONG`; the worker's `ux0:data` fallback never ran | Skip the join/risk pre-check for `*` and empty; let `default_local_dir` resolve it | `test_remote_download_from_all_drives` | `HW b37` |
| b37 | A high-risk DELETE confirmation lost the console-boot sentence | The confirm printed only `THIS CANNOT BE UNDONE.` | Use the full boot warning for any high-risk delete, keeping the risk path | `test_high_risk_delete_warning`, render check | `HW b37` |
| b37 | Upload preflight branches had no host coverage | The fake peer always advertised MLST and answered only 250/550; no download conflict test | Scripted MLST modes (unsupported, directory, failure) and a SKIP/OVERWRITE download-conflict test | `test_upload_preflight_*`, `test_download_conflict` | `HW b37` |
| b37 | A failed MLST control write left the upload check latched | `ftp_client_mlst` ignored `client_send` failure and returned OK | Return `NOT_CONNECTED` and clear the op when the write fails | `test_mlst_send_failure` | `HW b37` |
| b37 | The PASV data target and CANCEL outcome were not asserted | The fake exposed no connect target; the CANCEL test asserted a count SKIP also leaves | Expose the dialed peer and assert control peer:5004; assert `CANCELLED`, idle dock, and a fresh prompt | `test_pasv_nat`, `test_upload_conflict` | `HW b37` |
| b37 | The plan and M1 gate described superseded behavior | R2/R19/R21-R23/R26/R36/R41/M1 were not updated with D53/D59/D62/D63/D65 | Update the plan to the shipped ALL DRIVES root, control-peer PASV, 35 s budget, 20 s data idle, listing cap, free-space cache, MLST preflight, deferred folders, and the new M1 condition | plan review | `HW b37` |

## Remote pane, second pass (b36)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b36 | R21 had `UI_CMD_REFRESH` but no action or key | No UI entry; the command was unreachable | Add REFRESH to the remote ledger; it emits `UI_CMD_REFRESH` and the existing worker path re-lists the current folder | `test_remote_refresh` (worker), `test_remote_refresh_action` (UI), render check | `PENDING b36` |
| b36 | A remote name with `/` or `:` was flattened by `last_name` into a local name | The listing row carried no safety fact; the worker used the local name splitter | Mark an unsafe row (`/`, `\`, `:`, empty, `.`/`..`), draw the risk diamond, dim DOWNLOAD/RENAME/DELETE with `UNSAFE NAME`, and refuse Cross/Square before any local path | `test_remote_unsafe_name`, `test_remote_unsafe_and_folder`, client worker name backstop | `PENDING b36` |
| b36 | A download showed no total until the transfer completed | The listing/mark size never reached `XferItem` or `FtpClientTransfer`; the client reset total to zero | Carry size on the command, queue item, and transfer; the client emits it in progress; the dock shows it before the first byte | `test_client` total hint, `test_cancel` dock total, `test_remote_multi_download` totals | `PENDING b36` |
| b36 | An upload silently overwrote an existing remote file | No remote existence check; uploads went straight to STOR | Add the client MLST op and a worker preflight; an existing file asks OVERWRITE ALL / SKIP EXISTING / CANCEL; a directory destination fails; CANCEL clears the batch | `test_mlst`, `test_upload_conflict`, `test_client` listing-after-upload | `PENDING b36` |
| b36 | A selected folder was queued as one RETR/STOR and failed | R22/R23 recursion was not implemented | Deferred by user choice: dim the folder transfer with `FOLDER NOT SUPPORTED`; a marked set with a folder refuses the whole transfer; the worker repeats the refusal | `test_remote_unsafe_and_folder`, `test_marks` folder refusal | `PENDING b36` (deferred R22/R23) |
| b36 | A listing after a transfer could send the previous `STOR`/`RETR` instead of `MLSD`/`LIST` | `client_begin_listing` never reset `data_kind`; the verb selector reused the last transfer | Set `data_kind = CDATA_LIST` when a listing begins | `test_client` upload-then-list | `PENDING b36` |
| b36 | CANCEL at a batch conflict advanced to the next item | The conflict CANCEL path reused the active-item cancel helper | CANCEL clears the batch queue and reports `CANCELLED` | `test_upload_conflict` third attempt | `PENDING b36` |

## VitaShell parity review (b123)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b123 | A crafted package's `TITLE_ID` reached `ux0:app/<TITLE_ID>/sce_sys/param.sfo` before the nine-character check | The installed-SFO probe ran before `install_validate` and built the path with `snprintf` | Validate the metadata first and build the path with `path_join` | `test_app_thread_install`, review | `HOST` |
| b123 | The server's target denial began at the promote, leaving the staging tree and target open during extraction | `path_set_install_target` ran in the header step | Set the target and reserve it in the open step, before extraction | `test_server`, review | `HOST` |
| b123 | A batch preflight failure reset the accumulated card and nothing reached the UI | The failure path cleared `install_card_count` before the batch-last publish | Publish the refusal card on the failure; no partial batch starts | `test_uistate`, `test_app_thread_install` | `HOST` |
| b123 | More than 32 marked VPKs silently emitted no card | The UI had no cap and the worker returned before the publish | Disable/refuse with `MAX 32 PER BATCH` in the row, handler, and worker | `test_uistate`, review | `HOST` |
| b123 | A partial install batch read `FAILED` and `NO PARTIAL KEPT` beside `N INSTALLED` | The terminal's `ok` was false whenever any package failed, so the dock took the failure path | A batch with at least one installed package emits a done terminal; `INSTALLED` stays yellow with the counts | `test_render_screens`, review | `HOST` |

## VitaShell parity (b121)

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b121 | TSan reported a data race at `worker_power_sync`: the main loop read `Worker.power_held` while the worker thread wrote it | The flag had one writer but two readers across threads and was a plain `int` | Publish and read `power_held` with release/acquire atomics; the port call still happens once on a change | `./tools/test/tsan.sh` clean | `HOST` |

## Logging

| Build | Symptom → cause | Fix | Evidence | Status |
|---|---|---|---|---|
| b18 | `session.log` had only 9 lines and could not explain a listing, connect, or server start | Always-on structured records: app/screen/key/command/IME(no value)/list/queue/transfer/connect/server/save/error; 256 KiB × 3 generations; app pushes to the worker log ring (D54) | b18/b27 logs; password sentinel scan | `HW b18/b27` |
| b20 | A local rename crash produced a complete core but not a full stack because the b20 ELF was overwritten | Keep the unstripped ELF for any hardware build; the b20 core is in `logs/b20/` | b20 core analysis | note for future builds |

## Hardware evidence trail

| Build | What ran | Evidence |
|---|---|---|
| b16 | Installed after indexed-PNG fix; app opened | `VERIFICATION.md` install section |
| b18 | Drives, folders, files, traversal; IME unavailable; client failed at connect; server no client; 724-line log | `logs/b18/session.log` |
| b20 | IME opened; rename reached the worker; worker stack crash; complete 5,071,200-byte core | `logs/b20/`, `VERIFICATION.md` b20 core |
| b21 | Rename completed; no worker crash | User report; `PROJECTS.md` |
| b23 | Correct server IP; FTP works | `PROJECTS.md`, `VERIFICATION.md` b22/b23 |
| b27 | Local rename/delete; server start; localhost control/login; PASV data refusal | `logs/session-b27.log` |
| b28 | **Not tested** | PASV fix |
| b32 | **Not tested** | Remote pane fixes; the artifact for that run |

## Decisions from this period

| Decision | Subject |
|---|---|
| D53 | Local pane starts at `ALL DRIVES`; Triangle/Select swap |
| D54 | Always-on structured session log, 256 KiB × 3 |
| D55 | Listing applies inside begin/end; actions return to WORKSPACE |
| D56 | IME follows the SDK sample; raw failure code |
| D57 | 128 KiB worker stack; `fsop_run` frame budget |
| D58 | No selection is not the current folder |
| D59 | Host-order advertised address; free space is a device query |
| D60 | Local COPY/MOVE use clipboard + PASTE |
| D61 | Destructive confirmations name full paths; one gate |
| D62 | FTP client connect window and failure naming |
| D63 | PASV uses the control peer, not the advertised host |
| D64 | Remote sessions are explicit, refreshable, and self-healing |
| D65 | Remote refresh, unsafe names, upload preflight, and the folder-transfer limit |
| D66 | A session teardown owns the batch; `pump_queue` iterates; a capped listing is a truncated success |
| D67 | The unsafe-name rule guards transfers, not navigation |
| D68 | A refused action reports inside the pane, not only in the dock |

## Still open

- **b38 remote volume-root test:** install b38 and open `UX0:`, `UR0:`, and
  `UMA0:` through the remote pane; the server-side CWD is already proven by
  FileZilla.
- **b37 row-level observations:** the operator reported b37 hardware-tested on
  2026-11-13, but the M1–M8 rows, the remote-pane pass, the 2000+ entry folder,
  the high-risk delete warning, and the localhost/`FTP.GNU.ORG` data path still
  need their observed results transcribed into `VERIFICATION.md`.
- **b28 PASV hardware test:** superseded by b37; the PASV fix is still unproven
  on the console.
- **Cross-session batch latch:** `reset_remote_session` clears it, but no host
  test drives OVERWRITE -> server busy -> DISCONNECT -> CONNECT -> new upload.
- **b24/b25 local-action hardware pass:** clipboard copy/move, no-selection,
  stale-mark pruning, full-path delete, high-risk delete, confirm deferral.
  b27 observed basic rename/delete only.
- **External passive data port:** if `connect_fail ... stage=data ... value=2`
  appears at the correct IP, the network is blocking the passive port; test a
  LAN FTP server before changing the client.
- **R22/R23 recursive transfers** are built on the host; the console rows
  M28-M32 are PENDING. A server that reports no file sizes cannot verify a
  move, so it stays a copy; a server that reports no `perm` facts is never
  greyed out, and only `ux0:` reports free space today.
- **Upload conflict detection falls back to SIZE.** A server that does not
  advertise MLST is probed with SIZE (D91); a server that offers neither is not
  probed and keeps the prior overwrite behavior. A destination outside the
  current remote listing cannot be typed by SIZE alone.
- **Download totals trust the listing.** A server that reports a wrong size
  makes the dock total wrong; the bytes-done count remains correct.
- **M1–M13:** none is fully passed. M5 is PART (FileZilla rename/delete and
  the three-volume browse unobserved); M10 and M13 are partly observed; the
  rest await the b72 console run.
- **Remaining `[C]` claims:** `select` over SceNet, IME masked text, the
  128 KiB pthread stack acceptance, `ur0:`/`uma0:` free space (now reported
  unknown), the per-session data ports (D92), the reply-line cap, the ZipCrypto
  read path and the AES refusal on the console (D123), the Vita `"C"` locale
  replacing non-ASCII bytes in ZIP names, the archive large-job rows
  (M45-M56), the asynchronous promoter and synthesized `head.bin` (D124), the
  model-gated `os0:`/`vs0:` and PCH-2000 `imc0:` rows (D125), and the PS-button
  lock plus the dedicated tick for idle auto-suspend (D126-D128); the manual
  power button is accepted behavior, not a remaining claim (D129).

## Method for the next session

1. Read this file, then `PROJECTS.md`, then the plan and the relevant decision.
2. Reproduce with a host test before touching the Vita. If the host stack is
   larger than the worker's, add a stack-budget note or a core-dump check.
3. Check the platform claim against `vitasdk/` headers or a working reference
   (`vita-cap-test`, `ftpvitalib`, `vita-ftp-client`) before wiring it in.
4. Add a new row here with the build, symptom, root cause, fix, evidence, and
   hardware status. Add a decision if the choice would surprise a reader.
5. Run `./tools/test/run.sh`, `./tools/preview/run.sh`, and `./build.sh`; keep
   the unstripped ELF for the build handed to the console.
6. Pull the three session logs after every hardware run; the evidence is worth
   more than a verbal report.
