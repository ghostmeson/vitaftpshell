---
title: vitaFTPShell Text Editor - Plan
type: feat
date: 2026-12-09
topic: text-editor
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# vitaFTPShell Text Editor - Plan

## Goal Capsule

- **Objective:** A Vita user can open a text or INI file from either pane, change it with the controller, find and replace text, and save it safely — with a recoverable pre-edit copy for system paths and remote files — without a PC.
- **Means:** A new full-screen TEXT EDITOR built on the line-list model, with a policy-side editor buffer and the existing text-entry, path, write, network, and power contracts.
- **Product authority:** `docs/plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md` and `docs/DESIGN.md` remain the behavior and layout authority; `AGENTS.md` remains the safety contract. This plan adds one screen and one editing job and does not reopen settled scope.
- **Open blockers:** None at the product level. The 16 MB local cap is subject to the heap measurement in Outstanding Questions.
- **Execution profile:** code. Host implementation first; the console matrix stays PENDING.
- **Who finishes:** `ce-work` executes U1-U8; a post-editor console pass after U1-U8 promotes the new matrix rows, while the current D95 pass stays on b125 for M24 and M36-M73.
- **Stop conditions:** Return to planning if the 16 MB document plus checkpoint cannot fit the measured heap, if the IME cannot carry 2,048 UTF-16 units or multiline input on hardware, or if a server cannot replace a remote target with RNFR/RNTO.

## Product Contract

### Summary

Add a full-screen text editor that opens from a text preview or the ACTIONS ledger and edits local and remote UTF-8 text on the console. The line-list model keeps controller editing precise, the command rail keeps find, replace, save, revert, insert, and delete visible, and every system or remote edit is recoverable through a pre-edit backup.

### Problem Frame

The preview card made text readable on the Vita, but reading is where it stops. The card deliberately never writes, and the file manager can copy, move, rename, and delete, but it cannot change a byte inside a file. A user who needs to fix `tai/config.txt`, adjust an INI value, or correct a note must still start a PC, run an FTP client, and remember the path.

That round trip is the product gap. It is also the safety gap: a console user who edits a system config has no Trash, no undo, and no second copy unless they made one by hand. The editor must make the change possible without making the console the place where a config quietly disappears.

### Key Decisions

- **Line-list editing with the system IME, not a free caret.** The controller cannot place a text caret, and a line list keeps config edits precise while the IME owns typing, selection, and its own undo. (session-settled: user-directed — chosen over a note-first full-text IME and a rail-less line editor: the chosen rail keeps recovery and search visible.) Governs R4, R7, R8, R35.
- **The command rail carries REVERT instead of a manual BACKUP command.** Automatic backups make a BACKUP button redundant, so the slot goes to recovery. (session-settled: user-directed — chosen over keeping BACKUP: REVERT is the more useful recovery action once backups happen automatically.) Governs R1, R11, R18.
- **Both entry points are live.** A text preview carries `[□] EDIT`, and the ACTIONS ledger carries an `EDIT` row. (session-settled: user-directed — chosen over preview-only and ACTIONS-only: the preview is the natural discovery point and ACTIONS keeps the file-manager path.) Governs R2, R3.
- **Local and remote editing are both in v1.** Remote editing downloads into a transient spool, holds the working copy in memory, and uploads on save. (session-settled: user-directed — chosen over local-only and a separate download-then-edit action: the user wants remote files edited in place.) Governs R24-R30.
- **Remote originals are backed up locally, not as remote siblings.** A server cannot be assumed to allow a sibling file or a rename. (session-settled: user-directed — chosen over a remote sibling backup and no remote backup: the local copy survives without server permissions.) Governs R28-R29.
- **Automatic backups cover local `ur0:` and `tai` paths only.** (session-settled: user-directed — chosen over every edited file and config extensions only: covers the system configs the user named without cluttering every folder.) Governs R18-R20.
- **Remote saves check the server before overwriting.** (session-settled: user-directed — chosen over always overwrite and save-as-new: the check catches the stale-edit case without adding a rename step to every save.) Governs R26, R29.
- **Find and replace are literal, with a `MATCH CASE` toggle that defaults off.** (session-settled: user-directed — chosen over always-ignore-case and always-match-case: the toggle keeps the simple default without giving up precision.) Governs R13-R15.
- **The open file is claimed for the editor's lifetime.** A conflicting transfer, rename, move, delete, or server command gets `PATH BUSY`. (session-settled: user-directed — chosen over allow-and-detect and ask-on-conflict: the claim matches the existing reservation rule and prevents silent overwrites.) Governs R21.
- **A queued open or save is cancellable before its transfer starts.** (session-settled: user-directed — chosen over an uncancellable wait: a slow or stuck lane would trap the user. The cancel never interrupts an in-flight transfer.) Governs R4, R24, R30.
- **The preview card stays read-only.** EDIT leaves the card for the full-screen editor; the card does not gain an edit mode. (session-settled: user-approved — the synthesis proposed a separate editor screen and the user confirmed it: the preview remains an inspector.) Governs R2.
- **No external C editor library.** The standalone options are terminal tools, keyboard-oriented widgets, or bare gap buffers; VitaShell's GPLv3 line-list editor is the closest platform-proven model and this app already reuses VitaShell code. Governs R4, R7, R35.
- **Local and remote caps differ.** (session-settled: user-directed — chosen over a single 5 MB cap and a 1 MB cap: local files do not pay the network gate.) Governs R34.

### Requirements

**Editor surface and entry**

- R1. A new full-screen TEXT EDITOR screen opens for one text file at a time; it draws the file path, line position, dirty marker, a line list that never wraps a line and keeps a horizontal offset, and a right command rail with FIND, REPLACE, SAVE, REVERT, INSERT, and DELETE.
- R2. A text-file preview opened from a pane shows `[□] EDIT` when the path check allows the edit; activating it leaves the read-only preview and opens the editor for that file. An archive-entry render has no EDIT key, and a refused text preview omits the key so the ACTIONS row carries the reason.
- R3. The ACTIONS ledger shows an `EDIT` row immediately after PREVIEW for every file row that is not a directory, `..`, the ALL DRIVES root, a package, or an archive; it is dim with `BOOT CONFIG DENIED`, `PROTECTED PATH`, `READ-ONLY MOUNT`, or `RECOVERY COPY` where the path check refuses. The open classifies the content; a file that turns out not to be text reports `NOT A TEXT FILE` on the origin screen and no editor opens.
- R4. The editor has two focus modes. With the line list focused, D-pad Up and Down move the line cursor and Cross opens the IME on the current line. With the rail focused, Up and Down move the rail selection and Cross runs the focused row. Triangle toggles focus; Circle refuses with `SAVE IN PROGRESS` while a save is uploading, cancels a queued save, then clears a find, then leaves the rail, and closes the editor only from the line list. L and R page, except while a find is active (R13). The left or right stick pans the line list vertically and horizontally without moving the line cursor; whichever stick is deflected supplies the pan. Start and Select do nothing in the editor, matching SITE EDITOR; Circle is the only exit.
- R5. Opening a second file replaces the current one only after the dirty-close question is answered; the editor never holds two files.

```mermaid
flowchart TB
  H["Header: path · line n of m · dirty"] --> B
  subgraph B["Editor body"]
    direction LR
    L["Line list with line numbers"] --- R["Command rail: FIND · REPLACE · SAVE · REVERT · INSERT · DELETE"]
  end
  B --> F["Footer: key legend"]
```

**Editing and text model**

- R6. The editor edits valid UTF-8 text only. A file with invalid UTF-8 or a NUL byte is refused as `NOT A TEXT FILE` on the origin screen; it stays preview-only and no editor opens.
- R7. Cross opens the system text-entry dialog with the current line and a maximum of 2,048 UTF-16 units; OK replaces that line with the returned text, which may contain newlines and therefore add lines; CANCEL leaves the line unchanged.
- R8. INSERT adds an empty line after the cursor; DELETE removes the current line. Neither asks for confirmation; REVERT discards the edits made since the last save. The buffer always holds at least one line: DELETE on the only line clears it instead of removing it, INSERT moves the cursor to the new line, DELETE moves to the next line (or the previous line when the deleted line was last), and an empty file opens with one empty line.
- R9. The editor preserves each existing line's terminator (LF or CRLF), a UTF-8 BOM if present, and tabs. New lines use the file's dominant terminator; tabs display as four spaces but stay tabs in the buffer.
- R10. The editor is dirty exactly when the buffer differs from the last saved bytes; the opened bytes are the initial checkpoint. A clean editor closes without a question; a dirty editor asks `SAVE`, `DISCARD`, or `CANCEL` before closing, with CANCEL first.
- R11. REVERT restores the last saved bytes, which are the opened bytes before the first save, and never touches the file or its backup. A successful save rebases that checkpoint. REVERT clears the dirty mark only when the restored buffer matches the last saved bytes.
- R12. The editor holds the console awake while it is dirty or the system text-entry dialog is open, under the shared power hold in D126-D128, and releases the hold when it is clean and the dialog closes.

**Find and replace**

- R13. FIND prompts for a literal term, scans the whole buffer, highlights every match, and moves the cursor to the first match at or after the current line and stored column. If there is no match at or after the cursor, it reports `NOT FOUND` and changes nothing; FIND does not wrap. While a find is active, L and R move to the previous or next match. A line edit, INSERT, DELETE, REVERT, or a cancelled FIND clears the active find and returns L and R to paging; REPLACE keeps it active and advances. Circle clears it before the close path.
- R14. REPLACE prompts for a term and a replacement, then offers `REPLACE` for the current match, `REPLACE ALL` for every match, and `CANCEL`; the current match is the first match on the cursor line at or after the stored column, or the next match after it. REPLACE advances to the next match; REPLACE ALL reports the number changed.
- R15. FIND and REPLACE compare literal text, not patterns. A `MATCH CASE` toggle on the find/replace card defaults off and governs both commands.
- R16. A replace marks the editor dirty and leaves the cursor on the changed line; a replace that finds nothing reports `NOT FOUND` and changes nothing.

**Saving and backups**

- R17. SAVE writes the whole buffer through the app's existing safe-write discipline: a temporary file in the destination folder, a sync, and a rename into place; a failed save leaves the previous file byte-identical.
- R18. Before the first save of a session, the editor creates a reserved sibling backup named `<original_name>.vtps.bkp` for any local file under `ur0:` and any local file inside a `tai` folder.
- R19. If the automatic backup, the remote app-data backup (R28), or its external-change refresh (R29) cannot be written, the save is refused with `BACKUP FAILED`; the original file, the remote original, and the buffer stay unchanged.
- R20. An existing `.vtps.bkp` is replaced at the first save of a later session, so it always represents the bytes that session opened. Files outside the backup scope save without an automatic backup.
- R21. The editor claims the open file's path while it is open: for a local file the target and its `.vtps.bkp` sibling, and for a remote file the captured site and remote path plus the editor's local spool and backup. A transfer, rename, move, delete, or server command that targets a claimed path is refused with `PATH BUSY` until the editor closes and every save has reached a terminal state; the job, the buffer, and the claim live until that terminal, so a close with a queued save hides the screen but does not drop the claim.
- R22. A save re-reads the file and compares it with the last saved bytes; a difference or a missing file asks `FILE CHANGED` with `OVERWRITE` and `CANCEL`. Overwrite writes the buffer and recreates a missing file, cancel keeps the editor dirty.
- R23. On local storage, the editor writes only the target file, its `.vtps.bkp` sibling, the server-private remote backup leaf, and the app's own spool and temp files. It never creates, deletes, renames, or moves a user file outside that save path.

**Remote editing**

