---
title: vitaFTPShell UX and Bug Fixes - Plan
type: fix
date: 2026-12-10
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-plan-bootstrap
execution: code
---

# vitaFTPShell UX and Bug Fixes - Plan

## Goal Capsule

- **Objective:** After any job the workspace is clean and the user's place is kept: no leftover marks or clipboard, the cursor returns to the folder row, a lost remote has no stale file, and the preview and editor name their actions. Remote text saves work on the app's own server, a new text file is one action, ZIP creation never asks for a password, and a read-only remote is visible before a write fails.
- **Means:** Reducer-owned clear-at-terminal flags with operation and clipboard generations (KTD1), bounded per-folder cursor memory (KTD2), a one-row accelerating stick for the list screens (KTD3), a one-line preview band (KTD4), a bare triangle rail hint (KTD5), direct ZIP creation (KTD6), the reservation-gate and aside fixes for the remote save plus the symlink size fix (KTD7, KTD8), a new-text-file flow (KTD9), a lazy two-part read-only probe (KTD10), and the bind-failure event (KTD12).
- **Authority:** `docs/DESIGN.md` for layout and states, `AGENTS.md` for safety, this plan for behavior, and `docs/DECISIONS.md` for the supersessions and new decisions.
- **Execution profile:** One branch from `main` at `1d7fd61`; one commit per unit; the host suites green at each unit. The single build produced after U1-U11 and the U13 follow-up is the handoff build; record its actual number in U12 rather than pinning one. v0.1.1 is already published and is not rebuilt.
- **Stop conditions:** A unit that changes the palette, type ladder, or settled layout rhythm beyond the preview band; a probe that writes without cleanup; a remote save that loses the original; an unrecorded decision.
- **Who finishes and ships:** The implementer lands U1-U11, U12's host half, and U13; the operator flashes the handoff build and records the console rows; the release session publishes the next release.

---

## Product Contract

### Summary

This plan clears the state a job leaves behind, keeps the user's place across navigation, fixes the two remote file failures, adds new-text-file and read-only detection, and implements the bind-failure state. It is a follow-up to v0.1.1 and does not change the palette, type ladder, or settled layout rhythm.

### Problem Frame

The app's jobs end but their state does not. Marks stay after a copy, delete, install, extraction, or compression, and the clipboard stays after a paste. The cursor forgets the folder it came from, and a lost remote still resolves the file that was selected. The user sees leftovers and repeats actions by accident.

The remote path has two concrete failures. The app's own server refuses the editor's save at the commit rename: the editor holds its target path in the reservation table for the whole job, and the server's tree-write check sees that same hold and answers `450 Path busy`; the path rule is not the gate. Even with that gate fixed, the server's `RNTO` calls the platform rename directly, and the adapter reports replace-on-exists as unknown, so the local commit's aside fallback is also needed. Separately, the preview trusts a symlink's listing size, which is the link target's length, and cancels a real file as `FILE LARGER THAN CONFIRMED`. A read-only server is only discovered when a write fails, and ZIP creation asks a password question whose `SET PASSWORD` answer is always refused.

The preview and editor also misname their actions: the editor rail has no triangle cue before `COMMANDS`, and the preview shows the pane and the folder on two lines with a row counter. The bind-failure state in `DESIGN.md` — the error line and the port focus — is designed but not implemented.

### Key Decisions

- KD1. **Marks clear at every batch terminal, in both panes.** Chosen over D18's persist-after-batch, which left stale marks after a completed job. (session-settled: user-directed — chosen over D18's persist-after-batch: leftovers created inconsistencies.) Governs R1, R3.
- KD2. **The clipboard clears when a paste consumes it.** Chosen over D109's COPY-survives-paste, which let a second paste duplicate a set. (session-settled: user-directed — chosen over D109's COPY-survives-paste: one job, one clip.) Governs R2.
- KD3. **Navigation uses absolute pane keys, d-pad folder in/out, and per-folder cursor memory.** Chosen over toggle keys and index-based memory. (session-settled: user-directed — chosen over toggle pane keys: L must always mean left.) Governs R5, R6.
- KD4. **The stick moves one row per tilt, accelerates while held, and never wraps on the list screens.** Chosen over the deflection-scaled wrap that jumped rows and hid the cursor's old position. (session-settled: user-directed — chosen over the 1-5 row deflection: one tilt, one row.) Governs R7.
- KD5. **The preview band is one line; the row counter and subject row are dropped.** Chosen over the two-line pane/folder band. (session-settled: user-directed — chosen over the two-line band: the path and size belong together.) Governs R8.
- KD6. **New text files open the editor first and ask for the name on save.** Chosen over create-on-open, which left an empty file when the user backed out. (session-settled: user-directed — chosen over create-on-open: no file without a save.) Governs R12.
- KD7. **Read-only is per folder, detected by a lazy probe plus learning from a refused write.** Chosen over MLSD-only detection (rarely advertised) and a connect-time probe (writes on connect). (session-settled: user-directed — chosen over MLSD-only: the badge must appear before the write.) Governs R13.
- KD8. **ZIP creation has no password prompt.** Chosen over the dead `NO PASSWORD` / `SET PASSWORD` card whose SET answer is always refused. (session-settled: user-directed — chosen over the dead card: create immediately.) Governs R10.
- KD9. **Remote saves keep temp+rename with no direct-overwrite fallback.** Chosen over a fallback that could truncate the original on failure. (session-settled: user-directed — chosen over the direct overwrite: the original stays intact.) Governs R11.
- KD10. **The bind-failure state follows `DESIGN.md`.** Chosen over leaving the failure as a transient dock status. (session-settled: user-directed — chosen over the dock-only status: the port is the thing to fix.) Governs R14.
- KD11. **A marked set clears when the view moves to another folder.** Chosen over D18's persist-across-directory rule, which left an invisible armed set after navigation. (session-settled: user-directed — chosen over the persist-across-directory rule: a marked set belongs to its folder, the way a desktop selection does.) Governs R15.

### Requirements

**State after a job**

