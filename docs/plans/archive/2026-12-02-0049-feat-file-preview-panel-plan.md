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
- **Open blockers:** None.

---

## Product Contract

**Product Contract preservation:** changed: R2, R3, R4, R6, R9, R10, R13, R14, R16, R19, R20, R22, R23 — planning research corrected one factual claim (a PKG is not a ZIP), removed the named typeface because D113 retired it, filled reachable states the contract left undefined, and narrowed two promises the mechanism cannot keep. No requirement is removed and no scope is added.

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
  - **Steps:** The card opens with metadata; the CONFIRM panel carries the file and its size with CANCEL first, and Right then Cross selects `PREVIEW`; the transfer enters the network lane and the dock shows progress; text and hex fill from the mirror while an image waits for the commit; Circle closes and the spool is deleted.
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

- R1. Cross on a directory opens it and Cross on a file opens its preview card; Cross never starts a transfer. An unsafe remote name opens its card as well, because the card reads the name and never builds a local path from it; DOWNLOAD, RENAME, DELETE, and marking keep refusing that name. A package row is the exception: Cross reports that installation is unsupported (R24) instead of opening the card.
- R2. The ACTIONS ledger gains a PREVIEW row that opens the same card, enabled on files and on package rows, and disabled on directories, `..`, and the ALL DRIVES root. This row is the only way to enter preview from the menu, and it never enables on a non-file even though an open card follows the cursor onto folders. On a package row it is the supported way in, since Cross is reserved for the install refusal (R24). PREVIEW always follows the cursor row, never the marks, and is also disabled while the pane is `READING`.
- R3. The card covers the workspace pane region and leaves the transfer dock and the control legend visible; its band names the originating pane, the folder, `ROW n OF m` with the selected row's name, and the row's size and type (`--` when either is unknown), and its legend states the keys the card currently accepts. Inside an archive the position and count follow the entry cursor instead, and the breadcrumb is the body's first line.
- R4. The card owns the d-pad, the stick, Cross, and Circle. L/R cancel any in-flight preview, switch panes, and re-attach the card to the new pane's cursor; Square keeps marking; Triangle, Select, and Start close the card before opening their screen; Down on the last row enters an active dock. Circle closes the card when no archive level is open and returns input to the originating pane without changing its path, selection, or marks; while a remote preview is fetching, one press cancels it and closes; inside an archive it ascends one level instead (R10).
- R5. One card exists at a time; selecting another row replaces its content instead of stacking a second card.

**Cursor and scroll**

- R6. While the card is open, d-pad Up and Down move the originating pane's selection and the card re-renders for the newly selected row. While an archive listing is shown, the d-pad moves the card's entry cursor instead and the pane selection holds. A remote file preview begins only after the cursor settles; a local file begins on the key edge.
- R7. While the card is open, the left stick always scrolls the card body and does nothing when the content fits; it repeats at the cadence the workspace stick already uses. The d-pad keeps its browse meaning and is the only control that moves a selection.

**Rendering**