- R24. A remote text file can be edited in place: the editor downloads it through the network lane into a transient app spool, holds the working copy in memory, and uploads the buffer on SAVE. The spool is removed at the editor's terminal state, on a failed or cancelled open, after a dropped session, and at every launch; a queued save serializes the in-memory buffer to its own save temp when the save starts and never depends on the open spool. A remote open or save that is waiting for the network lane can be cancelled with Circle before its transfer starts; a transfer already in flight is not cancelled.
- R25. A remote open with a known size above 5 MB is refused with `FILE TOO LARGE` before any byte moves. An unknown size asks `EDIT` and `CANCEL`; on EDIT it reads with a 5 MB ceiling and refuses with `FILE TOO LARGE` if the ceiling is reached.
- R26. A remote save checks the remote size and modification time against the values captured at the last download or successful save. If they match, it overwrites immediately; if either changed, it asks `REMOTE CHANGED` with `OVERWRITE` and `CANCEL`. A successful save refreshes the captured facts. When the server reports only one of the two facts, that fact is the check; when it reports neither, the save asks.
- R27. A remote save uploads to a reserved sibling temp name (`<name>.vtps.part`); before STOR it probes for a free name and adds a suffix if needed. It renames the temp over the target. If the server refuses the rename, the save is refused with `SERVER CANNOT REPLACE` and the original remote file stays untouched. The temp is deleted after a refused rename or a failed or cancelled upload; a dropped session cannot delete it, so the next reconnect deletes it and a failed cleanup reports `TEMP LEFT AS <name>`. An upload whose final reply is lost is unconfirmed: the editor stays dirty, the pre-edit backup stays, and the save reports `SAVE UNCONFIRMED`.
- R28. Before the first remote upload, the downloaded original is kept as a local backup in a server-private leaf under the app data folder that the anonymous server cannot read, write, list, or delete. The backup is one escaped path component under one fixed backup folder, containing no separator, colon, `..`, or control character, with a hash suffix carrying uniqueness and length; it is replaced at the next editing session for that remote path.
- R29. If the remote file changed externally since the last download or successful save and the user chooses OVERWRITE, the local backup is refreshed from the current remote bytes before the upload. The refresh does not run for the editor's own previous save. A refresh whose current remote bytes exceed 5 MB is refused with `BACKUP FAILED`; CANCEL and DISCARD remain available.
- R30. The editor captures the originating site (host, port, and username) when a remote file opens. A dropped session leaves the editor open and dirty; SAVE offers `RECONNECT` and `CANCEL` with the mapped failure. RECONNECT reopens the captured site and keeps the buffer; a save is refused if the live session's site differs from the captured one. Remote open and save borrow the network lane only for the transfer; the editor can stay open while other transfers run, and a save queues behind the active network item. While a save waits for the network lane the dock reads `WAITING FOR NETWORK LANE`; while it runs it reads `SAVING`, and the rail stays the six commands. Circle cancels a save that is still waiting for the lane and keeps the editor dirty; once the upload starts, Circle is refused with `SAVE IN PROGRESS`. A second SAVE is refused until the first lands. Edits made after the save starts stay dirty and are not part of that save; because a local save streams the live buffer, the worker refuses text changes with `SAVE IN PROGRESS` for the duration of that stream (D138). A SAVE chosen from the dirty-close card keeps the editor open until the save reaches a terminal state; on failure it returns dirty with the reason. A close with a save in flight is refused with `SAVE IN PROGRESS`, and DISCARD never cancels a save. The dock stays visible and carries `SAVED` or the failure reason.

**Safety and refusals**

- R31. `ur0:tai/boot_config.txt` is denied to the editor for every role; the EDIT action is dim with `BOOT CONFIG DENIED`.
- R32. A read-only mount refuses EDIT with `READ-ONLY MOUNT`; a directory, `..`, the ALL DRIVES root, a package, and an archive have no EDIT action; a binary or hex file reports `NOT A TEXT FILE` on the origin screen when the editor is requested.
- R33. The editor logs one short mapped failure cause and stage; file contents and remote replies never enter the session log.

**Limits**

- R34. Local files are limited to 16 MB and 65,536 lines; remote files to 5 MB and 65,536 lines. A file over a limit is refused with `FILE TOO LARGE` or `TOO MANY LINES`.
- R35. A line longer than the system text-entry maximum of 2,048 UTF-16 units, measured before UTF-8 conversion, is not editable through the IME. The file still opens; the line is shown on one line number and pans horizontally, and an attempt to edit it refuses with `LINE TOO LONG` rather than truncating it. The line can be deleted or replaced as a whole, FIND and REPLACE still operate on its text, and a save writes it verbatim.
- R36. A save that would push the buffer over the same size or line limits is refused with the same reason and keeps the buffer.

### Actors

- A1. The Vita user, operating with the controller, the system text-entry dialog, and the command rail.
- A2. The local file system, behind the existing path checks, read-only mounts, safe-write discipline, and path reservations.
- A3. The remote FTP server, whose rename, permission, and modification-time behavior is not uniform across servers.

### Key Flows

- F1. Open a text file.
  - **Trigger:** The user activates `[□] EDIT` on a text preview or `EDIT` in ACTIONS.
  - **Steps:** Check the path and limits; for a remote file, pass the 5 MB gate and download through the network lane; for a local file, read the bytes; classify as valid UTF-8; open the TEXT EDITOR on the first line, or one empty line for an empty file.
  - **Outcome:** The editor shows the file, clean, with the first line selected.
  - **Covers:** R1-R3, R6, R24-R25, R31-R32, R34-R35.
- F2. Edit and search.
  - **Trigger:** The user moves the line cursor, presses Cross, or opens FIND or REPLACE.
  - **Steps:** Edit the current line through the IME or insert and delete lines; FIND highlights matches and jumps; REPLACE changes the current match or every match; every change marks the editor dirty.
  - **Outcome:** The buffer holds the user's changes and the cursor stays on the changed or matched line.
  - **Covers:** R4, R7-R9, R13-R16.
- F3. Save.
  - **Trigger:** The user presses SAVE or chooses SAVE on a dirty close.
  - **Steps:** For a local system or `tai` file, write the sibling backup first, refusing the save if it fails; write a temp, sync, and rename. For a remote file, check the server, refresh the local backup when overwriting a changed file, upload a remote temp, and rename it into place.
  - **Outcome:** The target file holds the buffer, the backup holds the pre-edit bytes, and the editor is clean.
  - **Covers:** R17-R22, R26-R29, R36.
- F4. Close, revert, or refuse.
  - **Trigger:** The user presses Circle on a dirty editor, presses REVERT, or requests an edit the path or limits refuse.
  - **Steps:** Dirty close asks SAVE, DISCARD, or CANCEL; REVERT restores the last saved bytes; a refusal names its reason and leaves the editor state unchanged.
  - **Outcome:** The editor closes clean, returns to the last saved bytes, or stays open with the refusal shown.
  - **Covers:** R5, R10-R12, R19, R31-R33.

### Acceptance Examples

- AE1. A local system file gets one session backup.
  - **Covers R18, R20.**
  - **Given:** `ur0:tai/config.txt` is opened and changed.
  - **When:** The user saves, edits again, and saves a second time.
  - **Then:** `ur0:tai/config.txt.vtps.bkp` holds the bytes the session opened, and the second save does not replace it. A later session replaces it with that session's opening bytes.
- AE2. A failed backup refuses the save.
  - **Covers R19.**
  - **Given:** The local backup path or the remote app-data backup cannot be written.
  - **When:** The user saves a local `ur0:` or `tai` file, or a remote file.
  - **Then:** The save is refused with `BACKUP FAILED`, the original file or remote original is untouched, and the editor stays dirty.
- AE3. The protected file stays protected.
  - **Covers R31.**
  - **Given:** The cursor is on `ur0:tai/boot_config.txt`.
  - **When:** The user opens the preview or ACTIONS.
  - **Then:** The EDIT action is dim with `BOOT CONFIG DENIED`; the preview remains available.
- AE4. A read-only mount refuses the editor.
  - **Covers R32.**
  - **Given:** The cursor is on a text file on `os0:`, `vs0:`, `gro0:`, or another read-only mount.
  - **When:** The user requests EDIT.
  - **Then:** The editor does not open and the refusal reads `READ-ONLY MOUNT`.
- AE5. The remote gate stops before bytes move.
  - **Covers R25.**
  - **Given:** A remote text file is 6 MB, or its size is unknown.
  - **When:** The user requests EDIT.
  - **Then:** A known 6 MB file is refused with `FILE TOO LARGE` and transfers nothing. An unknown size asks `EDIT` and `CANCEL`; CANCEL transfers nothing, and a read that reaches 5 MB refuses with `FILE TOO LARGE`.
- AE6. A changed remote file asks before overwrite.
  - **Covers R26, R29.**
  - **Given:** A remote file was downloaded or saved, and the server's size or modification time then changed externally.
  - **When:** The user saves.
  - **Then:** `REMOTE CHANGED` offers `OVERWRITE` and `CANCEL`; CANCEL keeps the editor dirty and the remote file untouched, and OVERWRITE refreshes the local backup from the current remote bytes before uploading. A second save that follows the editor's own first save sees no change and overwrites immediately.
- AE7. A server without rename keeps its original.
  - **Covers R27.**
  - **Given:** The server accepts the temporary upload but refuses the rename.
  - **When:** The user saves.
  - **Then:** The save is refused with `SERVER CANNOT REPLACE`, the temporary remote file is deleted, the original remote file is untouched, and the editor stays dirty. If the delete also fails, the refusal names the temp file.
- AE8. An overlong line is visible but not IME-editable.
  - **Covers R35.**
  - **Given:** A text file contains a line longer than 2,048 UTF-16 units.
  - **When:** The user opens the editor and pans to that line, then presses Cross on it.
  - **Then:** The file opens, the line stays on one line number and pans horizontally, Cross refuses with `LINE TOO LONG`, the other lines remain editable, FIND and REPLACE can still change its text, and deleting or replacing the line saves the change.
- AE9. A conflicting transfer gets PATH BUSY.
  - **Covers R21.**
  - **Given:** A file is open in the editor.
  - **When:** A transfer, rename, move, delete, or server command targets the same path.
  - **Then:** The operation is refused with `PATH BUSY` until the editor closes and every save reaches a terminal state.
- AE10. A dirty close offers all three answers.
  - **Covers R5, R10.**
  - **Given:** The editor is dirty.
  - **When:** The user presses Circle from the line list.
  - **Then:** The card offers `SAVE`, `DISCARD`, and `CANCEL` with CANCEL first; SAVE runs the save flow, DISCARD closes without writing, and CANCEL returns to the editor with the buffer intact.
- AE11. MATCH CASE governs both commands.
  - **Covers R13-R15.**
  - **Given:** The buffer contains `Kernel` and `kernel`, and the term is `Kernel`.
  - **When:** FIND runs with MATCH CASE off, then with it on.
  - **Then:** Off highlights both matches; on highlights only the exact-case match. REPLACE ALL follows the same setting and reports its count.
- AE12. A changed local file asks before overwrite.
  - **Covers R22.**
  - **Given:** A local file is open in the editor and another process changes or removes it on disk.
  - **When:** The user saves.
  - **Then:** `FILE CHANGED` offers `OVERWRITE` and `CANCEL`; CANCEL keeps the editor dirty and the disk file untouched, and OVERWRITE writes the buffer, recreating the file when it was removed.
- AE13. REVERT returns to the last saved bytes.
  - **Covers R8, R10, R11.**
  - **Given:** The editor opened a file, changed it, and saved it.
  - **When:** The user presses REVERT.
  - **Then:** The buffer shows the saved bytes, the editor is clean, and closing writes nothing; a REVERT before the first save returns to the opened bytes.
- AE14. Start and Select cannot abandon the buffer.
  - **Covers R4, R10.**
  - **Given:** The editor is dirty.
  - **When:** The user presses Start or Select.
  - **Then:** Nothing changes; the editor and buffer remain, and only Circle reaches the save, discard, or cancel question.
- AE15. A dropped session can reconnect.
  - **Covers R30.**
  - **Given:** A remote file is open and dirty, and the session drops.
  - **When:** The user saves.
  - **Then:** The save offers `RECONNECT` and `CANCEL`; RECONNECT reopens the captured site and keeps the buffer, and a live session on a different site refuses the save.
- AE16. The last line cannot disappear.
  - **Covers R8.**
  - **Given:** The file has one line.
  - **When:** The user presses DELETE.
  - **Then:** The line becomes empty, the buffer still has one line, the header still shows line 1 of 1, and Cross opens the IME on it.
- AE17. FIND ends and paging returns.
  - **Covers R13.**
  - **Given:** A find is active and matches are highlighted.
  - **When:** The user edits a line, presses INSERT or DELETE, presses REVERT, runs and cancels FIND, or presses Circle.
  - **Then:** The highlights clear, L and R page again, and a Circle that cleared the find does not close the editor.
- AE18. A queued open or save can be cancelled.
  - **Covers R4, R24, R30.**
  - **Given:** A remote open or save is waiting for the network lane, and its transfer has not started.
  - **When:** The user presses Circle on the origin for the open, or in the editor for the save.
  - **Then:** The open returns to the origin without a transfer; the save stays dirty with `SAVE CANCELLED`; once the transfer starts, Circle is refused with `SAVE IN PROGRESS`.

### Success Criteria

