---
title: One-size PVF UI type - Plan
type: feat
date: 2026-12-02
topic: pvf-one-size-type
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# One-size PVF UI type - Plan

## Goal Capsule

- **Objective:** Every UI string on every surface reads at one crisp native size from one face, so the app stops looking like several fonts at once.
- **Means:** Draw the Vita's system PVF face at 18 px, at 1.0, for all UI text; hierarchy comes from colour, case, tracking, and placement (KTD1, KTD4).
- **Product authority:** `docs/DESIGN.md` remains the layout authority. This plan supersedes D113's face and size ladder; D113's wordmark, font-failure gate, and preview rule carry forward. D114's CJK and name gates carry forward with PVF metrics.
- **Open blockers:** M36 and M38 are PENDING; the PVF line box, ascent, name count, and 300-codepoint coverage are measured in the console pass.
- **Execution profile:** `code`.
- **Stop conditions:** stop if a second size or a second face is needed, if a bundled font becomes necessary, if the 18 px layout cannot hold the full chrome without moving the settled frame, header, pane or row rects, or dock, or if the PVF Japanese group cannot draw ordinary kana or kanji.
- **Who finishes and ships:** the implementation lands the host-complete build and one VPK; the user runs the console pass and owns the `verified` claim.

---

## Product Contract

### Summary

Every UI string draws in the Vita's vector PVF face at one native 18 px size, at 1.0. The six-size PGF ramp retires; hierarchy comes from colour, case, tracking, and placement. The full chrome stays, and the 5×7 wordmark and the font-failure fallback remain the only stencil.

### Problem Frame

b97 put six text sizes on one PGF bitmap face. libvita2d rasterizes that face once at its native size into an atlas and rescales the bitmap, so every size other than 1.0 is a resample. The 12–18 px steps lose anti-aliasing and go thin and ragged, the 21–35 px steps go soft, and the per-glyph integer advance truncates spacing until the line is cramped. On the console the screen reads as several fonts fighting; beside VitaShell it looks unfinished.

The host preview could not catch it: it uses Spleen, a different face, and renders at 2×. The console gate could not catch it either: M36 and M38 checked coverage, truncation, and role use, not crispness or spacing. Both gates missed it, so the failure reached the console before any evidence could catch it.

### Key Decisions

- **One text size everywhere.** (session-settled: user-directed — chosen over a rebuilt multi-size rasterizer and a bundled custom face: one native size is the only way to keep every string on the raster.) Governs R1, R2, R8.
- **The Vita's PVF face at 18 px, not PGF at 23.** (session-settled: user-directed — chosen over PGF native and PVF 20 after a device specimen: 18 px keeps the ten-row density and reads crisp at 1.0.) Governs R3, R4, R5.
- **The full chrome stays.** (session-settled: user-directed — chosen over the trimmed variant A: at 18 px the host identity, three-line dock, and six hints fit without losing a row.) Governs R8, R11.
- **No second weight and no bundled font.** The system face has one weight, and hierarchy cannot fake bold. A bundled face would add an asset, a licence, and a CJK subset; it was rejected with the one-size choice. Governs R2, R7.
- **The host preview is a density check only.** Spleen at 18 px stands in; device screenshots are the type evidence. Governs R15, R16.
- **The console gate now judges the render.** M36 and M38 add native 1:1, one face, one size, spacing, and a screenshot set; coverage alone no longer passes. Governs R18.

The role names stay semantic, but the size column is the whole change:

| Role | Old start | New | Hierarchy at one size |
|---|---|---|---|
| Hero | 35 px | 18 px | colour, inversion, space |
| Emphasis | 21 px | 18 px | colour, space |
| Title | 15 px | 18 px | uppercase tracking |
| Reading | 18 px | 18 px | white data |
| Label | 13 px | 18 px | dim colour |
| Small | 12 px | 18 px | dim colour |

### Requirements

**Face and size**