- R8. JPEG, PNG, BMP, and WebP render fitted inside the card body with EXIF rotation applied and a decode-time downscale to card size; there is no zoom or pan.
- R9. A file whose bytes decode as UTF-8 renders as wrapped text in the reading face the type system currently ships (D121's READING zone at PVF 18), and Markdown is shown as raw text; a file whose bytes do not decode falls to R12's hex view.
- R10. An archive lists its entries with name, type, and size; folder rows descend, Circle ascends, and a breadcrumb names the current path inside the archive; nesting stops at one archive. A VPK is a ZIP and lists the same way; a PKG is not a ZIP, so its card states that its contents cannot be listed. The card never installs, extracts, or promotes either.
- R11. A file inside an archive previews by decompressing that entry into a bounded memory buffer; an entry above the cap reports as too large rather than spooling.
- R12. Any file without a renderer shows its name, size, and type with the first 4096 bytes as hex and ASCII; for a remote file the stream stops once those bytes have arrived.

**Remote preview and the spool**

- R13. A remote file's bytes spool to the transfer's own sidecar under the app's data folder. Text and hex render progressively from the worker's bounded mirror while it downloads; an image appears when the commit rename completes. The card re-points at the committed path when the rename lands, and a fetch stopped at the ceiling keeps the prefix it already rendered.
- R14. A remote preview larger than 5 MB starts only after a confirmation naming the file and its size, asked through the CONFIRM screen, whose title and context line carry the file and its size because the card is not drawn behind it; CANCEL is the first choice and `PREVIEW` is the committing one, so confirming takes Right then Cross. A file whose size is unknown also confirms, and when the size cannot be established the preview stops at a 5 MB read ceiling and says it was truncated.
- R15. A remote preview occupies the single network lane: it appears in the dock, queues behind an active transfer, and cancels like any transfer. The dock names the selected row, never the spool path, and at most one preview may be queued.
- R16. A spool sidecar is removed after its lane item reaches a terminal: closing the card, changing the selection, or a failure cancels the preview first, and a pending size confirmation is dismissed with it. A sidecar opened before the item is queued is removed as soon as the confirmation is refused or cancelled. The spool folder is emptied at every launch.
- R17. A spool start checks free space first and refuses with a stated reason when the volume cannot hold the file.
- R18. No preview path writes outside the app's own spool folder.

**Failure**

- R19. A failure, a refusal, or an unsupported format leaves the card open with a stated reason; no preview failure closes the card or crashes the app. A lost session is the exception and closes the card, because the pane's own `X RECONNECT` must stay reachable.

**Card states**

- R20. While the card is open and the cursor lands on a directory or `..`, the card lists that folder's entries with name, type, and size under a breadcrumb naming it; Cross opens a folder, or goes to the parent on `..`, and closes the card. A remote folder lists once the cursor settles, shows `READING` while the listing runs, and discards its result when the cursor moves on without aborting the client.
- R21. A card state is a row of the table below, and only those rows exist: each names its body, its legend, and what Cross and Circle do. A one-entry listing shows that entry normally.
- R22. The legend shows only the keys that act in the state, and `STICK SCROLL` appears only when the body scrolls; a key with no action is absent rather than dim.

| State | Body | Legend | Cross / Circle |
|---|---|---|---|
| Decoding | `DECODING` with the row's name | `[O] CLOSE` | none / close |
| Reading, remote peek | `READING` with the folder's name | `[O] CLOSE` | none / close |
| Queued, lane busy | `WAITING FOR NETWORK LANE` | `[O] CANCEL` | none / cancel and close |
| Fetching, text or hex | the prefix that has arrived | `[O] CANCEL` and `STICK SCROLL` when it scrolls | none / cancel and close |
| Fetching, image | `FETCHING n OF m` | `[O] CANCEL` | none / cancel and close |
| Truncated at the ceiling | the prefix, then `TRUNCATED AT 5 MB` | `[O] CLOSE` | none / close |
| Image | the fitted image | `[O] CLOSE` | none / close |
| Text | wrapped text | `[O] CLOSE` and `STICK SCROLL` | none / close |
| Hex | hex and ASCII | `[O] CLOSE` and `STICK SCROLL` | none / close |
| Empty file | `EMPTY FILE` | `[O] CLOSE` | none / close |
| Folder peek | entries under a breadcrumb | `[X] OPEN   [O] CLOSE` | open the folder / close |
| `..` peek | the parent's entries under a breadcrumb | `[X] UP   [O] CLOSE` | go to the parent / close |
| Empty folder | `EMPTY FOLDER` | `[X] OPEN   [O] CLOSE` | open the folder / close |
| Archive listing, subfolder | entries under a breadcrumb | `[X] OPEN   [O] BACK` | descend or render / ascend |
| Archive listing, root | entries under a breadcrumb | `[X] OPEN   [O] CLOSE` | descend or render / close |
| Archive entry shown | that entry's own rendering | `[O] BACK` | none / back to the listing |
| Archive, no entries | `EMPTY ARCHIVE - 0 ENTRIES` | `[O] CLOSE` | none / close |
| Package, listable `.vpk` | entries under a breadcrumb | `[X] OPEN   [O] CLOSE` | descend / close |
| Package, unlistable `.pkg` | `PACKAGE CONTENTS CANNOT BE LISTED` | `[O] CLOSE` | none / close |
| Peek refused | `NETWORK BUSY` | `[X] OPEN   [O] CLOSE` | open the folder / close |
| Failure | the stated reason | `[O] CLOSE` | none / close |

- R23. Preview mode does not exist at the ALL DRIVES root: Cross there opens the drive instead, arriving at that root leaves preview mode, and no card is drawn over the volume list. A volume row exists only at that root, so no card state is ever defined for one.
- R24. A package row — every extension the icon map classifies as a package, currently `.vpk` and `.pkg` — behaves like a folder rather than a file: Cross reports `INSTALLING APPLICATIONS IS NOT SUPPORTED` in the CONFIRM panel with one `CLOSE` choice, and reads, copies, installs, or promotes nothing. Its card still lists the package's contents when the cursor lands on it (R10) and when PREVIEW is chosen (R2).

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
- AE6. Folder peek
  - **Covers:** R20.
  - **Given:** the card is open on a file and the d-pad moves the cursor onto a folder.
  - **When:** the cursor settles.
  - **Then:** the card lists that folder's entries, and Cross opens it; moving on before the listing completes discards the result without aborting the client.
- AE7. Package row
  - **Covers:** R1, R24.
  - **Given:** the cursor on a `.vpk` row.
  - **When:** Cross is pressed.
  - **Then:** the CONFIRM panel reports that installing applications is unsupported, offers CLOSE, and no read, copy, or install begins.
- AE8. Package preview
  - **Covers:** R2, R10.
  - **Given:** the same `.vpk` row, with the card open or PREVIEW chosen from ACTIONS.
  - **When:** the card renders.
  - **Then:** it lists the package's entries as a ZIP, and nothing is installed.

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
- A folder peek needs its own bounded listing sink rather than the pane's 2000-row arena, and a settle delay so a held d-pad does not issue one listing per row; both are planning constants.
- `FsPort` has no random access, and a forward-only pass covers ZIP only: the 7z and RAR readers must seek. Archive reading therefore requires a random-access member with its own decision, and the forward-only option is not an equivalent alternative.
- The card's geometry, the Cross and stick bindings in the Input section, the ACTIONS row counts, the control legend strings, and the idle dock hint are all `docs/DESIGN.md` changes needing one numbered decision before implementation; the hint must stop naming Cross as the transfer key, and no coordinate is invented in code.
- The input-model change supersedes v1 R6, R9's Cross-on-marks clause, the WORKSPACE row of the v1 screen-binding table, and the Cross and input lines in `docs/DESIGN.md`; it amends the unsafe-name refusal for the preview path only. A numbered decision records both, and the preview ships after the v1 freeze pass so the matrix is not re-baselined by accident.
- `UiScreen` and `UiFocus` are closed enums in `src/core/uiact.h` and `src/core/uistate.h`; the card adds `UiPreview` state to `UiState` and no `UiScreen` value, which is exactly why KTD1 keeps key dispatch in the workspace.
- The install refusal needs a CONFIRM kind of its own and a `CLOSE` choice, neither of which exists today; both are enum additions recorded with the card's DESIGN decision.
- Preview buffers and the frame lane take their own budget rather than the named 6 MB listing arena.
- The prebuilt libarchive has no LZMA backend, so the 7z gap is a build fact rather than a defect this plan fixes.

### Outstanding Questions

- Blocking questions for planning: none.
- Resolved by this plan: the archive-entry cap, the text render cap, the spool slot, the random-access read, the hex renderer, the dock word, and the metric question are settled in the Planning Contract.
- Deferred to implementation: the geometry values and the DESIGN decision that records them (the next free number in `docs/DECISIONS.md`), and the two `[C]` probes for reading a file another handle appends to and for a `stat` that reports a growing size.

### Sources and Research

- `src/gfx/draw.h` — the renderer's two-primitive vocabulary, and why a texture primitive is required.
- `src/platform/fs.h` — the port surface and the absent seek.
- `src/core/uiact.h`, `src/core/uistate.h` — the closed screen and focus enums.
- `src/app/worker.h` — the listing-arena budget and the worker stack ceiling.
- `src/core/ftp/client.h` — the transfer descriptor; it carries paths and a size hint, with no in-memory sink.
- `docs/DECISIONS.md` D15 and `docs/PROJECT.md` — the non-goals that bound this work.
- The workspace VitaSDK outside this repo (`../vitasdk/arm-vita-eabi/lib`) — the shipped image and archive libraries, the 4096 px texture ceiling, and the missing LZMA backend.
- MuPDF's AGPL-3.0 licence and the size of a shipped Vita PDF build — why PDF is deferred rather than folded in.

---

## Planning Contract

### Key Technical Decisions

- KTD1. **The card is workspace-local state, not a screen.** A `UiPreview` member of `UiState`, drawn by the workspace between the panes and the dock. Chosen over a new `UiScreen` because key dispatch forks by screen, so a card screen would re-implement the L/R, Square, Triangle, Start and Select behaviour R4 keeps, and because the existing draw order already gives R3's dock and legend without a compositing rule. Governs R3, R4.
- KTD2. **One bounded payload lane carries everything the card draws.** The handoff grows a tagged lane — `PIXELS`, `TEXT`, `HEX`, `ENTRIES`, `STATE` — with two slots, a generation, and the bound path, copying the listing lane's claim-before-release protocol. Chosen over a pixels-only lane plus separate sinks, because text, hex, and entry rows need transport too and three protocols would drift. Governs R3, R21.
- KTD3. **The card snapshots its subject when it binds.** Name, path, type, size, and pane are captured once; the renderer never re-reads the listing arena per frame. A reload that keeps the name rebinds silently, and one that changes or loses the row closes the card as a selection change under R16. Chosen over a live read, which pairs a new row's name with the old row's content. Governs R3, R5.
- KTD4. **Decoding sits in its own layer behind a plain-C contract.** `src/core/previewfmt.c` classifies; `src/decode/` includes the codec headers and implements the contract. Chosen over codecs in `src/core/` (breaks the C-standard-library rule) or in `src/gfx/` (the renderer takes bytes, not files). The layering guard cannot see this, so the architecture table and a numbered decision are the enforcement. Governs R8-R12.
- KTD5. **The filesystem port gains one random-access read.** `FsPort.read_at` takes an absolute offset, never the handle's position, and is implemented in `psp2_fs.c` with a `[C]` for `sceIoLseek` against `sceIoLseek64`, and mirrored in the fake. Chosen over a forward-only pass, which covers no format safely: a ZIP's central directory sits at the end of the file, and the 7z and RAR readers seek as well. Governs R10, R11.
- KTD6. **A remote preview renders from the worker's mirror, not the growing sidecar.** The worker keeps a bounded in-memory mirror (`PREVIEW_MIRROR_BYTES`, 128 KiB) of what it has received and publishes it as text and hex payloads; the spool file is read only after the commit rename. Bytes reach the mirror through a new bounded chunk on the client's transfer event — a pointer and a length valid only during the callback, the same lifetime rule the listing-row event already uses — because the descriptor carries paths and the progress event carries counts, not bytes. Chosen over reading `<target>.vftp.part` while it is still being written, because the port contract says nothing about read-while-append and the failure would surface on hardware. Governs R13.
- KTD7. **The size gate is a sequential preflight.** Before the confirmation the worker calls `ftp_client_size`; the download's own `SIZE` stays the authority and a reply above the confirmed size is cancelled with `ftp_client_cancel`, which reaches the client's local abort and removes the sidecar. A refused confirmation starts no download at all, so no sidecar exists to abort. Chosen over intercepting the client's internal `SIZE` step, which has no event, pause, or callback. Governs R14.
- KTD8. **An unknown size gets a hard ceiling.** When neither the listing nor the preflight produces a size, the preview stops at 5 MB, keeps the decoded prefix, and says it truncated. Chosen over an unbounded pull, which is the failure the 5 MB rule exists to prevent. Governs R14.
- KTD9. **Remote previews coalesce; local ones do not.** A remote file preview starts only after the cursor settles (`PREVIEW_SETTLE_MS`, 250 ms); a local one starts on the key edge. Chosen over a start per key edge, because the d-pad repeats every 100 ms and each start would abort a running transfer. Governs R6.
- KTD10. **A preview occupies the network lane but is not a transfer.** It takes the one lane and shows in the dock under its own word (`PREVIEW` / `PREVIEWED`), keeps `n OF 1`, stays out of the batch counters, and is excluded from the transfer-completion metric. Chosen because `DOWNLOADED` would claim a file the user can reach, and a preview inside a user batch would shift that batch's `n OF m`. Governs R15.
- KTD11. **A remote folder peek never aborts.** It starts only when the client is ready, otherwise refuses with `NETWORK BUSY`; a started peek finishes into its own sink, is discarded if the cursor moved, and never reaches the pane's listing generation. Chosen over aborting, which blocks the next operation for a 250 ms grace and can drop the session on timeout. Governs R20.
- KTD12. **The card's two interrupts are UI-local confirms.** Two additions to the closed enums: a preview-size confirm with a `PREVIEW` choice and CANCEL first, and an install-refusal confirm with a single `CLOSE` choice. The reducer resolves both and no worker command is emitted. Chosen over a status line because the project has exactly one interrupt surface. Governs R14, R24.
- KTD13. **Texture access is an opaque slot API.** Upload, draw, and release take plain bytes and a size; the `vita2d_texture` handle stays private to `draw.c`, and the host shim grows the same three entry points and records the draw as a rectangle in the trace. Chosen over exposing the handle, which would leak `vita2d.h` into the presentation layer. Governs R8.
- KTD14. **The card's geometry lives once.** A `LAYOUT_PREVIEW` surface in `src/gfx/layout.c`, with the numbers settled in `docs/DESIGN.md` under the decision this work adds. Chosen because the CONFIRM panel already keeps its rectangle twice, and that duplication is not repeated. Governs R3.

### High-Level Technical Design

The card is fed by one lane, drawn by one overlay, and bound to one row. The worker owns every read and decode; the main thread owns the pixels and the card.

```mermaid
flowchart LR
  subgraph Worker
    A[preview start] --> B[classify by name and 4096-byte probe]
    B --> C{kind}
    C -->|image| D[decode rows into the frame slot]
    C -->|text / hex| E[fill the mirror]
    C -->|archive / folder| F[read entries into the entry slot]
    D --> G[(payload lane)]
    E --> G
    F --> G
  end
  subgraph Main
    G -->|adopt at frame boundary| H[preview_draw]
    H --> I{kind}
    I -->|pixels| J[draw_texture]
    I -->|text / hex / entries| K[text and rows via the face API]
  end
```

A remote card has five states, and one key covers the two exits:

```mermaid
stateDiagram-v2
    [*] --> Meta: Cross on a remote file
    Meta --> Confirm: size above 5 MB, or unknown
    Meta --> Queued: size known and within 5 MB
    Confirm --> Queued: PREVIEW chosen (CANCEL is first)
    Confirm --> [*]: CANCEL or Circle (row stays selected)
    Queued --> Fetching: lane free
    Queued --> [*]: card closed or cursor moved
    Fetching --> Rendering: bytes arrive, mirror published
    Fetching --> Cancelled: Circle (one press)
    Fetching --> Failed: stated reason, card stays open
    Rendering --> Done: commit rename
    Rendering --> Truncated: 5 MB ceiling with no known size
    Cancelled --> [*]: sidecar removed
    Done --> [*]: Circle closes
```

The gate is the only place where the client is asked a question twice, and the second answer wins:

```mermaid
sequenceDiagram
    participant R as Reducer
    participant W as Worker
    participant C as FTP client
    R->>W: PREVIEW_BEGIN(path)
    W->>C: SIZE path
    C-->>W: 213 size or unsupported
    W-->>R: size known / unknown
    R->>R: confirm when above 5 MB or unknown
    R->>W: PREVIEW_FETCH(path, confirmed_size)
    W->>C: download to sidecar
    C-->>W: SIZE reply inside the download
    alt reply exceeds the confirmed size
        W->>C: cancel
        W-->>R: too large, no partial kept
    else within the confirmed size
        C-->>W: bytes, 4 KiB at a time
        W-->>R: mirror frames
    end
```

### Assumptions

- The 4096 px texture ceiling and a failed texture allocation are both reachable, so the image path refuses above a named pixel cap before it allocates.
- Reading a committed spool is safe because the worker owns the file and no other handle holds it.
- `ftp_client_size` stays available as a sequential preflight, as the upload path already uses it.
- A PKG is the Vita package container with an encrypted item table, so no library in this toolchain lists one.
- The two-zone type pass (D121) has landed; the card body draws through READING and carries no typeface name of its own.

## Implementation Units

### U1. Preview format policy

- **Goal:** One pure classifier decides what the card will do with a row, by name first and bytes second.
- **Requirements:** R9, R10, R12, R24.
- **Dependencies:** None.
- **Files:** `src/core/previewfmt.h`, `src/core/previewfmt.c`, `tools/test/test_previewfmt.c`
- **Approach:**
  - Name gives the candidate: image, text, archive, package, or hex.
  - A 4096-byte probe confirms or overrules it: a ZIP-looking name with non-ZIP bytes is hex, and an extensionless UTF-8 file is text.
  - The package predicate reuses the icon map's package class rather than listing `.vpk` and `.pkg` again (D93).
  - Caps as named constants: `PREVIEW_PROBE_BYTES` 4096, `PREVIEW_TEXT_MAX` 64 KiB, `PREVIEW_MIRROR_BYTES` 128 KiB, `PREVIEW_ENTRY_MAX` 4 MiB, `PREVIEW_PIXEL_MAX` 24 megapixels.
- **Patterns to follow:** `src/core/fileicon.c` — one table, one entry point, a case-folded last-extension read.
- **Test scenarios:**
  - A `.jpg` with JPEG bytes classifies as an image; a `.jpg` holding text falls to hex.
  - An extensionless UTF-8 file classifies as text.
  - A `.txt` in Shift-JIS classifies as hex, not text.
  - A `.zip` whose bytes are not a ZIP classifies as hex.
  - `.vpk` classifies as a listable archive; `.pkg` classifies as a package that cannot be listed.
  - A name with two dots and mixed case resolves on the last extension.
  - An empty file classifies as text and reports zero bytes.
- **Verification:** The classifier is total over the icon map's categories, and no case falls through without a decision.

### U2. Card state, input routes, and the install refusal

- **Goal:** The card opens, follows, closes, and refuses exactly as R1-R7 and R19-R24 describe, without a new screen.
- **Requirements:** R1-R7, R19-R24.
- **Dependencies:** U1.
- **Files:** `src/core/uistate.h`, `src/core/uistate.c`, `src/core/uiact.h`, `src/core/uiact.c`, `src/ui/confirm.c`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`
- **Approach:**
  - `UiPreview` holds the bound row snapshot, the card's state, the entry cursor, and the scroll offset (KTD1, KTD3).
  - A branch at the top of the workspace key handler owns the card's keys before the session-lost and dock branches.
  - The unsafe-name guard moves after the preview branch, so a card opens for those rows while DOWNLOAD, RENAME, DELETE and marking keep refusing them.
  - PREVIEW joins the action table, follows the cursor rather than the marks, and is disabled on the same rows as R2.
  - The install refusal appends a confirm kind and a `CLOSE` choice, resolved in the reducer with no worker command (KTD12).
- **Patterns to follow:** `UI_CONFIRM_DUPLICATE` and its resolver for the confirm chain; `UiActions.source_*` for freezing facts at open.
- **Test scenarios:**
  - Cross on a file opens the card; Cross on a directory opens it and leaves no card (Covers AE5).
  - Cross on a `.vpk` emits the refusal and starts nothing (Covers AE7).
  - Cross on an unsafe remote name opens the card; DOWNLOAD on the same row still refuses.
  - d-pad Down rebinds the card to the next row; the previous row's preview is cancelled first.
  - Circle closes; Circle inside an archive ascends; Circle at the archive root closes.
  - L/R cancels an in-flight preview and rebinds to the other pane's cursor.
  - Triangle closes the card and opens ACTIONS; Square still marks with the card open.
  - Start and Select close the card before opening SERVER and SITES.
  - The stick scrolls the card body, repeats at the workspace cadence, and does nothing when the content fits.
  - Down on the last row enters an active dock; with no active lane it wraps.
  - Arriving at ALL DRIVES leaves preview mode (Covers R23).
  - A session loss closes the card and leaves the pane's reconnect reachable.
  - PREVIEW is disabled on a directory, `..`, the ALL DRIVES root, and a `READING` pane.
- **Technical design:** the key-route table the reducer must implement, one row per key, is the check list this unit is verified against:

| Key | Card state | Reducer case |
|---|---|---|
| Cross | file, image, text, hex | nothing (no Cross in the legend) |
| Cross | folder peek | open the folder, close the card |
| Cross | `..` peek | go to the parent, close the card |
| Cross | archive listing | descend, or render the entry |
| Cross | archive entry | nothing |
| Cross | package | the install refusal |
| Circle | fetching | cancel and close |
| Circle | archive level | ascend |
| Circle | any other card | close |
| L/R | any | cancel, switch pane, rebind |
| Up/Down | archive listing | move the entry cursor |
| Up/Down | any other card | move the pane selection |
| Stick | scrolling body | scroll; inert when it fits |
| Square | any | mark the pane row |
| Triangle / Start / Select | any | close, then open that screen |
- **Verification:** Every row in the key-route table has a reducer case, and no key reachable with the card open is unhandled.

### U3. The preview payload lane

- **Goal:** One bounded, tagged channel carries a card's payload from the worker to the main thread without either side reading the other's state.
- **Requirements:** R3, R13, R20, R21.
- **Dependencies:** None; U7 and U8 consume it.
- **Files:** `src/core/handoff.h`, `src/core/handoff.c`, `src/app/worker.h`, `src/app/app.c`, `tools/test/test_handoff.c`
- **Approach:**
  - A tagged record with two slots, a generation, and the bound path, adopted at a frame boundary (KTD2).
  - Claim the new slot before releasing the old, as the listing lane does; release only after the frame is drawn.
  - Invalidate the lane in the same step that closes the card, rebinds it, or cancels a fetch.
  - Payload buffers are heap-owned by the worker and named in one budget constant, outside the 6 MiB listing arena.
- **Patterns to follow:** `handoff_listing_*` — reserve, publish, adopt, release.
- **Test scenarios:**
  - A publish followed by an adopt yields the published bytes and generation.
  - Adopting a newer slot releases the older one only after the claim succeeds.
  - A second publish before adoption does not overwrite a held slot.
  - A stale generation from a previous row is identifiable and discarded.
  - Closing the card invalidates the lane, and an adopt after that returns nothing.
  - The arena assertion still holds with the new buffers allocated.
- **Verification:** A host test proves two publishes with one adopt never hand the UI a buffer the writer is using.

### U4. Texture primitive and card geometry

- **Goal:** The renderer can draw bytes as an image, and the card has one place its geometry lives.
- **Requirements:** R3, R8.
- **Dependencies:** None; U5 and U7 consume it.
- **Files:** `src/gfx/draw.h`, `src/gfx/draw.c`, `src/gfx/layout.h`, `src/gfx/layout.c`, `tools/preview/vita2d.h`, `tools/preview/vita2d_soft.c`, `tools/test/test_gfx.c`
- **Approach:**
  - Upload, draw, and release take plain bytes plus width and height; the texture handle never leaves `draw.c` (KTD13).
  - Allocation failure returns a plain result the card renders as a stated reason.
  - The shim grows the same three entry points and records the draw as a rectangle so `trace_has_rect` keeps working.
  - `LAYOUT_PREVIEW` is the card's single rect source (KTD14).
- **Patterns to follow:** `draw_tri`'s composition and failure style; the `LAYOUT_*` table's one-rect-per-surface shape.
- **Test scenarios:**
  - A 4 × 4 RGBA upload drawn at a rect records one rectangle at that rect.
  - A zero-size or over-cap upload returns an error and draws nothing.
  - Release twice is safe, and a draw after release draws nothing.
  - The card's rect stays inside the field and above the dock.
- **Verification:** `test_gfx` passes with the shim's new entry points, and no `vita2d_*` symbol appears outside `draw.c`.

### U5. Decode layer and image decoding

- **Goal:** Images and text decode off the main thread into the lane, with caps that refuse rather than exhaust memory.
- **Requirements:** R8, R9, R19.
- **Dependencies:** U1, U3, U4.
- **Files:** `src/decode/decode.h`, `src/decode/image.c`, `src/decode/text.c`, `CMakeLists.txt`, `tools/test/run.sh`, `tools/preview/run.sh`, `tools/test/asan.sh`, `tools/test/tsan.sh`, `tools/test/test_decode.c`
- **Approach:**
  - `src/core/previewfmt.h` stays codec-free; `src/decode/` includes `png.h`, `jpeglib.h`, `turbojpeg.h`, and `webp` (KTD4).
  - Read the header first, refuse above `PREVIEW_PIXEL_MAX`, and only then allocate.
  - JPEG decodes with a scale denominator chosen to land near the card size; PNG and BMP decode row by row into the frame slot; WebP decodes once and is downsampled.
  - EXIF orientation is applied to the frame geometry, never by rotating at draw time.
  - Text decodes UTF-8 into wrapped lines bounded by `PREVIEW_TEXT_MAX`; an invalid sequence abandons the text path for hex.
  - The build, the test runner, and the preview runner learn the new directory in the same change, and the sanitizer scripts gain the decode sources and codec links or `test_decode` cannot link there.
  - Every decode failure records one cause and one stage through the log port, never a raw library string (SC2).
- **Patterns to follow:** the port/adapter split — a plain-C contract in policy, a directory that owns the third-party headers.
- **Test scenarios:**
  - A 100 × 60 JPEG decodes to a frame no larger than the card body.
  - A PNG with an alpha channel composites against the field colour.
  - An EXIF-rotated JPEG reports swapped width and height.
  - A header above the pixel cap refuses with the cap's reason and allocates nothing.
  - A truncated JPEG reports a decode failure rather than a partial frame.
  - UTF-8 with a combining mark wraps without splitting the codepoint.
  - A file with one invalid byte abandons text for hex.
  - A 64 KiB text cap truncates at a line boundary and says so.
  - A corrupt image writes one log line naming the type and the reason, and the card states it.
- **Verification:** `test_decode` runs against fixtures on disk, and the same file renders identically through the host preview.

### U6. Random access and archive browsing

- **Goal:** The port can read at an offset, and archives and folders list their entries without extracting anything.
- **Requirements:** R10, R11, R20, R24.
- **Dependencies:** U1, U5.
- **Files:** `src/platform/fs.h`, `src/platform/psp2_fs.c`, `tools/fake/fake_fs.c`, `src/decode/archive.c`, `src/app/worker.c`, `tools/test/test_ports.c`, `tools/test/test_decode.c`
- **Approach:**
  - One `read_at` member, with the `[C]` naming the seek call and why (KTD5).
  - The fake implements it against the offset its `FsFile` already keeps, so a missing implementation fails a test rather than dereferencing null.
  - Archive open, list, descend, and read-entry, capped by `PREVIEW_ENTRY_MAX`; nesting stops at one archive.
  - VPK lists as a ZIP; PKG reports that it cannot be listed; LZMA 7z reports unsupported rather than empty.
  - A folder peek reuses the same entry sink with its own small cap, whose collector state lives in the worker beside the pane collectors, and it never touches the pane's listing generation (KTD11).
  - Every archive failure records one cause and one stage through the log port (SC2).
- **Patterns to follow:** `ftp_client_list` for a path-scoped read; `fs.h`'s error-enum style for the new member's failures.
- **Test scenarios:**
  - `read_at` at an offset returns the expected bytes and a short read at EOF.
  - A seek past the end returns the port's error, not a wrapped read.
  - A ZIP lists its entries in archive order with sizes.
  - A ZIP whose central directory is intact but whose entry is corrupt reports that entry as unreadable without losing the listing.
  - A 7z without LZMA lists; an LZMA 7z reports unsupported.
  - A `.pkg` reports that its contents cannot be listed.
  - An entry above the cap reports too large and writes nothing (Covers AE2).
  - A folder peek never emits a row into the pane's generation.
  - An unreadable entry keeps the listing and writes one log line with the reason.
- **Verification:** the same archive opens and lists through the fake and through a real card on hardware, with the `[C]` recorded.

### U7. The card renderer

- **Goal:** Every state the contract defines draws, with its own legend and a preview capture.
- **Requirements:** R3, R5, R8-R12, R20-R22.
- **Dependencies:** U1, U2, U3, U4, U5.
- **Files:** `src/ui/preview.c`, `src/ui/preview.h`, `src/ui/workspace.c`, `src/ui/render.c`, `src/ui/actions.c`, `tools/test/test_render_screens.c`, `tools/preview/preview.c`
- **Approach:**
  - The card draws between the panes and the dock, so R3's visibility comes from the order rather than a special case.
  - The band names the pane, folder, and `ROW n OF m` with the selected row.
  - Legends come from R22's state table, including `[X] UP` for `..` and `[O] CANCEL` for a fetch.
  - Empty, decoding, reading, and failed states each get their own string.
  - Each state gets a fixture, a draw assertion, and a preview PNG, per D50.
- **Patterns to follow:** `src/ui/server.c` and `src/ui/actions.c` for panel anatomy; `src/ui/parts.h` for every chrome primitive.
- **Test scenarios:**
  - Each R22 legend renders in its state and no other.
  - The band shows the bound row's name and position.
  - `EMPTY FILE`, `EMPTY FOLDER`, `EMPTY ARCHIVE - 0 ENTRIES`, `DECODING`, `READING`, and the failure reason each render.
  - An image state renders one texture rectangle inside the body.
  - The dock and legend are still drawn with the card open.
  - An archive listing draws the breadcrumb and the entry cursor slab.
- **Verification:** `test_render_screens` passes and `tools/preview/run.sh` writes one PNG per card state.

### U8. The remote preview lane and the size gate

- **Goal:** A remote preview spools, renders as it arrives, gates on size, cancels cleanly, and leaves nothing behind.
- **Requirements:** R13-R18.
- **Dependencies:** U2, U3, U5, U6.
- **Files:** `src/core/xfer.h`, `src/core/xfer.c`, `src/core/ftp/client.h`, `src/core/ftp/client.c`, `src/app/worker.c`, `src/app/app.c`, `src/core/store.h`, `tools/check_worker_stack.py`, `tools/test/test_app_thread_xfer.c`, `tools/test/test_uistate.c`
- **Approach:**
  - The spool path is one reserved slot under the app data folder, never derived from the remote name (KTD6, and R18).
  - The client's transfer event grows a bounded chunk — pointer plus length, valid only inside the callback — and the worker copies it into the mirror (KTD6).
  - `ftp_client_size` runs as a preflight before the confirmation; a refused confirmation starts no download; a download the client rejects on its own `SIZE` reply is cancelled through `ftp_client_cancel` (KTD7).
  - Free space is checked against the confirmed size before the spool opens, and a short volume refuses without creating a sidecar (R17).
  - A hex-classified remote file stops the fetch at `PREVIEW_PROBE_BYTES` and reaches a terminal state (R12).
  - The launch sweep empties the spool folder before the workspace accepts input.
  - `preview_pump` and the decode entry it calls join the measured chain in `tools/check_worker_stack.py`; every buffer they own is heap.
  - The dock word and counter follow KTD10, and the preview records a cause class without joining the completion metric.
- **Patterns to follow:** the upload preflight's size step; `reset_remote_session` for clearing lane state on loss.
- **Test scenarios:**
  - A 600 KB remote image previews as one lane item and leaves the spool empty on close.
  - A 6 MB file opens the confirm; CANCEL starts nothing and leaves no sidecar.
  - A file whose size is unknown confirms, then truncates at the ceiling with the stated reason (Covers AE1).
  - A confirmed size overtaken by the download's own `SIZE` is cancelled and keeps no partial.
  - A hex-classified remote file stops at 4096 bytes and reaches a terminal before the spool is removed.
  - A spool start on a volume short of the confirmed size refuses with the stated reason and creates no sidecar.
  - Circle during a fetch cancels and closes in one press.
  - Moving the cursor during a fetch cancels it before the spool is removed.
  - A preview queued behind an active download states that it is waiting and starts when the lane frees (Covers AE4).
  - A preview does not shift a user batch's `n OF m`.
  - A launch after a crash leaves the spool folder empty.
  - A remote folder peek while the lane is busy reports `NETWORK BUSY` and starts nothing.
  - A network failure leaves the card open with its reason and no sidecar (Covers R19).
- **Verification:** `test_app_thread_xfer` drives the scenarios through `fake_peer`; the build gate measures `preview_pump` in the fixed chain; the console run confirms the seek probe.

## Verification Contract

| Gate | Command | Proves |
|---|---|---|
| Layering guard, docs gate, host suites | `./tools/test/run.sh` | No platform header outside the seven allowed files; every suite green |
| Worker stack budget | `./build.sh` | `preview_pump` joins the measured chain and the sum stays inside the budget |
| Screen states | `./tools/preview/run.sh` | One PNG per card state, drawn from `UiState` alone |
| Sanitizers | `./tools/test/asan.sh`, `./tools/test/tsan.sh` | No leak or data race in the lane and the decode path |
| Console matrix | `docs/VERIFICATION.md` rows, PENDING | The card on hardware: image, text, archive, folder, hex, remote fill, refusal |

Two hardware probes are required before the archive path is claimed: how `sceIoLseek` behaves on `ux0:` for an offset past the end of a file, and whether the same call keeps the handle's position where `read_at` expects it. The spool needs no probe, because the card reads it only after the commit rename.

## Definition of Done

- The card opens, follows, closes, and refuses exactly as R1-R24 state, with the reducer tests listed above green.
- Every card state has a fixture, a draw assertion, and a preview PNG (D50).
- The decode layer, the lane, the `read_at` member, the preview-size confirm with its `PREVIEW` choice, and the install refusal with `CLOSE` each have their numbered decision in `docs/DECISIONS.md`, and `docs/DESIGN.md` holds the card's geometry, input bindings, ledger counts, and legend strings.
- Every decode and archive failure writes one cause-and-stage line to the session log (SC2).
- `docs/ARCHITECTURE.md` carries the new layer and the port member, `docs/THIRD_PARTY.md` names the codec libraries and their licences, and the stale legend sentence in `docs/design/README.md` is corrected.
- `./build.sh` produces one uniquely named VPK and the stack gate passes; no unused library is linked.
- No abandoned attempt code, dead lane slot, or debug path survives in the diff.
- Console rows are added only for behaviour that ran on hardware.