- R1. At the terminal of a batch that used marks, clear all marks in both panes, on done, partial, cancelled, or failed.
- R2. Clear the clipboard at the terminal of a paste or download-paste, regardless of outcome, but only for the set the paste started with; a COPY set no longer survives its paste.
- R3. A single-row operation that never used marks leaves marks and the clipboard untouched, and Cross after a clear acts on the cursor row.
- R15. A move to a different folder clears the pane's marks at the listing begin; a reload of the same folder, L/R, and a right-pane switch keep them. The clipboard still carries a set across folders.
- R4. On session loss, clear the remote listing and selection while keeping the dim last path and `NOT CONNECTED`; ACTIONS shows switch-to-local and RECONNECT, and reconnect returns to the last path.

**Navigation**

- R5. L1 selects the left pane and R1 selects the right, absolute, in every handler including the preview card; a repeated key is a no-op. D-pad Left goes to the parent, Right enters the selected folder, and Right on a file does nothing.
- R6. Each folder remembers its cursor by row name; entering it by Cross or d-pad restores that row, leaving it puts the parent cursor on the folder row, and the memory holds eight folders per pane with least-recently-used eviction. It is session-scoped.
- R7. The workspace and site-book stick moves one row per tilt with acceleration, clamps at the ends, and never wraps; the preview card stick remains a pure body scroll, and the editor keeps its multi-unit pan.

**Surfaces**

- R8. The preview band is one line `LOCAL: <full path>` or `REMOTE: <full path>` (the right local view reads `LOCAL`), with a white label, dim path, leading `..` truncation, and size/type at the right; the `O` keycap stays and only `CLOSE` is red. An archive binding shows the archive path in the band and the entry size/type at the right, with the entry name in the crumb.
- R9. The editor rail draws a bare white `△` before `COMMANDS`; L/R keep paging and find stepping, and Triangle keeps its toggle.

**Remote write path**

- R10. ZIP creation asks for the target/overwrite only and creates the archive directly; no password prompt or `SET PASSWORD` choice remains.
- R11. The app's own server completes the editor's commit rename: the editor's own target hold no longer refuses it, and the server uses the `.vtps.old` aside fallback when replace-on-exists is unknown. The `.vftp.part` source denial stays. A symlink row carries unknown size so the preview preflight resolves the real size; a server that refuses rename reports `SERVER CANNOT REPLACE` without a direct-overwrite fallback.
- R12. `NEW TEXT FILE` appears after `NEW FOLDER` in both ACTIONS orders and follows the pane's state like `NEW FOLDER`: dim `READING` while loading, absent at the ALL DRIVES root, dim `READ-ONLY MOUNT`, `NOT CONNECTED`, or `READ ONLY` by state. It opens an empty untitled editor buffer; Save, or Back with edits → SAVE, asks the name, appends `.txt` unless already `.txt`, and confirms an existing name. The atomic save creates the file; nothing is pre-created, and Back on an untouched buffer creates nothing. A failed first save returns to the untitled buffer with the name kept; a successful save keeps the editor open on the new path, except a save from Back-with-edits, which closes.
- R13. A remote folder shows `READ ONLY` in red in the remote band's value slot only when its known permissions grant none of write, create, delete, or mkdir, and each write row checks its own bit: upload, paste, EDIT, and NEW TEXT FILE need write/create; new folder needs mkdir; rename needs write; delete needs delete. Unknown permissions show no badge. Detection is a lazy `MKD`/`RMD` plus `STOR`/`DELE` probe when ACTIONS opens, plus a first-refused-write fallback that stamps only a permission-class refusal. The open ACTIONS ledger re-prepares when the result arrives; the editor save refuses early; a successful write clears a probed verdict, and a refresh or reconnect re-probes.

**Server state**

- R14. The server screen shows a bind failure as a red error line and focuses the port row; a no-network failure shows the error and keeps START focused; a successful start clears the error.

### Acceptance Examples

- AE1. **Copy and paste.** Mark two files, copy, paste, then press Cross on the cursor row: no marks remain, the clipboard is empty, and the cursor row opens.
- AE2. **Folder round trip.** Enter a folder, move to a row, leave, and re-enter with the d-pad: the same row is selected; Right on a file does nothing; L1 and R1 are absolute.
- AE3. **Stick and d-pad.** Hold the stick: one row per tilt, speeding up, clamped at the last row. Press Down on the last row: the d-pad wraps. The editor still pans by its multi-unit step.
- AE4. **Lost session.** The remote listing and selection clear, `NOT CONNECTED` stays, and ACTIONS offers RECONNECT and switch-to-local; reconnect returns to the last path.
- AE5. **Preview band.** A long path reads `LOCAL: ../cada/cd.txt` with the prefix visible, the path dim, size/type at the right, and `CLOSE` red. An archive entry shows the archive path in the band and the entry size/type at the right.
- AE6. **Editor rail.** `△ COMMANDS` draws at the rail header; L/R still page; Triangle still toggles.
- AE7. **ZIP creation.** Choosing COMPRESS asks for the target/overwrite only and creates the archive; no password card appears.
- AE8. **Remote save.** Editing a file on the app's own server saves with `SAVED`, not `SERVER CANNOT REPLACE`, including when the adapter reports replace-on-exists as unknown.
- AE9. **Symlink preview.** `CRYPTO.README` on ftp.gnu.org opens (or confirms an unknown size) instead of failing as `FILE LARGER THAN CONFIRMED`.
- AE10. **New text file.** `NEW TEXT FILE` opens an untitled editor; saving `notes` creates `notes.txt`; a failed first save keeps the name; Back without saving creates nothing.
- AE11. **Read-only remote.** A folder with no write bits shows `READ ONLY` in red and disables the rows; a folder that allows mkdir but denies file writes keeps new folder enabled and disables upload, EDIT, and NEW TEXT FILE; a writable folder shows no badge.
- AE12. **Busy port.** START SERVER on a busy port shows the red port error and focuses the port row; a successful start clears the line.
- AE13. **Folder change.** Mark a file, then enter another folder: the mark is gone when the new listing begins and the band no longer reports `n MARKED`; a refresh of the same folder keeps it. The clipboard still crosses the folder change.