- A hardware session can open, edit, find, replace, revert, and save a local text file and a remote text file, and reopening shows the saved bytes.
- A `ur0:` or `tai` save produces a byte-identical `.vtps.bkp`; a failed local or remote backup leaves the original untouched and the editor dirty.
- `ur0:tai/boot_config.txt`, read-only mounts, and over-limit files are refused with the named reason; an overlong line is visible on one line number, pans horizontally, and refuses only its IME edit.
- A known remote file above 5 MB is refused before transfer; an unknown-size read that reaches 5 MB refuses.
- A changed remote file asks before overwrite; CANCEL and a rename refusal both leave the remote original intact, and a second save that follows the editor's own first save overwrites immediately.
- A dropped remote session can reconnect to the captured site and keep the buffer; a live session on a different site refuses the save.
- A queued remote open or save can be cancelled before its transfer starts; an in-flight save refuses the cancel with `SAVE IN PROGRESS`.
- The EDIT action is dim with `BOOT CONFIG DENIED` on `boot_config.txt` and absent on packages and archives.
- Host tests cover the editor buffer, find and replace, backup naming and failure, remote staleness, path claims, and dirty close; the layering and docs guards pass.
- No new `[C]` claim escapes an adapter; the editor's console rows stay PENDING until hardware evidence exists.

### Scope Boundaries

**Deferred for later**

- Per-action undo and redo. REVERT discards the edits since the last save; the IME keeps its own undo inside a line.
- Syntax highlighting, line folding, and language-aware editing.
- Multiple open files, tabs, or split editor views.
- Creating a new text file from the editor; the file manager's NEW FOLDER remains the only creation surface.
- Editing binary or hex payloads.
- Folder-wide find and replace.
- Remote editing above 5 MB.

**Outside this product's identity**

- A free-caret editor or a terminal-style editor with a character grid.
- Auto-save or background file watching.
- A second theme, font system, or editor chrome outside `docs/DESIGN.md`.
- Editing files inside archives in place.

### Dependencies / Assumptions

- The existing path checks remain authoritative for `ur0:tai/boot_config.txt`, protected roots, read-only mounts, and sidecar names. The `.vtps.bkp` suffix joins the reserved sidecar set so the anonymous server cannot read, write, list, or delete the backup; the editor's own backup write uses the same own-write exemption the transfer executor uses. The editor does not add a second policy table.
- The server-private remote backup leaf and the editor's transient spool are carved out of the app data folder's anonymous exposure, following the install staging tree pattern in D124; the server cannot read, write, list, or delete either.
- The existing safe-write discipline, including the aside fallback when the platform cannot replace an existing target, is reused for local saves.
- The system text-entry dialog accepts requests up to 2,048 UTF-16 units. The adapter's initial-text and response buffers and the editor's command and result carriers must hold the UTF-8 form of 2,048 UTF-16 units, up to 6 KiB plus a terminator. The adapter reports truncation instead of cutting silently, and multiline input must be requested. The site editor and password carriers remain 256 bytes. The multiline behavior is `[C]` until hardware; if it fails, the editor reports `TEXT ENTRY UNAVAILABLE` and keeps the line unchanged.
- The system IME keeps its existing English-forced configuration; typing non-Latin text is not part of this feature.
- The network lane can carry the editor's download and upload without a second lane, and the worker can hold the editor buffer outside the listing arena; the 16 MB local cap needs a measured heap budget.
- The input port currently reports only the left stick. The editor's two-axis pan needs the adapter and reducer to carry the right stick as a second pair and choose the deflected stick; the preview scroll and workspace list keep their current left-stick behavior.
- The remote server supports RNFR and RNTO for the atomic save, including a replace of an existing target. A server that does not is refused rather than written in place.

### Outstanding Questions

- **Blocking:** None.
- **Resolved by this plan:** the TEXT EDITOR geometry, the rail focus order, the line-list offset, and the ACTIONS EDIT row position and counts (U6/U8); the right-stick policy (KTD8/U3); the remote backup folder and its bounded retention (U2/KTD4); the remote EDIT row classification (R3/U6); the queued open/save cancel (R24/R30/AE18/U5/U6).
- **Deferred to Planning:** the footer legend text and the horizontal pan's pixel step (U6/U8); whether the IME adapter's 2,048-unit multiline call works reliably on hardware and how an IME failure is reported (U3/U7); the editor buffer's measured heap budget against the 16 MB local cap and the 192 KiB worker stack (U1/U4).
- **Evidence scheduling:** M74-M87 run in a post-editor console pass after U1-U8; the current D95 pass on b125 covers M24 and M36-M73 and does not include the editor rows.

### Sources / Research

- `docs/DESIGN.md` — the settled screen geometry, type ladder, dock, and floating card rules the new screen must follow.
- `docs/DECISIONS.md` — D116 (the preview card is workspace state and read-only), D87 (the `tai` write policy and `boot_config.txt` denial), D122 and D124 (the archive and install write discipline), D126-D128 (the shared power hold and tick thread).
- `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` — the preview's read-only contract and the 5 MB remote gate.
- `docs/plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md` — the path, transfer, and safety requirements the editor extends.
- VitaShell `text.c` and `text.h` (GPLv3) — the line-list editor, per-line multiline IME, line insert and delete, search, and the 16 MB buffer precedent.
- VitaShell `ime_dialog.c` — the 2,048-unit IME call and multiline option.
- Simple Text Editor Vita — the same line-edit, insert-line, delete-line, save interaction on the Vita.
- `stb_textedit.h` — public domain, but keyboard- and mouse-oriented and not UTF-8-native; rejected as the editing core.
- `kilo` and `zepto` — terminal editors, not embeddable libraries; rejected.
- The gap-buffer projects reviewed — data structures only, not an editor; rejected in favour of the line-list model.

---

## Planning Contract

**Product Contract preservation:** restructured, no scope change except the user-directed queued open/save cancel: R2, R3, R4, R6, R13, R14, R21, R24, R27, R30, and R32 are clarified for the editor's refusal surface, replace-next, the site-and-path claim, the unconfirmed save, the dirty-close save, the origin-screen refusal, and the queued cancel; AE18 records the cancel; the text-entry dependency bullet is aligned with the 6 KiB command and transient result design; and the Outstanding Questions list is restructured into blocking, resolved, and deferred items. No other requirement, actor, flow, acceptance example, or scope boundary changed.

### Key Technical Decisions