- R1. In the healthy state, every UI string draws in the system PVF face at 18 px, at scale 1.0; the wordmark and the font-failure fallback are the only exceptions (R5, R13).
- R2. In the healthy state, the semantic roles stay as names but all resolve to the one size; outside the fallback, a role may vary tracking, colour, and case, never pixels.
- R3. Text width and right alignment use the face's native advances at the one size; a measured string and its drawn glyphs agree, with no scaled per-glyph truncation.
- R4. The app links the PVF system face and no PGF text path for UI strings; the Spleen table stays host-only.
- R5. A build-time guard fails when an app UI call asks for a size other than the one native, or a face other than PVF, outside the wordmark and the fallback.

**Surfaces and hierarchy**

- R6. All seven surfaces convert: workspace, sites, site editor, server, actions, confirm, and text entry; no surface keeps a second face or a second size.
- R7. Hierarchy comes from colour (white data, dim labels, cyan paths, yellow active, green and red state), uppercase tracking for section labels and the screen name, mixed case for data, and placement; no fake bold, shadow, or outline.
- R8. The settled geometry is the 960×544 frame, the 64 px header, the 456×352 pane rects with 30 px rows and ten visible rows, and the 64 px dock; those rects do not move. Only internal leading, keycap size, legend height, and the panel title accent bar height may change to fit 18 px, and the full chrome stays (host identity, three-line dock, six hints).
- R9. The name column's kept-character count beside a six-character value is measured and recorded; the target is 35, and a lower count is accepted only when the value column, both paths, and the `..` fit hold, without shrinking the 18 px step.
- R10. Selected rows keep the cyan slab and dark cut-out at 18 px; text stays legible on the slab and on the panel, and the icon rail and risk mark keep their x positions.
- R11. The server's `ON`/`OFF` word and its ACCESS, CLIENTS, and PORT readouts keep their emphasis through colour, inversion, and space, not size.

**CJK and failure**

- R12. The PVF load carries a Latin group and a Japanese or CJK group; every codepoint in the 300-codepoint Japanese folder is drawn or boxed once, and the box count, boxed codepoints, and loaded group are recorded.
- R13. A PVF load failure shows the existing notice, draws the stencil fallback, and refuses every write and destructive action; browsing stays available.
- R14. The stencil is the reading face only in the fallback state; no ordinary UI string uses it in the healthy state.

**Preview and evidence**

- R15. The host preview draws the Spleen stand-in at 18 px and checks density, truncation, and state layout only; no test claims a pixel-exact preview.
- R16. The console evidence is a set of 1× screenshots (PS + START) of the seven surfaces plus a type specimen sheet, recorded in `docs/VERIFICATION.md`.
- R17. The PVF native line box and ascent are measured on hardware and recorded; role baselines derive from that measurement, not from a guessed ratio.
- R18. M36 and M38 pass on one face, one size, 1.0 rendering, even spacing, drawn-or-boxed CJK, the recorded name count, and the screenshot set; coverage alone no longer passes.

**Documentation and supersession**

- R19. A new decision supersedes D113's face and ladder; it records PVF 18, the one-size rule, the hierarchy rule, the CJK group, the preview demotion, and the gate change. D113's wordmark, fallback, and preview rule carry forward.
- R20. DESIGN's type section, ARCHITECTURE's renderer note, THIRD_PARTY's font table, FIXES' current artifact, VERIFICATION's M36 and M38, and the shared status blocks are updated in the same pass.
- R21. No live document states the six-size PGF ramp or the PGF-era name measurement as current; the 35-character target carries forward as D114's reference until the PVF count is recorded.

### Acceptance Examples