### Scope Boundaries

**In scope**

- The eleven user items: marks and clipboard, stick, folder navigation and memory, session-lost selection, preview header, editor hint, archive password, remote save and symlink preview, new text file, and read-only detection.
- The bind-failure state from `DESIGN.md`.
- The decisions, tests, docs, and the single handoff build.

**Deferred to Follow-Up Work**

- The UI-polish composition follow-ups recorded in the 2026-12-10 regression plan: server button width, ACTIONS panel/dock gap, legend keycap height, editor `UNSAVED` wording, empty SITES band, CONFIRM background, server client panel void, `theme_panel` cleanup, and the `pane_outline` offset parameter.
- Release packaging for the next version; v0.1.1 is already published.

**Outside this product's identity**

- Palette, type ladder, and layout-rhythm changes beyond the preview band's one-line header.
- A direct-overwrite fallback for servers that refuse rename, a connect-time read-only probe, a server-level read-only badge, and a bulk mark-clear action.
- The app's own server advertising `perm` facts: its exposed volumes are all writable, so the facts cannot produce a read-only badge, and the probe answers writability.
- FTPS, SFTP, HTTP, WebDAV, PC-first UI, and VitaShell parity work.

### Success Criteria

- Every changed surface passes the host suites and the docs gate, and the new tests fail on the pre-fix code.
- The handoff console pass shows the cleared marks and clipboard, the restored cursor, the one-line preview, the `△ COMMANDS` hint, the saved remote file, the symlink preview, the new file, the `READ ONLY` badge on a read-only host, and the bind-failure line.
- No settled safety rule is weakened: the server still denies `ur0:tai/boot_config.txt`, a remote save still keeps the original on failure, and the probe removes its own path or reports the leftover.

---

## Planning Contract

### Key Technical Decisions

- KTD1. **The reducer owns the clear-at-terminal flags, keyed by operation.** `UiState` records the mark-consuming operation's batch id and the paste's clipboard generation. The terminals are `UI_EVT_BATCH_DONE` for the local batch lane, and the last per-item `UI_EVT_TRANSFER_DONE`, `TRANSFER_CANCELLED`, or `TRANSFER_FAILED` with `item_index == item_total` for the network, install, extract, and compress lanes. A terminal clears marks only when its operation id matches; it clears the clipboard only when the captured generation still matches.
- KTD2. **Per-folder cursor memory replaces the single cursor name.** Each `UiPaneState` carries eight `{path, name}` entries in LRU order, replacing `cursor_valid`/`cursor_name`; the same-folder reload routes through the table. The listing-end handler stores the old cursor's name for the old path and restores the name when it exists. The table clears on session loss, volume-root change, and view switch.
- KTD3. **The one-row step is a list rule.** The workspace and site-book stick step is `±1` with a repeat interval that starts at 140 ms and drops to 50 ms after 600 ms held; the reducer clamps the workspace selection (`wrap = 0`) and the d-pad keeps `wrap = 1`. The preview scroll and the editor pan keep the deflection magnitude.
- KTD4. **The preview band uses a leading fit and a label-color parameter.** A `font_fit_role_start` helper mirrors `font_fit_role` but keeps the tail and prefixes `..`; `ui_card_draw` gains a label color for the keycap, used only by the preview card. The band loses the subject row and `ROW n OF m`; `PREVIEW_BAND_H` and the worker's text window follow the new height, and DESIGN's text-line count moves with it.
- KTD5. **The rail hint draws the bare triangle.** The rail header draws the triangle glyph used by `ui_keycap` without the plate, then the `COMMANDS` band title. The existing legend and Triangle toggle are unchanged.
- KTD6. **The archive password stages are removed.** `CREATE_STAGE_PASSWORD`, `PENDING_CREATE_PASSWORD`, `create_job_prompt_password`, `create_job_apply_password`, and the `UI_CONFIRM_ARCHIVE_PASSWORD` card are deleted; `create_job_after_target` goes to preflight. The host-only `CreateJob.passphrase` hook stays for tests and is unreachable from the console.
- KTD7. **The remote save fixes the reservation gate and the rename commit.** The refusal is the editor's own target hold (`RESERVE_LANE_EDITOR`) seen by the server's RNTO tree check, not `path_check_rename`; the `.vftp.part` source denial stays. The fix exempts the editor's own commit from the target hold (a guard exclusion or a narrow commit action) and gives `server_handle_rnto` the same `.vtps.old` aside fallback `ftp_commit` uses when `rename_replaces()` reports 0.
- KTD8. **A symlink row carries unknown size.** `remote_listing_row` sets `size_known = 0` for `LISTING_OTHER`, so the preview preflight's `SIZE` resolves the target and the oversize check compares the real size.
- KTD9. **The new-file flow is editor-first and saves through the atomic path.** `UI_ACTION_NEW_TEXT` and `UI_CMD_TEXTEDIT_NEW` open the editor with a `new_file` flag and no path. The name prompt runs on Save or on Back with edits → SAVE; the worker normalizes the name, checks it with `path_check_write`, confirms an existing target, and saves through the temp-plus-rename with the staleness check skipped for the new file. Nothing is pre-created; a failed first save returns to the buffer with the name kept.
- KTD10. **The read-only probe is a lazy two-part worker command.** When ACTIONS opens on a remote folder with unknown permissions, the reducer emits `UI_CMD_PROBE_WRITE`; the worker tries `MKD`/`RMD` and `STOR`/`DELE` on `.vtps.probe`, sets only the observed bits, and emits `UI_EVT_REMOTE_PERM`. A transport error or an existing probe it cannot remove leaves the permissions unknown; a failed removal is reported and retried; the name is never hidden. The open ACTIONS ledger re-prepares on the result, the editor save refuses early, and a first refused write stamps only a 550-class permission refusal.
- KTD12. **The bind failure rides the server-state event.** `HANDOFF_EVT_SERVER_STATE` carries the error in `detail` and a port-focus flag in `ok`; the app copies `detail` into `text`; the reducer writes `server.error`, sets `focus_start = 0` when the flag is set, and clears the error on a successful ON or a port change. The server screen already draws the line.

