---
title: UI Type, Icons, and Visual Assets - Plan
type: feat
date: 2026-11-18
topic: ui-type-assets
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
status: approved 2026-11-18; revised and reviewed 2026-12-01; implementation not started
---

# UI Type, Icons, and Visual Assets - Plan

> **Approved 2026-11-18; revised and reviewed 2026-12-01; implementation not
> started.** This
> plan is the source for U1-U10. It was drafted and reviewed on 2026-11-17 and
> 2026-11-18; D105 carries the settled design. The 2026-12-01 revision
> rechecks it against the post-clipboard repository: the remote clipboard
> (D106-D112) and b87 are on the branch, the verification matrix is 35 rows
> with M28-M35 PENDING, and the v1 freeze pass is the only console run (D95).
> The revision folds UTF-8 into the face API, fixes the unit order, assigns the
> freeze-pass rows M36-M38, isolates the Spleen table from the art generator,
> adds the trace face, the path fit, and the `.vftp.old` icon rule, and
> corrects the D105 counts and the live documentation drift.
>
> **How to add to it:** put new items in [Additions](#additions), one row each.
> Every row becomes one unit, with its own evidence and acceptance line. Nothing
> in this pass ships as "misc".

## Revision 2026-12-01

| Area | What changed | Why |
|---|---|---|
| Repository baseline | The plan now starts from b87 and the clipboard branch, not b85 and the pre-clipboard tree. The matrix is 35 rows: 28 `PENDING`, 7 `PART`. | The plan was approved before the remote clipboard landed. The screens it touches now carry clipboard labels, and the board's next action is the freeze pass. |
| Console sequencing | The plan's console rows are **M36-M38** and they run in the one v1 freeze pass with M28-M35 (D95). The plan no longer asks for a separate console run. | D95 makes the freeze build the only console test; an interim run would claim rows the finished product must re-prove. |
| Unit order | UTF-8, tofu, and truncation move into the face API (U2). Units are renumbered U1-U10 in execution order; the icon units are U4-U6 and the documentation/build units are U8-U9. | The reading face cannot draw a name before the decoder exists. The old order put the documentation/build unit before the icon units, and it asked U3 to capture accented and CJK names before U5 added UTF-8. |
| Face API | The trace hook records the face. The workspace path has an explicit draw origin (23.0) and baseline (36.5); the name's draw origin is 8.5. The fit uses the face's glyph width and the correct last-cell correction. | The render suites cannot tell the stencil from Spleen at 1.5 when both report `px 1.5`. The old plan gave the path's cap top but not its draw origin, which the renderer and tests need. |
| Art generator | The Spleen table lives in `src/gfx/font_spleen.c`, outside the launcher-art generator's `font.c` parse. A test checks the generator still reads exactly the 51 stencil glyphs. | The generator splits `font.c` at `GLYPHS[]` and then regexes the rest of the file. A second table in that file could be read into the launcher art. |
| Paths | The workspace local path, remote host, and remote path are fitted with `..` at the reading face's advance; the host is fitted before the path. | `DESIGN.md` says names and paths end in `..`, but `workspace.c` draws the healthy paths unfitted today. |
| Debris | A kept `.vftp.old` aside uses the underlying name's icon. The mapping takes the row's `debris` flag, so `K.BIN.VFTP.OLD` is binary, not unknown. | The last extension is `old`; the aside is the user's file, not an unknown type. |
| Surface ledger | The plan records every data surface's current code position and px, and whether it takes the face. The workspace remote-band host takes the face; the header host, the server client address, the editor preview host, the editor field values, the counts, the explanations, and the clipboard labels stay stencil. | The old list omitted the band host, the client address, the editor field values, and the clipboard's labels. The clipboard's `COPY n`, `SAME SERVER`, and `PASTE IN A LOCAL PANE` strings are labels, not filenames or paths. |
| Counts | The correct figures are **18 absent marks** and **9 more characters, 9 more cells** (26 kept in 28 cells today; 35 kept in 37 cells beside `4.0 MB`). D105 says 19 marks and 11 characters; the plan's own parenthetical said 11 cells. | The stencil has 51 glyphs and misses exactly the 18 listed marks. 28 cells to 37 cells is +9, not +11. |
| Live documents | U8 now updates the yellow risk references to red, the DESIGN band path line, DESIGN's site-name sentence, DESIGN's provenance line, the THIRD_PARTY "Nothing is vendored" line, the ARCHITECTURE gfx row and trace-hook note, and the FIXES b85/D104 lines. The board's 34-row count is corrected to 35 in this revision; U9 takes it to 38. | Those documents had drifted from D105, from the current build, or from the current matrix. |
| Branch | The revision is a docs-only commit on `feat/remote-clipboard`. The implementation starts on a new branch from `main` after the clipboard branch lands. | The visual work stays independent of the clipboard diff and the other sessions. |

## Goal Capsule

- **Objective:** Every filename and path in the micro-step data surfaces reads
  as a name — case preserved, marks drawn, accents drawn, no silent holes — and
  every visual surface (launcher, LiveArea, boot frame, screens, dock, dialogs)
  shares one deliberate language, without changing behaviour. The 3.0 readouts,
  the editor preview host, and the dock's `LOCAL n/m` badge stay stencil; the
  badge repeats the transfer name the subject already carries. Folder and file-type icons join that
  language: one 16 px family, one row rail. The new console rows join the one
  freeze pass (D95).
- **Means:** Spleen 6×12 at the 1.5 step for data strings; the settled 5×7
  stencil stays for chrome, values, and labels; folder and type icons are
  16×16 1-bit masks from two MIT sets plus three drawn shapes; assets stay
  generated, indexed-8-bit, and guarded. The Spleen table is generated into its
  own file so the launcher art cannot read it.
- **Product authority:** `STRATEGY.md` (the console is the workspace),
  `docs/DESIGN.md` (layout law), `docs/DECISIONS.md` D103 and D104 (the shipped
  art), D105 (the type and icon design), and D106-D112 (the clipboard labels
  this plan reviews but does not change).
- **Execution profile:** design first, then one implementation branch, host
  suites and the docs gate on every unit, the console matrix at the v1 freeze
  (D95).
- **Stop conditions:** a geometry change outside `DESIGN.md`; a second writer
  of shared state; a new platform claim outside an adapter; an unlicensed font
  or asset; a visual claim without a host render or console evidence; a
  console row claimed before the freeze pass; a second glyph table inside
  `font.c`; a path left unfitted while `DESIGN.md` says it ends in `..`; a face
  inferred from `px` on the render trace.
- **Not active scope:** behaviour, path rules, transfer policy, server policy,
  screen inventory, input, and the clipboard's behaviour (D106-D112). This
  plan changes how surfaces look, not what they do. Only the clipboard's labels
  are reviewed for the face.

---

## Product Contract

### Summary

The app's in-app type is the last placeholder. The launcher icon, LiveArea page,
gate thumbnail, and boot frame were replaced in b83 (D103, D104) and are
unchanged through b87. The file list still uses the 5×7 display stencil for
filenames: it folds case, drops eighteen marks, has no lowercase or accents, and
advances silently over anything it does not carry. That is a correctness problem
before it is a taste problem, and it is visible in the one place a file manager
must be exact.

This pass replaces the data face, keeps the stencil where it belongs, and gives
the remaining visual additions a home so they land as deliberate changes rather
than a sweep. The remote clipboard (D106-D112) added no user data this plan must
convert; its `COPY n`, `SAME SERVER`, and `PASTE IN A LOCAL PANE` strings are
labels and stay stencil.

The row's left gutter is the second gap. Every entry is a page-shaped blank, so
a folder, a photo, a song, a plugin, a game, a disc image, and an executable look
the same. The icon pass gives each row a 16×16 type mark, drawn from a 1-bit
mask with no runtime asset loading, and moves the mark and risk badges into a
dedicated rail. The batch mark stays a 6×6 square; a star is reserved for a
future favorite, and the risk diamond becomes red. The ALL DRIVES root gets
three storage classes — card, drive, game card — so the mounts stop looking
identical.

### Problem Frame

The stencil was drawn to shout. It has 51 glyphs, is five pixels wide, seven
rows tall, uppercase only, and was authored for labels such as `LOCAL`,
`TRANSFER`, and `DELETE 3 ITEMS`. Filenames are the opposite kind of text:
mixed case, long, full of punctuation, often accented, and read in bulk.

The proof is in the D105 review (U8 adds the sheet):

- `README.md` and `readme.md` render as the same row, because `lookup()` folds
  lowercase away. A remote Unix server can hold both in one folder.
- Eighteen characters ordinary filenames use are absent:
  ``! # $ ' ( ) * ? @ = \ ^ ` { } ~ ; "``. The renderer advances without
  drawing, so `Holiday (2019)` becomes `HOLIDAY  2019 ` with invisible holes.
  The stencil misses 44 printable characters in all; the other 26 are the
  lowercase letters.
- `Pokémon` loses its accent; a CJK name draws nothing and consumes three cells
  per character.
- The name column keeps 26 characters (28 cells with the ellipsis) beside a
  six-cell size such as `4.0 MB`, so a normal Vita backup name gets an ellipsis.

The row budget is hard. The name sits at `y+8` in a 30 px row, leaving 22 px
for the whole glyph box. That is why most open bitmap faces do not fit: a
12-row terminal face is 24 px at 2.0 before the inset. Spleen 6×12 at 1.5 is
18 px, with a 12 px cap on the same 22 px baseline.

### Key Decisions

- **Two faces, two jobs.** The stencil keeps the app's voice: labels, titles,
  values, buttons, the wordmark, and the legend. A reading face takes the
  micro-step data: filenames, paths, hosts, and transfer subjects. The editor
  preview host stays stencil so the field and preview draw one host one way.
  The dock's active transfer name and the confirm item names move to 1.5 in U7; the dock's
  fixed words, counts, pane names, action labels, site names, the `LOCAL n/m`
  badge, and the ACTIONS 3.0 target stay stencil. A name or readout at 2.0 or
  above stays stencil. A face is chosen by role, never by screen or taste.
  Governs R1, R7, R8, R11.
- **Spleen 6×12 at 1.5.** Measured from `spleen-6x12.bdf` 2.3.0: 548 glyphs,
  544 inked, BSD-2-Clause, one leading row, eight-row capitals, six-row
  x-height, three-row descenders, a nine-row ascent, six-pixel advance. At the
  micro step it gives a 12 px cap, a 9 px x-height, a 9 px advance, and 37 cells
  (35 kept + `..`) beside `4.0 MB`. Governs R1-R6.
- **The name drops one ladder step, deliberately.** Names move from
  `PX_LABEL` 2.0 to `PX_MICRO` 1.5. The baseline stays at 22 px; the name's
  cap top moves from `y+8` to `y+10`; the draw origin is `y+8.5`. That is the
  accepted cost for full coverage and nine more characters (nine more cells:
  26 kept in 28 cells today, 35 kept in 37 cells). Governs R1, R7, R9.
- **The path keeps its baseline and changes its top.** The path's cap top is
  `y+24.5`, its draw origin `y+23.0`, its baseline `y+36.5`. The remote-band
  host sits on the same baseline. A path that does not fit ends in `..` at the
  face's advance. Governs R7, R12.
- **Spleen 5×8 is rejected as-is.** It fits at 2.0 with integer scaling and 33
  cells, but all 96 Latin-1 slots are blank (99 blank glyphs in all): `é`
  draws nothing. It stays as the fallback only with a composed accent block.
  Governs R4, R21.
- **The stencil's metrics do not move.** `FONT_GLYPH_H` stays 7, so `LINE_H`,
  `READOUT_STRIDE`, panel rhythm, and every label keep their positions. The
  reading face is a separate table with its own height and advance. Governs
  R9, R10.
- **Assets are generated, guarded, and already shipped.** The launcher and
  LiveArea art from D103/D104 is the baseline. This pass does not redraw it
  unless an addition says so, and any change keeps indexed 8-bit PNGs, the
  generator, and the drift check. The row icons are C masks, not image assets.
  Governs R16.
- **Every addition is a unit.** The remaining icon, asset, and visual items are
  first-class rows in [Additions](#additions), each with a surface, a reason,
  and evidence. The folder and file-type icons are core units (U4-U6), not
  additions. Governs R17.
- **Heroicons for navigation and content, Bootstrap for storage, three drawn
  shapes.** Heroicons 16/solid (MIT) covers the up arrow, the folder, and the
  content types, including plugin (`cpu-chip`), package (`cube`), and exe
  (`window`). The storage classes are Bootstrap Icons (MIT): `sd-card-fill` for
  cards and `device-ssd-fill` for the drive. The gamepad, the disc, and the
  game-card cartridge are drawn on the same grid. Both families are filled
  16 px and MIT. Governs R22-R25, R27.
- **Three storage classes.** `ux0:` and `imc0:` are cards, `ur0:`, `uma0:`, and
  `app0:` are the drive, and `gro0:`/`grw0:` are the game card. The value still
  says `DRIVE`/`DRIVE RO`; the class is shape only. Governs R22, R23.
- **Icons are shapes, not a second colour code.** Files use `C_DIM`; folders,
  volumes, and up use `C_WHITE`; the selected row uses `C_FIELD`. The numeric
  sizes stay white. No file type gets a colour. Governs R26.
- **The risk diamond is red, and it moves to the rail.** The current mark is a
  6×6 yellow diamond at `x+27`, `y+12`. D105 moves it to the shared rail and
  grows it to 8×8 at `x+31`, `y+4`, in `C_RED`. This moves risk out of the
  yellow warning family and into red, which also carries failure and refusal.
  Yellow keeps network activity, waiting local work, and the batch square.
  Governs R25, R26.
- **The batch mark stays a square; the star is a future favorite.** The review
  asked for a star, and a star normally means "favorite", so the 6×6 square
  stays the transient batch mark and the star is deferred to a favorites
  feature. The square is `C_YELLOW` at `x+31`, `y+18`; the name moves to
  `x+42`. Governs R25.
- **The icon is a bitmap, not a runtime asset.** 16×16 1-bit masks live in gfx
  and are drawn with the existing rect primitives. No SVG, PNG, or texture is
  loaded at runtime; the source SVGs, the drawn masks, and the three notices
  are vendored for provenance. Governs R24, R27.
- **The mapping is policy.** `file_icon_for(name, row_type, debris)` lives in
  core, matches extensions case-insensitively and mounts by name, and is
  host-tested across the content types, the three storage classes, and the
  `.vftp.old` aside. The renderer asks for the icon; the row struct does not
  grow. Governs R23, R28.
- **The console rows join the freeze pass.** The plan adds M36 (workspace
  reading face), M37 (icon rail and storage classes), and M38 (reading face on
  the other surfaces). They are PENDING until the one v1 freeze pass (D95).
  Governs R19, R20, R30.
- **The trace records the face.** `FontTraceFn` carries a `FontFace`, so a
  render test proves the face, not just the px. A face inferred from the size is
  rejected. Governs R12, R18.
- **The Spleen table lives in its own file.** `src/gfx/font_spleen.c` is
  generated; the launcher-art generator reads only `font.c` and sees the 51
  stencil glyphs. A test pins that count. Governs R14, R16.

### Requirements

**The reading face**

- R1. Workspace filenames draw in Spleen 6×12 at 1.5, on the row baseline of
  22 px (cap top `y+10`, draw origin `y+8.5`). The selected row is
  field-on-cyan and remains legible.
- R2. Case is preserved. `README.md` and `readme.md` are distinct rows.
- R3. Every printable ASCII mark draws from the face; no character advances
  without ink except the space.
- R4. Latin-1 accented letters draw in lower and upper case (`é É ü Ü ñ Ñ å Å
  ø Ø`, and the rest of the 96 Latin-1 slots; no-break space is blank). A name
  with an accent is not a hole.
- R5. An unsupported codepoint renders one tofu box, not one silent cell per
  UTF-8 byte. The box is a hollow 7×10 px box with a 1 px stroke, inset 1 px in
  the 9 px cell and centred on the 12 px cap band (top `y+2.5` in the 18 px
  glyph box), drawn in the string's colour; Spleen 6×12 has no U+FFFD glyph.
  Names are decoded as UTF-8 at the renderer, and a truncated name is never cut
  mid-codepoint.
- R6. `font_fit_face` truncates at the reading face's 9 px advance and appends
  `..`; the reading face's `..` is 18 px wide at 1.5 (the stencil's is 16.5 px).
  The result never overlaps the size column or the pane edge. The fit uses the
  face's glyph width, not the stencil's last-cell correction.
- R7. Paths (local and remote) and the remote-band host use the reading face at
  1.5, cap top `y+24.5`, draw origin `y+23.0`, baseline 36.5, so sighted names
  in a path are cased and accented too. A healthy path or host that does not
  fit is truncated with `..` at the face's advance; the host is fitted first,
  then the path. The local path fits to the free-space readout's measured left
  edge minus 8 px when the readout is shown; the remote band reserves at least
  12 cells for the path after fitting the site identity; the dock subject and
  path reserve the right readouts' measured width plus 12 px. The error line
  keeps its own fit and its stencil face.
- R8. Values (`3.2 GB`, `DIR`, `DRIVE RO`, `UP`, `ASIDE`), labels, titles,
  buttons, the wordmark, and the legend stay stencil. So do the 3.0 site names
  and selected names, the ACTIONS 3.0 target name and the dock's `LOCAL n/m
  name` badge (the only stencil filenames; the badge repeats the 1.5 subject
  name), the server and client addresses, the header site host, the editor
  preview host (the field and preview draw one host one way), the counts, the
  explanatory body lines, the disabled reasons (including `SAME SERVER`), the
  dock state word and readouts, and the clipboard's labels.
- R9. No pane or row geometry changes: 456×352 panes, 30 px rows, ten visible,
  value right 442, baselines, and the ladder constants. The one row change is
  the icon rail and the name's two-pixel shift in R25.
- R10. `FONT_GLYPH_H` remains 7. The reading face declares its own rows,
  advance, cap height, and x-height; `LINE_H` and `READOUT_STRIDE` do not move.

**The rest of the surfaces**

- R11. The other data surfaces are reviewed against the [surface
  ledger](#surface-ledger) and take the reading face only at `PX_MICRO` 1.5
  where the field is user data: the sites list host and the selected-site card
  host, the server client path, the actions panel path, the actions target
  path, the actions destination, the dock subject and path, and the confirm
  item names and context. The editor preview host stays stencil so the field
  and preview draw one host one way. The dock subject takes the face only
  when it is a transfer item name; the dock's fixed words, counts, pane names,
  action labels, and site names stay stencil. A name or readout at 2.0 or
  above — the site name, the editor's selected site name and field values, the
  server address, the client address, the header host, the counts, the actions
  selected name — stays stencil. The dock's active transfer name and the
  confirm item names move from 2.0 to 1.5; the dock path and the confirm's
  summary context already use `PX_MICRO` and switch face without a size change;
  the cancel/stop body context moves from 2.0 and its `UPLOAD`/`DOWNLOAD` label
  prefix stays stencil. The clipboard labels stay stencil.
- R12. A surface that takes the face is positioned by baseline, not by a
  guessed top; its baseline and the stencil text beside it must agree. The
  render trace records the face and the draw origin.
- R13. A surface that keeps the stencil records why in the surface ledger.

**Provenance and guards**

- R14. The Spleen table is reproducible from a vendored BDF 2.3.0 by a
  generator, and the generator's `--check` mode fails the host gate when the C
  table drifts from the BDF. The BDF's copyright and BSD-2-Clause notice are
  kept. The generated table is sorted by codepoint; the lookup is binary search.
- R15. `LICENSES/SPLEEN-BSD-2.txt` exists and `docs/THIRD_PARTY.md` names the
  face, its version, its source, and the files it enters.
- R16. The launcher art remains generated by `tools/art/build_launcher_art.py`;
  the generator still reads the stencil table explicitly, and the Spleen table
  lives in `font_spleen.c` so the generator's `font.c` parse cannot see it. A
  test pins the generator's 51-glyph read. No new image asset is added; the row
  icons are C masks, so `tools/check_assets.sh` is unchanged.
- R17. Every visual addition has a unit, a surface, a screenshot, and an
  acceptance line; no addition is "while we are here".

**Verification**

- R18. Host tests cover case, every mark, accented names, tofu, truncation at
  9 px, the reading baseline, the trace face, the path fit, the icon mapping
  including the `.vftp.old` aside, the exact mask rows, and the updated render
  traces.
- R19. The full host gate is green: layering, the stack-gate self-test, assets,
  art drift, font drift, docs, and every suite. `build.sh` runs the linked-ELF
  stack gate and packages one VPK.
- R20. The freeze pass records the 1.5 verdict on the PCH-1000 as **M36**: a
  mixed-case name, a selected row, a long name, an accented name, a CJK name, a
  long path, a truncated path, and a tofu box. The project is not `verified`
  without the full matrix pass.
- R21. If 1.5 reads soft on hardware, the documented fallback is Spleen 5×8 at
  2.0 plus a composed accent block (all 96 Latin-1 slots are blank in the
  font); GohuFont 11 at 2.0 is the no-glyph-work option at the cost of taller
  capitals and about 26 cells.

**Icons**

- R22. Every row draws a 16×16 icon: a folder for a directory, an up arrow for
  the `..` row, a plugin for a taiHEN module, and a type for every other file.
  A mount draws its storage class: card, drive, or game card.
- R23. A file's icon comes from its name: case-insensitive, the last extension.
  A dotfile with no other dot, a trailing dot, or an absent extension is
  `generic`; an unrecognised extension is `unknown`. A kept `.vftp.old` aside
  takes the `debris` flag and uses the icon of the name before the suffix; a
  non-debris file with the same name is `unknown`. Categories: text, image,
  audio, video, archive, code, binary, plugin, package, game, disc, exe, generic,
  unknown. Text: `txt`, `md`, `log`, `pdf`, `doc`, `docx`, `rtf`, `csv`, `nfo`;
  image: `png`, `jpg`, `jpeg`, `gif`, `bmp`, `webp`, `tif`, `tiff`, `heic`,
  `avif`; audio: `mp3`, `wav`, `ogg`, `flac`, `m4a`, `aac`, `at3`, `opus`,
  `mid`, `at9`, `vag`, `oma`; video: `mp4`, `mkv`, `avi`, `mov`, `webm`,
  `m2ts`, `mpg`, `wmv`, `pmf`; archive: `zip`, `7z`, `rar`, `tar`, `gz`, `tgz`,
  `bz2`, `xz`, `zst`, `lz`, `cab`; code: `c`, `h`, `cpp`, `py`, `js`, `ts`,
  `json`, `xml`, `html`, `css`, `sh`, `lua`; binary: `bin`, `elf`, `self`,
  `velf`, `sfo`; plugin: `skprx`, `suprx`, `prx`; package: `vpk`, `pkg`; game:
  `gba`, `gb`, `gbc`, `nes`, `sfc`, `smc`, `nds`, `n64`, `z64`, `md`, `gen`,
  `sms`, `gg`, `pce`, `ws`, `ngp`, `3ds`, `cia`, `pbp`, `wbfs`, `wad`, `gcm`;
  disc: `iso`, `cso`, `img`, `mdf`, `nrg`, `dmg`, `cue`, `chd`, `gdi`, `cdi`;
  exe: `exe`, `msi`, `bat`, `cmd`, `com`. `.bin` stays binary. PDFs stay text;
  fonts and VM disks stay `unknown`; no new category. `..` and directories
  never use the extension table. A volume's icon comes from its name: `ux0:`
  and `imc0:` card, `ur0:`, `uma0:`, and `app0:` drive, `gro0:` and `grw0:`
  game card; any other mount is the drive.
- R24. Icons are 16×16 1-bit masks in gfx, drawn with the existing rect
  primitives. No SVG, PNG, or texture is decoded at runtime; no platform header
  enters the table; no per-frame allocation.
- R25. The icon sits at `x+14`, `y+7`. The batch mark is the 6×6 square at
  `x+31`, `y+18`; the risk diamond is 8×8 at `x+31`, `y+4` and is `C_RED`. The
  name moves from `x+40` to `x+42` so the rail has clearance; the value column
  and the 30 px row do not move. The name keeps 35 characters in 37 cells (with
  `..`) beside a six-cell size such as `4.0 MB`; a longer value string reduces
  the name cells, as it does today. The star is not shipped; it is a future
  favorite.
- R26. File icons use `C_DIM`; folder, volume, and up use `C_WHITE`; the
  selected row uses `C_FIELD`. The numeric sizes stay white. The risk diamond
  is `C_RED`; the batch square stays `C_YELLOW`; no file type gets a colour.
- R27. The content and navigation set is Heroicons 16/solid (MIT), fourteen
  files: `arrow-up`, `folder`, `document`, `document-text`, `photo`,
  `musical-note`, `film`, `archive-box`, `code-bracket`, `circle-stack`,
  `cpu-chip`, `cube`, `window`, `question-mark-circle`. The storage pair is
  Bootstrap Icons (MIT): `sd-card-fill` and `device-ssd-fill`. The gamepad, the
  disc, and the game-card cartridge are project masks on the same 16×16 grid.
  The source SVGs, the drawn masks, and all three notices are vendored;
  `docs/THIRD_PARTY.md` names each set, its pinned version or commit, and the
  exact files.
- R28. The mapping is a pure core function, `file_icon_for(name, type,
  debris)`, with host tests: case, dotfile, no extension, trailing dot,
  multi-dot, the generic/unknown split, every category, every mount, row-type
  precedence, and the `.vftp.old` aside.
- R29. The mask table is tested for 19 masks × 16 rows: the exact rows of each
  mask are pinned (a literal table or a checksum), every mask has at least one
  bit, the table count is 19, and the draw placement is asserted on a sample
  row. The selected row uses the field knockout and the square's cutout.
- R30. The freeze pass covers **M37**: every mount the console presents (the
  PCH-1000 proves the card class with `ux0:` and the drive class with `ur0:`,
  `uma0:`, and `app0:`; the game card class with `gro0:`/`grw0:` if a game card
  is inserted; the `imc0:` card row is host-tested), a folder, the up row, a
  text, image, audio, video, archive, code, binary, plugin, package, game, disc,
  exe, generic, unknown, and `.vftp.old` file, a marked row (square), a red risk
  row, and a selected row, judged at 1×.

### Key Technical Decisions

- **KTD1 — Generate the C table from the BDF, in its own file.** Vendor
  `spleen-6x12.bdf` 2.3.0 under `tools/font/`, add
  `tools/font/import_spleen.py`, and emit `src/gfx/font_spleen.c` plus a small
  private header. The table is sorted by codepoint. The alternative — a
  hand-copied table — cannot be re-derived and cannot be checked. This mirrors
  the launcher art's generator and `--check` discipline. The separate file is
  deliberate: the art generator splits `src/gfx/font.c` at `GLYPHS[]` and
  regexes the rest, so a second table there could be read into the launcher.
- **KTD2 — Face-aware text, no hidden state.** Add a `FontFace` enum
  (`FONT_STENCIL`, `FONT_SPLEEN`) and `font_text_face`, `font_width_face`,
  `font_fit_face`, and `font_text_face_baseline`; the existing `font_text`,
  `font_width`, and `font_fit` remain stencil wrappers, so untouched call sites
  do not change. A global "current face" is rejected: it makes a render depend
  on call order. `FontTraceFn` gains a `FontFace` parameter (or a face field in
  the trace record), so a render test can prove which face drew the string.
- **KTD3 — Position the reading face by baseline.** Add
  `font_text_face_baseline(...)` and derive the draw origin from the face's
  nine-row ascent, not its cap height. The row's invariant is the 22 px
  baseline; a face change should not repeat the arithmetic at every call site.
  The name's cap top is `y+10`, its draw origin `y+8.5`; the path's cap top is
  `y+24.5`, its draw origin `y+23.0`, its baseline `y+36.5`. The dock's baseline
  is 464 (subject and path draw origin 450.5). The confirm item names keep
  their 14 px baseline (draw origin `y+0.5`); the context keeps its own
  baseline. The U7 surface ledger gives the exact origin for each surface.
- **KTD4 — Decode UTF-8 at the renderer.** The stencil walks bytes today; the
  reading face walks codepoints. One unsupported codepoint is one drawn tofu
  box (Spleen 6×12 has no U+FFFD glyph). The logic lives in `src/gfx/font.c` (no
  platform header) and is unit-tested with a mixed ASCII/2-byte/3-byte/4-byte
  string. `font_fit_face` copies only complete sequences and appends `..`.
- **KTD5 — Two tables, two metrics, one ladder.** The reading face has
  `FONT_SPLEEN_ROWS 12`, `FONT_SPLEEN_ASCENT 9`, `FONT_SPLEEN_ADVANCE 6`, one
  leading row, cap 8, x-height 6, descender 3, and `FONT_SPLEEN_MAX_RUNS 32`
  (the largest Spleen glyph needs 25). `FONT_GLYPH_H` 7 and the stencil advance
  6 stay. `LINE_H` is a stencil concept and is not reused for a name row. The
  reading face's glyph is 6 px wide at 1.5, so its width is `n * 9` and its fit
  has no stencil-style last-cell correction; the stencil keeps its 5 px glyph
  and 1 px correction.
- **KTD6 — Explicit table markers for tools.** The art generator keeps reading
  `GLYPHS[]` in `font.c`; the new table is in `font_spleen.c`, so the
  generator's split marker and regex cannot reach it. A host test runs the
  generator's `load_glyphs()` (or an equivalent Python check) and asserts 51
  stencil glyphs; the art drift check remains the backstop for a wrong
  wordmark.
- **KTD7 — Two families by role, three drawn shapes.** Heroicons 16/solid
  (MIT) carries navigation and content: `arrow-up`, `folder`, `document`,
  `document-text`, `photo`, `musical-note`, `film`, `archive-box`,
  `code-bracket`, `circle-stack`, `cpu-chip`, `cube`, `window`,
  `question-mark-circle`. Bootstrap Icons (MIT) carries the storage pair
  (`sd-card-fill`, `device-ssd-fill`), because Heroicons has no card or drive
  vocabulary. The gamepad, the disc, and the game-card cartridge are drawn on
  the same grid. The star is not in this pass; it is reserved for a future
  favorite. A third family is rejected.
- **KTD8 — Vendored SVGs, committed masks, no runtime loader.** Rasterise the
  fourteen Heroicons and two Bootstrap device icons once at 16×16 with a 50 %
  alpha threshold, commit the 16-row masks, and keep the source SVGs plus the
  conversion recipe under `tools/icons/`. The gamepad, disc, and cartridge are
  drawn in `tools/icons/project/` and join the table. A build-time rasteriser is
  not worth a dependency for sixteen fixed icons; the sources, the drawn masks,
  and the notices are the provenance. A host test pins the exact rows of every
  mask, not just that it has a bit. `docs/THIRD_PARTY.md` pins the Heroicons and
  Bootstrap versions or commit SHAs.
- **KTD9 — A badge rail, the square, and a two-pixel name shift.** The icon ends
  at `x+30`; the square and the red risk share the `x+31` rail; the name moves
  to `x+42`. The square is 6×6 at `y+18`; the diamond is 8×8 at `y+4`; the icon
  is 16×16 at `y+7`. The rail is the tightest part of the row, so the render is
  the gate. The star is a future favorite, not a batch mark. The layout
  constants are `LAYOUT_ROW_NAME_X 42`, `LAYOUT_ROW_ICON_X 14`,
  `LAYOUT_ROW_MARK_X 31`, `LAYOUT_ROW_RISK_X 31`, `LAYOUT_ROW_ICON_Y 7`,
  `LAYOUT_ROW_MARK_Y 18`, `LAYOUT_ROW_RISK_Y 4`.

### Units

**U1 — Import the face.**
Vendor `spleen-6x12.bdf` 2.3.0 under `tools/font/`, add the generator and the
sorted `src/gfx/font_spleen.c`/`.h`, the BSD-2 notice, and
`docs/THIRD_PARTY.md` entries. Add the font drift check to `tools/test/run.sh`.
No call site changes. Tests: table count (548), inked count (544), the
ascent/cap/x-height/descender/advance metrics, the generated table's maximum
run count (25 ≤ 32), `--check` drift, the font drift gate, and the art
generator's 51 stencil glyphs. Exit: the host gate is green and nothing on
screen has changed.

**U2 — Face-aware text, UTF-8, and measure.**
Add the `FontFace` enum, the `_face` text/width/fit functions, the baseline
variant, the reading metrics, the UTF-8 decoder, the 7×10 px hollow tofu box
from R5, and the trace face. Existing wrappers keep every current call site
identical. Tests: stencil output is byte-identical for a sample; the reading
face measures 9 px per cell at 1.5 with an 18 px box, 12 px cap, and 9 px
x-height; `fit` truncates correctly at both faces and never cuts a codepoint; a
mixed ASCII/2/3/4-byte string; an unsupported codepoint is one 7×10 px box; the
trace records the face. Exit: the app renders exactly as before; no call site
uses the face yet.

**U3 — The workspace panes.**
Switch row names, the local path, the remote-band host, and the remote path;
set the name's draw origin to `y+8.5` (baseline 22) and the path's to `y+23.0`
(baseline 36.5); use `font_fit_face` for the name at its `x+40` position; fit
the healthy path and host with `..` at the face's advance, host first; keep the
error line, free-space readout, and band counts stencil. Update
`test_render_workspace` and the screen traces for the new px, y, face, and
strings. U6 moves the name to `x+42` with the rail; it does not change the
fit. Add a 2× scale option to `tools/preview` (1920×1088; every rectangle and
line doubled) in this unit, and add trace assertions for a 40-cell local path
beside `FREE 23.4 GB` and a long remote identity beside a deep path. Capture
1:1 and 2× renders of the workspace in local and remote mode, the selected row,
a long name, an accented name, a CJK name, a tofu box, a long path, and a
truncated path. Exit: the pane reads as a file list, no geometry moves, the
size column still aligns, and a long path ends in `..`.

**U4 — Vendor the icon contract and masks.**
Add `src/core/fileicon.h` with the `FileIcon` enum (no logic), vendor the
fourteen Heroicons 16/solid SVGs and the two Bootstrap device SVGs under
`tools/icons/`, add both MIT notices and the conversion recipe, draw the
gamepad, disc, and cartridge under `tools/icons/project/`, and add
`src/gfx/file_icons.c`/`.h` with the 16×16 masks and `file_icon_draw`. The enum
lives in core; `gfx/file_icons.h` includes it (details depend on policy), and
gfx calls no core function. Tests: the exact 19 × 16 rows, at least one bit
each, the table count, the source SVGs' 16×16 viewBox, both notices, and the
draw placement on a sample. Exit: no row draws an icon yet; the enum, table,
and notices are in place.

**U5 — The extension and mount mapping.**
Add `src/core/fileicon.c` with
`FileIcon file_icon_for(const char *name, UiRowType type, int debris)`, the
extension table from R23, the generic/unknown split, the full text, image,
audio, video, archive, code, binary, plugin, package, game, disc, and exe sets;
the mount table (`ux0:`/`imc0:` card, `ur0:`/`uma0:`/`app0:` drive,
`gro0:`/`grw0:` game card); and the `.vftp.old` rule. `.bin` stays binary. Tests
in `test_fileicon.c` (core-only, the generic host branch): every extension
category, case, dotfile, no extension, trailing dot, multi-dot, the
generic/unknown split, every mount, the type precedence, and the debris rule
(`K.BIN.VFTP.OLD` with `debris=1` is binary; without it, unknown). Exit: the
mapping is proven without touching the renderer.

**U6 — Draw the icon rail.**
Draw the icon at `x+14`, `y+7` in `workspace.c`; draw the 6×6 square at
`x+31`, `y+18` and the red 8×8 risk at `x+31`, `y+4`; move the name to `x+42`;
set folder, volume, and up to white and files to dim; the selected row uses
`C_FIELD` and keeps the square/diamond field cutouts; add the layout constants
from KTD9 and move the name to `x+42`; the name's `font_fit_face` fit is
already in U3. Update the render traces and capture the screenshots for the U8
sheet. Capture 1:1 and 2× renders, using the 2× scale option added in U3, of
the ALL DRIVES root with the mounts the console presents in three classes, both
panes with a folder, the up row, every category, a plugin, a game, a disc, an
exe, generic, unknown, a `.vftp.old` aside, a marked row, a red risk row, and a
selected row. Exit: the type reads, the storage classes are distinguishable,
the square does not crowd the name, and the host suite is green.

**U7 — The other surfaces, one at a time.**
Review, decide, and record the [surface ledger](#surface-ledger): the sites
list host, the selected-site host, the editor preview host, the server client
path, the actions panel path, the actions target path, the actions destination,
the dock subject and path, and the confirm item names and context. The dock's
active transfer name and the confirm item names move from 2.0 to 1.5; the dock
path and the confirm's summary context already use `PX_MICRO` and switch face
without a size change; the cancel/stop body context moves from 2.0 and its
`UPLOAD`/`DOWNLOAD` label prefix stays stencil. The dock's idle/waiting labels,
counts, pane names, action labels, and site names stay stencil; give the dock
panel a per-string face so a caller can pass a data name or a label. Add render
assertions for `SERVER OFF`, `1 CLIENT`, `COPY`, `NO SITES`, `REMOTE`,
`3 ITEMS`, the badge, and a long dock subject beside `1 OF 2`. Draw the confirm item size
cell at `y+3.5` so it shares the name's 14 px baseline, and derive the name's
fit from the size cell's left edge (750 minus the measured size width and the
gap) rather than the fixed 500 px. The actions destination sits at 224, not the
target path's 126. The site names, the editor preview host, the editor field
values, the server address, the client address, the header host, the counts,
the explanations, and the clipboard labels stay stencil. For each: take the face or keep the stencil
(R13), position by baseline (R12), fit where a string can overflow, and add a
screenshot. Exit: every surface in the ledger has a recorded decision; the dock
and the confirm are converted at 1.5; no screen is half-converted; the confirm
name and size share their baseline and the name's fit ends before the size
cell.

**U8 — Documentation and assets.**
Verify D105, `DESIGN.md`'s type/row spec, and the plan index as landed. Add a
dated D105 amendment that corrects the two counts (eighteen absent marks; nine
more characters and nine more cells; 35 kept in 37 cells beside `4.0 MB`) and
splits generic/unknown in the extension-map line; do not silently rewrite the
decision's history. Fix DESIGN's band path line from `y+26` to `y+24.5` (cap
top; draw origin 23.0, baseline 36.5), drop site names from its type section
and name the surfaces that stay stencil, including the ACTIONS 3.0 target and
the `LOCAL n/m` badge, and add a provenance line: D105 landed before the code;
U3 and U6 replaced the stencil, the yellow diamond, and the x 19/x 27 badges.
Add the design sheet with the before/after, the icon set, and the tofu box
under `docs/design/`, plus its index row. Update `docs/THIRD_PARTY.md` (change
"Nothing is vendored" to the three vendored sets), the three `LICENSES/`
notices, the ARCHITECTURE gfx row and trace-hook note, and the AGENTS directory
map. Update the live risk-colour references to red: AGENTS.md Safety 4,
DESIGN's unsafe-row section and risk-marks section, ARCHITECTURE's risk mark
lines, VERIFICATION.md M23, the v1 plan's R71 and its selection-and-palette
row, and a D105 superseding note to the v1 plan's KTD24 (the square stays
yellow; the diamond is red at x 31, y+4; the rest of KTD24 stands). Add R64's
face requirement: the 5×7 stencil keeps labels, titles, values, and buttons;
Spleen 6×12 at 1.5 carries filenames, paths, and hosts; drop the `uppercase
ASCII labels` claim for data strings. Correct the FIXES current
artifact (b85) and decision range (D104), and add the case/mark failure as a
`HOST` fix. Confirm the board's 35-row count (corrected in this revision); U9
takes it to 38. Update the plan index. Add a semantic read of the row baseline and the risk
colour. Exit: the docs gate is green and the semantic read passes.

**U9 — Build and the freeze-pass rows.**
Build one VPK, confirm the font and icon tables are linked into the eboot and
the three notices are present in `LICENSES/` and named by `THIRD_PARTY.md` (do
not add licence files to the VPK), and add the freeze-pass rows:

- **M36 — Workspace reading face.** A mixed-case name, a long name, an accented
  name, a CJK name, a tofu box, a long path, a truncated path, a selected row,
  and the size column, judged at 1×.
- **M37 — Icon rail and storage classes.** Every mount the console presents in
  its class, a folder, the up row, every category including generic and
  unknown, a `.vftp.old` aside, a marked row, a red risk row, and a selected
  row, judged at 1×.
- **M38 — Reading face on the other surfaces.** The sites list host, the
  selected-site card host, the server client path, the actions panel path, the
  actions target path, the actions destination, the dock subject and path at
  1.5, and the confirm item names and context; the 3.0 readouts, the editor
  preview host, the field values, the confirm sizes, and the clipboard labels
  stay stencil.

Update the matrix tally to 31 `PENDING` / 7 `PART` (38 rows) and the board's
row count. The rows run in the one v1 freeze pass with M28-M35 (D95); no
interim console run claims them. Keep the unstripped ELF. Exit: the new
artifact is named, the rows are written, and `verified` is claimed only after
the freeze pass.

**U10 — The additions.**
One unit per row in [Additions](#additions), in the agreed order. Each unit:
change, screenshot, acceptance line, and its own commit. Exit: the addition is
visible, documented, and does not silently alter a settled surface.

### Additions

The place for the remaining design and asset work. One row per item. Fill the
columns; I will turn each into a unit with a concrete file list and a test or
screenshot gate.

The folder, plugin, game, disc, exe, and storage-class requests are **U4-U6**,
not additions; they are part of the core visual pass. No additions are queued as
of 2026-12-01. The table stays for later items.

| ID | Item | Type | Surface | Why | Evidence | Unit |
|---|---|---|---|---|---|---|
| A1 | | | | | | |
| A2 | | | | | | |
| A3 | | | | | | |

Type is one of `fix`, `add`, `change`. Surface is a screen, the launcher, the
LiveArea page, the boot frame, a repo image, or the design docs. Evidence is the
screenshot, the console run, or the test that proves it. If an item is a new
screen or a geometry change, stop: it needs its own decision and plan before it
enters this table.

### Surface ledger

The current code is the baseline. Positions are pane- or row-relative; the
renderer adds the region origin. The "Draw origin" is what the trace records,
not the cap top. This table is the evidence for U7's decisions.

| Surface | Current code | Decision | Baseline / draw origin |
|---|---|---|---|
| Workspace row name | `workspace.c`, `x+40`, `y+8`, `PX_LABEL` 2.0 | Spleen 1.5, `x+42` after U6 | 22 / `y+8.5`; cap top `y+10` |
| Workspace local path | `workspace.c`, `y+26`, `PX_MICRO` 1.5 | Spleen 1.5, fitted with `..` | 36.5 / `y+23.0`; cap top `y+24.5` |
| Workspace remote host | `workspace.c`, `y+26`, `PX_MICRO` 1.5 | Spleen 1.5, fitted before the path | 36.5 / `y+23.0` |
| Workspace remote path | `workspace.c`, `y+26`, `PX_MICRO` 1.5 | Spleen 1.5, fitted with `..` | 36.5 / `y+23.0` |
| Workspace error line | `workspace.c`, `y+26`, `PX_MICRO` | Stay stencil | It is a message, not a name or path |
| Workspace free space, `FIRST 2000`, `n MARKED` | `workspace.c`, `y+11.5`/`y+26`, `PX_MICRO` | Stay stencil | Values and labels |
| Sites list site name | `sites.c`, `y+8`, `PX_LABEL` 2.0 | Stay stencil | A 2.0 name; the selected card uses `PX_VALUE` 3.0 |
| Sites list host | `sites.c`, `y+11.5`, `PX_MICRO` 1.5 | Spleen 1.5, fitted | 22 / `y+8.5` |
| Selected-site card name | `sites.c`, 100, `PX_VALUE` 3.0 | Stay stencil | A readout |
| Selected-site card host | `sites.c`, 128, `PX_MICRO` 1.5 | Spleen 1.5, fitted | 138.5 / 125.0 |
| Editor selected name | `editor.c`, 100, `PX_VALUE` 3.0 | Stay stencil | A readout |
| Editor preview host | `editor.c`, 128, `PX_MICRO` 1.5 | Stay stencil; the field and preview draw one host one way | 138.5 / 128.0; no change |
| Editor field values | `editor.c`, `PX_LABEL` 2.0 | Stay stencil | Input controls; a mid-row face change would break the field rhythm |
| Server address | `server.c`, 156, `PX_VALUE` 3.0 | Stay stencil | A readout |
| Server client address | `server.c`, 108, `PX_LABEL` 2.0 | Stay stencil | A readout, not a path |
| Server client path | `server.c`, 133.5, `PX_MICRO` 1.5 | Spleen 1.5, fitted to the panel | 144 / 130.5 |
| Actions panel path | `actions.c`, 102, `PX_MICRO` 1.5 | Spleen 1.5, fitted | 112.5 / 99.0 |
| Actions target path | `actions.c`, 126, `PX_MICRO` 1.5 | Spleen 1.5, fitted | 136.5 / 123.0 |
| Actions destination | `actions.c`, 224, `PX_MICRO` 1.5, right-aligned at 928 | Spleen 1.5, fitted between `DESTINATION` and the right edge | 234.5 / 221.0 |
| Actions selected name | `actions.c`, 148, `PX_VALUE` 3.0 | Stay stencil | A readout |
| Dock subject — active transfer name | `dock.c`, 450, `PX_LABEL` 2.0 | Spleen 1.5, fitted; the path gets the remainder | 464 / 450.5; cap top 452 |
| Dock subject — idle/waiting label and `n ITEMS` count | `dock.c`, 450, `PX_LABEL` 2.0 | Stay stencil | Pane names, site names, action labels, `SERVER`/`n CLIENTS`, and counts |
| Dock path | `dock.c`, 453.5, `PX_MICRO` 1.5 | Spleen 1.5, fitted | 464 / 450.5 |
| Dock state word, readouts, line three | `dock.c`, `PX_LABEL`/`PX_MICRO` | Stay stencil | Labels and values, including the `LOCAL n/m` label and the badge's embedded name (it repeats the 1.5 subject) |
| Confirm item names | `confirm.c`, item `y`, `PX_LABEL` 2.0, fitted at 500 px | Spleen 1.5, fitted from the size cell's left edge | 14 / `y+0.5`; cap top `y+2` |
| Confirm item size | `confirm.c`, item `y`, `PX_MICRO` 1.5, right-aligned at 750 | Stay stencil; draw at `y+3.5` | 14 / `y+3.5` |
| Confirm context (summary at 168) | `confirm.c`, 168, `PX_MICRO` 1.5 | Spleen 1.5 for the user-data part; the label prefix stays stencil | 178.5 / 165.0 |
| Confirm context (cancel/stop body at 196) | `confirm.c`, 196, `PX_LABEL` 2.0 | Spleen 1.5 for the transfer name; the `UPLOAD`/`DOWNLOAD` label prefix stays stencil | 210 / 196.5 |
| Confirm title, warning, explanations | `confirm.c`, `PX_VALUE`/`PX_LABEL` | Stay stencil | Labels |
| Clipboard labels | `dock.c`, `actions.c`, `confirm.c`, `PX_MICRO`/`PX_LABEL` | Stay stencil | `COPY n`, `SAME SERVER`, `PASTE IN A LOCAL PANE`, `RECEIVES THE SERVER ITEMS HERE.` are labels, not names or paths |

### Resolved in the review

1. **Scope.** Workspace panes first; the other data surfaces are a per-screen
   review. The confirm and the dock follow at 1.5 when that review reaches
   them.
2. **Unsupported characters.** One 7×10 px hollow tofu box per codepoint.
3. **Size column.** Numeric sizes stay white.
4. **Hardware fallback.** Wait for the freeze pass; Spleen 5×8 at 2.0 plus
   accents is documented, not built.
5. **Icon family.** Heroicons for navigation and content, Bootstrap for the
   storage pair, three drawn shapes (gamepad, disc, cartridge).
6. **Plugin.** `cpu-chip`, one icon for `skprx`, `suprx`, and `prx`.
7. **Star.** Reserved for a future favorite; the batch mark stays the 6×6
   square.
8. **Rail.** Square and red risk at x 31; name x 42; icon x 14.
9. **Icon colour.** Folder, volume, and up white; files dim; selected field.
10. **Game and disc.** Drawn gamepad and drawn disc.
11. **Volumes.** Three classes: card (`ux0:`, `imc0:`), drive (`ur0:`, `uma0:`,
    `app0:`), game card (`gro0:`, `grw0:`). The class is shape only.
12. **Extra categories.** None; PDFs stay text, fonts and VM disks stay
    unknown.
13. **Extensions.** Added `at9`, `vag`, `oma`, `pmf`, `pbp`, `chd`, `gdi`,
    `cdi`, `wbfs`, `wad`, `gcm`; `.bin` stays binary.
14. **Additions.** None in this pass.
15. **Baseline API.** A baseline-positioned entry point.
16. **Spleen provenance.** Vendored BDF plus a generator with `--check`; the
    table lives in `font_spleen.c`.
17. **Art generator guard.** The generator still reads exactly the 51 stencil
    glyphs; the Spleen table is out of its reach.
18. **Trace face.** The render trace carries the face, not just the px.
19. **Path fit.** Healthy paths and the remote host end in `..` at the face's
    advance inside the R7 fit budgets; the host is fitted first.
20. **Debris.** A `.vftp.old` aside uses the underlying name's icon.
21. **Freeze pass.** The plan's console rows are M36-M38 and run in the one v1
    freeze pass (D95); no interim run.
22. **Counts.** 18 absent marks; 9 more characters and 9 more cells; 35 kept in
    37 cells beside `4.0 MB`.
23. **Surface table.** The 2.0+ readouts, the field values, the editor preview
    host, the explanations, and the clipboard labels stay stencil; the 1.5
    hosts and paths elsewhere take the face.

### Deferred

- The star/favorite feature; the mask is not shipped.
- The Spleen 5×8 fallback; it needs its own row spec, accent block, and unit if
  1.5 fails.
- The GohuFont 11 fallback; it is the no-glyph-work option at 2.0 with taller
  capitals and about 26 cells.
- The `imc0:` console leg is BLOCKED on a PCH-1000 (M24). The card class is
  host-tested; the v1 exit needs a PCH-2000 run or a decision that supersedes
  D95 for that leg. The M37 row covers the mounts the console presents.

### Verification Contract

**Host.** `./tools/test/run.sh` must be green after every unit: the layering
guard, the stack-gate self-test, the asset guard, the art drift check, the font
drift check, the docs gate, and every suite. `./build.sh` runs the linked-ELF
stack gate and packages one VPK. New coverage: the Spleen table and metrics,
the art generator's 51 stencil glyphs, case, marks, accents, tofu, truncation at
9 px, the reading baseline, the trace face, the path fit, the icon mapping
including the `.vftp.old` aside, the exact rows of the 19 masks, the mount
mapping, the icon rail placement, and the updated render traces.

**Visual.** 1:1 and 2× renders for the workspace (local, remote, selected, long
name, accented, CJK, tofu, long path, truncated path), the sites list, the
editor, the server, the actions, the dock and confirm at 1.5, and the icon rows
(the mounts the console presents in three classes, folder, up, every category
including generic and unknown, plugin, game, disc, exe, `.vftp.old`, marked, red
risk, selected). The 2× mode is the preview tool's scale option added in U3.
The before/after sheet and the icon set live beside the plan and in
`docs/design/` with its index row.

**Console.** The plan adds M36 (workspace reading face), M37 (icon rail and
storage classes), and M38 (reading face on the other surfaces). They are
PENDING and join the one v1 freeze pass with M28-M35 (D95); no interim build
claims them. The PCH-1000 covers the mounts it presents: `ux0:` card;
`ur0:`, `uma0:`, and `app0:` drive; `gro0:`/`grw0:` game card if a game card is
inserted. The `imc0:` card row is host-tested and BLOCKED on this console per
M24. Record the 1.5 verdict, the icon legibility, the storage classes, and any
softness in `docs/VERIFICATION.md`. `[C]` claims stay in adapters; this is a
rendering change with no platform API.

**Release.** One uniquely named VPK, one artifact in `build/`, the unstripped
ELF kept. The project stays `building` until every matrix row passes.

### Risks

| Risk | Mitigation |
|---|---|
| 1.5 reads soft for primary text on the panel | The freeze-pass M36 check; Spleen 5×8 at 2.0 plus accents is the fallback (R21) |
| Spleen's lowercase is less legible at 12 px than the survey suggests | The 2× preview mode and the console run; Gohu 11 is the taller alternative |
| The lighter name weight beside the stencil sizes | Numeric sizes stay white; the 1× console run checks the balance |
| A second glyph table breaks the art generator's parser | KTD1/KTD6: the table lives in `font_spleen.c`; a test pins the generator's 51 stencil glyphs; the art drift check stays |
| The trace cannot tell the stencil from Spleen at 1.5 | KTD2: `FontTraceFn` carries the face; the render suites assert it |
| A healthy path runs under the pane edge | R7/U3: the fit budgets, then `font_fit_face` fits the host before the path; the long-path tests |
| A `.vftp.old` aside reads as unknown | R23/U5: the `debris` flag selects the underlying name; the test covers both |
| The mapping test cannot link into the generic runner | U5 keeps `test_fileicon.c` core-only; U4 keeps the mask test in `test_gfx`; U6 keeps the rail test in `test_render_workspace` |
| The icon masks are hand-edited or under-tested | KTD8/R29: the exact 16 rows of every mask are pinned, not just one bit |
| The plan's console rows are run early | R19/R20/U9: the rows are PENDING and join the D95 freeze pass |
| The live docs still call the risk mark yellow | U8 updates AGENTS, DESIGN, ARCHITECTURE, VERIFICATION, the v1 plan, and the KTD24 note |
| The 35-character claim is false for a long size string | R25 qualifies it beside `4.0 MB`; the value width reduces the name cells, as today |
| The D105 count correction erases history | U8 adds a dated amendment instead of rewriting the decision |
| The clipboard labels are converted by taste | The surface ledger records them as labels; U7 keeps them stencil |
| The `imc0:` row cannot run on the PCH-1000 | M24 is BLOCKED; the card class is host-tested; the v1 exit needs a PCH-2000 or a superseding decision |
| The two faces are mixed by taste, screen by screen | Role rules R8/R11 and the surface ledger |
| Licence or provenance drift | The vendored BDF, the three notices, the pinned icon versions, and `THIRD_PARTY.md` |
| Scope creep in the additions | One unit per row, each with a screenshot and acceptance |
| The 31-39 rail crowds the name at x 42 | The U6 screenshot gate; the 1× console run |
| The deferred star leaves the batch mark as a square | A future favorite needs its own decision; the star is not shipped |
| The red risk diamond shares the failure colour | The diamond shape and the row context distinguish it; the palette docs record the change |
| The plugin chip reads as hardware, not a plugin | The puzzle alternatives are recorded; the chip is chosen for 16 px |
| A second icon family for storage devices looks mixed | Both families are filled 16 px and MIT; the ALL DRIVES contact sheet is the gate |
| The game-card cartridge is the only drawn storage icon | The 1× ALL DRIVES run; the cartridge shape is the same one used for the game class |
| Filled icons read heavier than the HUD's lines | Navigation white, files dim; the row render, not the strip |
| Mask provenance or a wrong icon file | Vendored SVGs, the conversion recipe, the MIT notices, and the exact-row tests |
| Doc conflicts with other active sessions | The revision is a docs-only commit on `feat/remote-clipboard`; the implementation starts on a new branch from `main` after the clipboard branch lands |
| The FIXES/THIRD_PARTY/ARCHITECTURE lines stay stale | U8 owns the b85, D104, "Nothing is vendored", gfx-row, and trace-hook corrections |

### Sequencing

1. **Phase 0 — Brainstorm.** This document and the resolved decisions. No code.
2. **Phase 1 — Foundation.** U1-U2: the table, the licence, the face API, the
   UTF-8 decoder, the metrics. The screen is unchanged.
3. **Phase 2 — Workspace.** U3: names, paths, the host, the fit, the
   screenshot gate.
4. **Phase 3 — Icons.** U4-U6: the enum, the vendored masks, the mapping, the
   rail.
5. **Phase 4 — Surfaces.** U7: the per-surface review and the dock/confirm
   conversion.
6. **Phase 5 — Docs and build.** U8-U9: the D105/DESIGN/risk docs, the design
   sheet, the VPK, the freeze-pass rows.
7. **Phase 6 — Additions.** U10, only if the table gains a row.

The type and icon changes are one commit series; the additions do not ride on
it. The plan revision is a docs-only commit on `feat/remote-clipboard`. The
implementation starts on a new branch from `main` after the clipboard branch
lands (or from the clipboard branch if the owner merges it first), so the
visual work stays independent of the clipboard diff and the other sessions.

### Documentation Duties

- **Decision entry:** D105 is the settled decision for the two faces, Spleen
  6×12 at 1.5, the name's step and baseline, the fallback, the icon family, the
  1-bit mask pipeline, and the x 42 rail. U8 corrects its two counts and its
  generic/unknown line with a dated amendment; no new decision is needed unless
  the owner changes the design. The v1 plan's KTD24 gets a D105 superseding
  note (the square stays yellow; the diamond is red at x 31, y+4; the rest of
  KTD24 stands).
- **`docs/DESIGN.md`:** the type constraint, the workspace row spec (name 1.5,
  cap top `y+10`, baseline 22, draw origin 8.5), the icon column (16×16 at
  x 14, y 7), the rail at x 31, the name at x 42, the path line (cap top
  `y+24.5`, draw origin 23.0, baseline 36.5), and the surfaces that stay
  stencil. Add the provenance line: D105 landed before the code; U3 and U6
  replaced the old row, the yellow diamond, and the x 19/x 27 badges.
- **`docs/design/`:** the sheet with the shipped stencil, the proof, the Spleen
  pane, the rejected faces, and the icon row set; the additions' screenshots;
  the README index row.
- **`docs/THIRD_PARTY.md` and `LICENSES/`:** Spleen 6×12 2.3.0 (BSD-2-Clause),
  Heroicons 16/solid (MIT, pinned version or commit), and Bootstrap Icons (MIT,
  pinned version or commit), with sources, the fourteen navigation/content
  files, the two storage files, and a note for the three drawn masks. Change
  the "Nothing is vendored" line.
- **`docs/ARCHITECTURE.md`:** the gfx row now carries the two faces and the
  1-bit icon masks; the trace hook records the face; the new files are
  `src/gfx/font_spleen.c`, `src/gfx/file_icons.c`, and
  `src/core/fileicon.c`.
- **`AGENTS.md`:** Safety 4's yellow risk mark becomes red; the directory map
  adds `tools/font/`, `tools/icons/`, the two gfx files, the core file, and the
  three licences.
- **`docs/VERIFICATION.md`:** M23's yellow risk mark becomes red; M36-M38 are
  added with their pass conditions; the tally becomes 31 `PENDING` / 7 `PART`
  (38 rows); the freeze pass records the 1.5 verdict.
- **The v1 plan:** R71's yellow risk mark becomes red; the selection-and-palette
  row's "yellow activity and risk" becomes "yellow activity, red risk"; KTD24
  gets the D105 note; R72's "warning mark" needs no colour change. R64's face
  requirement is qualified: the 5×7 stencil keeps labels, titles, values, and
  buttons; Spleen carries filenames, paths, and hosts; the `uppercase ASCII
  labels` claim no longer covers data strings.
- **`docs/FIXES.md`:** the case and mark failures as a fixed visual defect,
  `HOST` until the freeze pass; correct the b85 current-artifact line and the
  D104 decision range.
- **`PROJECTS.md`:** the board row and the log entry after every job; the
  matrix count is 35 now (corrected in this revision) and 38 once U9 adds
  M36-M38; the old U6 reference is U8.
- **The plan:** this file, under `docs/plans/`; it is the source for U1-U10.

### What Not To Do

- Do not invent screen geometry or a new row height; `DESIGN.md` is law.
- Do not add a second writer, a global face, or a hidden render state.
- Do not mix faces by taste; role decides.
- Do not put the Spleen table in `font.c` or anywhere the art generator's
  `GLYPHS[]` parse can reach; use `font_spleen.c`.
- Do not change the 51-glyph stencil table; the art generator reads it.
- Do not infer the face from `px` on the render trace; pass the face.
- Do not leave the workspace paths unfitted while `DESIGN.md` says they end in
  `..`.
- Do not map a `.vftp.old` aside to `unknown`; use the underlying name.
- Do not redraw the launcher art without an addition and a decision.
- Do not ship a truecolor PNG, an unlicensed font or icon, or an asset without
  a generator or a provenance note.
- Do not load an SVG, PNG, or texture at runtime for a row icon.
- Do not give file types their own colours.
- Do not mix families inside a role: navigation and content are Heroicons,
  storage is the Bootstrap card/SSD pair.
- Do not ship the star as the batch mark; it is a future favorite.
- Do not use yellow for the risk diamond; it is red, 8×8 at x 31, y+4.
- Do not ship the whole icon library; only the icons the mapping uses.
- Do not convert the 3.0+ readouts (address, site name, counts), the editor
  field values, the explanations, or the clipboard labels to the reading face.
- Do not add the type/icon console rows to a separate run; they join the D95
  freeze pass.
- Do not claim 35 characters without the `4.0 MB` qualifier.
- Do not correct D105's history by rewriting it silently; add the dated
  amendment.
- Do not claim `verified` without the freeze pass.
- Do not let a visual finding live only in chat.