- AE1. **Healthy launch.** Given the app on 3.65 Enso, when it launches, every surface draws in PVF 18 at 1.0; the app ELF has no Spleen or PGF text symbols; no surface shows a second size. Covers R1, R4, R6.
- AE2. **Long name.** Given a 60-character mixed-case name and a six-character value, when the row draws, the name ends in `..` before the value column; the value is right-aligned on its measured width; the row stays one line. Covers R3, R9.
- AE3. **CJK folder.** Given the 300-codepoint folder, when it lists, every codepoint is drawn or boxed once; the box count, boxed codepoints, and loaded group are recorded; no wrong glyph appears. Covers R12.
- AE4. **Font failure.** Given the PVF face cannot load, when the app starts, the notice shows; the stencil fallback draws; every write and destructive action is refused; browsing stays available. Covers R13, R14.
- AE5. **Selected row.** Given a selected row on each surface, when it draws, the cyan slab and dark cut-out are legible; the icon rail and risk mark keep their x positions. Covers R10.
- AE6. **Preview.** Given the 47-state preview at 18 px, when each state renders, density and truncation hold; no test claims type quality. Covers R15.
- AE7. **Size refusal.** Given a UI call that asks for 20 px, when the build runs, the guard fails and names the call. Covers R2, R5.
- AE8. **Full chrome.** Given the workspace and server at 18 px, when they draw, the host identity, three-line dock, six hints, and server readouts all hold without a geometry change. Covers R8, R11.

### Success Criteria

- The seven-surface screenshot set at 1× shows one face, one size, even spacing, and sharp edges.
- The name count, PVF line box and ascent, and CJK box count are recorded.
- `./tools/test/run.sh`, the docs gate, and the link guard pass; the app ELF has no Spleen or PGF text symbols.
- M36 and M38 PASS on hardware; the full matrix still gates `verified`.
- No surface requests a second size, and the guard proves it.

### Scope Boundaries

- **Deferred for later:** a second weight, a second size, a bundled or custom face, a preview that renders the device face, and atlas eviction for large CJK sets.
- **Outside this product's identity:** a new HUD layout, FTPS or SFTP, a branding typeface, and the preview panel, which has its own plan.
- **Not this work:** launcher and LiveArea art, icon masks, the `imc0:` leg of M24, and the uncommitted preview-panel work.

### Dependencies and Assumptions

- PVF is available and links on 3.65 Enso; the device specimen's 18 px band is the evidence, but the final build must confirm.
- The system PVF's native 18 px line is the one size; the exact box and ascent are measured on the console.
- The Japanese or CJK group is installed. If it boxes ordinary kana or kanji, stop and record a superseding decision; the bundled-face contingency is not silently triggered.
- The 512×512 atlas holds the 300-codepoint folder at 18 px. If it overflows, planning chooses eviction or a second atlas before implementation.
- The host preview's Spleen table stays host-only, and no test claims pixel parity with the device face.

### Outstanding Questions

- `Resolve Before Planning`: none.
- `Deferred to Planning`: the measured PVF ascent and raster confirmation; the loaded Japanese group; atlas pressure beyond the 300-codepoint folder; whether the dim-label contrast (about 3.95:1 on the panel) is accepted at the one size or the dim tint is lifted; whether the `ScePvf_stub` link needs a sysmodule load; whether `freetype` can be dropped.

### Sources and Research

- `src/gfx/type.c` — the six roles and their start sizes.
- `src/gfx/font.c` — the role draw, fitting, and fallback.
- `src/gfx/draw.c` — the PGF port and its per-glyph advance.
- `tools/preview/vita2d_soft.c` — the Spleen stand-in and its 2× preview scale.
- `docs/DECISIONS.md` D113 and D114; `docs/DESIGN.md`; `docs/VERIFICATION.md` M36 and M38.
- libvita2d's PGF and PVF atlases (`https://github.com/xerpi/libvita2d`), VitaShell's `FONT_SIZE 1.0f` and `FONT_Y_SPACE 23` (`https://github.com/TheOfficialFloW/VitaShell/blob/master/main.h`), and the VitaSDK `psp2/pvf.h` for `scePvfSetCharSize` and the language groups.

---

## Planning Contract

### Key Technical Decisions

