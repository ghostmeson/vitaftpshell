---
title: Local Archive Extract and ZIP Creation - Plan
type: feat
date: 2026-12-03
topic: archive-extract-zip-create
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# Local Archive Extract and ZIP Creation - Plan

## Goal Capsule

- **Objective:** On the Vita, a user can unpack any archive the app can read and create a ZIP from a selection, without a PC.
- **Means:** A shared floating card shell for the preview, password, and confirm surfaces, then one local archive lane with extraction and creation jobs (KTD1, KTD2).
- **Product authority:** This plan owns the card shell redesign, local archive extraction, local ZIP creation, and ZIP password handling. Remote archive chaining, archive editing, other creation formats, and the liblzma/7z/XZ unlock are not active scope.
- **Delivery parts:** Part 1 is the card shell and surface redesign (R35-R37); Part 2 is the archive feature (R1-R34). Part 1 ships independently and Part 2 depends on its shell.
- **Execution profile:** Host suites, the preview renderer, the layering and docs guards, and one build gate; the console probes under D95 follow.
- **Stop conditions:** A failed AES write probe refuses password creation per R23 and a failed AES read probe narrows reading per the Risks section, while extraction and unprotected creation continue; a console probe that invalidates the lane refactor stops the archive part; a card geometry that DESIGN cannot settle stops the UI part; the worker stack gate refuses a build that exceeds the budget.
- **Who finishes:** `ce-work` executes the units in order; the main session runs the document review before implementation.

## Product Contract

**Product Contract preservation:** changed: the archive requirements as a group (R5-R7, R9-R20, R22, R25-R30, R32-R34); added R35-R37; the Outstanding Questions resolved into the Verification Contract. Intent preserved; the stream-format skip limit, the read-only refusals, the case-folded collisions, and the card shell are evidence-driven refinements, not scope reductions.

### Summary

Add local archive extraction and ZIP creation, and give every card-like surface one floating shell. A user unpacks next to the archive, compresses a selection into an optional AES-256 ZIP, and sees the preview, password, and confirm surfaces as one consistent window system.

### Problem Frame

The app can already look inside an archive, but that is where it stops. A user who pulls a homebrew ZIP from an FTP site still has to leave the app, or the console, to unpack it. A user who wants to hand a set of files to another machine, or back them up, has to find a PC to make the ZIP. Password-protected ZIPs are worse: the listing works, but every entry read fails as unreadable, with no way to supply the password.

The preview card has no title bar and covers the pane region exactly, so it reads as a panel rather than a window, and there is no visible cue that Circle leaves it. The new password and archive cards would each invent their own chrome. The existing confirm panels already look like small popups; the card sits beside them as a different species.

The preview card is intentionally read-only: the decode layer never writes, and the v1 plan recorded no archive extraction as a non-goal. That boundary made sense while the card was the only archive surface. It no longer matches the product: the app is a file manager, and an archive is a file a file manager should be able to produce and consume.

### Requirements

#### Extraction

- R1. In a local pane, `EXTRACT` in ACTIONS unpacks the whole archive at the cursor row into the derived destination. The row uses the cursor, never the marks; it refuses a non-archive with `NOT AN ARCHIVE`, a read-only volume with `READ ONLY`, and a `READING` pane.
- R2. Inside the card, `[□] EXTRACT` unpacks the focused entry; on a folder row it unpacks that folder's subtree. The card gains a third legend key on the archive root and subfolder listings, the entry render, and the listable `.vpk` package, and loses it on the empty archive, folder peek, refusal, failure, and unsafe rows; a remote archive card shows it and refuses with `DOWNLOAD FIRST`; Square stops marking while the card is open.
- R3. The destination is the archive's own folder plus a wrapper directory named from the archive's stem. `game.zip` becomes `game/`, `game.tar.gz` becomes `game/`, and a `.vpk` follows the same rule.
- R4. Every entry is written under the wrapper. When every entry shares one top-level directory, that directory is collapsed, so `game.zip` holding `game/…` yields `game/…`, not `game/game/…`. A single-file gzip, bzip2, or zstd stream writes the file itself, named from the archive's stem, with no wrapper.
- R5. An existing wrapper directory is merged; a file with the wrapper's name refuses with `NAME IN USE`. On the first entry that would replace an existing file, one prompt offers CANCEL (first), SKIP ALL, and OVERWRITE ALL; the answer covers the whole job, uses the settled five-row scrolling list, and names only the files that would be replaced. A duplicate path inside the archive counts as a replacement. A file/directory type mismatch is skipped and reported, never replaced; case-only collisions follow the console's case-folded name rule.
- R6. Cancel is observed between write chunks: the job aborts the entry being written, removes its temp, and keeps completed entries. A wrapper the job created is removed if nothing completed; an existing wrapper stays, and when the created wrapper is removed the skip report is written into the archive's own folder instead. The terminal reports `CANCELLED n OF m`, and a cancelled or partial job writes the skip report.
- R7. Unsafe or unsupported entries are skipped and reported where the format can resynchronise: traversal outside the wrapper, absolute paths, volume or drive prefixes, backslashes, NUL, symlinks, hardlinks, devices, a component over 255 bytes, a full path of 1,024 bytes or more, reserved sidecar names, a corrupt ZIP entry, and a case or type collision. A corrupt entry in a stream-compressed TAR (gz, bz2, zst) cannot resynchronise; the job stops with completed entries kept and names the reason. The report is `skipped.txt` in the wrapper, written on success, cancel, or partial failure, and it never replaces a file the job did not write; when R6 removes the created wrapper it is written into the archive's own folder, and a single-file gzip, bzip2, or zstd stream writes no report. The report keeps at most 1,000 rows and ends with a `N MORE SKIPPED` line for the remainder.
- R8. Extraction streams entry data to the filesystem port; the preview caps of 4 MiB per entry, 4096 entries, and 32 MiB of declared work do not apply.
- R9. Free space is preflighted against the sum of declared uncompressed sizes after the header scan and the collision answer, with a margin, plus the stat'd sizes of the existing files that will be replaced; a known shortfall refuses with `NOT ENOUGH SPACE`. Unknown sizes make the sum a lower bound and never a refusal. The job re-checks free space at entry boundaries and inside a long entry against its declared size; a write that returns `NO SPACE` is terminal: the current temp is removed and completed entries stay. The preflight is authoritative on `ux0:`; `ur0:` and `uma0:` report unknown and rely on the re-check.
- R10. The job occupies the local lane and the dock as `EXTRACT`/`EXTRACTED`, reports `n OF m` where both count files and directories the job attempted, and cancels from the dock.
- R11. The card closes when an extraction it started begins; the command carries the flat row index so the worker can reopen the archive, resolve the full stored path, and extract the selection.
- R12. The card's package line drops "extracts", so DESIGN's "The card never installs, extracts, or promotes either." becomes "The card never installs or promotes either." A `.vpk` extracts as a ZIP; a `.pkg` remains unlistable and unextractable.

#### ZIP creation

- R13. In a local pane, `COMPRESS TO ZIP` in ACTIONS is enabled when the pane has marks or the cursor is a file or folder. Marks count only when they are in the current pane folder; a mark from another folder refuses with `SAME FOLDER ONLY`. The volume row (the entry for a volume in the ALL DRIVES root), a `READING` pane, the ALL DRIVES root itself, `..`, and a read-only volume refuse it; a pane folder that sits at a volume root is allowed with marks and derives `ARCHIVE.zip` per R14. The row is not offered on a remote pane.
- R14. The target name is derived without a prompt. One file uses its stem plus `.zip`; one folder uses its whole name plus `.zip`; several marks use the pane folder's name plus `.zip`; a volume root uses `ARCHIVE.zip`.
- R15. The target never overwrites a selected source. When the derived target is one of the inputs, the job uses the existing copy-name rule. When the target would land inside a selected folder, the job refuses with `TARGET INSIDE SELECTION`.
- R16. An existing target asks CANCEL (first), REPLACE, or KEEP BOTH. KEEP BOTH uses the copy-name rule. REPLACE commits through the aside rule, so the old archive survives a failed or cancelled job; a target that is a directory refuses with `NAME IN USE`.
- R17. The archive stores each selected item under its own name, with folders recursive. Only regular files and directories are written; an empty folder gets a directory entry. An unreadable, unsupported, or `OTHER` entry, a short or long read against the stat size, or a file whose size changes during the job fails the whole job, names the entry, removes the temp, and leaves no archive; a same-size content change is not detected on the Vita, where stat reports no mtime.
- R18. The output is one deflated ZIP at the library default level with UTF-8 entry names and known sizes where the stat reports them. It is written to a sidecar temp and committed with the aside rename after the last entry and a successful close; a close failure removes the temp.
- R19. Cancel and failure remove the temp. A previously existing target stays untouched.
- R20. Free space is preflighted against the sum of selected regular-file sizes with a deflate-overhead margin; unknown sizes make the sum a lower bound. A read-only volume refuses before writing.
- R21. The job occupies the local lane and the dock as `COMPRESS`/`COMPRESSED`, reports `n OF m` and bytes, and cancels from the dock.
- R22. After the target is settled, a confirm asks `NO PASSWORD` (first) or `SET PASSWORD`. SET opens one password card with two masked fields, `PASSWORD` and `CONFIRM PASSWORD`, on the same screen; each field uses the system IME and the card keeps both values. Save validates them: one empty field shows `PASSWORD REQUIRED`; both empty is not accepted here, so `NO PASSWORD` is the only way to create an unprotected archive; a mismatch shows `PASSWORDS DO NOT MATCH`, keeps both values, and focuses the first field; Circle on the card returns to the password confirm. Passwords are at most 128 bytes in the IME's English mode, with no normalization.
- R23. A protected ZIP uses AES-256. The writer never falls back silently to ZipCrypto; if AES encryption is unavailable, the password choice refuses with `ENCRYPTION UNAVAILABLE`.
- R24. On success, the new archive's password enters the session password memory, so opening the archive does not prompt.