- KTD1. **The document lives in the worker and the UI holds a bounded window.** A heap `TextEditorJob` owned by `Worker` holds the line list, checkpoint, cursor facts, find state, and save state; it publishes a fixed window (16 visible line slices, line numbers, the visible lines' match spans, the current line up to 6 KiB, dirty, line count, overlong, a queued-save flag, save state) through a two-slot lane cloned from the preview lane. The reducer keeps only cursor, rail focus, pan offset, find term/toggle, and messages, and emits commands. Chosen over a reducer- or `App`-owned document because `UiState`/the reducer allocates nothing and a save can outlive the screen; a 16 MB buffer must not cross a ring or a frame. Governs R1, R4, R6-R11, R35.
- KTD2. **The editor is a long-lived job with its own path claims, not a transfer-lane occupant.** `TextEditorJob` uses a new `RESERVE_LANE_EDITOR` for the local target, its `.vtps.bkp`, and the backup's own sidecars; a remote open adds a site-and-path claim that the remote pane and FTP operations consult. The job does not hold `LOCAL_JOB_*` or the network lane while merely open; only its open and save transfers borrow the network lane. Chosen over holding the local lane because a long-lived editor would block every copy and archive job, and over staleness-only remote protection because the user chose `PATH BUSY`. Governs R21, R24, R30.
- KTD3. **The line list keeps byte-exact terminators and a serialized last-saved checkpoint.** `TextBuf` stores each line's text and terminator; the BOM is a file prefix, the final-newline flag is preserved, and new lines use the dominant terminator. A 16 MB checkpoint holds the last saved bytes; a save streams the buffer to a save temp, commits the target, and only then re-streams the committed bytes into the checkpoint, so a failed save leaves the checkpoint byte-identical. The open streams into the line list and checkpoint; the save writes in 64 KiB steps. Chosen over a gap buffer because line edits and the line window map directly; chosen over a second line list because the checkpoint must be byte-exact. Governs R6-R11, R17, R34-R36.
- KTD4. **Backups are atomic reserved sidecars; remote stores live in a server-private leaf.** `.vtps.bkp` is a new `PathSidecarKind`; the editor writes it through `FtpTempWrite` (temp, sync, rename) so a failed replacement keeps the old backup. The server role cannot read, write, delete, rename, or list it; the local pane keeps it visible and a rename from the backup restores it. Remote originals and the editor spool live under `ux0:data/vitaFTPShell/editor`, denied to the server by the install-tree pattern. A missing original skips the backup. Chosen over a plain sibling write because a partial or server-readable backup breaks the recovery promise. Governs R18-R23, R28-R31.
- KTD5. **The IME carries 2,048 UTF-16 units through a 6 KiB command text and a result pointer.** `IME_TEXT_MAX` grows to 6,145 bytes; the adapter's initial and input buffers grow to 2,049 units; `ImeRequest` gains `multiline`; `ImeResponse` gains `truncated` and the exact length. `UiCommand.text` grows to 6 KiB so each command carries one seed, term, or replacement; REPLACE sends its term as its own command before the replacement, and the worker's find state holds it for REPLACE and REPLACE ALL. `UiStateEvent.text` stays 256 bytes and the app passes the IME result through a `const char *ime_text` valid only during `feed`. The site editor and password card keep their 256-byte carriers. Chosen over a second app-to-worker lane because the command ring carries values and no release handshake is needed; a truncated result is refused, never written into the line. Governs R7, R13-R15, R35.
- KTD6. **Remote open and save are staged, verified, and unconfirmed-aware.** A remote open checks MLST/SIZE first (the client event gains `file_mtime`/`file_mtime_known` by copying MLST `modify`), downloads into the editor spool through the network lane with a 5 MB ceiling, parses the spool, then drops it; the remote-original backup is written from the serialized checkpoint at the first save, before the first upload. A save serializes to its own local save temp, checks the last captured size and mtime, uploads to `<name>.vtps.part` with a free suffix, and RNFR/RNTO. A refused rename deletes the temp; an unconfirmed upload keeps the editor dirty and the pre-edit backup, and persists a marker so a retry or the next open re-downloads under 5 MB and compares with the uploaded snapshot; a match is the editor's own write, so the captured facts refresh and the pre-edit backup stays. A reconnect matches the captured host, port, and username in the book and refuses `SITE NOT FOUND` or `SITE CHANGED` rather than using `last_site_index`. Chosen over direct STOR because a failed direct write can truncate the only copy. Governs R24-R30.
- KTD7. **The editor is a ninth full-screen surface with a line window and a command rail.** `UI_SCREEN_TEXT_EDITOR`, `UI_FOCUS_TEXT_EDITOR`, `UiTextEditor`, and `src/ui/texteditor.c` are new; the preview card remains read-only. The line list never wraps; the left or right stick pans both axes (left wins ties), D-pad Left/Right pan horizontally, and the header shows the cursor line with an off-screen marker. The screen uses `LAYOUT_TEXT_EDITOR` and the shared dock and legend. (session-settled: user-directed — chosen over a card mode and a wrapped line list: the user chose the full-screen rail and the horizontal pan.) Governs R1-R4, R35.
- KTD8. **The input port carries both sticks and a two-axis pan event.** `InputState` gains right-stick `x` and `y`; `UiInputEvent` and `UiStateEvent` gain `stick_x`; `input_repeat_poll` chooses the deflected stick per axis and emits a pan event. The workspace list keeps its left-stick row step; the editor uses both axes with the existing deadzone, step, and cadence. A horizontal pan step is the same one-to-five column step as the vertical row step. (session-settled: user-directed — chosen over right-stick-only: the user asked for either stick.) Governs R4.
- KTD9. **A refused open stays on its origin; FIND and REPLACE use field-focus cards with replace-next.** `UiTextEditorState` names `CLOSED`, `OPENING`, `QUEUED`, `OPEN`, `SAVING`, `SESSION_LOST`, and `REFUSED`; a local or remote open that refuses reports on the preview card or ACTIONS/workspace and no editor screen opens. FIND and REPLACE are two card stages that fit the three-choice shell: FIND has `TERM` and `FIND`/`CANCEL`; REPLACE has `TERM`, `REPLACE WITH`, and `REPLACE`/`REPLACE ALL`/`CANCEL`. Up/Down moves between fields, Cross edits the focused field, Square toggles `MATCH CASE`, Left/Right moves to the slabs, and Circle cancels. The current match is the first on the cursor line at or after the stored column; the column resets on a line move or edit; REPLACE advances and keeps the find, and an empty term changes nothing. Case folding is ASCII-only, matching the app's path comparison. Chosen over a two-field free-form card because the confirm shell has no field focus. Governs R2, R3, R6, R13-R16, R31-R32.
- KTD10. **An editor save is a lane occupant with its own dock word and log.** `XFER_DIR_LOCAL_SAVE` for a local save and `XFER_DIR_EDITOR` for a remote save keep the save out of the batch counters and the 95% completion metric; the dock draws `SAVING` and `SAVED`, and the terminal writes `LOGEV_LOG`. The editor's dirty or IME hold is folded into the worker's one power predicate through a latch command, under D126-D128. Chosen over reusing UPLOAD because an editor save must not move the release metric. Governs R12, R30, R33.
- KTD11. **The implementation is new GPLv3 policy code, not a vendored editor.** The line-list interaction follows VitaShell's `text.c` and `ime_dialog.c` as a behavioural reference, but the buffer, search, view lane, and save path are new; if any VitaShell code is copied, its GPLv3 notice stays and `THIRD_PARTY.md` names it. Chosen over a standalone C editor library because the reviewed options are terminal or keyboard-oriented, and over a wholesale VitaShell copy because its UI and I/O coupling would break this project's layers. Governs R4, R7, R35.
- KTD12. **A queued open or save is cancelled before its transfer starts.** The window carries a queued-save flag; the reducer sends `CANCEL_OPEN` from the origin or `CANCEL_SAVE` from the editor; the worker cancels only while the open waits for the lane (before the first network command) or while the save waits for the lane (before `save.bin` is written), and refuses with `SAVE IN PROGRESS` once the transfer starts. Chosen over cancelling an in-flight transfer because a half-uploaded temp or a half-renamed target has no safe rollback. Governs R4, R24, R30.

### Editor Contracts

| Concern | Contract | Owner |
|---|---|---|
| Document | One worker-owned line list and one serialized checkpoint; the UI reads a bounded window | KTD1, KTD3 |
| States | `CLOSED`, `OPENING`, `QUEUED`, `OPEN`, `SAVING`, `SESSION_LOST`, `REFUSED`; refusals stay on the origin | KTD9, R2/R3/R6 |
| IME | 2,048 UTF-16 units, 6 KiB carriers, multiline, truncation refused | KTD5, R7/R35 |
| Save and close | Dirty-close SAVE stays open until the terminal; checkpoint is the last saved bytes and changes only after a confirmed write; no close in flight | R10/R30, KTD3 |
| Backup | First-save temp-sync-rename, old backup survives, missing original skips, server denied, local restore, bounded retention | KTD4, R18-R23 |
| Remote | Site-and-path plus local leaf claim, first-save backup from the checkpoint, own save temp, temp plus rename, unconfirmed marker, captured-site reconnect, queued open/save cancel | KTD2/KTD6/KTD12, R21/R24-R30 |
| Cancel | Queued open or save cancels before its transfer; an in-flight save refuses with `SAVE IN PROGRESS`; no temp or half-state is left | KTD12, R4/R24/R30 |
| Find and replace | Field-focus card, stored column reset on a line move, replace-next, empty term refused, ASCII case folding | KTD9, R13-R16 |
| Lines | Split IME text, BOM prefix, final-newline flag, empty file, dominant terminator | KTD3, R6-R11 |
| Presentation | Ninth screen, no wrap, either stick, rail, header cursor marker, dock status line | KTD7/KTD8, R1-R4 |
| Metric | Local and remote save directions, `LOGEV_LOG`, no 95% entry | KTD10, R33 |

### High-Level Technical Design

```mermaid
flowchart LR
  UI["UiState reducer"] -->|commands| W["TextEditorJob (worker)"]
  W -->|window lane| A["App adopt"] --> UI
  W -->|FsPort| L["local target + .vtps.bkp"]
  W -->|FTP client| R["remote temp + rename"]
  UI -->|IME seed/result| I["system IME"]
```

```mermaid
stateDiagram-v2
  [*] --> CLOSED
  CLOSED --> OPENING: EDIT
  OPENING --> QUEUED: network lane busy
  QUEUED --> OPENING: lane free
  QUEUED --> CLOSED: Circle cancel
  OPENING --> OPEN: read/classify ok
  OPENING --> REFUSED: path/size/UTF-8
  OPEN --> OPEN: IME failure keeps the line
  OPEN --> SAVING: SAVE (queued if lane busy)
  SAVING --> OPEN: fail, unconfirmed, or Circle cancel while queued
  SAVING --> CLOSED: saved and close
  OPEN --> CLOSED: discard
  OPEN --> SESSION_LOST: session drops
  SESSION_LOST --> OPENING: RECONNECT
```

```mermaid
sequenceDiagram
  participant UI
  participant W as TextEditorJob
  participant F as FTP client
  UI->>W: SAVE
  W->>F: MLST/SIZE
  alt changed
    W->>UI: REMOTE CHANGED
    UI->>W: OVERWRITE
  end
  W->>W: serialize to save temp
  W->>F: STOR <name>.vtps.part
  W->>F: RNFR/RNTO
  alt rename refused
    W->>F: DELE temp
    W->>UI: SERVER CANNOT REPLACE
  else confirmed
    W->>UI: SAVED
  end
```

### Assumptions

- `SceCtrlData.rx` and `ry` report the same 0..255 range as the left stick under `ANALOG_WIDE`; the right-stick range is `[C]` until hardware.
- The system IME accepts a multiline request and the full 2,048 UTF-16 units; a truncated result is reported and refused. This is `[C]` until hardware.
- The FTP servers in use answer MLST `modify` or MDTM, and accept RNFR/RNTO over an existing target; a server that does not is treated as size-only or refused.
- The 16 MB document plus the 16 MB checkpoint plus the roughly 1 MB of command ring and app command text (64 entries × 6 KiB twice) fits the measured heap; the unit gate measures before the cap is treated as fixed.
- The editor's open and save stream in 64 KiB steps; no 16 MB read buffer or second serialization buffer is allocated; the save writes a file temp and re-streams the committed bytes into the checkpoint only after the commit.
- The remote backup is written at the first save, not at open, so a refused or never-saved open leaves no copy; the private leaf keeps one entry per remote path with a bounded total-byte cap and oldest-first eviction at launch.
- The server cannot rename or delete `PATH_APP_DATA_DIR` in any state, so the private `editor` leaf cannot be exposed by moving its parent.
- The editor's `editor` leaf is under the app data folder and the preview spool keeps its current exposure; only the editor leaf and the `.vtps.bkp` sidecar gain server denials.
- The fake IME, input, filesystem, and FTP peer can script 6 KiB text, both sticks, MLST `modify`, RNTO refusal, captured STOR bytes, and a held transfer.
- The editor's dirty or IME hold can be a latch command into the one worker power predicate under D126-D128.

### System-Wide Impact

- **UI:** a ninth screen, a preview `[□] EDIT` key, an ACTIONS `EDIT` row; the exact ledger counts and positions change in `test_uistate`, `test_render_screens`, `DESIGN.md`, and the `uistate.h` comment.
- **Input:** both sticks reach policy; the workspace list keeps its left-stick behavior.
- **IME:** the editor uses 6 KiB carriers and multiline; the site editor and password card keep 256 bytes.
- **Handoff:** `UiCommand.text` grows to 6 KiB; `UiStateEvent` gains a transient `ime_text` pointer; the window lane is new and the preview lane is unchanged.
- **Worker:** a long-lived `TextEditorJob`, a fourth reserve lane, a site-and-path remote claim, two save directions, an MLST mtime fact, and a connect-by-value reconnect.
- **Path and storage:** `.vtps.bkp` policy, the private `editor` leaf, the backup temp, the spool sweep, and the local recovery rename.
- **Server:** read, write, delete, rename, and listing denials for the backup and the private leaf.
- **Docs:** the screen count in three status blocks, the DESIGN screen inventory and ACTIONS counts, ARCHITECTURE, DECISIONS, VERIFICATION, and THIRD_PARTY.
- **Metric:** editor saves stay out of the 95% transfer-completion metric; the power hold includes the editor.
- **Tests:** two new pure suites, extended reducer and render suites, extended app/worker tests, and new fake knobs.

### Risks & Mitigations

| Risk | Consequence | Mitigation |
|---|---|---|
| 16 MB document plus 16 MB checkpoint plus ~1 MB command text | Allocation failure or an OOM on a large file | Measure in U1/U4 and M87; stream open and save; keep the checkpoint intact on failure; refuse `FILE TOO LARGE` or `NO MEMORY`; keep the 5 MB remote cap |
| IME multiline or 2,048 units fails on hardware | A line cannot be edited or a result is truncated | Report `truncated` and refuse; `TEXT ENTRY UNAVAILABLE` keeps the line; M80 |
| Right-stick range or behavior differs | Panning works on the wrong axis or not at all | Clamp both sticks; left wins ties; `[C]` in the adapter; M79 |
| MLST has no `modify` or RNTO refuses a replace | The stale check is size-only or a remote save is refused | Copy `modify` when present; `REMOTE STATUS UNKNOWN` when neither fact; delete the temp and report `SERVER CANNOT REPLACE`; M83 |
| Unconfirmed remote save | A retry mistakes the editor's own upload for an external change and replaces the pre-edit backup | Persist the unconfirmed marker; re-download under 5 MB and compare with the uploaded snapshot; treat a match as the editor's own and keep the backup |
| Server renames the app data folder | The private `editor` leaf becomes readable | Deny the server any rename or delete of `PATH_APP_DATA_DIR` in every state; test the rename-then-read path |
| `.vtps.bkp` policy spans path, server, listing, and reserve | A backup is readable, deletable, or not restorable | Full policy table in U2 with path/server/listing tests; local rename-from allowed |
| Remote backup accumulation | The private leaf fills `ux0:` | Bounded total-byte retention with oldest-first eviction at launch; never evict the active path |
| Editor job interleaves with preview or a transfer | Two FTP operations or two claims | `editor_owns_lane` in the queue, preview, and peek gates; claim after a download; one terminal; tests |
| Cancel races the lane grant | A cancel arrives after the upload starts and leaves a temp or a half-state | The worker checks the stage: `SAVE_QUEUED` cancels and writes nothing; `SAVING` refuses `SAVE IN PROGRESS`; `CANCEL_OPEN` releases every claim; test both sides of the boundary |
| Dirty or IME hold is invisible to the worker | The console sleeps while the editor is dirty | Latch command into `worker_power_busy`; D126-D128; M85 |
| ACTIONS row ripple | Existing exact-count tests and DESIGN counts fail | Dedicated ledger pass in U6/U8; run `check_ui_semantics` and the render suites |
| Screen count is duplicated in three status blocks | The docs gate fails | Update `README.md`, `AGENTS.md`, and `docs/PROJECT.md` identically in U8 |
| Overlong line has no IME path | The user cannot type inside it | Visible, single-line, pannable; `LINE TOO LONG` on edit; `REPLACE` or whole-line delete; M78 |

### Alternatives Considered

- **Copy VitaShell `text.c` wholesale.** Rejected: it owns its UI, I/O, threads, and globals; this project needs host-testable policy and the worker-owned path.
- **A reducer- or `App`-owned document.** Rejected: the reducer allocates nothing, a save can outlive the screen, and a 16 MB buffer would cross rings or frames.
- **Hold the local lane for the editor session.** Rejected: a long-lived editor would block every copy and archive job; a fourth reserve lane gives the claims without the lane.
- **A second app-to-worker text lane.** Rejected: the command ring carries values and a lane needs a release handshake; `UiCommand.text` at 6 KiB is the smaller coherent change.
- **Direct remote STOR.** Rejected: a failed direct write can truncate the only remote copy; temp plus RNTO keeps the original.
- **A card-mode editor.** Rejected by the user's rail choice and the nine-line body limit.
- **Chunked IME editing for overlong lines.** Rejected by the user: the line is visible and pannable, with a per-line refusal.

### Documentation Plan

- A new dated text-editor sheet under `docs/design/` — the design sheet: header, line list, rail, find/replace card, queued cancel states, input, legends, and ACTIONS counts; indexed from `docs/design/README.md`.
- `docs/DESIGN.md` — the TEXT EDITOR section and screen inventory; the ACTIONS counts (left local 10→11, right local 11→12, remote 11→12; armed 12/13/12→13/14/13; the multi-VPK INSTALL ALL variant left local 12 at rest and 14 armed, right local 13 at rest and 15 armed); the preview edit key.
- `README.md`, `AGENTS.md`, `docs/PROJECT.md` — the identical status block changes “the eight screens” to nine; the traceability table stays at three rows.
- `docs/ARCHITECTURE.md` — the screen and render-suite lists, the editor job, the fourth reserve lane, and the window lane.
- `docs/DECISIONS.md` — the new numbered decisions after D128: the worker-owned document and window lane; the editor job and reserve lane; the 6 KiB IME carriers; the `.vtps.bkp` sidecar and private leaf; the save directions and metric; the ninth screen and either-stick pan; the save/close/checkpoint, unconfirmed-save, and queued-cancel rules. D127 is the shell-event setup; D128 is the dedicated tick thread; D126-D128 own the power hold.
- `docs/VERIFICATION.md` — M74-M87, all PENDING.
- `docs/THIRD_PARTY.md` — extend the VitaShell row to name the text and IME behavioural reference; no new vendored code.
- `docs/plans/README.md` and `docs/features/2026-12-09-text-editor.md` — move the plan row to implementation-ready and update the feature status.
- `tools/preview/preview.c` and `tools/test/text_zone_manifest.txt` — the editor render scenario and the regenerated type manifest.

### Sequencing

1. U1 (text buffer) and U3 (input and IME carriers) can start together.
2. U2 (edit plan and path policy) follows U1.
3. U4 (window lane and local editor job) follows U1, U2, and U3.
4. U5 (remote editor job) follows U4.
5. U6 (UI state, input, and screen) follows U1, U3, and the U4/U5 types.
6. U7 (app composition and IME routing) follows U4, U5, and U6.
7. U8 (design, decisions, verification, and docs) follows U6 and U7.

---

## Implementation Units

### U1. Text buffer and line model

- **Goal:** A host-testable line-list document that opens UTF-8 text, preserves byte-level line endings, edits lines, finds and replaces, tracks the last-saved checkpoint, and enforces the caps.
- **Requirements:** R6-R11, R13-R16, R34-R36; KTD1, KTD3, KTD5.
- **Dependencies:** none.
- **Files:** `src/core/textbuf.h`, `src/core/textbuf.c`, `tools/test/test_textbuf.c`.
- **Approach:**
  - `TextBufLimits` carries the size, line-count, and per-line UTF-16-unit caps. `textbuf_open_begin`, `textbuf_open_feed`, and `textbuf_open_finish` stream bytes into the line list and the checkpoint, so no 16 MB read buffer is allocated.
  - `TextBufLine` holds the line text, length, capacity, terminator kind, and overlong flag. The BOM is a file prefix; `final_newline` is a flag; `dominant_terminator` is counted at open.
  - A line edit splits `\n`, `\r\n`, and `\r`; middle lines use the dominant terminator, the last line keeps the original line's terminator, and the cursor stays on the first line. An empty file is one empty line with no terminator; an untouched empty file serializes to zero bytes.
  - `invalid UTF-8`, a NUL byte, a file over 16 MB, and a file over 65,536 lines each return a named `TextBufResult`. A line over 2,048 UTF-16 units does not refuse the open; it sets that line's overlong flag.
  - `textbuf_generation` increments on a real edit; an edit that leaves the line byte-identical does not increment it. `textbuf_mark_saved` records the generation snapshot the worker wrote; `textbuf_dirty` compares them.
  - `textbuf_revert` rebuilds the line list from the checkpoint; `textbuf_serialize_begin`, `textbuf_serialize_next`, and `textbuf_serialize_finish` stream the current buffer into a save temp. The checkpoint is replaced only after the target commit, either by swapping or by re-streaming the committed bytes; a failed save leaves it byte-identical.
  - `textbuf_find` scans from a line and column; the stored column resets to 0 when the line cursor moves and after a line edit, insert, or delete. `textbuf_line_matches` returns the visible line's match ranges for the window record. `textbuf_replace_current` and `textbuf_replace_all` operate on the line list; ASCII case folding matches the app's path comparison. REPLACE advances and keeps the find; an empty term is `TEXTBUF_NOT_FOUND`.
  - `textbuf_line_slice` returns a bounded horizontal slice; `textbuf_current_line` returns the full current line only when it fits the 6 KiB IME carrier.
- **Patterns to follow:** `src/decode/text.c` UTF-8 and cluster rules; `src/core/previewfmt.c` strict UTF-8 probe; `src/core/listing.c` line parsing; the `FsOp` result/reason style.
- **Test scenarios:**
  - Open an empty file, an LF file, a CRLF file, a CR-only file, and a mixed file; assert the line count, terminators, `final_newline`, and byte-exact serialize round-trip.
  - Open a BOM-prefixed file and a tabbed file; assert the BOM is a prefix, tabs stay bytes, and the serialize restores both.
  - Reject invalid UTF-8, a NUL byte, an overlong encoding, a surrogate, a value above U+10FFFF, and a truncated tail.
  - Edit a line to add characters; edit a line to add two newlines; assert the split, the terminator of each new line, the cursor, and the dirty generation.
  - Insert before the first line, insert after the last line, delete the only line, delete the last line, and open an empty file; assert the cursor and the one-line minimum.
  - Find with case off and on, from a line and column, at the last match, and with no match; assert the line/column and `NOT FOUND`.
  - Replace the current match, replace all, replace with an empty term, and replace with the term equal to the replacement; assert the count, the cursor, and the dirty state.
  - Revert after an edit; save, edit during the save, and mark the saved generation; assert the revert target and the dirty state.
  - Open a file at the 16 MB, 65,536-line, and 2,048-unit boundaries; assert the caps and the overlong flag. A file containing an overlong line opens with the flag set; only its IME edit refuses. `Covers AE8.`
  - Revert after a save and before a save. `Covers AE13.`
  - Force a save to fail and assert the checkpoint is byte-identical to the last saved bytes, REVERT restores them, and the dirty state stays.
  - Edit a line to the same text and assert the generation does not change; edit it to different text and assert it does.
  - Find from a stored column, move the line cursor, and find again; assert the column reset and that a match before the old column is found. `Covers AE17.`
- **Verification:** `test_textbuf` passes under the host runner; no UI or platform header is included.

### U2. Edit plan, backup names, and path policy

- **Goal:** One policy home for the caps, backup scope, `.vtps.bkp` policy, remote backup and temp names, staleness comparison, safe save and backup, and the private editor leaf.
- **Requirements:** R17-R23, R27-R29, R31; KTD2, KTD4, KTD6.
- **Dependencies:** U1.
- **Files:** `src/core/editplan.h`, `src/core/editplan.c`, `src/core/path.h`, `src/core/path.c`, `src/core/ftp/ftp.h` (if a helper is added), `src/core/ftp/server.c` (listing filter), `tools/test/test_editplan.c`, `tools/test/test_path.c`, `tools/test/test_server.c`.
- **Approach:**
  - `PATH_EDITOR_DIR`, `PATH_EDITOR_BACKUP_DIR`, and `PATH_EDITOR_SPOOL_DIR` live beside `PATH_INSTALL_DIR`. `server_install_denied` denies the editor leaf to the server; the server listing hides the `editor` leaf beside `install`. The server role also cannot rename or delete `PATH_APP_DATA_DIR` in any state, so moving the parent cannot expose the leaf.
  - `PATH_SIDECAR_BKP ".vtps.bkp"` joins `PathSidecarKind`; `path_sidecar_kind`, `path_is_sidecar_of`, and `path_sidecar_path` include it. `path_check_write` denies a local create; `path_check_read`, `path_check_delete`, and `path_check_rename` deny it when `server_role` is set; `path_check_rename` allows a local rename from a backup so the user can restore it; a local rename to a backup stays denied; `path_component_check` refuses it as an archive entry. The reducer's edit gate maps a backup to `RECOVERY COPY` before the general `PATH_DENIED` reason.
  - The server listing filter skips `PATH_SIDECAR_BKP`; the local pane keeps it visible and marks it as a recovery copy, not debris.
  - `editplan_backup_required(path)` is `ur0:` any file or a `tai` leaf on a writable volume; it does not reuse `path_is_high_risk`.
  - `editplan_backup_name` appends `.vtps.bkp`; a name that would exceed `PATH_NAME_MAX` returns `NAME TOO LONG` and refuses the save. `editplan_remote_component` percent-escapes the host and path, rejects control characters and separators, truncates on a boundary, and appends a 64-bit FNV-1a hash, the original length, and a collision counter when the derived name already exists. `editplan_remote_temp_name` derives `<leaf>.vtps.part` with a free suffix and the same length guard.
  - `editplan_save_local` and `editplan_write_backup` use `FtpTempWrite`: temp, sync, close, and the aside commit; a failed backup leaves the old backup; a failed save leaves the target and the checkpoint unchanged. A missing target skips the backup. `editplan_copy_file` streams a download spool to the private backup leaf. `editplan_sweep_spool` removes the editor spool at launch and at the editor's terminal; a close with a queued save defers the sweep until that save terminal. `editplan_sweep_backups` enforces a bounded total-byte cap under the backup leaf, evicts the oldest entries first at launch, and never evicts the path the editor currently holds.
  - `editplan_stale` compares the captured and current size/mtime and returns `SAME`, `CHANGED`, or `UNKNOWN`; the remote save uses `UNKNOWN` for the neutral prompt.
  - `RemoteClaim` is a small fixed table keyed by host, port, username, and path; the editor also claims `PATH_EDITOR_DIR` on `RESERVE_LANE_EDITOR` so a local delete or rename of its spool or backup sees `PATH_BUSY`. `editplan_remote_claim`, `editplan_remote_release`, and `editplan_remote_held` serve the remote pane and the client operations.
- **Patterns to follow:** `src/core/path.c` sidecar predicates and `server_install_denied`; `src/core/ftp/ftp.c` `FtpTempWrite`; `src/core/store.c` sidecar recovery; `src/core/ftp/server.c` listing filter; `src/core/archive_plan.c` FNV-1a hash; `src/core/report.c` rename recovery.
- **Test scenarios:**
  - `editplan_backup_required` is true for `ur0:` and `ur0:tai`/`ux0:tai`, and false for `ux0:data`, `ux0:/notes.txt`, and a read-only `os0:` file.
  - Backup name for a 250-byte target returns `NAME TOO LONG`; a normal target returns the original name plus `.vtps.bkp`.
  - Remote component for `host/with/slash`, `../x`, `a:b`, a control byte, and a long path returns one bounded component with a 64-bit hash and no separator; a second path that derives the same component gets a collision counter.
  - Remote temp name for a 250-byte leaf returns a bounded name or a refusal; a free suffix is chosen when the base exists.
  - Backup write succeeds; a failed backup leaves the old backup and refuses the save; a missing target skips the backup; a failed save leaves the target and the checkpoint byte-identical. `Covers AE1, AE2.`
  - Save uses the aside path with `fake_fs_set_rename_replaces(0)` and leaves no `.vftp.part`/`.vftp.old`.
  - Local read/list of `.vtps.bkp` allowed; local create denied; local delete allowed; local rename from allowed; local rename to denied; server read/write/delete/rename denied; server list hides it; archive entry refused; the edit gate reports `RECOVERY COPY`.
  - The `editor` leaf is denied to the server and hidden from its listing; a server rename of `PATH_APP_DATA_DIR` and a follow-up list/read of the `editor` leaf both refuse; the local pane can read the leaf.
  - The backup sweep evicts the oldest entries when the total-byte cap is exceeded, never evicts the path the editor holds, and leaves the active backup byte-identical.
  - Staleness returns `SAME`, `CHANGED`, and `UNKNOWN` for the size-only, mtime-only, both, and neither cases.
  - Remote claim add/held/release for the same site and path, a different site, and a different path; a local delete or rename of the editor spool/backup sees `PATH_BUSY` while the claim is held.
- **Verification:** `test_editplan`, `test_path`, and `test_server` pass; the docs guard still resolves every D/R reference.

### U3. Input and IME carriers

- **Goal:** Both sticks, a two-axis pan event, a 2,048-unit multiline IME, explicit truncation, and the 6 KiB command text and transient result pointer.
- **Requirements:** R4, R7, R13-R15, R35; KTD5, KTD8.
- **Dependencies:** none.
- **Files:** `src/platform/input.h`, `src/core/input.h`, `src/core/input.c`, `src/platform/psp2_input.c`, `src/platform/ime.h`, `src/platform/psp2_ime.c`, `src/core/uiact.h`, `src/core/uistate.h`, `tools/fake/fake_input.c`, `tools/fake/fake_input.h`, `tools/fake/fake_ime.c`, `tools/fake/fake_ime.h`, `tools/test/test_input.c`, `tools/test/test_ports.c`.
- **Approach:**
  - `InputState` adds `right_stick_x` and `right_stick_y`; `UiInputEvent` and `UiStateEvent` add `stick_x`; `psp2_input.c` reads `SceCtrlData.rx` and `ry` with the same clamp and `[C]` comment.
  - `input_repeat_poll` chooses the stick with the larger absolute deflection per axis (left wins ties) and emits one `UI_INPUT_STICK` event with `stick_x` and `stick_y`; the workspace list keeps using `stick_y`, the editor uses both.
  - `IME_TEXT_MAX` is `(2048 * 3 + 1)` = 6,145 bytes; `PSP2_IME_INITIAL_CAP` and `s_input` are 2,049 UTF-16 units; `ImeRequest` adds `multiline`; `ImeResponse` adds `truncated` and `len`.
  - `ime_begin` passes `param.option = SCE_IME_OPTION_MULTILINE` when requested and clamps `maxTextLength` to 2,048; `ime_utf16_to_utf8` sets `truncated` when it stops at the cap; `ime_poll` returns the flag.
  - `UiCommand.text` grows to 6,145 bytes; `UiStateEvent` gains `const char *ime_text` and `size_t ime_len`, valid only during `feed`; the site editor and password card keep their 256-byte `UiTextEntry.value`.
  - `fake_ime` stores 6 KiB and multiline text; `fake_input` sets both sticks.
- **Patterns to follow:** `src/platform/psp2_ime.c` bounded converters; `src/core/input.c` stick step; `tools/fake/fake_ime.c` scripted results.
- **Test scenarios:**
  - Left stick only, right stick only, both sticks, and both centered; assert the selected stick, the x/y steps, and the deadzone.
  - Left and right at equal deflection; assert left wins ties.
  - Workspace list still moves by `stick_y` only; the editor receives both axes.
  - IME with 2,048 ASCII characters, 2,048 CJK characters, and a mix of emoji and BMP characters; assert the exact UTF-8 length and no truncation.
  - IME with a result that exceeds the carrier; assert `truncated` and the exact length.
  - Multiline result with `\n`, `\r\n`, and `\r`; assert the adapter preserves the bytes and the editor split contract.
  - IME cancel, unavailable, and error; assert no text is returned and the line is unchanged.
- **Verification:** `test_input` and `test_ports` pass; `sizeof(UiCommand)` and `sizeof(Handoff)` are recorded in the stack and heap notes, not assumed.

### U4. Window lane and local editor job

- **Goal:** The worker-owned local editor job, the window lane, the local open/save/backup path, the editor reserve lane, and the local close/release behavior.
- **Requirements:** R1, R4, R6-R11, R17-R24, R30-R31, R35; KTD1, KTD2, KTD3, KTD4, KTD12.
- **Dependencies:** U1, U2, U3.
- **Files:** `src/core/handoff.h`, `src/core/handoff.c`, `src/app/worker.h`, `src/app/worker.c`, `src/core/reserve.h`, `src/core/reserve.c`, `src/core/ftp/server.c`, `tools/test/test_handoff.c`, `tools/test/test_reserve.c`, `tools/test/test_app_thread.c`, `tools/test/test_integration.c`.
- **Approach:**
  - `HandoffTextEditor` mirrors the preview lane: two slots, a generation, a mutex, and a fixed record with the `UiTextEditorState`, path, line count, cursor line/column, first line, horizontal offset, dirty, overlong, a queued-save flag, save state, message, 16 visible line slices, the current line up to 6 KiB, and the visible lines' match spans. `handoff_texteditor_begin/publish/acquire/adopt/release/invalidate` follow the preview functions.
  - `RESERVE_LANE_EDITOR` is a fourth reserve lane. `reserve_claim_texteditor_target` claims the target, `.vtps.bkp`, and the nested `.vftp.part`/`.vftp.old` names; `reserve_conflict` sees the editor lane; `worker_local_end` never releases it. The server's existing 450 path guard then refuses a conflicting server command.
  - `TextEditorJob` is a heap job in `Worker`, not a `LOCAL_JOB_*`. Its internal stages are `OPENING`, `READY`, `SAVE_QUEUED`, `SAVING`, `CLOSE_WAIT`, and `CLOSED`; the window carries `UiTextEditorState` plus the queued-save flag, and the job maps `READY` to `OPEN` and `SAVE_QUEUED`/`CLOSE_WAIT` to `SAVING`. `worker_texteditor_command` cancels `SAVE_QUEUED` before `save.bin` is written and `OPENING` before the first network command, and refuses `SAVING` with `SAVE IN PROGRESS`; `worker_texteditor_open`, `worker_texteditor_step`, `worker_texteditor_command`, and `worker_texteditor_end`; the pump joins `worker_step` beside `preview_pump`; one terminal frees the job and releases every claim.
  - Local open: `path_check_write` for the edit intent, `stat`, the 16 MB/65,536-line caps, `open(FS_OPEN_READ)`, and 64 KiB read steps into `textbuf_open_feed`; on success publish `OPEN`, on failure publish `REFUSED` with the reason and keep the origin. The open does not require the local transfer lane; it only holds the editor claim.
  - Local save: re-read the target and compare it with the checkpoint; a difference or a missing file asks `FILE CHANGED` with `OVERWRITE`/`CANCEL`. On the session's first save, if `editplan_backup_required`, write the backup first and refuse `BACKUP FAILED` on failure. Serialize the buffer to the save temp, write the target through `FtpTempWrite`, and only after the commit re-stream the committed bytes into the checkpoint and rebase the saved generation. On failure keep the editor dirty and the checkpoint byte-identical. A save can run while the editor is open; a close with a save in flight is refused by the reducer.
  - The editor's open/save file reads and writes are 64 KiB steps with the worker's byte budget; no 16 MB stack or frame buffer. The window publish happens on open, cursor/pan commands, edits, find/replace, save terminals, and close.
  - The local pane shows `.vtps.bkp`; the server listing hides it and the private `editor` leaf; the server path checks deny both; a local edit of a backup reports `RECOVERY COPY`.
- **Patterns to follow:** `src/core/handoff.c` preview lane; `src/app/worker.c` archive/install heap jobs and `preview_pump`; `src/core/reserve.c` `reserve_claim_target`; `src/core/ftp/ftp.c` `FtpTempWrite`; `src/app/worker.c` 64 KiB local steps; `src/core/ftp/server.c` listing filter.
- **Test scenarios:**
  - Open a local text file; assert the window state, line count, current line, first line, dirty false, and the editor claim.
  - Open a file that is missing, read-only, `boot_config.txt`, binary, over 16 MB, or over 65,536 lines; assert the refusal reason and that no editor window is published. `Covers AE3, AE4.`
  - Open a file with an overlong line; assert the file opens, the window publishes with the overlong flag, the line pans on one line number, and only Cross refuses with `LINE TOO LONG`. `Covers AE8.`
  - Move the cursor and pan the window; assert the view changes without moving the buffer.
  - Edit a line, insert, delete, and revert; assert the window, dirty, and cursor. `Covers AE13, AE16, AE17.`
  - Save a clean file and a dirty file; assert the checkpoint, the clean state, and the target bytes. A second save does not rewrite a clean file.
  - Change or remove the file before a save; assert `FILE CHANGED` with `OVERWRITE`/`CANCEL`, and that CANCEL keeps the editor dirty. `Covers AE12.`
  - Save a `ur0:tai` file; assert the `.vtps.bkp` bytes and that a later save in the same session does not replace the backup; reopen it as a new session, change and save, and assert the backup is replaced with the new session's opening bytes; a forced backup failure refuses the save and keeps the target and checkpoint byte-identical. `Covers AE1, AE2.`
  - Force a target-write failure; assert the checkpoint is byte-identical to the last saved bytes and REVERT restores them.
  - Start a transfer, rename, delete, or server command on the open path; assert `PATH BUSY` or the server 450 and that the editor buffer survives.
  - Close clean and close dirty; assert the claim release and the state.
  - Publish and adopt the window lane across generations; assert the held slot is not reused, a stale generation is ignored, and the match spans ride the same record.
  - Publish a `SAVE_QUEUED` window; assert the queued-save flag and `CANCEL_SAVE`; assert the job returns `OPEN` dirty with `SAVE CANCELLED` and no save temp exists. Send `CANCEL_SAVE` in `SAVING`; assert `SAVE IN PROGRESS`.
- **Verification:** `test_handoff`, `test_reserve`, `test_app_thread`, and `test_integration` pass; the stack gate includes the editor pump, step, and terminal names.

### U5. Remote editor job

- **Goal:** Remote open, stale-aware save, backup refresh, temp upload and rename, reconnect by captured site, remote claim, and lane interleaving.
- **Requirements:** R24-R30; KTD2, KTD6, KTD10, KTD12.
- **Dependencies:** U2, U4.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/core/ftp/client.h`, `src/core/ftp/client.c`, `src/core/xfer.h`, `src/core/editplan.c`, `src/core/editplan.h`, `tools/test/test_app_thread_xfer.c`, `tools/test/test_integration.c`, `tools/fake/fake_peer.c`, `tools/fake/fake_peer.h`, `tools/fake/fake_ftpd.c`, `tools/fake/fake_ftpd.h`.
- **Approach:**
  - `FtpClientEvent` gains `file_mtime` and `file_mtime_known`; `client_parse_mlst` copies `entry.mtime`; the fake peer can script `modify=` on MLST and a missing modify fact.
  - `TextEditorJob` gains the remote stages. `editplan_remote_claim` holds the captured host, port, username, and path; the remote pane's rename, delete, upload, and the client operation path consult it. The `editor_owns_lane` test joins `pump_queue`, `preview_lane_free`, and `preview_remote_peek`; `client_event` routes editor `RETR`, `STOR`, `MLST`, `SIZE`, `RNFR`, `RNTO`, and `DELE` before the preview and pane handlers.
  - Open: `SIZE`/`MLST` first; a known size above 5 MB is `FILE TOO LARGE`; an unknown size asks once with `EDIT`/`CANCEL` and reads to a 5 MB ceiling. The download uses `ftp_client_download` into `PATH_EDITOR_SPOOL_DIR`; a progress check enforces the ceiling. `textbuf_open_feed` reads the spool in 64 KiB steps; the spool is removed; a refused or binary open leaves no backup. The remote path and the local `PATH_EDITOR_DIR` are claimed; `OPEN` is published. While the open waits for the lane, `CANCEL_OPEN` stops it before the download; no spool, backup, or remote claim remains.
  - Save: when the network lane is granted, on the first save write the remote-original backup from the serialized checkpoint before the upload. Serialize the buffer to `PATH_EDITOR_SPOOL_DIR/save.bin` at that point; while the save waits for the lane, `CANCEL_SAVE` drops it before `save.bin` is written and keeps the editor dirty; once the upload starts, the cancel is refused with `SAVE IN PROGRESS`. `editplan_stale` compares the captured size/mtime; `SAME` uploads, `CHANGED` asks `REMOTE CHANGED`, `UNKNOWN` asks `REMOTE STATUS UNKNOWN`; an accepted external change refreshes the backup from the current remote bytes (refusing over 5 MB). `ftp_client_upload` sends `save.bin` to the remote temp; `ftp_client_rename` commits; a refused rename deletes the temp and reports `SERVER CANNOT REPLACE`; an unconfirmed final reply reports `SAVE UNCONFIRMED`, keeps the editor dirty and the backup, and persists an unconfirmed marker. A retry or the next open re-downloads under 5 MB and compares with the uploaded snapshot; a match is the editor's own write, so the captured facts refresh and the pre-edit backup stays. A confirmed save refreshes the captured facts and the backup baseline.
  - Reconnect: the job stores the captured `Site`; `RECONNECT` matches host, port, and username in the book, connects by value, and refuses `SITE NOT FOUND` or `SITE CHANGED`; no password prompt inside the editor. The next reconnect deletes a leftover remote temp for the captured target and reports `TEMP LEFT AS <name>` if cleanup fails.
  - `XFER_DIR_EDITOR` joins `xfer.h`; the dock draws `SAVING`/`SAVED`; the terminal writes `LOGEV_LOG`; the editor save stays out of the batch counters and the 95% metric. The remote listing hides `.vtps.part`; the claim covers it; the backup leaf has a bounded total-byte retention with oldest-first eviction at launch.
  - The remote pane's `READ ONLY` facts and the editor claim use the existing `PATH BUSY` prompt or a flat `PATH BUSY` where the editor is the target. While a remote open is queued, the origin shows `WAITING FOR NETWORK LANE` in the preview card body or the workspace dock status; the editor rail does not exist yet.
- **Patterns to follow:** `preview_pump`, `preview_client_progress`, and `preview_lane_free`; `folder_job` upload/rename; `worker.c` `client_event` dispatch; the fake peer's scripted listing and transfer knobs; `editplan_stale`.
- **Test scenarios:**
  - A known 6 MB remote file refuses `FILE TOO LARGE` without a transfer; an unknown size asks, a read that reaches 5 MB refuses, and a read that ends below 5 MB opens. `Covers AE5.`
  - Open a remote file; assert the private spool is removed, the window opens, and the remote path plus the local editor leaf are claimed; assert no backup exists until the first save.
  - Refuse a remote open (binary, over 5 MB, session loss); assert no backup and no spool remain.
  - Save unchanged remote; assert the first save writes the backup, immediate upload, RNTO, captured-fact refresh, clean state, and `LOGEV_LOG`.
  - Change the remote between open and save; assert `REMOTE CHANGED`, CANCEL keeps dirty, and OVERWRITE refreshes the backup then uploads. `Covers AE6.`
  - Refuse RNTO; assert `SERVER CANNOT REPLACE`, the temp is deleted, the original remains, and the editor is dirty. `Covers AE7.`
  - Lose the final reply after the data; assert `SAVE UNCONFIRMED`, the editor stays dirty, the backup stays the pre-edit copy, and the retry re-download compare treats the editor's own upload as its own, refreshes the facts, and keeps the backup.
  - Drop the session and save; assert `RECONNECT`/`CANCEL`, a captured-site reconnect keeps the buffer, a different site refuses, and a deleted site reports `SITE NOT FOUND`; a leftover temp is deleted on reconnect and a failed cleanup reports `TEMP LEFT AS <name>`.
  - Queue the open/save behind a transfer or preview; assert `WAITING FOR NETWORK LANE` on the origin for the open and on the dock for the save, no interleaved FTP operation, and the correct lane handoff. Cancel the queued open and save with Circle; assert no FTP operation starts, the open returns to the origin, the save stays dirty with `SAVE CANCELLED`, and no `save.bin` or remote temp exists. Start the upload, cancel, and assert `SAVE IN PROGRESS`. `Covers AE18.`
  - Leave a `.vtps.part` on the server; assert the remote listing hides it, the claim covers it, and reconnect offers cleanup.
  - Exceed the private backup retention cap; assert the oldest entry is evicted, the active path's backup stays, and the leaf remains server-private.
  - Confirm the editor save does not increment the transfer-completion metric.
- **Verification:** `test_app_thread_xfer` and `test_integration` pass; the fake peer proves MLST modify, RNTO refusal, captured STOR bytes, and the 5 MB ceiling.

### U6. UI state, input, and the TEXT EDITOR screen

- **Goal:** The ninth screen, its state table, command and event vocabulary, rail and find/replace input, preview and ACTIONS entry points, dirty close, and the renderer.
- **Requirements:** R1-R5, R10, R13-R16, R21, R24, R30-R32; KTD7, KTD8, KTD9, KTD12.
- **Dependencies:** U1, U3, U4, U5 (types).
- **Files:** `src/core/uiact.h`, `src/core/uiact.c`, `src/core/uistate.h`, `src/core/uistate.c`, `src/gfx/layout.h`, `src/gfx/layout.c`, `src/ui/texteditor.h`, `src/ui/texteditor.c`, `src/ui/render.c`, `src/ui/preview.c`, `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/dock.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`, `tools/test/test_render_workspace.c`.
- **Approach:**
  - Add `UI_SCREEN_TEXT_EDITOR`, `UI_FOCUS_TEXT_EDITOR`, `UI_ACTION_EDIT_TEXT`, `UI_CMD_TEXTEDIT_*` (including `CANCEL_OPEN` and `CANCEL_SAVE`), `UI_EVT_TEXTEDIT_*`, and the confirm kinds `TEXTEDIT_CLOSE`, `TEXTEDIT_REVERT`, `TEXTEDIT_SIZE`, `TEXTEDIT_REMOTE_CHANGED`, `TEXTEDIT_STATUS_UNKNOWN`, `TEXTEDIT_FILE_CHANGED`, `TEXTEDIT_RECONNECT`, and `TEXTEDIT_PATH_BUSY`. Add choices `SAVE`, `REVERT`, `RECONNECT`, and `EDIT`.
  - `UiTextEditor` holds the state table, cursor line and column, first line, horizontal offset, rail focus and index, find term and toggle, replace term and replacement, message, close-after-save latch, queued-save flag, path, and site facts. `UiTextEditorView` holds the copied window. `ui_state_set_texteditor_view` copies the window at the frame boundary; the reducer never points at the lane.
  - Open routing: preview `[□] EDIT` and ACTIONS `EDIT` set `OPENING` and send `OPEN`; the origin stays until `OPEN` or `REFUSED`. While the open is `QUEUED`, the preview card shows `WAITING FOR NETWORK LANE` in its body and the ACTIONS origin shows the same word in the workspace dock; Circle cancels the queued open and returns to the origin without a transfer. A refused open shows on the preview card or the ACTIONS/workspace status and never enters the editor. A file that turns out not to be text reports `NOT A TEXT FILE` on the origin; a `.vtps.bkp` row dims with `RECOVERY COPY`. `Covers AE3, AE4, AE5, AE8.`
  - Key routing: line list vs rail; Up/Down, Cross, Triangle, Circle, D-pad Left/Right pan, either-stick pan, Start/Select no-op; L/R page when no find is active and step matches while one is; Circle refuses with `SAVE IN PROGRESS` while a save is uploading, otherwise cancels a queued save, then clears a find, then leaves the rail and takes the close path; the rail runs FIND, REPLACE, SAVE, REVERT, INSERT, DELETE. A dirty REVERT opens the revert confirm; a clean REVERT is a no-op. A clean SAVE is a no-op with `NO CHANGES`; a dirty close opens SAVE/DISCARD/CANCEL with CANCEL first. A close with a save in flight is refused with `SAVE IN PROGRESS`.
  - FIND/REPLACE: two card stages that fit the three-choice shell. FIND shows `TERM`, a `MATCH CASE` toggle, and `FIND`/`CANCEL`; REPLACE shows `TERM`, `REPLACE WITH`, the toggle, and `REPLACE`/`REPLACE ALL`/`CANCEL`. Up/Down moves between TERM and REPLACE WITH, Cross edits the focused field, Square toggles, Left/Right moves to the slabs, Cross runs the focused slab, and Circle cancels from anywhere. The term is sent as its own 6 KiB command before the replacement, so each command carries one string. REPLACE keeps the find and advances; the stored column resets to 0 on a line move and after a line edit, insert, or delete; an empty term changes nothing; the header/legend names the current match. `Covers AE11.`
  - Entry points: the preview `[□] EDIT` uses a shared `ui_preview_can_edit` helper in the reducer and renderer; the ACTIONS row sits immediately after PREVIEW in both orders, is absent on non-file rows, dims with `BOOT CONFIG DENIED`, `PROTECTED PATH`, `READ-ONLY MOUNT`, or `RECOVERY COPY` on local, and `READ ONLY` on remote. The ledger ripple updates `LOCAL_ORDER`, `REMOTE_ORDER`, `action_for_pane`, `action_is_write`, the disable blocks, `ui/actions.c`, the `uistate.h` count comment, `DESIGN.md`, `test_uistate.c` exact counts, and `test_render_screens.c` row positions. Left local 10→11, right local 11→12, remote 11→12; armed 12/13/12→13/14/13. The multi-VPK INSTALL ALL variant moves left local 11→12 at rest and 13→14 armed, and right local 12→13 at rest and 14→15 armed; the extra row is present in both ledgers while a set is armed.
  - IME routing: the editor field ids sit outside `UI_FIELD_COUNT`; the branch runs before the site editor and `pending_action` paths. The editor's `UI_CMD_OPEN_IME` carries max 2,048 and the current line; the result returns to the same field.
  - Layout: `LAYOUT_TEXT_EDITOR` `{0,0,960,64}`, `{18,76,700,352}`, `{730,76,212,352}`, `{18,440,924,64}`, `{18,510,924,16}`. The line list uses a 22 px pitch and 16 visible lines; the rail has six 30 px rows; the dock and legend are shared. The dock's line three is the one status surface for `NOT FOUND`, `LINE TOO LONG`, `SAVE CANCELLED`, `SAVING`, `SAVED`, and `SAVE UNCONFIRMED`; the rail stays the six commands. The renderer draws only the sliced line text, the line numbers, the match segments, the rail, and the dock status; no clipping API exists, so the slice is measured and drawn from a byte offset. A tab expands to four display columns; the horizontal offset counts display columns, and the renderer maps a raw byte offset to that column for the match segments and the pan. No text may leave the body rect.
- **Patterns to follow:** `handle_editor_key` (site editor) for field focus and IME; `handle_preview_key` and `preview_extract_card` for the card key; `LOCAL_ORDER`/`REMOTE_ORDER` and `ui_actions_prepare` for the ledger; `ui_card_draw` and `confirm.c` for the find/replace card; `ui/editor.c` and `ui/preview.c` for the screen and text body; `ui/dock.c` for the save word.
- **Test scenarios:**
  - Open from the preview key and from the ACTIONS row; assert the editor screen, the state, the first line, and the origin on refusal; a queued remote open shows `WAITING FOR NETWORK LANE` on the origin, and Circle cancels it before the transfer.
  - A text preview that is read-only or `boot_config` omits the preview key; the ACTIONS row dims with the exact reason. `Covers AE3, AE4.`
  - A directory, `..`, ALL DRIVES root, package, and archive have no EDIT row; a binary file reports `NOT A TEXT FILE` on the origin; a `.vtps.bkp` row dims with `RECOVERY COPY`.
  - Rail focus, Up/Down, Cross, Triangle, Circle, L/R, Start/Select, D-pad Left/Right, and either-stick pan; assert the focus, cursor, offset, and no-op keys. `Covers AE14.`
  - Edit a line, insert, delete, empty buffer, and an overlong line; assert the window, cursor, and dock message; the overlong file opens, the line pans, and only Cross refuses. `Covers AE8, AE16.`
  - FIND with case off/on, no match, and L/R step; the FIND card's field and slab focus; REPLACE current/all, replace-next, and empty term; assert the highlights, cursor, count, find state, and that each command carries one 6 KiB string. `Covers AE11.`
  - Move the line cursor after a find and find again; assert the stored column resets and a match before the old column is found.
  - Dirty close SAVE/DISCARD/CANCEL; SAVE keeps the editor open through `SAVING`; a failure returns dirty; a close in flight is refused; DISCARD never cancels a save. `Covers AE10, AE13.`
  - Queue a remote save; press Circle; assert the save is cancelled and the editor stays dirty with `SAVE CANCELLED`; start the upload, press Circle, and assert `SAVE IN PROGRESS`. `Covers AE18.`
  - REVERT when dirty asks; CANCEL/REVERT; a clean REVERT is a no-op.
  - `REMOTE CHANGED`, `REMOTE STATUS UNKNOWN`, `FILE CHANGED`, `RECONNECT`, and `PATH BUSY` cards; assert the choices and the return screen. `Covers AE6, AE7, AE12, AE15.`
  - The ACTIONS ledger orders and exact counts, including the INSTALL ALL variant; the preview legend; the editor header, line numbers, rail, dock status line, and legend; no text outside the body.
- **Verification:** `test_uistate`, `test_render_screens`, and `test_render_workspace` pass; the text-size manifest classifies every new literal; `check_ui_semantics` passes.

### U7. App composition and IME routing

- **Goal:** Wire the window lane, the IME seed and result, the editor power hold, the save directions, and the app frame loop without a second thread or a second writer.
- **Requirements:** R2, R7, R12, R24, R30; KTD1, KTD5, KTD10, KTD12.
- **Dependencies:** U4, U5, U6.
- **Files:** `src/app/app.c`, `src/app/app.h`, `src/main.c`, `tools/test/test_app_thread.c`, `tools/test/test_integration.c`.
- **Approach:**
  - The app adopts the window lane once per frame after the preview lane, invalidates it on close, and calls `ui_state_set_texteditor_view` with the small copied window. The held slot is released only after a newer claim succeeds.
  - The IME seed is the `UiCommand.text` filled by the reducer from the window's current line; the app's `open_ime` passes `max_length = 2048` and `multiline = 1` for the editor field ids. The result is copied into an app-owned 6 KiB buffer, and `UI_EVT_IME_RESULT` carries `ime_text`/`ime_len` valid during `feed`; the reducer copies the text into the worker command. A truncated result feeds `TEXT ENTRY TRUNCATED` and the reducer keeps the line unchanged.
  - The reducer emits `UI_CMD_TEXTEDIT_HOLD` when the editor dirty/IME state changes; the worker folds the latch into `worker_power_held`; the adapter's ten-second tick thread reads the atomic hold state (D128), with the main-loop tick as fallback. D126-D128 own the shared hold.
  - `pane_for_direction` and `direction_known` include `XFER_DIR_LOCAL_SAVE` and `XFER_DIR_EDITOR`; the dock draws `SAVING`/`SAVED`; the screen log names `TEXT EDITOR`.
  - The app's command buffer and the handoff command ring grow with the 6 KiB `UiCommand.text`; the roughly 1 MB total is recorded in the heap and worker-stack notes. The worker's command dispatch places the editor before the preview and pane handlers and routes `CANCEL_OPEN` and `CANCEL_SAVE` through the same path; no second thread is added.
  - A close with a queued save hides the editor screen but keeps the `TextEditorJob`, the buffer, and the claim until the save terminal; a failed save reopens the editor dirty with the reason, and a successful save releases them. A close with a save already running is refused by the reducer.
- **Patterns to follow:** `preview_lane_adopt`/`preview_lane_invalidate`; `open_ime`/`drain_ime`; `app_tick` power tick; `drain_events`; `pane_for_direction`.
- **Test scenarios:**
  - App-thread local open, edit, save, and backup; assert the view, the checkpoint, and the worker terminal.
  - App-thread remote open and save; assert the window, the backup leaf, the temp upload, and the clean state.
  - IME seed from the current line, a 6 KiB result, and a truncated result; assert the line is replaced only on a complete result.
  - Dirty and IME hold; assert `worker_power_held` is true while dirty or the IME is open and false when clean and closed.
  - Close with a queued save; assert the screen hides, the job/buffer/claim continue until the terminal, a successful save releases them, and a failed save reopens the editor dirty.
  - Queue an open and a save; cancel each; assert the open returns to the origin, the save stays dirty with `SAVE CANCELLED`, and no transfer starts. `Covers AE18.`
  - A dropped session; assert the editor stays open and the reconnect path keeps the buffer.
  - The window lane invalidation on close and the stale-generation discard. `Covers AE15.`
- **Verification:** `test_app_thread` and `test_integration` pass; the stack gate measures the editor command path; no second thread or direct filesystem call is added to the app.

### U8. Design, decisions, verification, and documentation

- **Goal:** The design sheet, the DESIGN and ARCHITECTURE updates, the numbered decisions, the hardware matrix, the third-party note, and the plan and feature status.
- **Requirements:** all; the documentation duties in `AGENTS.md`.
- **Dependencies:** U6, U7.
- **Files:** `docs/design/`, `docs/design/README.md`, `docs/DESIGN.md`, `docs/ARCHITECTURE.md`, `docs/DECISIONS.md`, `docs/VERIFICATION.md`, `docs/THIRD_PARTY.md`, `README.md`, `AGENTS.md`, `docs/PROJECT.md`, `docs/plans/README.md`, `docs/features/2026-12-09-text-editor.md`, `tools/preview/preview.c`, `tools/test/text_zone_manifest.txt`.
- **Approach:**
  - The design sheet records the header, the 700 px line list and 212 px rail, the 22 px line pitch, the six rail rows, the FIND and REPLACE cards, the header cursor and off-screen marker, the either-stick/D-pad pan, the dock status line and legend, the `RECOVERY COPY` row, the queued cancel states, and the state illustrations.
  - `docs/DESIGN.md` gains the TEXT EDITOR section and screen inventory row; the ACTIONS counts become left local 11, right local 12, remote 12, armed 13/14/13, with the INSTALL ALL variant at left local 12 at rest and 14 armed, right local 13 at rest and 15 armed; the preview edit key, the `RECOVERY COPY` row, and the queued cancel status are recorded.
  - `README.md`, `AGENTS.md`, and `docs/PROJECT.md` change the identical status block from “the eight screens” to nine; `docs/PROJECT.md`'s three-row traceability table stays at three rows.
  - `docs/ARCHITECTURE.md` adds the editor job, the fourth reserve lane, the window lane, and the screen and render-suite lists.
  - `docs/DECISIONS.md` adds the new numbered decisions after D128: the worker-owned document and window lane; the editor job and reserve lane; the 6 KiB IME carriers; the `.vtps.bkp` sidecar and private leaf; the save directions and metric; the ninth screen and either-stick pan; the save/close/checkpoint, unconfirmed-save, and queued-cancel rules. D127 is the shell-event setup, D128 is the dedicated tick thread, and D126-D128 own the power hold.
  - `docs/VERIFICATION.md` adds M74-M87, all PENDING. `docs/THIRD_PARTY.md` extends the VitaShell row to name the text and IME behavioural reference; no new vendored code.
  - `docs/plans/README.md` keeps the plan row implementation-ready until execution and marks it executed after U1-U8; `docs/features/2026-12-09-text-editor.md` updates its status and link; `PROJECTS.md` updates after implementation.
  - `tools/preview/preview.c` adds the editor render states; `tools/test/text_zone_manifest.txt` is regenerated with `--write-manifest`.
- **Patterns to follow:** `docs/design/2026-11-08-text-entry.html` and the launcher sheets; `docs/DECISIONS.md` D116-D128; `docs/VERIFICATION.md` M57-M73; `docs/THIRD_PARTY.md`'s VitaShell row; `tools/test/check_text_size.py`.
- **Test expectation:** none for code — this is design and documentation. The docs guard, the render sheet, and the design review are the checks.
- **Verification:** `python3 tools/check_docs.py --root .` passes; `./tools/preview/run.sh` renders the editor states; the design sheet is linked and reviewed.

---

## Verification Contract

| Command | Proves | Applies |
|---|---|---|
| `./tools/test/run.sh` | Layering, docs, text-size, UI semantics, stack self-test, and every host suite | U1-U7 |
| `./tools/test/asan.sh` | The document, checkpoint, window lane, and backup path are memory-safe | U1-U7 |
| `./tools/test/tsan.sh` | The window lane, handoff, and worker transition are race-free | U4-U7 |
| `./tools/preview/run.sh` | The editor states render inside the body, with the rail, header, dock, and legend | U6, U8 |
| `./build.sh` | One age-stamped VPK, the asset gates, the type manifest, and the worker-stack gate | U1-U8 |
| `./send.sh <vita-ip>` | Hardware evidence for the new matrix rows | after host |

New and changed host coverage:

- `tools/test/test_textbuf.c` — UTF-8/NUL, BOM, LF/CRLF/CR, tabs, split/join, insert/delete, empty file, overlong line, caps, find/replace, checkpoint, generation.
- `tools/test/test_editplan.c` — backup scope/name, remote component/temp, staleness, save/backup atomicity, private leaf, remote claim.
- `tools/test/test_input.c` — both sticks, deadzone, tie, two-axis events, workspace y-only.
- `tools/test/test_ports.c` — 2,048-unit IME, 6 KiB result, multiline, truncation, cancel.
- `tools/test/test_path.c` and `test_server.c` — `.vtps.bkp` local/server policy, the private `editor` leaf, the listing filter.
- `tools/test/test_reserve.c` and `test_handoff.c` — the editor lane, target/sidecar claim, window slots, generation, invalidation, the queued-save flag, and the cancel commands.
- `tools/test/test_uistate.c` — editor states, entry points, rail, find/replace, dirty close, queued cancel, confirm routing, ACTIONS order/counts.
- `tools/test/test_app_thread.c` and `test_integration.c` — local open/edit/save/backup, power hold, window adoption, queued cancel.
- `tools/test/test_app_thread_xfer.c` — remote open/save, 5 MB gate, stale/overwrite, rename refusal, unconfirmed save, reconnect, temp cleanup, queued cancel.
- `tools/test/test_render_screens.c` and `test_render_workspace.c` — the editor screen, rail, line slices, states, preview key, ledger rows.

The runner branch for `test_integration` and `test_app_thread*` must include any new app/worker test file, or the editor app test is folded into `test_integration`. `check_worker_stack.py` `FIXED_CHAIN` gains the editor open/step/save/terminal names. `check_text_size.py --write-manifest` runs after `src/ui/texteditor.c` exists. `check_ui_semantics` runs after the DESIGN literals settle.

Hardware matrix rows, appended to `docs/VERIFICATION.md` and PENDING:

| Row | Passes when |
|---|---|
| M74 | Open, edit, insert, delete, save, and reopen a local text file from the preview and from ACTIONS |
| M75 | A `ur0:`/`tai` save writes `config.txt.vtps.bkp`; a failed backup refuses; the backup survives a failed save |
| M76 | `boot_config.txt`, a read-only mount, and a protected path refuse with their exact words |
| M77 | FIND/REPLACE with `MATCH CASE`, replace-next, replace-all, empty term, and no match |
| M78 | An overlong line stays on one line number, pans, refuses only its IME edit, and can be replaced or deleted; an empty buffer keeps one line |
| M79 | Either stick pans both axes; D-pad Left/Right pans; the workspace list still moves by the left stick |
| M80 | A 2,048-unit CJK/emoji line round-trips; a truncated result is refused; multiline IME adds lines |
| M81 | A known remote file over 5 MB refuses; an unknown size asks and stops at 5 MB |
| M82 | A remote save writes the local backup, uploads a temp, renames, and reports `SAVED` |
| M83 | A changed remote asks `OVERWRITE`; a refused rename deletes the temp; an unconfirmed save stays dirty; reconnect uses the captured site; a queued open or save cancels before its transfer, and an in-flight save refuses the cancel |
| M84 | A conflicting transfer gets `PATH BUSY`; the server answers 450; the server cannot read/list/delete/rename `.vtps.bkp` or the private leaf |
| M85 | The console stays awake while the editor is dirty or the IME is open, and releases when clean |
| M86 | Dirty close offers SAVE/DISCARD/CANCEL; a close with a save in flight is refused; REVERT asks and restores the last saved bytes |
| M87 | A 16 MB local file opens and saves; the free-heap reading before and after is recorded; the 16 MB cap survives or returns to planning |

---

## Definition of Done

- **Host:** `./tools/test/run.sh` passes, including the two new suites and every extended suite; `./tools/test/asan.sh` and `./tools/test/tsan.sh` pass for the document, checkpoint, lane, and worker paths.
- **Build:** `./build.sh` emits one uniquely named VPK, passes the asset, type-manifest, and worker-stack gates, and keeps the unstripped ELF.
- **Render:** `./tools/preview/run.sh` renders the editor states, the rail, the find/replace card, the dirty/refused/saving states, and no text outside the body.
- **Docs:** the design sheet, `DESIGN.md`, `ARCHITECTURE.md`, the new decisions after D128, `VERIFICATION.md` M74-M87, `THIRD_PARTY.md`, the three status blocks, the plan and feature indexes, and `PROJECTS.md` reflect the change; the docs gate passes.
- **Product boundary:** the Product Contract is unchanged except the recorded clarifications and the user-directed AE18 queued cancel; no R/A/F/AE ID was renumbered or weakened.
- **Safety:** no `[C]` claim escapes an adapter; `boot_config.txt` stays denied; the server cannot see the backup or the private leaf; the backup is restorable by a local rename.
- **Evidence:** every console row M74-M87 is PENDING until the post-editor console pass; `verified` is not claimed.
- **Cleanup:** no abandoned buffer, lane, or editor experiment remains in the diff; no dead code or unused test helper survives.

Per-unit completion:

| Unit | Done when |
|---|---|
| U1 | `test_textbuf` covers the byte-level round trip, edit, find/replace, checkpoint, limits, and overlong line; records the maximum line-list and checkpoint allocation and the 16 MB open result |
| U2 | `test_editplan`, `test_path`, and `test_server` cover the backup policy, private leaf, names, staleness, and atomic save |
| U3 | `test_input` and `test_ports` cover both sticks, 2,048 units, 6 KiB text, multiline, and truncation |
| U4 | `test_handoff`, `test_reserve`, `test_app_thread`, and `test_integration` cover the window lane, local job, claims, save, backup, queued-save flag, and cancel commands; records the worker's peak allocation for a 16 MB open/save and the free-heap reading |
| U5 | `test_app_thread_xfer` and `test_integration` cover remote open/save, stale, rename refusal, unconfirmed, reconnect, temp cleanup, and queued cancel |
| U6 | `test_uistate`, `test_render_screens`, and `test_render_workspace` cover the screen, rail, find/replace, queued cancel, confirms, ledger, and refusals |
| U7 | `test_app_thread` and `test_integration` cover the lane adoption, IME seed/result, power hold, save directions, and queued cancel |
| U8 | The docs gate, the design sheet, and the render sheet are complete and linked |