### High-Level Technical Design

The clear-at-terminal flow has one writer, an operation id, and a clipboard generation.

```mermaid
flowchart LR
  A[Reducer emits a mark-consuming operation] --> B[record its batch id]
  C[Reducer emits a paste] --> D[record the clipboard generation]
  B --> E{local BATCH_DONE or last per-item TRANSFER_DONE/CANCELLED/FAILED}
  D --> E
  E --> F{operation id matches?}
  F -->|yes| G[clear all pane marks]
  F -->|no| H[another lane's terminal; leave state]
  E --> I{clipboard generation matches?}
  I -->|yes| J[clear clipboard]
  I -->|no| K[a newer COPY stays armed]
```

The read-only probe resolves to observed bits, unknown, or a cleanup notice.

```mermaid
sequenceDiagram
  participant U as User
  participant R as Reducer
  participant W as Worker
  participant S as FTP server
  U->>R: ACTIONS on a remote folder
  R->>W: UI_CMD_PROBE_WRITE (perm unknown)
  W->>S: MKD .vtps.probe
  alt MKD succeeds
    W->>S: RMD .vtps.probe
    W->>S: STOR .vtps.probe (empty)
    W->>S: DELE .vtps.probe
    W->>R: UI_EVT_REMOTE_PERM (observed bits)
  else MKD refused with a permission reply
    W->>R: UI_EVT_REMOTE_PERM (mkdir bit absent)
  else transport error or unremovable leftover
    W->>R: UI_EVT_REMOTE_PERM (unknown, no badge)
  end
  R->>R: re-prepare the open ACTIONS ledger
  R->>U: READ ONLY badge + per-bit disabled rows
```

The new-file flow creates the target only on a successful save.

```mermaid
stateDiagram-v2
  [*] --> Untitled: NEW TEXT FILE
  Untitled --> Untitled: edit
  Untitled --> NamePrompt: Save, or Back with edits -> SAVE
  NamePrompt --> Untitled: IME cancel (pending close dropped)
  NamePrompt --> ConfirmOverwrite: name exists
  ConfirmOverwrite --> Untitled: cancel
  NamePrompt --> Saving: name free
  ConfirmOverwrite --> Saving: overwrite
  Saving --> Untitled: failure (name kept, reason shown)
  Saving --> Saved: write completes
  Saved --> [*]: close only when the save came from Back
```

---

## Implementation Units

| Unit | Title | Files touched | Depends on |
|---|---|---|---|
| U1 | Clear marks and clipboard at the terminal | `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_integration.c` | — |
| U2 | Session-lost selection and RECONNECT | `src/core/uistate.c`, `src/core/uiact.h`, `src/ui/actions.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c` | U1 |
| U3 | Pane keys, d-pad folders, cursor memory | `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_render_workspace.c` | — |
| U4 | Stick clamp and acceleration | `src/core/input.c`, `src/core/input.h`, `src/core/uistate.c`, `tools/test/test_input.c`, `tools/test/test_uistate.c` | — |
| U5 | One-line preview band | `src/gfx/font.c`, `src/gfx/font.h`, `src/ui/preview.c`, `src/ui/card.c`, `src/ui/card.h`, `docs/DESIGN.md`, `tools/test/test_render_screens.c` | — |
| U6 | `△ COMMANDS` rail hint | `src/ui/texteditor.c`, `src/ui/parts.c`, `tools/test/test_render_screens.c` | — |
| U7 | Remove the archive password prompt | `src/app/worker.c`, `src/core/uistate.c`, `src/core/uiact.h`, `src/ui/confirm.c`, `tools/test/test_integration.c`, `tools/test/test_uistate.c` | — |
| U8 | Server rename gate, aside fallback, symlink size | `src/core/ftp/server.c`, `src/core/reserve.c`, `src/core/path.c`, `src/app/worker.c`, `tools/test/test_path.c`, `tools/test/test_server.c`, `tools/test/test_listing.c`, `tools/test/test_integration.c` | — |
| U9 | New text file | `src/core/uiact.h`, `src/core/uistate.c`, `src/core/uistate.h`, `src/app/worker.c`, `src/app/app.c`, `src/ui/actions.c`, `src/ui/texteditor.c`, `tools/test/test_uistate.c`, `tools/test/test_integration.c` | U8 |
| U10 | Read-only detection and badge | `src/core/uistate.c`, `src/core/uistate.h`, `src/core/uiact.h`, `src/core/ftp/client.c`, `src/core/ftp/client.h`, `src/ui/workspace.c`, `src/app/worker.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`, `tools/test/test_integration.c` | U9 |
| U11 | Bind-failure server state | `src/app/worker.c`, `src/app/app.c`, `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_integration.c` | — |
| U12 | Docs, build, and console handoff | `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `PROJECTS.md`, `AGENTS.md`, `README.md`, `docs/PROJECT.md`, `BUILD_NUMBER` | U1-U11 |
| U13 | Marks clear on folder navigation | `src/core/uistate.c`, `tools/test/test_uistate.c` | U1 |

### U1. Clear marks and clipboard at the terminal

- **Goal:** A finished batch leaves no marks, and a paste clears only the clipboard set it consumed.
- **Requirements:** R1, R2, R3.
- **Dependencies:** None.
- **Files:** `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_integration.c`.
- **Approach:**
  - Record the mark-consuming operation's batch id when the emitted command's sources came from the marked set; a cursor-row operation never sets it.
  - Record the clipboard generation at the paste emit; increment the generation on every COPY, MOVE, and CLEAR.
  - Clear marks at `UI_EVT_BATCH_DONE` or the last per-item `TRANSFER_DONE`/`TRANSFER_CANCELLED`/`TRANSFER_FAILED` (`item_index == item_total`) when the operation id matches; clear the clipboard when the generation still matches.
  - Leave marks untouched for a single-row operation and for a plain download or upload.
- **Patterns to follow:** `UI_EVT_BATCH_DONE` at `src/core/uistate.c:5355`; `clear_marks`; the clipboard fields at `UiState`; the per-item terminal fields `item_index`/`item_total`.
- **Test scenarios:**
  - Mark two files, copy, paste: both panes' marks are zero and the clipboard is empty.
  - A remote COPY set pastes as a two-file download: the remote marks and the clipboard clear on the last item.
  - A delete batch with one failed item: all marks clear.
  - A compress, extract, and install job each reach their transfer terminal: all marks clear.
  - A single download runs while marks exist on another row: the marks stay.
  - A cursor delete runs while marks are armed elsewhere: those marks stay.
  - A cancelled download-paste: the clipboard clears.
  - A COPY armed during a running paste: the paste terminal leaves the new set armed.
  - After the clear, Cross acts on the cursor row.
- **Verification:** `test_uistate` and `test_integration` pass; the new assertions fail on the pre-fix code.

### U2. Session-lost selection and RECONNECT

- **Goal:** A lost remote has no stale file selection, and ACTIONS offers a reconnect.
- **Requirements:** R4.
- **Dependencies:** U1.
- **Files:** `src/core/uistate.c`, `src/core/uiact.h`, `src/ui/actions.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - In `UI_EVT_SESSION_LOST`, clear `rows`, `row_count`, `selected`, and `scroll`; keep `path` and `session_lost` for the dim band.
  - Add `UI_ACTION_RECONNECT` to the remote order when `session_lost`; the actions builder shows RECONNECT and switch-to-local only.
  - The reconnect action emits the existing `UI_CMD_RECONNECT`; the worker returns to the last path. The cursor memory clears with the session, so the first listing after reconnect starts at the top.