- KTD1. **PVF at 1.0, with the native raster pinned to 18 px.** libvita2d reports `vita2d_pvf_text_height` as 10.125 at scale 1.0, but the face is set to 10.125 pt at 128 dpi, which is an 18 px raster. The renderer uses an explicit 18 px constant, passes 1.0 to every PVF call, and never derives the scale from the wrapper height. The host stand-in reports 18 and would hide a 1.78× mistake, so the 18 px claim is tagged `[C]` and confirmed on the console. Governs R1, R3, R17.
- KTD2. **Keep the renderer's shape and the per-codepoint probe.** Only the five PGF back-end calls change in `src/gfx/draw.c`; the role API, fitting, tofu, trace, and fallback stay. A new platform text port was rejected: `draw.c` is already the renderer's `vita2d` boundary, the policy layer never sees it, and a port would add an adapter and a host fake for no host benefit. The per-codepoint width probe is deliberate: libvita2d's width call inserts the glyph in the atlas, and a refused width becomes a box, so atlas-full degrades to boxes rather than invisible text. A whole-string draw would lose that safety. Governs R3, R12, R18.
- KTD3. **The load ladder is Japanese + Latin, then Japanese only, then Latin or default, then stencil.** `vita2d_load_system_pvf` tears down and returns NULL if any configured group fails, and the default loader does not request Japanese. The renderer tries the two-group face, then a Japanese-only face for a console whose Latin group fails, then the single default face, then sets `draw_text_ready = 0` for the existing stencil fallback. A Latin-only success is not a load failure; CJK boxes, and M36 records the box count. Governs R12, R13.
- KTD4. **One size in the role table; the fallback keeps its stencil ladder.** `TypeSpec` loses its `line_box` and `start_px` fields; one `TEXT_PX` 18 px serves every role, the per-role `fallback_px` stays for the failure state, and the wordmark keeps its own constant. The helper `px` ladder is deleted so a second size has no path. Governs R1, R2, R5, R14.
- KTD5. **The ascent is measured, not derived.** `draw_text_native_ascent` returns a `[C]` measured constant, and `role_ascent` uses it directly instead of scaling a guessed ratio. The 14 px ascent and 18 px line box are placeholders until the console measurement; U8 records them first, and if the ascent differs by more than 0.5 px it updates the constant and re-leads U3 and U4 before the screenshots. The render trace derives baseline expectations from that constant rather than the old 13.5. Governs R17, R18.
- KTD6. **The HERO treatment is an inversion band inside the settled rects.** The band is 18 px tall at the existing x, content width plus 8 px; the server state is green for ON, yellow for STARTING, dim for OFF, and the ACTIONS count is yellow (the mark colour). The text is field-coloured, and the band is suppressed when the stencil fallback is active. No panel or row moves, and DESIGN records the treatment before code. Governs R7, R11.
- KTD7. **The host preview stays a density check.** The preview implements the PVF entry-point names with the existing Spleen raster, which is already 18 px at 1.0; the PGF shim names are removed once the renderer switches. `check_font_link --preview` still requires Spleen, and no test claims device type quality. Governs R15, R16.
- KTD8. **The gates and live docs move with the code.** The link gate pins PVF and PGF absence; a new source gate forbids the retired `PX_*` ladder and direct `draw_text` calls outside the role layer; the semantic pin is rewritten to the PVF prose; D115 supersedes D113's face and ladder. Governs R4, R5, R19, R20, R21.
- KTD9. **One atlas, and atlas-full degrades to boxes.** The 512×512 8-bit atlas holds the 300-codepoint folder at about 55 percent. The per-codepoint probe turns a full atlas into boxes, not missing text. A second page or eviction is deferred unless the console folder overflows, and M36 records the box count. Governs R12, R18.

### High-Level Technical Design

```mermaid
flowchart TB
  UI[Seven surfaces] --> ROLE[font.c: one 18 px role spec]
  ROLE --> PORT[draw.c: PVF text port]
  PORT --> PROBE[Per-codepoint width probe]
  PROBE -->|glyph present| ATLAS[vita2d PVF atlas: 512x512, 18 px raster]
  PROBE -->|width 0| BOX[One tofu box]
  PORT --> LOAD{PVF load ladder}
  LOAD -->|Japanese + Latin| ATLAS
  LOAD -->|Latin or default| ATLAS
  LOAD -->|all fail| STENCIL[Stencil fallback + write gate]
```

### Product Contract Preservation