#### Passwords

- R25. An encrypted ZIP lists its names without a password. The first read or extract that needs one opens the masked prompt; Circle cancels, the card shows `PASSWORD REQUIRED`, and an extraction does not start. The password is held for the app session: local archives by canonical path, remote previews by site plus remote path, never written to disk or the log, and dropped at quit. Every copy the password touches — the card fields, the IME response and its event text, the consumed command slot, the job passphrase, and the remembered entry — is zeroed on clear, on a wrong password, and at quit.
- R26. A wrong password reopens the prompt with `WRONG PASSWORD` and an empty field, and clears the remembered entry. Extraction validates the password before the wrapper is created by reading the first encrypted entry to a discard buffer; a typo leaves no wrapper or partial tree.
- R27. Encrypted RAR and 7z, and any format this build cannot decrypt, refuse with `ENCRYPTED - UNSUPPORTED` and never open a password prompt.
- R28. A password remembered from creation or an earlier card or job is reused without prompting until the app quits.

#### Shared safety and verification

- R29. Extraction and creation share one local job lane and never run together. The job holds a read-tree claim on every source folder, which conflicts with a write anywhere inside it but not with another read, and a write claim on the target and its sidecars, so the FTP server cannot rewrite a source or the output mid-job while an unrelated path in the same folder stays free; the claim excludes the job's own writes.
- R30. Every write goes through the filesystem port and the canonical path policy. Archive entry names are screened component by component before any join; the final path must stay under the wrapper; `ur0:tai/boot_config.txt` stays denied for every role.
- R31. No new external library is added. 7z, XZ, and encrypted RAR or 7z keep their current unsupported outcomes.
- R32. Recognition widens to `.jar`, `.cbz`, `.epub`, and `.zipx` as ZIPs, plus ISO 9660 and LHA. `.iso` keeps its disc icon and gains an archive classification path (`CD001` at 32769, read through a second sector probe at 32768); `.lha` uses its `-lh` signature; `.pkg` stays out.
- R33. Archive jobs are excluded from the transfer-completion metric, like previews; they log a plain log event, not a transfer-done record.
- R34. Host suites cover the policy and UI state; console probes cover AES read, AES write, the IME mask, a 1,000-entry extraction, a 200 MB creation, a ZIP64 entry (a generated upload when no file that size exists), a case collision, a collision prompt, a mid-job cancel, and one ISO 9660 and one LHA extraction, before the feature is called verified.

#### Card shell and floating surfaces

- R35. The preview card, the new password card, and every CONFIRM prompt draw in one floating card shell: a title bar with that surface's title, a raised frame, an offset shadow, and an inset that leaves the workspace visible. Only the title and body differ; the confirm copy and choices stay unchanged.
- R36. The shell is one shared component. Preview, confirm, and password surfaces call it; none reimplements the frame, shadow, title bar, or inset.
- R37. The preview title bar shows `PREVIEW` at the left and the current Circle keycap and label at the right, while the band keeps the subject name and facts; a confirm title bar shows the confirm's title; the password title bar shows `PASSWORD` and the archive name.

### Key Decisions