- **Patterns to follow:** The lost-state block at `src/ui/workspace.c:376`; the actions order at `src/core/uistate.c:1180`.
- **Test scenarios:**
  - Feed `UI_EVT_SESSION_LOST`: `row_count` is 0, `selected` is 0, and ACTIONS contains RECONNECT and switch-to-local but no file row.
  - Reconnect from the lost view emits `UI_CMD_RECONNECT` and restores the last path.
  - The lost view renders `NOT CONNECTED` and the dim path.
- **Verification:** The reducer and render tests pass; the lost view has no file actions.

### U3. Pane keys, d-pad folders, and cursor memory

- **Goal:** L/R select a side absolutely, the d-pad enters and leaves folders, and each folder remembers its cursor.
- **Requirements:** R5, R6.
- **Dependencies:** None.
- **Files:** `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_render_workspace.c`.
- **Approach:**
  - L1 selects `UI_PANE_LOCAL`; R1 selects `state->right_view`; if the target is already active, return without a command. Apply the same rule in `handle_preview_key`, before `preview_cancel`/rebind.
  - In the workspace list, `UI_KEY_LEFT` goes to the parent (same path as Circle) and `UI_KEY_RIGHT` opens the selected folder; Right on a file does nothing.
  - Replace `cursor_valid`/`cursor_name` with a bounded `{path, name}` table per pane; store the cursor name on listing end and on folder exit; restore it by name on entry; clear on session loss, volume-root change, and view switch.
- **Patterns to follow:** The reload-by-name path at `src/core/uistate.c:5000`; `row_by_name`; the preview card's L1/R1 block at `src/core/uistate.c:2696`.
- **Test scenarios:**
  - L1 on the left pane is a no-op; R1 from the left selects the right; L1 from the right selects the left.
  - R1 on the right pane with the preview card open is a no-op; L1 switches and rebinds.
  - Right on a folder enters it and restores the folder's remembered row; Left returns and the parent cursor is on the folder row.
  - Right on a file does nothing.
  - A refresh of the same folder keeps the remembered row; visiting nine folders evicts the first while the most recent eight restore.
  - A session loss clears the table.
- **Verification:** The reducer and workspace render tests pass.

### U4. Stick clamp and acceleration

- **Goal:** One row per tilt on the list screens, acceleration while held, and no wrap.
- **Requirements:** R7.
- **Dependencies:** None.
- **Files:** `src/core/input.c`, `src/core/input.h`, `src/core/uistate.c`, `tools/test/test_input.c`, `tools/test/test_uistate.c`.
- **Approach:**
  - Apply the `±1` step and the 140→50 ms acceleration to the workspace and site-book list paths; the preview scroll and the editor pan keep the deflection magnitude.
  - The reducer calls `move_selection` with `wrap = 0` for stick events; the d-pad keeps `wrap = 1`.
- **Patterns to follow:** `input_repeat_poll` and `stick_step` at `src/core/input.c:100`; `move_selection` at `src/core/uistate.c:515`; `texteditor_stick`.
- **Test scenarios:**
  - Full deflection moves one workspace row, not five.
  - A held stick emits faster after 600 ms.
  - Down on the last row clamps; d-pad Down on the last row wraps.
  - The site book moves one row per tilt.
  - The editor pan still moves by its multi-unit step.
  - The preview card's stick scrolls the body and leaves the selection.
- **Verification:** `test_input` and the workspace render tests pass.

### U5. One-line preview band

- **Goal:** `LOCAL: <path>` / `REMOTE: <path>` on one line, with size/type at the right and a red CLOSE.
- **Requirements:** R8.
- **Dependencies:** None.
- **Files:** `src/gfx/font.c`, `src/gfx/font.h`, `src/ui/preview.c`, `src/ui/card.c`, `src/ui/card.h`, `docs/DESIGN.md`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Add `font_fit_role_start`, mirroring `font_fit_role` but keeping the tail and prefixing `..`.
  - Draw the label (`LOCAL`/`REMOTE`/`LOCAL`), the full path (dim, leading fit), and the size/type at the right on the label row.
  - Remove `ROW n OF m` and the subject row; set the new band height, update `PREVIEW_BAND_H` and the worker's text window, and move DESIGN's text-line count.
  - For an archive binding, draw the archive path in the band and the current entry's size/type at the right; the crumb keeps the entry name.
  - Add a keycap label color to `ui_card_draw`; the preview passes red for `CLOSE` only.