Product Contract restructured, no scope change: R3 now names the face's native advances, because the PVF API exposes integer 26.6 advances at 1.0 and cannot deliver subpixel placement; R1 and R2 are scoped to the healthy state so the designed stencil fallback stays legal; R8 defines the settled rects and lists the panel title accent bar as an allowed internal; R10 names the shipped cyan slab; R21 carries D114's 35-character target forward instead of retiring it. No R or AE was split, dropped, or weakened.

### Assumptions

- The PVF raster is 18 px at 1.0: 10.125 pt at 128 dpi in libvita2d. The b101 specimen's 18 px band is the device evidence; the final build confirms it.
- The PVF ascent is about 14 px and the line box about 18 px; both are placeholders until U8 measures them. If the ascent differs by more than 0.5 px, U8 updates the constant and re-leads U3 and U4 before the final screenshots.
- The console has a Japanese or CJK PVF group. If it does not, the Latin-only load still draws Latin and boxes CJK; a total load failure uses the stencil fallback.
- The 512×512 atlas holds the 300-codepoint folder at 18 px. A larger CJK session can box ordinary names; eviction or a second page is deferred.
- The host preview's Spleen advances are not device advances. No test claims device type quality from the preview.
- The `freetype` link can be dropped only if the linked ELF has no `vita2d_font_*` references; otherwise it stays.

### Sequencing

U1 and U2 land first and together; the port, the app link, the link gate, and the one-size table are one compile unit. U3 creates the size gate and moves the render trace with the macro deletion. U4 and U5 follow; U6 can run beside U3. U7 extends the gates and closes the docs, and U8 measures, re-leads if needed, and captures the console evidence. The work lands on `feat/pgf-ui-type` after `f263f9b` and supersedes the PGF implementation; PR #3 is updated or closed, never merged as the type fix.

## Implementation Units

### U1. PVF text backend at the native raster

- **Goal:** Replace the renderer's PGF back end with the PVF face at one 18 px raster, with a safe load ladder and a measured ascent.
- **Requirements:** R1, R3, R4, R12, R13, R14, R17.
- **Dependencies:** None.
- **Files:** `src/gfx/draw.c`, `src/gfx/draw.h`, `CMakeLists.txt`, `tools/check_font_link.py`, `tools/preview/vita2d.h`, `tools/preview/vita2d_soft.c`, `tools/test/test_gfx.c`.
- **Approach:**
  - Add an explicit `PVF_NATIVE_PX` 18 px constant; divide the requested px by it; pass scale 1.0 to every PVF call at 18.
  - `draw_text_init` tries the Japanese and Latin two-group face with a CJK predicate and a Latin catch-all, then a Japanese-only face, then the single default PVF, then sets `draw_text_ready = 0` for the stencil fallback.
  - `draw_text_native_height` returns 18; `draw_text_native_ascent` returns the `[C]` measured constant; do not call `vita2d_pvf_text_height` for either.
  - Keep the per-codepoint width probe, the four-byte refusal, the tracked draw, and the trace hook.
  - Add the PVF entry points to the host shim and the app link here; U6 only removes the PGF shim and reframes the host assertions.
  - Rewrite `tools/check_font_link.py` in the same unit: PVF present, PGF and Spleen absent. The build cannot stay green through the port otherwise.
- **Patterns to follow:** the current `draw.c` port shape; the `[C]` comments in `src/platform/psp2_*.c`.
- **Test scenarios:**
  - The shim reports 18 px height; a codepoint width equals the advance the draw uses.
  - A four-byte codepoint returns width 0 and the role draws one box.
  - `draw_text_set_ready_for_test(0)` draws the stencil; 1 draws the system face; the trace records the face.
  - A role's traced baseline equals the passed top plus the measured ascent.
- **Verification:** `test_gfx` and the render suites pass; the app links the PVF stub and no PGF text symbols; the rewritten link gate passes on the linked app.

### U2. One-size role table and measured ascent

