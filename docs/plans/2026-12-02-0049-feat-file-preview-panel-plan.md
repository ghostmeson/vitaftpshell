---
title: File Preview Panel - Plan
type: feat
date: 2026-12-02
topic: file-preview-panel
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# File Preview Panel - Plan

## Goal Capsule

- **Objective:** A Vita owner can find out what a file contains before moving it — one card answers for a photo, a text file, an archive, or an unknown binary without leaving the console and without transferring the file first.
- **Means:** A preview overlay inside the workspace, fed by the existing worker and transfer lane.
- **Product authority:** This plan owns the preview card only. Media playback, PDF rendering, and VPK installation are separate jobs and are not active scope; their relationship to this one is recorded under How This Work Fits Together.
- **Open blockers:** None before planning.

---

## Product Contract

### Summary

One card, opened with Cross, shows what a file contains — a fitted image, wrapped text, a navigable archive listing, or a hex dump — and stays attached to the cursor so a folder can be browsed by flicking through it. Cross becomes OPEN, the transfer verbs consolidate into the ACTIONS ledger, and a remote file streams into a temp spool, rendering as it arrives.

### Problem Frame

The workspace currently reports a name, a size, and a type icon. That is enough to pick a file you already know and not enough to identify one you do not. Checking whether a download is the patch you wanted means transferring the whole thing and deleting it afterwards, and the console offers no way to look inside an archive at all, so that judgement happens on a PC or not at all.

The cost lands hardest on the anonymous-first user, whose sites serve files with unhelpful names and no previews. A wrong guess costs a transfer, a delete, and the time to notice the mistake. The console can read these bytes; it simply has no surface that shows them.

### Key Decisions