- **Patterns to follow:** `font_fit_role` at `src/gfx/font.c:637`; `band_draw` at `src/ui/preview.c:219`; `ui_card_draw` at `src/ui/card.c:52`.
- **Test scenarios:**
  - A long path fits with a leading `..` and the `LOCAL:` prefix stays visible.
  - The label is white and the path dim; the size/type sits at the right edge.
  - The subject row and `ROW n OF m` are absent.
  - An archive binding shows the archive path and the entry size/type, with the entry name in the crumb.
  - `CLOSE` draws red; `CANCEL` and `BACK` do not.
  - The right local view reads `LOCAL`, not `LOCAL RIGHT`.
- **Verification:** The render tests pass; `docs/DESIGN.md` matches the new band.

### U6. `△ COMMANDS` rail hint

- **Goal:** A bare white triangle marks the rail header as the Triangle target.
- **Requirements:** R9.
- **Dependencies:** None.
- **Files:** `src/ui/texteditor.c`, `src/ui/parts.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Draw the triangle glyph before the `COMMANDS` band title in `rail_draw`.
  - Keep the existing legend and the Triangle toggle.
- **Patterns to follow:** The triangle glyph in `ui_keycap` at `src/ui/parts.c:199`; `rail_draw` at `src/ui/texteditor.c:261`.
- **Test scenarios:**
  - The triangle draws at the rail header's left, before `COMMANDS`.
  - The existing rail legend and toggle tests still pass.
- **Verification:** The render tests pass.

### U7. Remove the archive password prompt

- **Goal:** COMPRESS creates the ZIP directly, with no password card.
- **Requirements:** R10.
- **Dependencies:** None.
- **Files:** `src/app/worker.c`, `src/core/uistate.c`, `src/core/uiact.h`, `src/ui/confirm.c`, `tools/test/test_integration.c`, `tools/test/test_uistate.c`.
- **Approach:**
  - Delete the create-password stages, the prompt and apply helpers, and the `UI_CONFIRM_ARCHIVE_PASSWORD` card and `SET PASSWORD` choice.
  - `create_job_after_target` goes to `CREATE_STAGE_PREFLIGHT`.
  - Keep the host-only `CreateJob.passphrase` hook; the console never sets it.
- **Patterns to follow:** `create_job_prompt_password` at `src/app/worker.c:7497`; the confirm card at `src/core/uistate.c:780`.
- **Test scenarios:**
  - COMPRESS with a free target starts the job and produces a valid ZIP; no password card appears.
  - COMPRESS with an existing target still shows the overwrite/KEEP BOTH prompt.
  - The `SET PASSWORD` choice no longer exists.
- **Verification:** The integration test passes; the archive is valid.

### U8. Server rename gate, aside fallback, and symlink size

- **Goal:** The editor's remote save works on the app's own server, and a symlink preview no longer fails the size check.
- **Requirements:** R11.
- **Dependencies:** None.
- **Files:** `src/core/ftp/server.c`, `src/core/reserve.c`, `src/core/path.c`, `src/app/worker.c`, `tools/test/test_path.c`, `tools/test/test_server.c`, `tools/test/test_listing.c`, `tools/test/test_integration.c`.
- **Approach:**
  - Write the failing integration test first: an editor job holds its target, the server receives `RNFR <leaf>.vtps.part` → `RNTO <target>`, and the current code answers 450. Confirm the gate is the reservation, not `path_check_rename`.
  - Exempt the editor's own commit from the target hold (a guard exclusion or a narrow commit action), and keep the `.vftp.part` source denial.
  - Give `server_handle_rnto` the `.vtps.old` aside fallback when `fs_rename_replaces()` reports 0: rename the target to the aside, rename the temp to the target, remove the aside.
  - Set `size_known = 0` for `LISTING_OTHER` rows in `remote_listing_row`.
- **Patterns to follow:** `te_claim` at `src/app/worker.c:14436`; `server_path_guard` at `src/app/worker.c:844`; `server_handle_rnto` at `src/core/ftp/server.c:1700`; `ftp_commit`'s aside fallback; `remote_listing_row` at `src/app/worker.c:2016`.
- **Test scenarios:**
  - The integration test opens an editor on the app's own server and reaches `SAVED`, not `SERVER CANNOT REPLACE`.
  - The server's RNTO over an existing target with `rename_replaces() == 0` uses the aside fallback and leaves the target with the new bytes.
  - A rename whose source is a `.vftp.part` temp is still denied.
  - A symlink row has `size_known = 0`; the preview preflight resolves the target size and does not set `oversize`.
- **Verification:** The path, server, listing, and integration tests pass.

### U9. New text file

- **Goal:** `NEW TEXT FILE` opens an untitled editor, asks for the name on save, and creates the file only through the atomic save.
- **Requirements:** R12.
- **Dependencies:** U8.
- **Files:** `src/core/uiact.h`, `src/core/uistate.c`, `src/core/uistate.h`, `src/app/worker.c`, `src/app/app.c`, `src/ui/actions.c`, `src/ui/texteditor.c`, `tools/test/test_uistate.c`, `tools/test/test_integration.c`.
- **Approach:**
  - Add `UI_ACTION_NEW_TEXT` after `NEW_FOLDER` in both orders, and `UI_CMD_TEXTEDIT_NEW`.
  - The editor opens with `new_file = 1`, no path, and an `UNTITLED` header.
  - Save, or Back with edits → SAVE, opens the name prompt; normalize `.txt`, check `path_check_write`, confirm an existing name.
  - The atomic save creates the target with the staleness check skipped; nothing is pre-created. A failed save returns to the buffer with the name; a successful save keeps the editor open, except a Back-with-edits save, which closes.
  - Gate the row like `NEW FOLDER`: `READING`, absent at the ALL DRIVES root, `READ-ONLY MOUNT`, `NOT CONNECTED`, `READ ONLY`.
- **Patterns to follow:** `texteditor_begin_open` at `src/core/uistate.c:1968`; the editor save stages at `src/app/worker.c:15280`; the IME field table in `src/core/uiact.h`; `NEW FOLDER`'s action gating.
- **Test scenarios:**
  - `NEW TEXT FILE` appears after `NEW FOLDER` in both orders and opens the editor with `UNTITLED`.
  - Save opens the name prompt; `notes` becomes `notes.txt`; `notes.txt` stays; `notes.md` becomes `notes.md.txt`.
  - An existing name shows the overwrite confirm; cancel returns to the editor.
  - A failed first save returns to the untitled buffer with the name kept.
  - Back on an untouched buffer closes with no file; Back with edits shows SAVE/DISCARD/CANCEL; a save from Back closes after writing.
  - A local save creates the file and lists it; a remote save creates it on the server.
  - The row is absent at the ALL DRIVES root and dimmed with the right reason on a read-only mount, a lost session, and a read-only remote.
- **Verification:** The reducer and integration tests pass; the file exists only after a save.

### U10. Read-only detection and badge

- **Goal:** A read-only remote folder says so before a write, and each write row reflects the bit it needs.
- **Requirements:** R13.
- **Dependencies:** U9.
- **Files:** `src/core/uistate.c`, `src/core/uistate.h`, `src/core/uiact.h`, `src/core/ftp/client.c`, `src/core/ftp/client.h`, `src/ui/workspace.c`, `src/app/worker.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`, `tools/test/test_integration.c`.
- **Approach:**
  - Draw `READ ONLY` in red in the remote band's value slot only when all four write bits are absent; reserve its width from the path.
  - Gate each row by its bit: upload, paste, EDIT, and NEW TEXT FILE need write/create; new folder needs mkdir; rename needs write; delete needs delete. The existing six-row read-only gate is the base; add the new rows and the per-bit checks.
  - Emit `UI_CMD_PROBE_WRITE` when ACTIONS opens on a remote folder with unknown perms; the worker tries `MKD`/`RMD` and `STOR`/`DELE` on `.vtps.probe`, sets only the observed bits, and emits `UI_EVT_REMOTE_PERM`. A transport error or an unremovable leftover leaves the permissions unknown; a failed removal is reported and retried; the name is never hidden.
  - Re-prepare the open ACTIONS ledger on `UI_EVT_REMOTE_PERM`; the preview EDIT gate and the editor save refuse early; a 550-class refused write stamps the relevant bit, a 552/553 leaves it unknown; a successful write clears a probed verdict; a refresh or reconnect re-probes.
  - The local ledger's UPLOAD to a read-only remote view is disabled with `READ ONLY`.
- **Patterns to follow:** `pane_read_only` at `src/core/uistate.c:1369`; the remote band at `src/ui/workspace.c:216`; `ui_preview_can_edit` at `src/core/uistate.c:1131`; `UI_EVT_REMOTE_PERM` at `src/core/uistate.c:5728`; the client's reply code in `src/core/ftp/client.c`.
- **Test scenarios:**
  - A folder with no write bits renders `READ ONLY` and disables the rows; a folder with mkdir only keeps new folder enabled and disables upload, EDIT, and NEW TEXT FILE.
  - An unknown-permission folder shows no badge and leaves the rows enabled.
  - ACTIONS open emits the probe; a successful `MKD`/`RMD`/`STOR`/`DELE` reports the observed bits; a refused `MKD` reports the mkdir bit absent.
  - An existing probe, a failed `RMD`, and a transport error leave the permissions unknown and report the leftover.
  - The open ledger re-prepares when the result arrives.
  - A 550 refused upload stamps the write bit; a 552 leaves the folder unknown; a successful write clears a probed verdict.
  - The editor save refuses with `READ ONLY` before the upload.
  - The local UPLOAD row to a read-only remote is disabled.
- **Verification:** The reducer, render, and integration tests pass.

### U11. Bind-failure server state

- **Goal:** A busy port shows the red error line and focuses the port; a successful start clears it.
- **Requirements:** R14.
- **Dependencies:** None.
- **Files:** `src/app/worker.c`, `src/app/app.c`, `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_integration.c`.
- **Approach:**
  - Add `emit_server_state_full(worker, run, clients, error, port_focus)`; `emit_server_state` delegates with `NULL, 0`.
  - The bind failure and invalid port pass the error and `port_focus = 1`; no-network passes the error and `0`.
  - The app copies `event.detail` into `ui.text`; the reducer writes `server.error`, sets `focus_start = 0` when the flag is set, and clears the error on ON or a port change.
- **Patterns to follow:** `emit_server_state` at `src/app/worker.c:1463`; the server screen error line at `src/ui/server.c:82`; `UI_EVT_SERVER_STATE` at `src/core/uistate.c:5383`.
- **Test scenarios:**
  - A bind failure sets `UI_SERVER_OFF`, the error text, and `focus_start = 0`.
  - A no-network failure sets the error and keeps `focus_start = 1`.
  - A successful ON clears the error; a port change clears it.
  - The integration test fails the fake listener, starts the server, and asserts the error and focus; a retry succeeds and clears the line.
- **Verification:** The reducer and integration tests pass; the server screen draws the red line.

### U12. Docs, build, and console handoff

- **Goal:** The decisions, design, fixes, verification, board, and build match the code.
- **Requirements:** All.
- **Dependencies:** U1-U11.
- **Files:** `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `PROJECTS.md`, `AGENTS.md`, `README.md`, `docs/PROJECT.md`, `BUILD_NUMBER`.
- **Approach:**
  - Rewrite the DESIGN passages this plan supersedes: the Input block's L/R and stick bullets, the marks sentence's "completed batch (D18)" clause, the remote read-only row list, the preview band paragraph and its text-line count, the ACTIONS row orders and per-view counts, the editor rail header, and the archive password card.
  - Add the superseding decisions for D18 and D109 and the new decisions for the reservation exemption and aside fallback, the preview band, the new-file flow, the read-only probe and per-bit gating, and the bind-failure state.
  - Add the FIXES rows with `HOST` status and the handoff build record; keep the console rows `PENDING`.
  - Update the status blocks, the board, and the plan index.
  - Run `./build.sh` once after U1-U11 and U13; record the actual build number and VPK in FIXES and VERIFICATION; keep the unstripped ELF.