- **Goal:** Collapse the six role sizes to one 18 px spec and make the role ascent the face's measured ascent.
- **Requirements:** R1, R2, R17.
- **Dependencies:** U1.
- **Files:** `src/gfx/type.c`, `src/gfx/type.h`, `src/gfx/font.c`, `src/gfx/font.h`, `tools/test/test_gfx.c`.
- **Approach:**
  - Remove `line_box` and `start_px` from `TypeSpec`; keep one `TEXT_PX` 18 and the per-role `fallback_px`.
  - `role_ascent` uses `draw_text_native_ascent()` when the face is ready and `7 × fallback_px` otherwise. The constant starts at the 14 px placeholder; U8 replaces it with the measured value and re-leads if it differs.
  - The role draw, width, fit, and advance use `TEXT_PX`; the trace records 18 or the fallback scale.
- **Test scenarios:**
  - Every role traces 18 px; the fallback traces the old stencil ladder.
  - `role_ascent` equals the measured ascent for every role and `7 × fallback_px` when not ready.
  - A role width equals the sum of codepoint widths plus tracking.
- **Verification:** `test_gfx`; no role table size field remains.

### U3. Helper ladder collapse and 18 px keycaps

- **Goal:** Remove the second-size path from the shared helpers and size keycaps, slabs, and the legend for the 18 px line.
- **Requirements:** R2, R5, R8, R10.
- **Dependencies:** U2.
- **Files:** `src/ui/parts.c`, `src/ui/parts.h`, `src/gfx/theme.c`, `src/gfx/theme.h`, `src/gfx/layout.h`, `src/gfx/layout.c`, `src/ui/server.c`, `src/ui/confirm.c`, `src/ui/workspace.c`, `src/ui/sites.c`, `tools/test/check_text_size.py`, `tools/test/run.sh`, `build.sh`, `tools/test/render_trace.h`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Drop the `px` argument from `ui_slab`, `ui_center`, `ui_lines`, `ui_legend_right`, and the `theme_readout_px` pair; use the one role and line box.
  - Set the keycap box to 18×18 with a 1 px border; give the letter a 2 px top inset, scale the SQUARE mark to 8×8 and the TRIANGLE to 12×9 at the cell centre, and share the 512 baseline with the plain hints. Set `LAYOUT_LEGEND_H` to 22 and the theme accent bar to 18.
  - Create `tools/test/check_text_size.py` here, scoped to the files this unit converts: fail any draw call whose px argument is not the one native (except the fallback) and any retired `PX_*` use. Wire it into `tools/test/run.sh` and `build.sh` so the build fails on a non-native size.
  - Replace `trace_role_for_px` and the `PX_*` expectations in `render_trace.h` and the two render suites in the same edit, so the host suites compile when the macros disappear.
  - Keep `PX_HERO` and `WORDMARK_PX` for the stencil wordmark only; delete `PX_MICRO`, `PX_LABEL`, `PX_VALUE`, and `PX_PRIMARY`.
- **Test scenarios:**
  - A keycap is 18×18; its label starts at the right x; the SQUARE and TRIANGLE marks are centred; the legend height is 22.
  - The slab label is centred on the 18 px line.
  - The source gate fails on a 20 px draw call and on a retired `PX_*` use.
- **Verification:** `test_gfx`, `test_render_workspace`, and the source gate.

### U4. Leading pass for one ascent

- **Goal:** Re-lead every line where two roles shared a baseline, so one 18 px ascent reads correctly on all surfaces.
- **Requirements:** R7, R8, R9, R10.
- **Dependencies:** U2, U3.
- **Files:** `src/ui/header.c`, `src/ui/workspace.c`, `src/ui/dock.c`, `src/ui/sites.c`, `src/ui/editor.c`, `src/ui/server.c`, `src/ui/actions.c`, `src/ui/confirm.c`, `tools/test/render_trace.h`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Header: server line 45.5 to 44; identity parts to 22; name stays 42.
  - Pane: title offset 8 to 4; band marks 11.5 to 4; error and free 26 to 22.5; row value 11.5 to 8; keep the name baseline 22 and path baseline 36.5.
  - Dock: right readouts 453 to 450; keep the word 450, bar 473, line 3 483.
  - Sites and editor: card name 100 to 104; row badge 11.5 to 8.
  - Server: address label 166.5 to 156; readout labels to 214, 244, 274.
  - Actions: label and description 6 and 23 to 4 and 24.
  - Confirm: context 168 to 164.5; item 3.5 to 0.
  - Sites and editor LOGIN/PASSWORD rows 100/130 to 104/134; SITES table count 209.5 to 206; SITES empty count 87.5 to 84; server CONNECTED 87.5 to 84; ACTIONS band 86 to 84; ACTIONS destination 221 to 224; header server 44 to 42; FIRST 2000 11.5 to 4.
  - Remote MOVE consequence second line 332 to 338.
  - Fit the header host with the role fit so a 255-character host cannot overlap the port or connection state; keep the `render_trace.h` baseline expectations derived from `draw_text_native_ascent()`.