- **Extraction is local and self-contained.** (session-settled: user-directed — chosen over remote download-and-extract and a folder picker: keeps the job on one volume and the network lane free.) Governs R1, R3, R13.
- **Two entry points split by scope.** (session-settled: user-directed — chosen over card-only and ACTIONS-only: whole-archive work belongs with transfers, single entries need the card.) Governs R1, R2.
- **Wrapper directory, with a single root collapsed.** (session-settled: user-directed — chosen over exact-path wrapping and an ask-each-time prompt: matches how homebrew archives are packed.) Governs R3, R4.
- **Merge with one collision answer.** (session-settled: user-directed — chosen over keep-both and stop-at-first: keeps the archive's layout and asks before any replacement.) Governs R5.
- **Cancel keeps completed entries.** (session-settled: user-directed — chosen over a rollback and a cancel confirm: a long extraction should not lose finished work.) Governs R6.
- **Passwords are lazy and session-scoped.** (session-settled: user-directed — chosen over eager prompting and card-lifetime memory: ZIP listings do not need a password, and reopening should not re-ask.) Governs R25-R28.
- **Format breadth stops at the linked library.** (session-settled: user-directed — chosen over vendoring liblzma and over keeping the current whitelist: adds ISO and LHA without a new dependency.) Governs R31, R32.
- **Creation derives its name.** (session-settled: user-directed — chosen over always prompting and prompting only for multiple marks: keeps the flow to the password question.) Governs R14-R16.
- **Square becomes EXTRACT inside the card.** (session-settled: user-directed — chosen over a card submenu: marking has no effect while the card follows the cursor.) Governs R2.
- **Creation is all-or-nothing.** Inferred from the need for a ZIP that honestly matches the selection: a partial archive is worse than a refusal. Governs R17, R19.
- **AES-256 only, no silent downgrade.** Inferred: a weak archive presented as protected is worse than a refusal. Governs R23.
- **The card closes when extraction starts.** Inferred: one reader at a time, and the dock is the job's surface. Governs R11.
- **The extraction non-goal is retired.** (session-settled: user-approved — chosen over keeping D15's exclusion: the request is an on-device file-manager capability, not a PC-first parity move.) Supersedes D15's extraction clause, the v1 plan's non-goal, and the preview plan's read-only clause; the new numbered decision also supersedes D116's Square-mark rule and card geometry, and D117 point 2's extraction cap scope.
- **The card shell is shared by every card-like surface.** (session-settled: user-directed — chosen over preview-only chrome: the UI should read as one system, with only titles changing.) Governs R35-R37.

<!-- ce-section: work-relationships -->
### How This Work Fits Together

This plan adds the write counterpart to the preview card's archive reader, and it gives that card, the new password card, and every confirm one shell. The preview plan remains the card's input authority, and D116-D120 remain the card's decisions except where this plan changes them.

- Part 1 depends on: the existing preview and confirm draw code and the settled DESIGN language.
- Part 2 depends on: Part 1's card shell for the password card, and the preview card for the entry-level extraction key.
- Shares: the local job lane, the dock, the conflict prompts, and the filesystem port with folder copy and move.
- Can proceed independently of: the liblzma/7z/XZ unlock, archive editing, and remote archive chaining.

### Key Flows

- F1. Extract the whole archive.
  - **Trigger:** a local archive row is the cursor, then ACTIONS → EXTRACT.
  - **Steps:** derive the wrapper, scan headers, preflight free space, ask the collision question once if needed, write entries through per-entry temps, write the skip report, publish the terminal.
  - **Outcome:** the wrapper holds the extracted tree, the destination pane reloads, and the dock reports `EXTRACTED n OF m`.
  - **Covers:** R1, R3-R10, R12.
- F2. Extract one entry or folder from the card.
  - **Trigger:** `[□] EXTRACT` on a card archive row.
  - **Steps:** close the card, carry the archive path and the flat row index, reopen and re-list the archive, run the same job with the selected entry or subtree as its source, keep the wrapper and collision rules.
  - **Outcome:** only the selected subtree lands under the wrapper, and the destination pane reloads.
  - **Covers:** R2-R10.
- F3. Compress a selection to a new ZIP.
  - **Trigger:** marks or a file/folder cursor in a local pane, then ACTIONS → COMPRESS TO ZIP.
  - **Steps:** derive the name, avoid a source collision or pick a copy name, ask CANCEL / REPLACE / KEEP BOTH when the target exists, ask NO PASSWORD / SET PASSWORD, collect and confirm a password on the two-field card when set, write the temp ZIP, commit it with the aside rule, remember the password, publish the terminal.
  - **Outcome:** one ZIP sits next to the selection, the pane reloads, and the dock reports `COMPRESSED n OF m`.
  - **Covers:** R13-R24.
- F4. Supply a password for an encrypted ZIP.
  - **Trigger:** a read or extract needs a password and the session has none for that archive.
  - **Steps:** open the masked prompt, validate the password, reopen with `WRONG PASSWORD` on failure, remember it on success, stop on Circle.
  - **Outcome:** the entry renders or the job starts, with no disk or log trace of the password.
  - **Covers:** R25-R28.

```mermaid
flowchart TB
  A[COMPRESS TO ZIP] --> B{Target exists?}
  B -->|yes| C[CANCEL / REPLACE / KEEP BOTH]
  B -->|no| D{Password?}
  C --> D
  D -->|NO PASSWORD| J[Job starts]
  D -->|SET PASSWORD| E[Two-field password card]
  E -->|mismatch| E
  E -->|match| J
```

### Acceptance Examples

- AE1. Covers R4. Given `game.zip` contains `game/readme.txt` and `game/data.bin`, when extract-all runs, then the destination is `game/readme.txt` and `game/data.bin`, not `game/game/…`.
- AE2. Covers R5. Given `game/readme.txt` already exists, when extraction reaches it, then one prompt appears; SKIP ALL leaves the old file, OVERWRITE ALL replaces it, and CANCEL leaves only entries already written.
- AE3. Covers R6. Given 340 entries, when the user cancels at entry 12, then 11 entries stay, the 12th temp is removed, and the dock says `CANCELLED 12 OF 340`.
- AE4. Covers R7. Given an entry named `../../ur0:tai/boot_config.txt`, when extraction runs, then it is skipped, `skipped.txt` names it, and the job completes.
- AE5. Covers R25, R26. Given an AES ZIP with no remembered password, when the user opens an entry, then the masked prompt appears; a wrong password reopens it with `WRONG PASSWORD`; a correct one renders the entry and is remembered for the session.
- AE6. Covers R27. Given an encrypted RAR or 7z, when the card opens it, then `ENCRYPTED - UNSUPPORTED` appears and no password prompt opens.
- AE7. Covers R14. Given three marked files in `ux0:data/games`, when COMPRESS TO ZIP runs, then `ux0:data/games/games.zip` appears and contains the three files at its root.
- AE8. Covers R15. Given `game.zip` is the selected file, when compression starts, then the output is `game copy.zip`, never `game.zip`.
- AE9. Covers R22-R24. Given SET PASSWORD, when the two fields match, then the ZIP is AES-256 and stays openable by the app without a prompt in the same session; a mismatch keeps both values and focuses the first field.
- AE10. Covers R19. Given a creation job, when it is cancelled or an entry fails, then the temp is gone, no new ZIP appears, and an existing target is unchanged.
- AE11. Covers R12, R32. Given `game.vpk`, when EXTRACT runs, then it unpacks as a ZIP; given `game.pkg`, then the card still says its contents cannot be listed and no extraction is offered.
- AE12. Covers R31. Given a typical LZMA 7z or an XZ file, when the card opens it, then it reports the unsupported compression and does not crash or show an empty listing.
- AE13. Covers R1, R13. Given a remote pane, when ACTIONS opens, then neither EXTRACT nor COMPRESS TO ZIP is offered.
- AE14. Covers R3, R7. Given `empty.zip`, when EXTRACT runs, then `EMPTY ARCHIVE` appears and no wrapper is created.
- AE15. Covers R35-R37. Given the preview on `game.zip` and a DELETE confirm, both draw in the same frame, shadow, title bar, and inset; the preview title reads `PREVIEW` with the close keycap and the band names `game.zip`, the confirm title reads `DELETE`, and the confirm's copy and choices are unchanged.

### Success Criteria

- Part 1: every preview and confirm state draws in the shared shell; the host render traces cover the shell at both rects; one console visual pass; no confirm copy or choice changes.
- Part 2: the host suite proves the wrapper and collapse, the skip and collision policies, the creation naming and source guard, the password classification and session memory, the per-entry temp commit, cancel cleanup, the free-space refusal, and the widened recognition.
- The layering guard passes; only `src/decode/` touches codec headers; no new external library is linked.
- The console pass proves AES ZIP read, AES ZIP write, the IME mask, a 1,000-entry extraction, a 200 MB creation, a ZIP64 entry (a generated upload when no file that size exists), a case collision, the collision prompt, a mid-job cancel, and one ISO 9660 and one LHA extraction; the two existing `[C]` `read_at` probes are re-run.
- Archive jobs leave the transfer-completion metric unchanged (D33).
- A failed job leaves no half-written ZIP and no partial entry that looks complete.

### Scope Boundaries

Deferred for later:

- Remote archive download-and-extract, and extraction into a remote pane.
- liblzma and the 7z, XZ, and ZIP-LZMA unlock.
- Encrypted RAR and encrypted 7z.
- ZIP creation options beyond deflate and AES-256: levels, ZipCrypto, comments, and split volumes.
- Other creation formats such as TAR and 7z.
- Editing inside archives: add, delete, and rename.
- Multi-volume and split archives.
- Opening an archive nested inside another archive.
- Batch extraction of several marked archives.
- mtime, permission, and owner preservation.
- `.Z`, CPIO, AR, XAR, and RPM recognition.

Outside this product's identity:

- A PC-first sidecar or desktop-client port.
- A kernel plugin or background daemon.
- `.pkg` installation or extraction.
- A VitaShell parity race; this adds an archive capability, not a feature list.
- A theme system or alternate HUD; the shell uses the existing theme and type roles.

### Dependencies / Assumptions

- VitaSDK 2026.08 links libarchive 3.8.9. It reads ZIP (store, deflate, bzip2, zstd, PPMd), RAR4 and RAR5, TAR and compressed TAR, CAB (store, MSZIP, LZX), ISO 9660 with Rock Ridge, Joliet, and zisofs, LHA, CPIO, AR, and XAR. The library also reads CPIO, AR, and XAR, but this plan recognises only the ZIP family, ISO 9660, and LHA. It has no LZMA backend and no RAR or 7z decryption.
- The ZIP reader carries the built-in AES-CTR and PBKDF2-SHA1 cryptor; the ZIP writer accepts `aes128` and `aes256`; `arc4random_buf` exists in libc and is backed by `sceKernelGetRandomNumber`. Both AES paths need console probes.
- Host libarchive is 3.8.11 with CommonCrypto. Host fixture tools include `7zz`, `zip -P`, `bsdtar`, and `unrar`.
- The preview caps are preview-only: 4 MiB per entry, 2000 card rows, 4096 reader entries, 32 MiB of declared work, a 5 MB remote gate, and a 255-byte entry-name field. Extraction must stream full stored paths and must not reuse the preview listing.
- The filesystem port exposes list, stat, open, read, read_at, write, sync, close, mkdir, rmdir, rename, remove, and free space, with no utime or chmod. Names are 256 bytes per entry and paths 1024 bytes. The Vita adapter reports no mtime, so a creation job can detect a file whose size changes during the job, not a same-size content change.
- One local job lane exists, and the reservation table already guards server writes. The lane is currently `FsOpRun`-specific; this plan makes it an explicit arbiter.
- The report module writes `skipped.txt` into the local folder captured at job start, reuses an unowned base name, and currently requires an `XferPlan`; this plan adds a row-writer entry point that treats every existing report and its sidecars as taken and caps the rows.
- The IME port has a masked password mode and opens one dialog at a time; the two-field card therefore uses two sequential IME calls on one app-drawn screen.
- The UI has two local views and one remote view. ACTIONS is the transfer surface, and the card owns its keys.
- The fake filesystem caps file content at 16 KiB and nodes at 2,200; large extraction and creation jobs are console probes, not host fixtures.

### Outstanding Questions

None block implementation. The console probes and the DESIGN-settled card geometry are verification gates named in the Verification Contract and the unit dependencies.

### Sources / Research

- `src/decode/archive.c` and `src/decode/archive.h` — the read-only libarchive bridge, its caps, and its reason strings.
- `src/core/previewfmt.c` and `src/core/fileicon.c` — the extension whitelist and the name-plus-signature rule.
- `src/app/worker.c` — preview archive browsing, the local lane, the folder job, reservations, and the report call.
- `src/core/fsop_plan.c` and `src/core/fsop_run.c` — the fixed 2,048-step plan, the 256 KiB arena, the rollback, and the copy temp pattern.
- `src/core/report.c` and `src/core/report.h` — the `skipped.txt` format, the free-name rule, and the aside commit.
- `src/core/reserve.c` and `src/core/reserve.h` — the lane/lane conflict rules and the tree kind.
- `src/core/path.c` and `src/core/path.h` — canonicalization, `path_join`'s `:`/`..` behavior, protected paths, and sidecar names.
- `src/core/uiact.h`, `src/core/uistate.h`, `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/preview.c`, `src/ui/dock.c`, and `src/app/app.c` — ACTIONS, confirm kinds, card keys, legend, dock words, and direction routing.
- `src/gfx/layout.h`, `src/gfx/theme.h`, `src/ui/parts.c` — surfaces, colors, and the panel frame the shell replaces.
- `src/platform/fs.h`, `src/platform/ime.h`, and `src/platform/psp2_ime.c` — the filesystem and text-entry contracts.
- `docs/DECISIONS.md` D15, D87, D116-D121; `docs/DESIGN.md` PREVIEW, CONFIRM, ACTIONS, TEXT ENTRY; `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` K7 and R10.
- VitaSDK evidence from the workspace `vitasdk/arm-vita-eabi/lib/libarchive.a` 3.8.9: no `lzma_*` symbols; the ZIP reader references `__archive_cryptor` and `__archive_hmac` with `aes_ctr_init` and `pbkdf2_sha1`; the ZIP writer accepts `aes128` and `aes256`; the RAR5 reader reports "Encryption is not supported"; the 7z reader references no cryptor; `arc4random_buf` in libc uses `sceKernelGetRandomNumber`.
- Host tools `7zz`, `zip -P`, `bsdtar`, and `unrar` for encrypted ZIP, 7z, ISO, and RAR fixtures.
- `tools/check_worker_stack.py`, `tools/test/run.sh`, `tools/check_docs.py`, `tools/test/check_text_size.py`, `tools/fake/fake_fs.c` — the gates and limits the units must satisfy.

## Planning Contract

### Key Technical Decisions

- KTD1. **One shared floating card shell, drawn in 2D.** The shell draws the offset shadow, the raised frame, the title bar, the hairline, and the inset, and returns the body rect; the preview, confirm, and password surfaces draw their own bodies. The title bar is chrome in the stencil face and the subject/value is PVF 18 per D121, and the shell takes a title role so a confirm keeps its EMPHASIS 3.0 step while PREVIEW and PASSWORD use TITLE 2.0. The shadow is a solid offset rectangle with named theme constants for offset, colour, and alpha, bounded inside the card's safe area. The preview and confirm rects, the title-bar height, the inset, the body rows, and the title and subject baselines settle in `docs/DESIGN.md` as one numbered decision before the first draw call. Governs R35-R37.
- KTD2. **A heap-owned streaming archive job, not an `FsOpPlan`.** `FsOpPlan` is a fixed 2,048-step, 256 KiB table with rollback-on-cancel and a file-to-file copy step; extraction is dynamic, keeps completed entries, and can exceed the table. `ArchiveJob` is heap-owned beside `FolderJob` and `Preview`, with stages `OPEN → SCAN → PROMPT → WRITE → REPORT → TERMINAL`, one terminal function, and a pump called from `worker_step` before the queue. The scan's read callback checks a cancel flag the main thread sets and aborts, and each pump does a bounded amount of work. Governs R1-R24, R29.
- KTD3. **A streaming decode read contract and a separate ZIP write contract.** `archive.h` grows a forward iterator with the untruncated stored path, type, declared size, encrypted flag, and a chunk read; a new `archive_write.c` grows a writer with a plain-C sink, deflate, UTF-8 names, known sizes, and an optional AES-256 passphrase. `src/decode/` remains the only codec consumer; the core and worker see plain C types. Governs R7-R9, R17-R18, R25-R27.
- KTD4. **Path containment is a core sanitizer that screens every component before any join.** `path_join` treats `:` as absolute and clamps `..` at the volume root, so the job rejects a leading `/`, a drive or volume token, `\`, NUL, empty/`.`/`..` segments, components over 255 bytes, full paths of 1,024 bytes or more, and reserved sidecar names before joining; the final path must stay under the wrapper and then pass `path_check_write` on the target. Governs R7, R30.
- KTD5. **Every extracted file writes through a temp and an aside rename.** The old file survives until the new entry is complete; a cancel or short read removes the temp and keeps the destination. The job uses the existing `PATH_SIDECAR_TEMP`/`PATH_SIDECAR_ASIDE` sequence, and the entry's overwrite decision is applied only at commit. Governs R5, R6, R19.
- KTD6. **Password support is a reader passphrase, an encrypted-entry classification, and a worker-owned session memory.** `archive_read_add_passphrase` is set before each fresh stream; `archive_read_has_encrypted_entries` and the format capabilities separate "needs a password" from "cannot decrypt"; the classifier maps libarchive's wording in one file to `ARCHIVE_PASSWORD_REQUIRED`, `_WRONG`, and `_UNSUPPORTED`. Extraction validates the passphrase by reading the first encrypted entry to a discard buffer before the wrapper exists. The worker keys local archives by canonical path and remote previews by site plus remote path, clears on a wrong password, and never logs the value. Governs R25-R28.
- KTD7. **The local lane becomes an explicit arbiter.** One `LocalJobKind` plus an owner pointer replaces the hard-coded `local_run`/`busy_plan` checks in the busy gate, cancel routing, worker tick wait, changed-dir reload, reservation release, dock cancel, and metric exclusion. `reserve_claim_tree` claims the wrapper/output tree while excluding the caller's own lane; source folders take read-tree claims and the target plus its sidecars take a write claim. `LocalJobKind` distinguishes a running job from a plan waiting on a reservation, so the busy gate and cancel treat both as occupied while only a running job zeroes the network wait. New `XFER_DIR_LOCAL_EXTRACT`/`COMPRESS` values sit inside the local range, and the archive job logs `LOGEV_LOG`, not a transfer-done record. Governs R29, R33.
- KTD8. **The card extraction command carries the selected row's flat archive index.** `preview_close` tears down the worker's level map, so the command carries the archive path, the flat row index, the depth, and the pane; the worker reopens the archive, re-lists to resolve the full stored path, and extracts by prefix. The card closes before the job starts. A remote card refuses with `DOWNLOAD FIRST`. Governs R2, R11.
- KTD9. **The two-field password card is its own screen with two IME-backed masked fields.** `UI_SCREEN_PASSWORD` and a `UiPassword` state hold two 128-byte values, the active field, and an error; `UI_CMD_OPEN_IME` carries the field id; `UI_EVT_IME_RESULT` routes by screen and field; Circle keeps the field value and returns to the password confirm. The same screen serves a one-field read mode for an encrypted archive: `PASSWORD REQUIRED` and `WRONG PASSWORD` on the card, Circle returning to the preview or extraction origin. The card uses KTD1's shell, the stencil chrome labels, and PVF 18 values per D121. Governs R22, R25, R37.
- KTD10. **Creation writes one deflated ZIP through the decode writer into a sidecar temp, then commits with the aside rule.** `zip:compression=deflate`, UTF-8 names, known sizes where available, and `zip:encryption=aes256` only when a password is set; the passphrase call is skipped for no password; an AES option failure refuses the job. A close failure removes the temp; REPLACE swaps in only at commit. No silent ZipCrypto. Governs R18, R22-R23.
- KTD11. **The collapse and free-space scan is a header-only first pass.** The scan keeps one top-level component, a single-root flag, the declared-size sum, the encrypted flag, and a capped heap index of stored paths (a hash per path with the live path kept for verification) so an in-archive duplicate is known before the write pass; the index is sized in the job and overflow skips and reports the excess. ZIP skips headers cheaply; tar.gz, tar.bz2, and tar.zst inflate the whole stream in the scan and again in the write pass, so the plan budgets two passes and the large console probe uses a format that does not pay twice. The read callback checks the cancel flag, so a scan is cancellable without a second thread. Governs R4, R8, R9.
- KTD12. **The report module gains a row-writer entry point; `skipped.txt` is never overwritten.** The extraction report is a `(path, reason)` row list, not an `XferPlan`; it shares the escaping, free-name search, temp/aside commit, and a 1,000-row cap with an `N MORE SKIPPED` tail, treats every existing `skipped.txt` and its sidecars as taken, and writes on success, cancel, or partial failure. Governs R7.
- KTD13. **Recognition widening is an icon-table plus classifier change; ISO keeps its disc icon.** `.jar`, `.cbz`, `.epub`, and `.zipx` join the archive table and the ZIP signature; `.iso` keeps `FILE_ICON_DISC` but gets an archive-candidate branch that checks `CD001` at 32769 through a second 4,096-byte sector read at 32768; `.lha` gets a `-lh` check at offset 2; `.pkg` stays out. Governs R32.

### High-Level Technical Design

The two delivery parts and the job shape:

```mermaid
flowchart TB
  subgraph P1[Part 1 - card shell]
    Shell[Shared card shell]
    Shell --> Preview[Preview card]
    Shell --> Confirm[Confirm prompts]
  end
  subgraph P2[Part 2 - archive]
    Reader[Decode streaming reader] --> Extract[Extraction job]
    Writer[Decode ZIP writer] --> Create[Creation job]
    Policy[Core archive policy] --> Extract
    Policy --> Create
    Lane[Local lane arbiter] --> Extract
    Lane --> Create
    Shell --> Password[Password card]
    Password --> Extract
    Password --> Create
  end
```

The archive job state machine:

```mermaid
stateDiagram-v2
  [*] --> Scan
  Scan --> Prompt: collision or password
  Scan --> Write: clear
  Prompt --> Write: answered
  Prompt --> Terminal: cancelled
  Write --> Report
  Report --> Terminal
  Terminal --> [*]
```

The card shell composes the title bar, the band or body, the frame, the shadow, and the inset; the preview and the confirm pass their own title and body, and the password card passes its two fields. The shell has no state of its own.

### Phased Delivery

**Part 1 — card shell and surface redesign (R35-R37).** U1-U3. It ships independently: no archive behavior changes, and the preview and every confirm draw in one floating shell. The gate is the host render traces for every card state plus one console visual pass. Part 1 lands before any archive unit that draws a card.

**Part 2 — archive extraction and ZIP creation (R1-R34).** U4-U12. It depends on Part 1 for the password card and the preview's third key. The gate is the archive host suites and the console probes. Part 2 may start on the decode and core units while Part 1 is in review; the UI units wait for the shell.

### Assumptions

- The VitaSDK libarchive 3.8.9 linking facts in the Dependencies section hold; the console probes confirm AES read and write.
- The host fake filesystem's 16 KiB and 2,200-node caps mean large jobs are console-only; host tests use small but representative archives.
- Free space is authoritative only on `ux0:`; `ur0:` and `uma0:` rely on the per-entry re-check.
- The console folds file names case-insensitively; the collision keys fold case.
- The exact card geometry and title-bar height are settled in DESIGN before U1's first draw call.
- The two-part delivery is the user's chosen sequencing; Part 2's decode and core units are independent of Part 1.

### Risks & Dependencies

- **AES on the Vita.** The built-in cryptor is present in the library, but only a console probe proves read and write. A failed write probe refuses password creation per R23; a failed read probe narrows reading to ZipCrypto with a visible label.
- **Two-pass stream cost.** A large tar.gz pays two decompressions. The plan accepts the cost rather than weaken the collapse rule, and the large console probe uses a ZIP.
- **Lane refactor blast radius.** The local lane's busy gate, cancel, tick, reload, reservations, dock, and metric are all touched. U7 keeps `FsOpRun` behavior under the existing tests.
- **Path traversal and case folding.** `path_join` is unsafe for untrusted names. U6's sanitizer and its host cases are the guard, and the per-entry temp prevents a half-written overwrite.
- **Zip bombs and a full card.** The declared-size preflight is honest only for honest archives; the per-entry re-check and `FS_NO_SPACE` terminal are the bound. A total ceiling is not added because it would refuse legitimate large archives.
- **Card shell regression.** Every confirm changes chrome. U3 enumerates every confirm state and the render traces, and no copy or choice changes.
- **Host/Vita libarchive difference.** The host uses CommonCrypto; the Vita uses the built-in cryptor. AES fixtures prove the API on the host; the console probe proves the Vita.
- **Stack budget.** The new pump and writer frames are added to `tools/check_worker_stack.py`'s fixed chain; bulk buffers live in the heap job.

### Alternatives Considered

- **Reuse `FsOpPlan`/`FsOpRun`.** Rejected: the fixed 2,048-step table, the 256 KiB arena, the rollback-on-cancel, and the file-to-file copy step cannot express a dynamic stream that keeps completed entries.
- **Reuse the existing `xfer_report_write`.** Rejected: it requires an `XferPlan` and a transfer header, and it replaces an existing `skipped.txt`; a row-writer entry point is smaller and safer.
- **Two sequential IME prompts instead of one card.** Rejected by the user's direction; the card keeps both fields visible and lets a mismatch focus the first field.
- **Preview-only shell.** Rejected by the user's direction; one shell for preview, password, and confirm keeps the UI consistent.
- **Single-pass collapse with a rename after the write.** Rejected: it cannot know the single root before writing, and it would rename a wrapper after the fact when the first entry's root differs.
- **Extend `FolderJob`.** Rejected: the folder job is a scan/copy/verify/delete pipeline for a known tree; the archive job's stages, prompts, and per-entry temp are different enough that a shared state machine would obscure both.

### System-Wide Impact

- The decode layer gains a write path and a streaming read path; `docs/ARCHITECTURE.md` and `docs/THIRD_PARTY.md` change from "archive listing and entry reads" to "archive reads and ZIP writes".
- The worker's local lane becomes an arbiter; every local job and the dock cancel route through it.
- The UI's preview and every confirm adopt the card shell; the DESIGN PREVIEW, CONFIRM, ACTIONS, and a new PASSWORD/CARD section change, and the render tests follow.
- The console matrix gains a card-shell visual row and archive rows for AES, the IME mask, the large jobs, the collisions, and the cancel.
- No new library; the VPK size is unchanged apart from code.
- The new numbered decision records the supersessions: D15's extraction clause, the v1 plan's non-goal, K7, D116 point 4 (Square marks), D117 point 2's extraction cap scope, and D116's card geometry.

## Implementation Units

Unit index:

| Unit | Title | Primary files | Depends on |
|---|---|---|---|
| U1 | Shared floating card shell | `src/ui/card.c`, `src/gfx/layout.c`, `docs/DESIGN.md` | — |
| U2 | Preview card retrofit | `src/ui/preview.c`, `src/gfx/layout.c` | U1 |
| U3 | Confirm prompt retrofit | `src/ui/confirm.c`, `src/gfx/layout.c` | U1 |
| U4 | Decode streaming reader and password classification | `src/decode/archive.c`, `src/decode/archive.h` | — |
| U5 | Decode ZIP writer and AES | `src/decode/archive_write.c`, `src/decode/archive_write.h` | — |
| U6 | Core archive policy and recognition | `src/core/archive_plan.c`, `src/core/fileicon.c`, `src/core/previewfmt.c` | — |
| U7 | Local lane arbiter and reservation tree claim | `src/app/worker.c`, `src/core/reserve.c`, `src/core/xfer.h` | — |
| U8 | Extraction job | `src/app/worker.c`, `src/core/archive_plan.c`, `src/core/report.c` | U4, U6, U7 |
| U9 | Creation job | `src/app/worker.c`, `src/core/archive_plan.c`, `src/decode/archive_write.c` | U5, U6, U7 |
| U10 | ACTIONS, card key, dock, and confirm wiring | `src/core/uiact.h`, `src/core/uistate.c`, `src/ui/actions.c`, `src/ui/dock.c`, `src/ui/preview.c` | U1, U8, U9 |
| U11 | Password card and IME routing | `src/core/uistate.c`, `src/ui/password.c`, `src/app/app.c` | U1, U8, U9 |
| U12 | Verification, docs, and console probes | `tools/test/run.sh`, `tools/check_worker_stack.py`, `docs/DECISIONS.md`, `docs/VERIFICATION.md` | all |

**Part 1 — card shell and surface redesign.**

### U1. Shared floating card shell

- **Goal:** One draw component produces the title bar, raised frame, offset shadow, inset, and body rect for every card-like surface.
- **Requirements:** R35-R37.
- **Dependencies:** None.
- **Files:** `src/ui/card.c`, `src/ui/card.h`, `src/gfx/layout.c`, `src/gfx/layout.h`, `src/gfx/theme.h`, `src/ui/parts.c`, `src/ui/parts.h`, `tools/test/test_gfx.c`, `tools/test/test_render_screens.c`, `tools/preview/preview.c`, `docs/DESIGN.md`.
- **Approach:** Add a shell draw call that takes the card rect, the title, a title role, an optional right keycap/label, and draws the shadow, frame, title bar, and hairline; it returns the body rect. The title bar is chrome in the stencil face and the subject/value is PVF 18 per D121; the role keeps a confirm at EMPHASIS 3.0 while `PREVIEW` and `PASSWORD` use TITLE 2.0. The shadow is a solid offset rectangle with named theme constants for offset, colour, and alpha, bounded inside the card's safe area. Settle the preview and confirm rects, the title-bar height, the inset, the body rows, and the title and subject baselines in DESIGN as one numbered decision before the first draw call. The shell holds no state.
- **Patterns to follow:** `ui_panel_frame` and the theme colors in `src/ui/parts.c`; the existing layout surface table; the render trace pattern in `test_render_screens.c`.
- **Test scenarios:**
  - The preview rect draws a shadow, frame, title bar, and body inside the frame; no pixel lands outside the card's safe area, and `test_gfx` asserts the shadow's offset and bounds.
  - A short title and a long subject name fit; an over-long title truncates without crossing the frame.
  - The optional right keycap appears only when supplied and stays inside the title bar.
  - The confirm rect draws the same chrome at a different size, and its title keeps the EMPHASIS 3.0 step while `PREVIEW` and `PASSWORD` draw TITLE 2.0.
  - `test_gfx` proves the shadow and frame primitives; the render trace renders the shell at both rects.
- **Verification:** The host render traces and `test_gfx` pass; DESIGN carries the geometry.
- **Execution note:** Settle the geometry in DESIGN before the first draw call; the render trace is the first proof.

### U2. Preview card retrofit

- **Goal:** The preview card uses the shell and shows a title bar with `PREVIEW` and the `[O] CLOSE` or `[O] BACK` keycap, the existing band (which keeps the subject) and body below.
- **Requirements:** R35, R37.
- **Dependencies:** U1.
- **Files:** `src/ui/preview.c`, `src/ui/preview.h`, `src/gfx/layout.c`, `src/app/worker.c`, `tools/test/test_render_screens.c`, `tools/test/test_uistate.c`, `tools/preview/preview.c`, `docs/DESIGN.md`.
- **Approach:** Pass the current Circle label and the title role to the shell; move the band below the title bar, keeping the subject, facts, and rules in the band; recompute the body rect, the visible line count, and the scroll geometry. Expose the shell's body rect so the worker's text wrap and image fit use it rather than the full card region. Keep the existing card keys and the two-slot legend, dropping the Circle entry while the card is open because the title bar carries it; the third key is U10.
- **Patterns to follow:** The current `band_draw`/`body_rect`/`legend_spec` split in `src/ui/preview.c`; the `UiPreview` subject fields.
- **Test scenarios:**
  - The root card shows `PREVIEW` and `[O] CLOSE` in the title bar, the subject name in the band, and exactly one Circle cue.
  - An archive subfolder shows `[O] BACK` and the breadcrumb.
  - A long subject name truncates in the band.
  - The body's text line count and scroll match the new inset, and a wrapped text line and a fitted image stay inside the body rect.
  - The card's existing d-pad, stick, Cross, Triangle, Start, and Select behavior is unchanged.
- **Verification:** Render traces for every preview state pass; the console visual shows the title bar and inset.

### U3. Confirm prompt retrofit

- **Goal:** Every CONFIRM prompt draws in the shell with its own title; the copy, items, and choices are unchanged.
- **Requirements:** R35-R37.
- **Dependencies:** U1.
- **Files:** `src/ui/confirm.c`, `src/ui/confirm.h`, `src/gfx/layout.c`, `tools/test/test_render_screens.c`, `tools/preview/preview.c`, `docs/DESIGN.md`.
- **Approach:** Pass the confirm's title and its EMPHASIS 3.0 role to the shell; move the body below the title bar; shift the item and choice rows; keep the three-choice limit, the install refusal's single choice, and the warning copy. The shell's title bar has no right keycap for a confirm.
- **Patterns to follow:** The existing `confirm_draw` state table and `open_confirm` titles; the render traces in `test_render_screens.c`.
- **Test scenarios:**
  - The delete, conflict, preview-size, install-refusal, path-busy, move, stop-server, discard, delete-site, duplicate, cancel-lanes, and cancel-transfer confirms each draw the shell with their title.
  - The choices and item rows are unchanged in content and order.
  - A long title and a long context label truncate inside the title bar, and the title keeps its 3.0 step.
  - The single-choice install refusal and the three-choice conflict prompt keep their geometry.
- **Verification:** Render traces for every confirm state pass; the console visual shows one confirm beside the preview.

**Part 2 — archive extraction and ZIP creation.**

### U4. Decode streaming reader and password classification

- **Goal:** A forward archive iterator returns untruncated stored paths, entry types, declared sizes, and the encrypted flag; a passphrase can be supplied; failures distinguish a needed or wrong password from corrupt or unsupported data.
- **Requirements:** R7-R9, R25-R27.
- **Dependencies:** None.
- **Files:** `src/decode/archive.c`, `src/decode/archive.h`, `tools/test/test_decode.c`, `tools/test/fixtures/make_archives.py`, `tools/test/fixtures/single-root.zip`, `tools/test/fixtures/flat.zip`, `tools/test/fixtures/trav.zip`, `tools/test/fixtures/aes256.zip`, `tools/test/fixtures/zipcrypto.zip`.
- **Approach:** Add a scan contract with a full `PATH_MAX_LEN` stored path, a file/dir/link/other type, declared size and `size_known`, and an encrypted flag; add a chunk read and a passphrase on each fresh stream. Use `archive_read_has_encrypted_entries` and the format capabilities to classify encrypted RAR/7z as unsupported and a ZIP as needing a password. Map libarchive's wording in this file only. Do not reuse `archive_list` or `archive_read_entry` for the job.
- **Patterns to follow:** The existing `ArchiveIo` callback bridge, the `fail`/reason discipline, and the `reader_begin` fresh-stream rule.
- **Test scenarios:**
  - A ZIP with a 300-byte component reports the full path, not a 255-byte truncation.
  - A single-root archive sets the single-root flag; a flat archive does not.
  - The scan reports the declared-size sum, zero-byte entries, and directory-only archives.
  - An AES-256 ZIP with the right passphrase reads; the wrong passphrase returns the wrong-password result; no passphrase returns the needed-password result.
  - An encrypted RAR or 7z returns the unsupported-encryption result.
  - A corrupt ZIP entry is skippable; a corrupt tar.gz entry is terminal after the completed entries.
  - A ZIP64 entry and an ISO/LHA fixture list with the expected types and sizes.
  - An empty passphrase is never passed to libarchive.
- **Verification:** The host decode suite passes; the console AES read probe.

### U5. Decode ZIP writer and AES

- **Goal:** A plain-C writer produces one deflated UTF-8 ZIP through a caller sink, with known sizes and an optional AES-256 passphrase.
- **Requirements:** R18, R22-R23.
- **Dependencies:** None.
- **Files:** `src/decode/archive_write.c`, `src/decode/archive_write.h`, `tools/test/test_decode.c`, `tools/test/fixtures/make_archives.py`.
- **Approach:** Add an `ArchiveWriter` over a sink callback with open, entry begin/write/end, and close. Set the ZIP format, `zip:compression=deflate`, UTF-8 pathnames, and known sizes; when a password is set, add the passphrase and `zip:encryption=aes256`, check the option return, and refuse on failure. Skip the passphrase call for no password. A close failure invalidates the output. A console spike proving AES write and read runs before U11; if the cryptor fails, R22-R24 drop before the password card is built.
- **Patterns to follow:** The reader's plain-C callback style and the existing `fail`/reason discipline; the `archive_write_set_format_zip` option names from the VitaSDK header.
- **Test scenarios:**
  - A two-file ZIP with a folder round-trips through the reader with the expected names and bytes.
  - An AES-256 ZIP round-trips with the right password and fails with the wrong one.
  - No password writes a readable unprotected ZIP and never calls the passphrase setter.
  - A known size avoids Zip64; an unknown size round-trips, and a synthetic declared size over 4 GiB writes a Zip64 entry.
  - A UTF-8 name round-trips.
  - A sink failure or a close failure returns an error and does not report success.
- **Verification:** The host decode suite passes; the early console AES spike and the console AES write probe.

### U6. Core archive policy and recognition

- **Goal:** Pure-C policy screens stored paths, derives wrapper and creation names, summarises the scan, builds skip and report rows, and widens recognition.
- **Requirements:** R3-R5, R7, R14-R17, R32.
- **Dependencies:** None.
- **Files:** `src/core/archive_plan.c`, `src/core/archive_plan.h`, `src/core/path.c`, `src/core/path.h`, `src/core/fileicon.c`, `src/core/previewfmt.c`, `src/core/previewfmt.h`, `src/app/worker.c`, `tools/test/test_archive_plan.c`, `tools/test/test_path.c`, `tools/test/test_fileicon.c`, `tools/test/test_previewfmt.c`.
- **Approach:** Define a plain `ArchiveScanEntry` in `archive_plan.h` so the core does not include the decode header. Add the component-by-component screen, the wrapper/stem derivation with the same screen plus `path_check_write` on the wrapper before any merge, the single-root decision, the creation name and source-collision rules, the case-folded collision key, and the skip/report row builders. Recognition adds the ZIP-family names, the ISO `CD001` probe at 32769 through a second 4,096-byte sector read at 32768 with the disc icon, and the LHA `-lh` probe.
- **Patterns to follow:** `path_name_is_safe`, `path_canonicalize`, and `fsop_copy_name`; the `fileicon.c` table and `previewfmt.c` signature rule.
- **Test scenarios:**
  - `../x`, `/abs`, `ux0:evil`, `a\b`, a NUL, `.`, `..`, a 256-byte component, a 1,024-byte path, and a `.vftp.part` name are refused with distinct reasons.
  - A safe path joins under the wrapper and stays there; a case-only collision folds.
  - `game.zip`, `game.tar.gz`, `game.tgz`, `game.tar.bz2`, `notes.txt.gz`, a folder `my.game`, and the hostile `..zip`, `...zip`, and `.zip` derive the intended wrapper or creation names, and a hostile stem is refused rather than escaping the destination.
  - A single-root archive collapses; a flat archive does not; an empty archive is reported.
  - Creation names for one file, one folder, several marks, and a volume root; a source collision uses the copy name; a target inside a selection refuses.
  - `.jar`, `.cbz`, `.epub`, `.zipx`, ISO, and LHA classify as archives; the ISO case reads its signature from the second sector probe; `.pkg` does not; a mislabeled `.7z` still falls to hex.
- **Verification:** The host policy suites pass.

### U7. Local lane arbiter and reservation tree claim

- **Goal:** One explicit local-lane owner governs the busy gate, cancel, tick, reload, reservations, dock, and metric, and the reservation table can claim a tree for the caller's own writes.
- **Requirements:** R29, R33.
- **Dependencies:** None.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/core/reserve.c`, `src/core/reserve.h`, `src/core/xfer.h`, `src/app/app.c`, `tools/test/test_reserve.c`, `tools/test/test_integration.c`, `tools/test/test_app_thread_xfer.c`, `tools/check_worker_stack.py`.
- **Approach:** Add a `LocalJobKind` and an owner pointer/union; replace the `local_run`/`busy_plan` checks in `handle_action`, `cancel_local_lane`, `cancel_current_transfer`, the tick wait, `finish_local_run`, `local_batch_flush`, and the reload with one predicate and one cancel route. `LocalJobKind` distinguishes a running job from a plan waiting on a reservation: the busy gate and cancel treat both as occupied, while only a running job zeroes the network wait. Add `reserve_claim_tree` that excludes the caller's lane from later conflict tests, read-tree claims for source folders, and a write claim for the target plus its sidecars. Keep `FsOpRun` behavior unchanged under the existing tests.
- **Patterns to follow:** `FolderJob`'s heap ownership and one-terminal discipline; `reserve_local_plan`'s all-conflicts-first order.
- **Test scenarios:**
  - A second local action is refused while any local job kind runs, and a plan waiting on a reservation keeps the network wait while still refusing a second action.
  - A dock cancel reaches the archive job, not the network lane.
  - The worker tick uses a zero wait while the archive job runs.
  - The changed-dir reload fires for the wrapper and for a view inside it.
  - A tree claim excludes the caller's own child writes but conflicts with a server write.
  - A server write inside a claimed source folder conflicts, while an unrelated write in the output folder is allowed.
  - A terminal releases every claim, and the transfer metric excludes the archive job.
- **Verification:** The host lane and reservation suites pass; the build's stack gate finds the new chain.

### U8. Extraction job

- **Goal:** Extract all, one folder, or one entry into the wrapper, with one collision prompt, per-entry temps, skip reporting, free-space checks, cancel, and dock progress.
- **Requirements:** R1-R10, R25-R26, R29-R30.
- **Dependencies:** U4, U6, U7.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/core/archive_plan.c`, `src/core/archive_plan.h`, `src/core/report.c`, `src/core/report.h`, `tools/test/test_integration.c`, `tools/test/test_report.c`, `tools/test/fixtures/make_archives.py`.
- **Approach:** Add the heap `ArchiveJob` with the KTD2 stages and one terminal. The scan reads the full paths and the summary, including the capped duplicate index KTD11 describes; the prompt uses a new `UI_CONFIRM_ARCHIVE_CONFLICT` kind on the settled five-row viewport; each entry writes to its sidecar and commits with the aside rule; the skip rows feed the new report writer under its 1,000-row cap; the wrapper is removed only if this job created it and nothing completed, and the report moves to the archive's own folder in that case. A gzip, bzip2, or zstd stream writes no report. Reserve the source read-tree and the wrapper write. The first encrypted entry is read to a discard buffer with the remembered passphrase before the wrapper exists.
- **Patterns to follow:** `FolderJob`'s stage/terminal structure and `finish_local_run`'s progress/terminal; `ftp_temp_open`/`ftp_temp_finish`; the report commit tail.
- **Test scenarios:**
  - `game.zip` with one root extracts to `game/readme.txt`, not `game/game/…`.
  - An existing `game/readme.txt` asks once in the five-row viewport, naming only the file that would be replaced; SKIP ALL keeps it, OVERWRITE ALL replaces it.
  - A traversal entry is skipped and named in `skipped.txt`; the job completes.
  - A corrupt ZIP entry is skipped; a corrupt tar.gz stops the job with the completed entries kept.
  - A duplicate path inside the archive is detected by the scan and answered by the single prompt.
  - Cancel mid-entry removes the temp, keeps 11 completed entries, and removes an empty created wrapper; a cancel before the first entry writes the report into the archive's own folder.
  - A job with more than 1,000 skipped entries writes 1,000 rows and an `N MORE SKIPPED` tail.
  - A needed or wrong passphrase leaves no wrapper or partial tree.
  - The free-space refusal and the mid-job `NO SPACE` terminal behave as R9.
  - A case-only collision and a file/directory mismatch are skipped, not overwritten.
  - A cancel during the scan aborts before the first entry and leaves no wrapper or partial tree.
  - The dock reports `EXTRACTED n OF m`; the source and wrapper reservations release on terminal.
- **Verification:** The host integration suite passes; the console 1,000-entry extraction probe.

### U9. Creation job

- **Goal:** Create one ZIP from the selection, with the derived name, target conflict, optional AES-256 password, all-or-nothing failure, and temp/aside commit.
- **Requirements:** R13-R24, R29-R30.
- **Dependencies:** U5, U6, U7.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/core/archive_plan.c`, `src/core/archive_plan.h`, `src/decode/archive_write.c`, `src/decode/archive_write.h`, `tools/test/test_integration.c`.
- **Approach:** Add the heap `CreateJob`; gather the marks into one selection (the command carries one item; the marks batch is aggregated by the worker), derive the target, ask the target conflict, ask the password question, and run the writer to a sidecar temp. Set known sizes, skip the passphrase when no password, and commit with the aside rule. A source whose size changes fails the job; a same-size change is not detected. On any failure, remove the temp and leave the old target.
- **Patterns to follow:** The `local_batch` aggregation for multi-item actions; `fsop_copy_name`; `ftp_temp_finish`; the `UI_CONFIRM_*` choice table.
- **Test scenarios:**
  - One file `readme.txt` creates `readme.zip`; one folder `game` creates `game.zip`; three marks in `games` create `games/games.zip`.
  - A selected `game.zip` produces `game copy.zip`.
  - A target that exists asks CANCEL / REPLACE / KEEP BOTH; REPLACE keeps the old archive on failure and swaps it only on success.
  - A target inside a selected folder refuses with `TARGET INSIDE SELECTION`.
  - An unreadable or `OTHER` entry fails the job, removes the temp, and names the entry; a file whose size changes during the job fails the same way; an empty folder gets a directory entry.
  - AES-256 with a password opens without a prompt in the same session; no password writes an unprotected ZIP; a wrong field confirms nothing.
  - Cancel removes the temp and leaves an existing target untouched.
- **Verification:** The host integration suite passes; the console 200 MB and ZIP64 probes.

### U10. ACTIONS, card key, dock, and confirm wiring

- **Goal:** The new ACTIONS rows, reasons, confirms, card `[□]` command, third legend key, dock words, and direction routing are wired to the jobs.
- **Requirements:** R1, R2, R10, R11, R13, R16, R21, R22, R33, R37.
- **Dependencies:** U1, U8, U9.
- **Files:** `src/core/uiact.h`, `src/core/uistate.c`, `src/core/uistate.h`, `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/dock.c`, `src/ui/preview.c`, `src/app/app.c`, `src/core/xfer.h`, `tools/test/test_uistate.c`, `tools/test/test_input.c`, `tools/test/test_render_screens.c`, `tools/preview/preview.c`.
- **Approach:** Add `UI_ACTION_EXTRACT` and `UI_ACTION_COMPRESS` next to PREVIEW and COPY; add the reason matrix and read-only refusals; make EXTRACT cursor-only and COMPRESS marks-first; accept a scrolling local ledger and update DESIGN/render tests; add the archive confirm kinds and choices; make `[□]` emit the row-index command and close the card; add the third legend key only where it acts; make the target panel follow the selected action (EXTRACT shows the cursor archive even when marks exist, COMPRESS shows the marked set and the derived name as the destination) and give the archive jobs their own dock-cancel copy; add the dock words and the two directions inside the local range; update `pane_for_direction` and the `direction_known` allowlist.
- **Patterns to follow:** `LOCAL_ORDER`/`REMOTE_ORDER`/`ARMED_ORDER`, `prepare_visible`, and `disable` in `uistate.c`; the PREVIEW cursor branch; `preview_close`; the dock word switches.
- **Test scenarios:**
  - The local ledger shows EXTRACT next to PREVIEW and COMPRESS next to COPY; nine rows scroll with seven visible.
  - EXTRACT targets the cursor archive while marks exist; COMPRESS targets the marks; a cross-folder mark refuses `SAME FOLDER ONLY`.
  - With marks armed, EXTRACT's target panel shows the cursor archive and COMPRESS's destination shows the derived archive name.
  - The archive dock cancel says extraction keeps completed entries and creation removes only the partial ZIP, never the transferred-file wording.
  - A remote pane shows neither archive row; `gro0:` and `app0:` show `READ ONLY`.
  - The card's `[□]` emits the archive path plus the flat row index, closes the card, and starts the entry job; a stored path over 255 bytes still resolves.
  - The third legend key appears on the archive root, subfolder, entry, and listable `.vpk` states, and not on the empty, peek, refusal, failure, or unsafe states; a remote card shows it and refuses with `DOWNLOAD FIRST`.
  - The dock shows `EXTRACT`/`EXTRACTED` and `COMPRESS`/`COMPRESSED`; cancel routes to the local job; the transfer metric is unchanged.
- **Verification:** The uistate, input, and render suites pass.

### U11. Password card and IME routing

- **Goal:** One app-drawn card holds the two masked creation fields and the one-field read prompt, routes each through the system IME, validates them, and returns to its origin on Circle.
- **Requirements:** R22, R25-R28, R37.
- **Dependencies:** U1, U8, U9.
- **Files:** `src/core/uistate.c`, `src/core/uistate.h`, `src/ui/password.c`, `src/ui/password.h`, `src/ui/render.c`, `src/app/app.c`, `src/gfx/layout.c`, `src/gfx/layout.h`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`, `tools/test/test_integration.c`, `tools/preview/preview.c`, `docs/DESIGN.md`.
- **Approach:** Add `UI_SCREEN_PASSWORD`, a `UiPassword` state with two 128-byte values, the active field, the mode (create or read), and an error; add a `LAYOUT_PASSWORD` region and use KTD1's shell with a `PASSWORD` title and the archive name. Fix the card anatomy in DESIGN: the rect, two field rows with the label column and a right-aligned ten-dot value, the focused row's bar, and one footer slot for `PASSWORD REQUIRED`, `PASSWORDS DO NOT MATCH`, `WRONG PASSWORD`, and `TEXT ENTRY UNAVAILABLE`. `UI_CMD_OPEN_IME` carries the field id; `UI_EVT_IME_RESULT` routes by screen and field; IME cancel keeps the field; panel Circle returns to the password confirm in create mode and to the preview or extraction origin in read mode. The chrome labels are stencil and the values PVF 18 per D121.
- **Patterns to follow:** The existing `UI_EVT_IME_RESULT` editor routing and the `open_ime` request shape; the site editor's masked display; the confirm panel's choice layout.
- **Test scenarios:**
  - Two fields render as ten-dot masks; d-pad moves the focus; Cross opens the IME for the focused field.
  - A completed first field and a mismatch focuses the first field and shows `PASSWORDS DO NOT MATCH`.
  - A read with no remembered password opens the one-field prompt; a wrong password reopens it with `WRONG PASSWORD` and clears the memory; a correct one is reused on the next read without prompting.
  - Circle on the read prompt cancels, shows `PASSWORD REQUIRED`, and starts no extraction.
  - One empty field shows `PASSWORD REQUIRED`; both empty is rejected on the SET path.
  - Circle in the first IME, the second IME, and on the card returns to the password confirm without starting.
  - The IME-unavailable path shows the existing notice and starts nothing.
  - The password never appears in the session log or the command title, proven by the integration suite's password sentinel through the creation and extraction commands.
  - Clearing a password, a wrong password, and quit zero the card values, the IME response, the command slot, and the remembered entry.
- **Verification:** The uistate and render suites pass; the console IME mask probe.

### U12. Verification, docs, and console probes

- **Goal:** Wire the new suites and gates, record the decisions and design, and add the console rows.
- **Requirements:** R31, R33, R34; the project documentation duties.
- **Dependencies:** All units.
- **Files:** `tools/test/run.sh`, `tools/check_worker_stack.py`, `tools/test/check_text_size.py`, `tools/test/text_zone_manifest.txt`, `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/THIRD_PARTY.md`, `docs/ARCHITECTURE.md`, `docs/VERIFICATION.md`, `docs/FIXES.md`, `PROJECTS.md`, `docs/plans/README.md`, `docs/PROJECT.md`, `README.md`, `AGENTS.md`.
- **Approach:** Extend the existing `test_decode` and `test_integration` entries in `run.sh`'s special-case list; the new `test_archive_plan` links with the default core suite. Add the archive pump and writer frames to `FIXED_CHAIN`; regenerate the text manifest after the new labels; add the new numbered decision with the supersessions; add the DESIGN CARD/PASSWORD/ACTIONS/PREVIEW/CONFIRM sections; change THIRD_PARTY to "reads and writes"; add the decode write path and the new reservation kind to ARCHITECTURE; add the M45+ console rows and the Part 1 visual row; refresh the status blocks and the surface, ledger, and suite counts in README, AGENTS, and PROJECT; replace the archive-extraction non-goal in PROJECT with the on-device capability; update the board and the plan index.
- **Patterns to follow:** The existing `run.sh` special-case suites, the `check_worker_stack.py` `FIXED_CHAIN`, and the docs guard inventory.
- **Test expectation:** none — this unit is docs, gate configuration, and console-row bookkeeping; `./build.sh` and `./tools/test/run.sh` prove the configuration.
- **Verification:** The build, the docs guard, and the stack gate pass; the console rows exist.

## Verification Contract

| Gate | Command | Applies | Proves |
|---|---|---|---|
| Host suites | `./tools/test/run.sh` | Both parts | Layering guard, docs guard, all host tests |
| Preview render | `./tools/preview/run.sh` | Part 1 and the card UI | Every card shell, preview, confirm, and password state |
| Build | `./build.sh` | Both parts | One UNSAFE eboot and VPK; the worker stack gate |
| Docs | `python3 tools/check_docs.py --root .` | Both parts | Links, fences, plan/design inventory, decision references |
| Text roles | `python3 tools/test/check_text_size.py` | UI units | Every new label is classified; regenerate the manifest with `--write-manifest` |
| Console | `./send.sh <vita-ip>` plus the matrix rows | Both parts | The Part 1 card-shell visual row; the Part 2 AES read/write, IME mask, 1,000-entry extract, 200 MB create, ZIP64, case collision, collision prompt, mid-job cancel, and one ISO 9660 and one LHA extraction |

Console rows are added under D95. The archive rows stay PENDING after the D95 pass, and the Part 1 visual row is the only shell row in it; the feature is not called `verified` until a later pass the user schedules, and the Definition of Done records that status.

## Definition of Done

- Part 1: the preview and every confirm draw in the shared shell; no confirm copy or choice changes; the render traces cover every card state; DESIGN carries the card geometry; one console visual pass.
- Part 2: the archive host suites pass; the D95 console rows pass; the archive rows stay PENDING and `verified` is not claimed until a later pass the user schedules; the archive jobs leave the transfer metric unchanged; a failed job leaves no half-written ZIP and no partial entry that looks complete.
- The layering guard passes; only `src/decode/` includes a codec header; no new external library is linked; the worker stack gate passes with the new chain.
- The new numbered decision records the supersessions; DESIGN, THIRD_PARTY, ARCHITECTURE, VERIFICATION, FIXES, PROJECTS, PROJECT, README, AGENTS, and the plans index reflect the change.
- The superseded header/band code, the per-surface chrome, and any abandoned card variant are removed; no dead helper or unused draw path remains.
- The project is not promoted to `verified`; the archive rows stay PENDING after the D95 pass until a later pass the user schedules.