- **Patterns to follow:** The 2026-12-10 regression plan's U8 record; the FIXES HW/HOST table; the VERIFICATION build record.
- **Test scenarios:**
  - The docs gate passes; the plan and design indexes resolve.
  - The build emits one `vitaftpshell-v01.01-b<number>.vpk`; the stack gate passes.
  - The FIXES rows carry `HOST`; the console rows are `PENDING`.
- **Verification:** `./tools/test/run.sh`, the docs gate, and `./build.sh` pass.

### U13. Marks clear on folder navigation

- **Goal:** A marked set never stays armed after the user moves to another folder.
- **Requirements:** R15.
- **Dependencies:** U1.
- **Files:** `src/core/uistate.c`, `tools/test/test_uistate.c`.
- **Approach:**
  - In `UI_EVT_LISTING_BEGIN`, clear the pane's marks when the reported path differs from the pane's current path; keep the volume-root cursor clear and the session-loss clear.
  - Leave a same-folder reload, L/R, and the right-pane switch untouched; the clipboard remains the cross-folder carrier (D156).
  - Update the `prune_marks` comment: it owns the deleted-row prune, not cross-folder survival.
- **Patterns to follow:** `UI_EVT_LISTING_BEGIN` at `src/core/uistate.c:5286`; `clear_marks`; `prune_marks`; the mark tests in `tools/test/test_uistate.c`.
- **Test scenarios:**
  - A local pane marked in `ux0:data` clears when its listing begins at `ux0:data/sub`.
  - A remote pane marked in `/SUB` clears when its listing begins at `/`.
  - A same-folder reload keeps the set; L1/R1 keeps it; a right-pane switch keeps each view's set.
  - A volume change clears as before.
  - The cleared set no longer enables a mark-consuming action; Cross acts on the cursor row.