- **Test scenarios:**
  - The server address and port share a baseline; the pane title and path do not overlap; the row name and value share a baseline; the header identity and server lines fit; the dock word and right readouts share a baseline; the sites and editor label and name stack; the actions label and description and the confirm label and context fit; the companion labels named above share their row title's baseline.
  - Every traced y equals top plus ascent within the trace tolerance.
  - A 255-character host stays inside the header and does not overlap the port or the connection state.
  - The remote MOVE consequence lines are at least 18 px apart.
  - No text crosses a panel, band, or legend bottom.
- **Verification:** `test_render_workspace`, `test_render_screens`, and the preview.

### U5. HERO treatment without size

- **Goal:** Keep the server state and the ACTIONS count emphatic at 18 px.
- **Requirements:** R7, R11, R14.
- **Dependencies:** U2, U3.
- **Files:** `docs/DESIGN.md`, `src/ui/server.c`, `src/ui/actions.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Record the treatment in DESIGN before code: an 18 px tall band at the existing x, content width plus 8 px; server ON green, STARTING yellow, OFF dim; the ACTIONS count yellow (the mark colour); field-coloured text.
  - Draw the band behind the state or count; suppress it when the stencil fallback is active; keep the settled rects.
- **Test scenarios:**
  - The server state and the ACTIONS count draw the band and field-coloured text inside the panel.
  - The font-failure state still draws the notice and the stencil fallback, with no band.
- **Verification:** `test_render_screens` and the docs gate.

### U6. Host preview stand-in

- **Goal:** Make the preview render the PVF names with Spleen at 18 px and remove the dead PGF shim.
- **Requirements:** R15, R16.
- **Dependencies:** U1.
- **Files:** `tools/preview/vita2d.h`, `tools/preview/vita2d_soft.c`, `tools/preview/run.sh`, `tools/test/test_gfx.c`.
- **Approach:**
  - Keep the PVF shim and the app link from U1; remove the PGF functions from the shim and the preview.
  - Keep `check_font_link --preview` on Spleen; reframe the host CJK assertions as stand-in facts.
- **Test scenarios:**
  - The preview renders all states; `check_font_link --preview` passes; no PGF symbols remain in the preview.
  - The host CJK test says stand-in and does not claim device coverage.
- **Verification:** `tools/preview/run.sh` and `test_gfx`.

### U7. Gates, D115, and live docs

- **Goal:** Move the link, source, semantic, and docs gates to PVF 18 and supersede D113.
- **Requirements:** R4, R5, R19, R20, R21.
- **Dependencies:** U1 through U6.
- **Files:** `tools/test/check_ui_semantics.py`, `tools/test/check_text_size.py`, `tools/test/run.sh`, `docs/DECISIONS.md`, `docs/DESIGN.md`, `docs/ARCHITECTURE.md`, `docs/THIRD_PARTY.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `README.md`, `AGENTS.md`, `docs/PROJECT.md`, `PROJECTS.md`.
- **Approach:**
  - The link gate and the app link are already in U1; do not re-add them. Extend the source gate from U3 to the full tree; rewrite the semantic pin to the PVF prose.
  - Verify and update the existing D115; it already supersedes D113's face and ladder and keeps the wordmark, fallback, preview rule, and D114's gates. Do not add a duplicate.
  - Update DESIGN's type and leading, ARCHITECTURE's renderer note, THIRD_PARTY's font table, FIXES' artifact row, VERIFICATION's M36 and M38, the plan index, the three status blocks, and the board. The new PVF design row is U8's.