- K1. **One card over both panes, never a pane swap.** (session-settled: user-directed — chosen over replacing the other pane's view: keeps the ledger you were about to send from visible behind the card.) Governs R3, R4, R5.
- K2. **Cross becomes OPEN.** A folder opens; a file opens its card. (session-settled: user-directed — chosen over keeping Cross as send: preview becomes the default way a file is touched.) Governs R1.
- K3. **Transfers live only in the ACTIONS ledger, marked sets included.** (session-settled: user-directed — chosen over keeping Square then Cross as a batch send: one key means one thing, and the ledger already carries both transfer rows.) DOWNLOAD and UPLOAD are already ledger rows; this removes Cross's send path rather than inventing a new one. Governs R1, R2.
- K4. **The card is a live inspector.** (session-settled: user-directed — chosen over a modal card: browsing a folder means flicking, not open-close-open-close.) Governs R6, R7.
- K5. **Stream into the card and spool to temp.** (session-settled: user-directed — chosen over fetch-on-open and over a memory-only cap: lets archives and large text work without a second path.) Governs R13, R16.
- K6. **A remote preview over 5 MB asks first.** (session-settled: user-directed — chosen over fetching any size silently: a mistaken preview must not become a 2 GB pull.) Governs R14.
- K7. **Nothing is ever extracted.** An entry inside an archive is decompressed into a bounded memory buffer to be shown and dropped on close; no preview writes outside the app's own spool. (session-settled: user-directed — chosen over per-entry extraction to temp: keeps the recorded no-archive-extraction non-goal intact.) Governs R10, R11, R18.
- K8. **Hex is the catch-all.** Every file opens a card, so Cross never fails silently on an unknown type. (session-settled: user-directed — chosen over refusing with a status line.) Governs R12.
- K9. **A remote preview is an ordinary occupant of the network lane.** (session-settled: user-directed — chosen over a parallel read path: one control connection, one data transfer.) Governs R15.
- K10. **The formats this build cannot decode are recorded as deferred work, not as gaps to rediscover.** The register lives in Scope Boundaries with a cost order. Governs Scope Boundaries.

<!-- ce-section: work-relationships -->
### How This Work Fits Together

This plan covers the preview card. The wider request split into four areas, and that split is the current understanding rather than a committed roadmap.

- **Preview card** — this plan.
- **Media playback** — shares the card surface and the spool that K5 creates, and depends on an audio output path this plan does not build. Can proceed independently of the archive work.
- **PDF rendering** — extends this card with one more renderer. Still to decide: whether the AGPL obligation and the binary size are acceptable for the whole app.
- **VPK installation** — independent of preview. It needs the promoter path, a package header, and a system-write story; nothing here enables or blocks it.

### Flows

- F1. Local image preview
  - **Trigger:** Cross on an image row in a local pane.
  - **Steps:** The card opens with metadata; the worker decodes at card size; the main thread uploads the texture; the card draws the fitted image; Circle closes.
  - **Covers:** R1, R3, R4, R8.
- F2. Large remote preview
  - **Trigger:** Cross on a remote file larger than 5 MB.
  - **Steps:** The card opens with metadata and a confirm prompt; Cross confirms; the transfer enters the network lane and the dock shows progress; the bytes spool and the renderer fills as they arrive; Circle closes and the spool is deleted.
  - **Covers:** R13, R14, R15, R16.
- F3. Browse while previewing
  - **Trigger:** A card is open on a text file.
  - **Steps:** D-pad Up and Down move the pane selection and the card re-renders for each row; the stick scrolls the body and does nothing when the text fits; Circle closes.
  - **Covers:** R6, R7, R9.
- F4. Drill into an archive
  - **Trigger:** Cross on a ZIP, RAR, or supported 7z.
  - **Steps:** The card lists entries; Cross on a folder descends and the breadcrumb updates; Circle ascends; Cross on a file decompresses that entry into memory and renders it; Circle at the archive root closes the card.
  - **Covers:** R10, R11.

### Requirements

**Opening and focus**

- R1. Cross on a directory opens it and Cross on a file opens its preview card; Cross never starts a transfer. An unsafe remote name opens its card as well, because the card reads the name and never builds a local path from it; DOWNLOAD, RENAME, DELETE, and marking keep refusing that name.
- R2. The ACTIONS ledger gains a PREVIEW row that opens the same card, enabled on files and disabled on directories, `..`, and the ALL DRIVES root.
- R3. The card covers the workspace pane region and leaves the transfer dock and the control legend visible; its band names the originating pane, the folder, and `ROW n OF m` with the selected row's name, and its legend states the keys the card currently accepts.
- R4. The card owns the d-pad, the stick, Cross, and Circle. L/R switch panes and re-attach the card to the new pane's cursor; Square keeps marking; Triangle, Select, and Start close the card before opening their screen; Down on the last row enters an active dock. Circle closes the card when no archive level is open and returns input to the originating pane without changing its path, selection, or marks; inside an archive it ascends one level instead (R10).
- R5. One card exists at a time; selecting another row replaces its content instead of stacking a second card.

**Cursor and scroll**

- R6. While the card is open, d-pad Up and Down move the originating pane's selection and the card re-renders for the newly selected row. While an archive listing is shown, the d-pad moves the card's entry cursor instead and the pane selection holds.
- R7. While the card is open, the left stick always scrolls the card body and does nothing when the content fits; it repeats at the cadence the workspace stick already uses. The d-pad keeps its browse meaning and is the only control that moves a selection.

**Rendering**

- R8. JPEG, PNG, BMP, and WebP render fitted inside the card body with EXIF rotation applied and a decode-time downscale to card size; there is no zoom or pan.
- R9. A file whose bytes decode as UTF-8 renders as wrapped text in the Spleen face, and Markdown is shown as raw text; a file whose bytes do not decode falls to R12's hex view instead of rendering as boxes.
- R10. An archive lists its entries with name, type, and size; folder rows descend, Circle ascends, and a breadcrumb names the current path inside the archive; nesting stops at one archive.
- R11. A file inside an archive previews by decompressing that entry into a bounded memory buffer; an entry above the cap reports as too large rather than spooling.
- R12. Any file without a renderer shows its name, size, and type with the first 4096 bytes as hex and ASCII; for a remote file the stream stops once those bytes have arrived.

**Remote preview and the spool**

- R13. A remote file's bytes spool to the transfer's own sidecar under the app's data folder and render from it as they arrive; text and images fill progressively, and the card re-points at the final path when the commit rename lands.
- R14. A remote preview larger than 5 MB starts only after a confirmation naming the file and its size, asked through the CONFIRM screen with CANCEL focused first and the card reading `WAITING FOR CONFIRMATION` behind it. A file whose size is unknown also confirms, and the gate re-checks the first SIZE reply and re-asks when the real size exceeds the confirmed one.
- R15. A remote preview occupies the single network lane: it appears in the dock, queues behind an active transfer, and cancels like any transfer. The dock names the selected row, never the spool path, and at most one preview may be queued.
- R16. A spool sidecar is removed only after its lane item reaches a terminal: closing the card, changing the selection, or a failure cancels the preview first, and a pending size confirmation is dismissed with it. The spool folder is emptied at every launch.
- R17. A spool start checks free space first and refuses with a stated reason when the volume cannot hold the file.
- R18. No preview path writes outside the app's own spool folder.

**Failure**

- R19. A failure, a refusal, or an unsupported format leaves the card open with a stated reason; no preview failure closes the card or crashes the app.

**Card states**

- R20. A directory, `..`, or volume row shows a metadata body naming the row, its type (`FOLDER`, `PARENT`, `DRIVE`), and its size or `DRIVE RO`; Cross on such a row opens the target and closes the card.
- R21. A zero-byte file states `EMPTY FILE`, an archive with no entries states `EMPTY ARCHIVE - 0 ENTRIES`, and a card still decoding states `DECODING` with the row's name; a one-entry archive lists that entry normally.

### Acceptance Examples

- AE1. Unknown remote size
  - **Covers:** R14.
  - **Given:** a remote file whose size the server did not report.
  - **When:** Cross opens its card.
  - **Then:** the card asks for confirmation before any byte moves.
- AE2. Entry above the memory cap
  - **Covers:** R11, R18.
  - **Given:** an archive holding an entry one byte above the configured memory cap.
  - **When:** Cross previews that entry.
  - **Then:** the card reports the entry as too large and nothing is written to the card.
- AE3. Unsupported archive
  - **Covers:** R19.
  - **Given:** a 7z compressed with LZMA.
  - **When:** the card opens on it.
  - **Then:** the card reports the archive unsupported rather than showing an empty list.
- AE4. Network lane busy
  - **Covers:** R15.
  - **Given:** an active download.
  - **When:** Cross opens a remote preview.
  - **Then:** the card states it is waiting for the network lane and the running transfer finishes first.
- AE5. Cross on a directory
  - **Covers:** R1.
  - **Given:** the cursor on a directory row.
  - **When:** Cross is pressed.
  - **Then:** the folder opens and no card appears.

### Success Criteria

- SC1. Every type in the render list opens a card that either renders or states a reason; no row produces a blank card.
- SC2. Every decode or archive failure lands on a card state and never a crash or a reboot, with the type and the reason in the session log.
- SC3. The spool folder is empty after a clean exit, and the next launch empties it before the workspace accepts input.
- SC4. Console rows are added to `docs/VERIFICATION.md` only for behaviour that ran on the hardware.

### Scope Boundaries

**Deferred for later**, ordered by what it would cost to close:

- GIF — one small decoder library; the cheapest gap here.
- TIFF, JPEG 2000, JPEG XL — a decoder each, none ported to the console.
- PDF — its own job, carrying the AGPL obligation and a binary-size decision.
- Audio: MP3, AAC, FLAC, WAV, OGG, Opus, M4A, ATRAC9 — the media-player job.
- Video: MP4, MKV, MOV, AVI, WebM — the same job, with container support on top of the hardware decoder.
- LZMA-compressed 7z and `.xz` — needs liblzma built and libarchive relinked.
- Encrypted ZIP, RAR, and 7z contents — names may list; opening them needs a password prompt this plan does not add.
- Non-UTF-8 text — Shift-JIS and CP1252 need encoding tables the face does not carry.
- HEIF, HEIC, AVIF — a decoder port before the first pixel; the most expensive item on this list.

Audio, video, and VPK installation sit behind a settled boundary rather than on this list: D15 records media playback and every VitaShell utility as outside the product, so admitting any of them needs a superseding entry in `docs/DECISIONS.md`.

**Outside this product's identity:**

- Extracting an archive into a user-visible folder. The recorded no-archive-extraction non-goal stands, and the spool is not a destination.
- The card is inspection only: no playback, no USB mounting, no system writes. The parity non-goal does not reach a pre-transfer viewer, and that reading is recorded with the same decision as the card's geometry.
- Thumbnails or inline previews in the ledger rows.
- Zoom and pan on images.
- Persisting a preview across launches.
- Background or predictive prefetch of neighbouring files.

### Dependencies and Assumptions

- The toolchain already carries libpng, libjpeg, turbojpeg, libwebp, and libarchive. They need one owning layer behind a plain-C decode contract, because the policy layer is limited to the C standard library, so the layer table is amended by a numbered decision.
- The renderer gains one texture primitive; `src/gfx/draw.c` stays the only file that includes `vita2d.h`.
- The handoff carries fixed event records, listing rows, and a 16 KiB bulk lane already owned by the site book. Decoded pixels need a bounded frame lane of their own, published by the worker and adopted at a frame boundary, recorded by a numbered decision.
- `FsPort` has no random access, and a forward-only pass covers ZIP only: the 7z and RAR readers must seek. Archive reading therefore requires a random-access member with its own decision, and the forward-only option is not an equivalent alternative.
- The card's geometry, the Cross and stick bindings in the Input section, the ACTIONS row counts, and the control legend strings are all `docs/DESIGN.md` changes needing one numbered decision before implementation; no coordinate is invented in code.
- The input-model change supersedes v1 R6 and R9, the WORKSPACE row of the v1 screen-binding table, and the Cross and input lines in `docs/DESIGN.md`; it amends the unsafe-name refusal for the preview path only. A numbered decision records both, and the preview ships after the v1 freeze pass so the matrix is not re-baselined by accident.
- `UiScreen` and `UiFocus` are closed enums in `src/core/uiact.h` and `src/core/uistate.h`; the card adds a value to each.
- Preview buffers and the frame lane take their own budget rather than the named 6 MB listing arena.
- The prebuilt libarchive has no LZMA backend, so the 7z gap is a build fact rather than a defect this plan fixes.

### Outstanding Questions

- Resolve before planning: none.
- Deferred to planning:
  - The memory cap for an archive entry, and whether it is one constant or per type.
  - The render cap for very large text files.
  - Whether the spool lives in one reused slot or a dedicated subfolder, and what exactly the launch-time empty deletes.
  - The shape of the random-access archive read on `FsPort`, and the decision that records it.
  - Whether the hex view shares the text renderer or gets its own.
  - The card's geometry values and the DESIGN decision that records them.
  - Whether a preview transfer counts toward the transfer-completion metric and the zero-app-failure gate, or is excluded from both.
  - Whether a user batch's CANCEL also clears a queued preview, and what the card shows when it does.

### Sources and Research

- `src/gfx/draw.h` — the renderer's two-primitive vocabulary, and why a texture primitive is required.
- `src/platform/fs.h` — the port surface and the absent seek.
- `src/core/uiact.h`, `src/core/uistate.h` — the closed screen and focus enums.
- `src/app/worker.h` — the listing-arena budget and the worker stack ceiling.
- `src/core/ftp/client.h` — the transfer descriptor; it carries paths and a size hint, with no in-memory sink.
- `docs/DECISIONS.md` D15 and `docs/PROJECT.md` — the non-goals that bound this work.
- The workspace VitaSDK outside this repo (`../vitasdk/arm-vita-eabi/lib`) — the shipped image and archive libraries, the 4096 px texture ceiling, and the missing LZMA backend.
- MuPDF's AGPL-3.0 licence and the size of a shipped Vita PDF build — why PDF is deferred rather than folded in.