- **Verification:** `test_uistate` passes; the new assertions fail on the pre-fix code.

---

## Review hardening (2026-12-10)

The full-spine code review of the branch confirmed 16 findings. The applied
set, folded into U1 and U8-U11:

- U1: a paste of a marked set consumes those marks at its terminal (the
  copy-then-paste leak).
- U8: the editor commit is the worker's exact canonical pair, consumed
  one-shot; the `.vtps.old` aside is editor-commit-only and refuses a
  directory target; a failed second rename restores the original.
- U9: an unanswerable first-save existence check prompts `REMOTE STATUS
  UNKNOWN` instead of replacing the name.
- U10: the probe stats `.vtps.probe` before writing, reports an existing name,
  retries a failed `RMD`/`DELE` once, reports every leftover, cleans up on
  session reset, and a reply code is reported only for a server cause.
- U11: the server-state focus is three-state (`KEEP`/`START`/`PORT`), and a
  permission refresh preserves the open ledger's selected row.
- The archive-commit error tail refactor (maintainability finding #10) and the
  550-class real-write stamp narrowing (finding #11) are deferred: the first is
  non-behavioral, the second needs a product decision on server reply texts.
  D165 records both.

Tests added: paste-terminal marks, ledger keep, three focus states, exact-pair
negatives, plain-rename 550, directory target, aside rollback, reply-code
reset, existing probe, refused DELE, unknown-STAT save, and `.vtps.old`
debris.

---

## Follow-up: folder-scoped marks (2026-12-10)

The user reported that a marked set stayed armed after the pane moved to
another folder: the band counted rows out of sight and a later action used the
invisible set. U13 applies the desktop rule (D166).

- `UI_EVT_LISTING_BEGIN` clears the pane's marks when the reported path differs
  from the pane's current path; a same-folder reload, L/R, and the right-pane
  switch keep them, and the clipboard remains the cross-folder carrier.
- `prune_marks` keeps its deleted-row prune and no longer claims cross-folder
  survival.
- The mark tests assert a local and a remote navigation clear, a same-folder
  reload keep, the L/R keep, the right-pane switch keep, and the volume change.
- The handoff build is `vitaftpshell-v01.01-b142.vpk` (1,686,090 bytes;
  SHA-256
  `0fa52a3e813ef896173f502813e0c4855528a125b51f57595979f6acdda4dfb5`);
  the host suites, ASan, TSan, the 94-state preview, the docs gate, and the
  stack gate pass. The console rows are PENDING.

---

## Verification Contract

| Command | Proves |
|---|---|
| `./tools/test/run.sh` | The layering, docs, text-size, UI-semantics, worker-stack, and host suites, including the new clear, memory, stick, preview, editor, archive, rename, aside, symlink, new-file, read-only, and bind tests |
| `./tools/test/asan.sh` and `./tools/test/tsan.sh` | The sanitizer convention for a build handed to hardware |
| `./tools/preview/run.sh` | Every preview state still renders, including the one-line band, the archive binding, and the read-only server states |
| `python3 tools/check_docs.py --root .` | The decisions, design, fixes, verification, plan index, and status blocks stay consistent |
| `./build.sh` | One VPK through the stack gate with no new platform include; record its number |
| The handoff console pass | The cleared marks and clipboard, the restored cursor, the one-line preview, `△ COMMANDS`, the saved remote file, the symlink preview, the new file, `READ ONLY` on a read-only host such as ftp.gnu.org, and the bind-failure line |

## Definition of Done

- R1-R15 are implemented and the host suites pass.
- The new tests fail on the pre-fix code and pass after.
- The docs, decisions, FIXES, VERIFICATION, plan index, design index, status blocks, and board are updated.
- The handoff build is one `vitaftpshell-v01.01-b<number>.vpk`; the actual number is recorded; the unstripped ELF is kept.
- The console rows are `PENDING`; the project stays `verified` for b136 and b135 until the operator's pass.
- No dead archive password stage, no stale `ROW n OF m`, no `LOCAL RIGHT`, no direct-overwrite fallback, and no unremoved probe path remains.