- **Test scenarios:**
  - The link gate from U1 passes with PVF and fails on a PGF symbol.
  - The extended source gate fails on a fixture with a 20 px draw call or a `PX_LABEL` use.
  - The semantic pin and docs guard pass; the three status blocks match.
- **Verification:** `./tools/test/run.sh`, the docs gate, and the source gate self-test.

### U8. Console evidence for M36 and M38

- **Goal:** Prove the PVF 18 render on the console and record the gates.
- **Requirements:** R6, R9, R12, R16, R17, R18.
- **Dependencies:** U7.
- **Files:** `docs/VERIFICATION.md`, `docs/design/2026-12-02-pvf-type.md`, `docs/design/README.md`, `PROJECTS.md`, and, only if the measured ascent differs, `src/gfx/draw.c` plus the U3 and U4 leading files.
- **Approach:**
  - Build one VPK and install it. Measure the 18 px raster, the ascent, the line box, and the loaded group before capturing the final screenshots.
  - If the ascent differs from 14 px by more than 0.5 px, update the constant and re-lead U3 and U4, rebuild, and re-run the host suites before the screenshots.
  - Capture 1× PS + START screenshots of the seven surfaces, a known baseline, and the 300-codepoint folder. Record the CJK box count and boxed codepoints, the kept-name count beside a six-character value, the dim-label contrast, and the one-face and one-size check.
  - Update the design index row with the measured result, and update M36 and M38 only with the record; no `verified` claim until the full matrix passes.
- **Test scenarios:**
  - The device run draws one face and one size on every surface, including text entry.
  - The measured ascent drives the re-lead if it differs from the placeholder.
  - A missing screenshot, group, or measurement leaves the row PENDING.
- **Verification:** the VPK installs; the record is complete; M36 and M38 PASS.

## Verification Contract

| Gate | Command | Applies | Done signal |
|---|---|---|---|
| Build | `./build.sh` | every unit | one VPK; stack, font link, and size guard pass |
| Host suites | `./tools/test/run.sh` | every unit | layering, docs, semantic pin, and 25 suites pass |
| ASan and UBSan | `./tools/test/asan.sh` | U1 through U6 | clean |
| TSan | `./tools/test/tsan.sh` | U1 through U6 | ordering clean |
| Preview | `./tools/preview/run.sh` | U3 through U6 | every state renders with the Spleen stand-in at 18 |
| Docs guard | `python3 tools/check_docs.py --root .` | U7 | OK |
| Link gate | `python3 tools/check_font_link.py --app build/vitaftpshell` | U1, U7 | PVF present, PGF and Spleen absent |
| Source gate | `python3 tools/test/check_text_size.py` | U3, U7 | no non-native size or retired `PX_*` use |
| Device | `./send.sh <ip>` and PS + START | U8 | screenshots and measurements recorded; M36 and M38 PASS |

## Definition of Done

- Every requirement R1 through R21 is true; in the healthy state no surface draws a second face or size.
- The PVF load ladder, the 18 px raster, the measured ascent, and the loaded group are recorded.
- The 300-codepoint folder is drawn or boxed once, with its box count and boxed codepoints recorded.
- The kept-name count beside a six-character value is recorded against the 35-character target, and a shortfall follows the D114 rule.
- The host suites, ASan, TSan, preview, docs guard, link gate, and source gate pass.
- The build emits one uniquely named VPK and keeps the unstripped ELF.
- D115 and every live document named in R20 are updated; the plan and design indexes and the three status blocks agree.
- No PGF text path, no Spleen table in the app, no dead `PX_*` ladder, no dead PGF shim, and no throwaway device specimen or abandoned PVF experiment remains in the diff; the recorded PVF type sheet stays.
- M36 and M38 PASS on hardware; the project reaches `verified` only after the full matrix.
- PR #3 is not merged as the type fix.
