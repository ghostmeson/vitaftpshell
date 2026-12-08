---
title: PGF UI type pass - Plan
type: feat
date: 2026-12-02
topic: pgf-ui-type
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# PGF UI type pass - Plan

## Goal Capsule

- **Objective:** Every filename, path, host, label, title, and value reads smoothly at 1x on the Vita, at a comfortable size, while the UI keeps the HUD's color, tracking, and pixel wordmark.
- **Means:** Draw all UI text with the console's PGF system face at the C2 scale through the role API; keep the 5x7 stencil for the header wordmark and a degraded fallback; retire Spleen from the app (KTD1, KTD2, KTD4).
- **Product authority:** `docs/DESIGN.md` remains the layout authority. This plan supersedes D105's type system only; the icon, asset, and launcher portions of `docs/plans/archive/2026-11-18-0727-feat-ui-type-assets-plan.md` stay in force. The file-preview plan is separate.
- **Open blockers:** The system font's native raster height, the resulting PGF scale factors and cap heights, and the font-heavy CJK coverage are measured on hardware during implementation and confirmed in the D95 pass. If the 18 px reading target is below the native raster, the reading step moves to native or the bundled face returns. The M24 `imc0:` leg is blocked on the PCH-1000 and is not part of this plan.
- **Execution profile:** `code`.
- **Stop conditions:** stop if the app would link the Spleen table, if a behavior or geometry change becomes necessary, or if the launcher art or icon masks would change. The font-failure fallback and the bundled-face contingency are the only allowed escapes.
- **Who finishes and ships:** the implementation lands the host-complete build and one VPK; the user runs the D95 console pass and owns the `verified` claim.

---

## Product Contract

### Summary

The app's UI moves to the console's system font at the C2 scale: 18 px reading, 15 px titles, 13 px labels and values. PGF supplies anti-aliased text and Japanese names; the 5x7 wordmark stays, and the Spleen reading face retires from the app while staying as the host-preview stand-in.

### Problem Frame

On the Vita, the b91 reading face is too small and its 1.5x bitmap stems step; the 2026-12-02 console observation in `docs/VERIFICATION.md` records the report. Mixed-case names, accented names, and long paths are harder to scan than the stencil labels beside them. The host preview at 2x did not expose the cost, but the 5-inch screen does: the thin x-height and the fractional-scale edges read as unfinished next to VitaShell.

The cost is scanning speed: the user reads a row twice before acting on it. The labels are not the problem; the data is.

### Key Decisions

- **One system face for the UI; the wordmark and the explicit font-failure fallback are the only stencil uses.** (session-settled: user-directed - chosen over the bundled-face and hybrid options: exact VitaShell texture was the priority.) Governs R1, R2, R11, R12.
- **The C2 scale: 18 px reading, 15 px titles, 13 px labels and values.** (session-settled: user-directed - chosen over the 20 px C3 step: 18 px keeps the 16 px icon rail and the 30 px row balanced.) Governs R3, R4.
- **The system font's native raster and glyph cache are measured, not assumed; the bundled face is the fallback.** (session-settled: user-approved - accepted the measured-scale and coverage gate over switching mechanisms now: keeps the system face with a documented fallback.) Governs R3, R8, R9, R10.
- **The coverage gates record boxes and the measured name count; neither shrinks the face to force a number.** The CJK row passes on drawn-or-boxed, and a recorded name count below 35 is accepted when the column and `..` hold (D114). Governs R7, R9, R16.
- **Hierarchy comes from size, uppercase tracking, and color; no bold is faked.** (session-settled: user-approved - the one-weight PGF panel showed this result before the plan.) Governs R5.
- **The host preview uses a documented stand-in and is not claimed pixel-identical for type.** (session-settled: user-approved - accepted the weaker visual evidence path for exact system-font parity.) Governs R9, R10.
- **The stencil table stays for the wordmark, the launcher-art generator, and a PGF-failure fallback; Spleen retires.** The stencil table is the only one the art pipeline and the fallback can share. Governs R2, R11, R12.
- **Layout geometry, behavior, and the icon rail do not move.** This is a type pass, not a layout pass. Governs R13, R14.

<!-- ce-section: work-relationships -->
### How This Work Fits Together

This plan covers the type system. The wider UI type and asset work is the current understanding, not a committed roadmap.

- **Type system** - this plan. Supersedes D105's two-face decision and the Spleen reading face.
- **Icon rail and launcher art** - shares the row and asset geometry; stays with `docs/plans/archive/2026-11-18-0727-feat-ui-type-assets-plan.md`; can proceed independently of the type change.
- **D95 freeze pass** - depends on this plan for the redefined M36 and M38 rows; the other matrix rows can run independently.
- **File-preview panel** - independent; its own plan; no shared type work.

### Requirements

**Type system**

- R1. Every UI string except the header wordmark, and except the PGF-failure state in R12, draws in the console's PGF system face: filenames, paths, hosts, labels, titles, values, readouts, dock, legend, site editor, server, actions, confirm, and text-entry prompts.
- R2. The header wordmark keeps the 5x7 stencil and the launcher/LiveArea art keeps the same table; the art does not change.
- R3. Every string class maps to a measured PGF line box that meets its target. The C2 sizes are the starting PGF sizes for reading, title, and label/value; the hardware measurement records the rendered line box each produces with the PGF text height, and any class below its target is an explicit accepted shrink in M36/M38. The hierarchy order is hero > emphasis > reading > title > label >= small. The 18 px reading step is conditional on the measured native raster: if the native raster is above it, the reading step moves to native or the bundled face becomes the documented fallback.
| Class | Strings | Target line box | C2 starting size |
|---|---|---|---|
| Hero | Server `ON`/`OFF`/`STARTING`, ACTIONS count | 35 px | measured PGF scale |
| Emphasis | Server PORT, CLIENTS, ACCESS; selected-site card name; confirm title | 21 px | measured PGF scale |
| Title | Panel titles, dock words, header host, editor preview host | 14 px | 15 px, line box recorded |
| Reading | Names, paths, hosts, site list row names, transfer subjects | 18 px | 18 px |
| Label/value | Labels, values, status lines | 10.5 px | 13 px, line box recorded |
| Small | Legend, header status | 10.5 px | 11-12 px, line box recorded |

- R4. For normal UI text the old 1.5/2.0/3.0/4.0/5.0 stencil ladder is replaced by the named PGF steps; a fourth small step covers the legend and header status. The old ladder stays for the R12 fallback, and no screen invents a size between steps.
- R5. PGF's one weight is the only weight; hierarchy comes from size, uppercase tracking, and color. No synthesized bold and no second face. Screen names track 1 px; panel titles, strip words, and dock words track 2 px; paths, values, and readouts are untracked. The exact track is confirmed with the measured scale.
- R6. Text is anti-aliased by PGF. No UI string draws as stencil runs or Spleen BDF glyphs, except the header wordmark in R2 and the PGF-failure state in R12.
- R7. Every fitted string measures against PGF's advance; an overlong string ends in `..` and never crosses its column or its right-aligned value. The name column targets b91's 35 kept characters beside a six-character value. M36 records the measured count; a count below 35 is accepted when the name ends in `..` before the value column, the value column and both paths hold, and the reading step is not reduced to chase the count (D114).
- R8. An unsupported codepoint draws the system face's own missing-glyph mark at the string's step; a codepoint the glyph cache refuses draws one hollow box at that step, never one per UTF-8 byte.
- R9. Japanese names render while the system face and its glyph cache hold them. M36 records a font-heavy Japanese folder with more than 300 distinct codepoints and asserts every character is drawn or one box; the row records the box count, the boxed codepoints, and the loaded language or font group. A boxed ordinary kana or kanji codepoint first tries an explicit Japanese/CJK font group; a residual box count for codepoints outside that group is accepted and named. A face that predominantly boxes ordinary Japanese fails. Chinese and Korean coverage is recorded in the same row.
- R10. The host preview draws every screen with the existing Spleen 6x12 table as its documented stand-in; the table, BDF, generator, drift check, and notice stay host-only. The preview is labelled approximate for type and truncation, and the device's PGF measurement is authoritative.
- R11. The stencil table stays in `src/gfx/font.c` for the wordmark, the launcher-art generator, and the fallback. The Spleen table, BDF, generator, drift check, and notice stay for the host preview only and are not linked into the app. `tools/test/check_font_tables.py` survives as the stencil-to-launcher-art guard; only its Spleen assertion retires.
- R12. If PGF fails to load, the app degrades to the stencil at the old ladder and refuses every write and destructive action while the state is active: download, upload, paste, delete, rename, move, overwrite, new folder, editor and settings saves, server start, and the server's write commands. Browsing and reading stay available. The app shows a visible font-failure notice that names are uppercase-only and non-ASCII names are boxed, and does not crash. This is the only UI use of the stencil outside the wordmark.
- R13. The change is visual only: row pitch, pane/dock/legend rectangles, screen inventory, input map, path rules, transfer policy, server policy, and the clipboard do not change. Text baselines inside those rectangles are re-derived for PGF.
- R14. The 19 16x16 icon masks and the 16 px rail do not change.

**Docs and verification**

- R15. D113 supersedes D105; `docs/DESIGN.md`'s type section, `docs/ARCHITECTURE.md`'s renderer notes, `docs/THIRD_PARTY.md`, and the plan index record the system face.
- R16. M36 is redefined for PGF: mixed-case, accented, Japanese, Chinese, and Korean names, a font-heavy Japanese folder over 300 distinct codepoints, the missing-glyph result, the measured native raster and reading scale, truncation, the selected row, the measured name count against the 35-character target, and one tracked title. M38 covers the other data surfaces, including the server ON state and its PORT, CLIENTS, and ACCESS readouts; M37 (icon rail) is unchanged.
- R17. No `verified` claim until the D95 freeze pass records the PGF rows on hardware; the project stays `building` until then.

### Acceptance Examples

- AE1. **Long mixed-case name.** Given a name wider than the column, when the row draws on device, then it is fitted against PGF, ends in `..`, and the right-aligned value stays clear; two names that differ only in their final character within the kept-name count (the 35-character target when it fits) both show that character. Covers R3, R7, R13.
- AE2. **Japanese name.** Given `報告書.pdf` in a local or remote pane, when the row draws on device, then PGF renders the characters, the row height and value column hold, and an uncovered or refused codepoint draws the face's mark or one box at the string's step. M36 records the result, including a folder with more than 300 distinct codepoints. Covers R8, R9, R13, R16.
- AE3. **Wordmark and fallback.** Given any screen, when the header draws, then the wordmark is the 5x7 stencil and every other string is PGF; given a PGF load failure, then the app draws the stencil fallback with a visible notice, shows a case-distinct name pair folded, refuses write and destructive actions, and does not crash. Covers R1, R2, R11, R12.
- AE4. **Host preview.** Given `./tools/preview/run.sh`, when a screen renders, then the text uses the documented stand-in, the preview is labelled approximate for type, and no host test asserts a retired Spleen face. Covers R10, R11.
- AE5. **One weight.** Given a title and a label on the same screen, when they draw, then the title's hierarchy comes from size and its settled track, and the label is not synthesized bold. Covers R5.

### Success Criteria

- On the Vita at 1x, a mixed-case name, a long name, an accented name, a Japanese name, a path, and the selected row read smoothly with no visible staircase or 1 px stem gaps; the 30 px row, the icon rail, and the value column hold. The server ON state and its PORT, CLIENTS, and ACCESS readouts meet their accepted caps. A font-heavy Japanese folder over 300 distinct codepoints draws every character or one box, and its box count and loaded group are recorded. The kept-name count is recorded against the 35-character target, and the native raster is recorded before the reading scale is fixed.
- A repo render trace shows no UI string drawn with `FONT_SPLEEN` or the stencil except the wordmark and the explicit PGF-failure state.
- The host gate passes: layering, docs, font, icon, art, semantic checks, and every suite. The 1x and 2x preview renders, and the build produces one uniquely named VPK with an incremented build number.
- The D95 pass records M36 and M38 PASS, or the exact failing row; the project remains `building` otherwise.

### Scope Boundaries

**Deferred for later**

- A bundled two-weight face as the primary mechanism; it remains the fallback only if the native-raster or coverage gate fails.
- The 20 px reading step and an 18-20 px icon rail.
- Chinese and Korean coverage beyond PGF's default face.
- A selectable font or theme.
- Regenerating the launcher/LiveArea art or the wordmark.

**Outside this product's identity**

- Any behavior, path, transfer, server, clipboard, or input change.
- Any pane, row, or dock geometry change.
- Bold or italic variants synthesized from the one PGF weight.

### Dependencies and Assumptions

- The app links `ScePgf_stub` and `freetype`; the current link line has neither, and the `vita2d.h` weak-import comment is stale for this SDK. A normal link works.
- libvita2d exposes one system face and does not set a weight; `vita2d_system_pgf_config` carries only a language code and an in-font-group callback.
- libvita2d rasterizes each PGF codepoint once at the system font's native size and samples the atlas with point minification, so a target below the native raster is downsampled. The atlas is a fixed 512x512 U8 texture with no eviction, and its draw loop skips a codepoint it cannot insert. The native raster height, the atlas ceiling, and the default language coverage are measured on hardware; the host cannot derive them.
- `vita2d_load_default_pgf` uses the system default language; whether it covers Japanese, Chinese, and Korean is measured. If it does not, `vita2d_load_system_pgf` with an explicit language or font group is the alternative.
- The host preview cannot load PGF; its stand-in is the host-only Spleen table, and its metrics differ from the device. The bundled face remains the documented fallback if the native raster or coverage gate fails.
- The stencil table must stay in `src/gfx/font.c` because the launcher-art generator parses it and `tools/test/check_font_tables.py` guards it.
- D95 governs the one-pass matrix; M24 `imc0:` is blocked on the PCH-1000.

### Outstanding Questions

**Resolve Before Planning**

- None.

**Deferred to Planning**

- The measured native raster and the resulting reading scale; if the reading target is below native, native versus the bundled face.
- The exact PGF scale factors for the 18/15/13 targets.
- The small step for the legend and header status: 11 or 12 px.
- Resolved by D114: the CJK row passes on drawn-or-boxed with a recorded box count and loaded group; the name count below 35 is recorded and accepted when the column and `..` hold, without shrinking the reading step.

### Sources and Research

- `docs/plans/archive/2026-11-18-0727-feat-ui-type-assets-plan.md` - the current two-face pass, R1-R24 and the 1.5 fallback. Its type portions are superseded; its icons and assets remain.
- `docs/DECISIONS.md` D105 - the two-face decision; D113 supersedes the type system.
- `docs/DESIGN.md` Type and WORKSPACE - the type and row geometry this plan holds fixed except for type.
- `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` - separate scope; not active here.
- VitaSDK `vita2d.h` and `libvita2d` - `vita2d_load_default_pgf`, `vita2d_pgf_draw_text`, `vita2d_pgf_text_width`; one weight; `ScePgf_stub` and `freetype` at link. libvita2d `vita2d_pgf.c` and `texture_atlas.c` set point minification and skip a codepoint the atlas cannot insert.
- VitaShell (TheOfficialFloW) `src/main.h` - uses `vita2d_pgf` at scale 1.0; the text-quality reference, no code copied. https://github.com/TheOfficialFloW/VitaShell
- The type probe at `/tmp/compound-engineering-501/ce-brainstorm-font-legibility/screens/001-font-direction.html` - machine-local and best effort; the C2 and PGF panels informed the direction. A missing probe is not a blocker; the requirements govern any disagreement.
- The grounding dossier at `/tmp/compound-engineering-501/ce-brainstorm/font-legibility/grounding.md` - machine-local and best effort.

---

## Planning Contract

**Product Contract preservation:** unchanged from the reviewed 2026-12-02 version; the 12 review fixes are in place. Implementation planning adds this contract and the units below.

### Key Technical Decisions

- KTD1. **The PGF text port lives in `draw.c`; the host shim implements the same `vita2d` PGF calls with the host-only Spleen face.** `font.c` and the screens never include `vita2d.h` or `font_spleen.h`. The app target excludes `font_spleen.c`; the preview target includes it. This keeps the platform boundary and makes the preview a stand-in rather than a second type system. Governs R1, R6, R10, R11.
- KTD2. **A `TextRole` data table replaces the face-and-scale pairs.** `src/gfx/type.c` owns each role's PGF pixel target, line-box target, and fallback stencil scale; `font.c` exposes role-based draw, width, and fit calls, and each call passes its track (0, 1, or 2 px). The wordmark and the failure fallback are explicit stencil paths. A call site chooses a role, never a raw face or a size between steps. Governs R3, R4, R5, R7.
- KTD3. **The native raster and ascent are measured before the reading scale is fixed.** `draw.c` reports the PGF line height and ascent at scale 1.0; `font.c` scales each role to its pixel target and computes a top-origin draw as `baseline = top + ascent * scale`. If the native raster is above 18 px, the reading role moves to native or the bundled face returns, and the role table records the measured line box. The host shim reports the Spleen height and draws the stand-in. Governs R3, R10.
- KTD4. **The PGF failure is a startup state, not a per-string fallback.** `draw_text_init` returns 0, the app sets `UiState.font_ready` to 0, and every writer refuses: the action ledger, editor and settings saves, server start, and the server's write commands. Every role draws the stencil at its fallback scale with the notice. The stencil table stays for the wordmark and this state. Governs R12.
- KTD5. **The host preview is approximate by construction.** The shim's PGF functions draw the host-only Spleen face at the scale `draw.c` computes from the role's pixel target and the 18 px native height, not at the failure fallback scales; widths and truncation use Spleen. The preview is labelled approximate; the device's PGF measurement is authoritative. Governs R10.
- KTD6. **The build split is proven, not assumed.** The app links `ScePgf_stub` and `freetype`; the preview does not. `tools/check_font_link.py --app build/vitaftpshell` asserts the PGF entry points are defined in the app ELF and the Spleen glyph table is absent; `--preview build/preview/preview` asserts the Spleen table is present. The app-ELF half runs from `build.sh` only, because CI's preview job has no Vita ELF; the preview half runs from `tools/preview/run.sh`. The app CMake source list removes `src/gfx/font_spleen.c` in U7. Governs R6, R11.
- KTD7. **Docs and gates move with the code.** The DESIGN type section, the semantic gate's pins, ARCHITECTURE, THIRD_PARTY, the plan index, and the board change in the same pass; M36/M38 are redefined before the console pass. Governs R15, R16, R17.

### High-Level Technical Design

The type path is a single role API over two renderer targets, with the wordmark and the failure state on the stencil path.

```mermaid
flowchart TB
  UI[src/ui call sites] -->|choose TextRole| FONT[src/gfx/font.c roles]
  FONT -->|wordmark or fallback| STENCIL[5x7 stencil table]
  FONT -->|system ready| DRAW[src/gfx/draw.c text port]
  DRAW -->|device| PGF[libvita2d PGF]
  DRAW -->|host preview| SHIM[tools/preview PGF shim]
  SHIM -->|host-only| SPLEEN[Spleen 6x12 table]
```

The reading scale is a measured gate, not a constant.

```mermaid
flowchart TB
  INIT[load PGF] --> OK{loaded?}
  OK -->|no| FALLBACK[stencil fallback + notice + write refusal]
  OK -->|yes| MEASURE[measure native raster]
  MEASURE --> ABOVE{native above 18 px?}
  ABOVE -->|no| C2[reading role at 18 px]
  ABOVE -->|yes| ACCEPT{accept native reading?}
  ACCEPT -->|yes| NATIVE[reading role at native]
  ACCEPT -->|no| BUNDLED[bundled face fallback]
```

### Assumptions

- The system face's native raster is near the 23 px at which VitaShell draws scale 1.0; KTD3's gate handles a different measurement.
- The host shim's Spleen widths are close enough for layout review; the device's PGF widths govern the shipped fit. The PGF text height is the acceptance measure for each class; the old ladder's 35/21/14/18/10.5/10.5 values are line-box targets, not cap heights.
- `vita2d_pgf_text_width` returns 0 for a codepoint the atlas refuses; the font layer uses that as the tofu trigger. Combining marks that legitimately have zero advance are outside this app's file-name text.

## Implementation Units

### U1. Renderer text port and PGF link

**Goal:** The renderer can load the system face, report its native height and readiness, measure a string, draw a string, and draw tracked text; the app links the PGF path and the host build compiles against the shim.

**Requirements:** R1, R3, R6, R10, R12.

**Dependencies:** None.

**Files:** `src/gfx/draw.h`, `src/gfx/draw.c`, `CMakeLists.txt`, `tools/preview/vita2d.h`, `tools/preview/vita2d_soft.c`, `tools/test/test_gfx.c`.

**Approach:**
- Add a plain-C text port to `draw.h`: init, shutdown, ready, native height, native ascent, width, draw, tracked draw, codepoint width, and a test-only readiness override. No Vita type crosses the port. If libvita2d does not expose the ascent, `draw.c` measures it once from a probe glyph and records the method as a `[C]` adapter claim.
- `draw.c` loads `vita2d_load_default_pgf`; `ready` is 0 on a null handle. `native_height` uses the PGF text height at scale 1.0; `native_ascent` reports the baseline-to-line-top distance. A draw takes a baseline, computes `scale = px / native_height`, and calls `vita2d_pgf_draw_text`; width uses `vita2d_pgf_text_width`; tracked text decodes codepoints and advances each by the face width plus the track. A top-origin role computes `baseline = top + ascent * scale`.
- Add `ScePgf_stub` and `freetype` to the app link. Keep `src/gfx/font_spleen.c` in the app through U2; U7 removes it from the app source list and leaves it in the host builds.
- The host `vita2d.h` shim declares the PGF handle and the PGF calls; `vita2d_soft.c` implements them over the Spleen table so the preview keeps rendering. Its native height is the Spleen 1.5 height (18 px); its ascent is the Spleen 9-row ascent at 1.5.

**Patterns to follow:** `src/gfx/draw.c`'s single-adapter boundary and `tools/preview/vita2d_soft.c`'s software stand-in.

**Test scenarios:**
- `draw_text_init` returns ready on the host and `native_height` is 18 with a positive ascent; a null device handle is the only not-ready path. A top-origin draw at 18 px computes the baseline from the ascent, not the top.
- `draw_text_width("M", 18)` is positive and grows when the pixel target grows.
- A tracked draw of `AB` advances by two face widths plus one track; an untracked draw advances by two face widths.
- The host shim's draw records a text call without changing the existing rectangle trace.

**Verification:** `test_gfx` passes; the app and preview builds compile with the new port.

### U2. Type roles, role API, and the failure state

**Goal:** One role API replaces the face-and-scale pairs; every role maps to a PGF target, a fallback stencil scale, and a track; the wordmark stays stencil; a font-load failure switches all roles to the fallback and marks the UI unsafe for writes.

**Requirements:** R3, R4, R5, R6, R7, R8, R9, R12.

**Dependencies:** U1.

**Files:** `src/gfx/type.h`, `src/gfx/type.c`, `src/gfx/font.h`, `src/gfx/font.c`, `src/gfx/theme.h`, `src/core/uistate.h`, `src/core/uistate.c`, `src/app/app.c`, `tools/test/render_trace.h`, `tools/test/test_gfx.c`, `tools/test/test_uistate.c`.

**Approach:**
- `TextRole`: HERO, EMPHASIS, TITLE, READING, LABEL, SMALL. `TypeSpec` carries the line-box target, starting PGF px, and fallback stencil scale. The targets are 35, 21, 14, 18, 10.5, 10.5; the starting PGF sizes are 18 reading, 15 title, 13 label, and 11-12 small, with hero and emphasis starting at the measured scale. The fallback scales are 5.0, 3.0, 2.0, 1.5, 1.5, 1.5. The first hardware measurement replaces a starting px with the measured line box and records any accepted shrink. Track is a per-call argument, not a role field: 0 for paths, values, and hosts; 1 for the screen name; 2 for panel titles, strip words, and dock words.
- `font.h` exposes role-based text, right, baseline, width, fit, and advance calls, each taking a track, plus an explicit stencil call for the wordmark. `FONT_SYSTEM` and `FONT_STENCIL` are the faces; `FONT_SPLEEN` stays as a deprecated alias through U6 so the unconverted screens keep compiling, and U6 deletes it.
- The role draw uses the PGF port when ready; otherwise it draws the stencil at the role's fallback scale. `font_fit_role` measures with the active path.
- UTF-8 decoding stays in `font.c`; a codepoint with zero PGF width draws one hollow box at the role's pixel size. The wordmark draws the stencil at `PX_HERO` 4.0.
- `UiState` gains `font_ready` and a `ui_state_writes_allowed` helper; the app sets the flag from the renderer at startup. Every writer calls the helper when it is 0: the action ledger (including NEW FOLDER), editor and settings saves, server start, and the server's write commands. The renderer's draw path follows the text port's readiness; a test-only override on the port drives the fallback render without making gfx read `UiState`.
- The trace hook gains the role and track so a render test can distinguish READING from LABEL and the 1 px screen name from the 2 px panel title at the same face.

**Patterns to follow:** `src/gfx/font.c`'s UTF-8 and fit logic; `src/core/uistate.c`'s one-writer initialization.

**Test scenarios:**
- Each role returns its settled spec; an unknown role returns an empty spec.
- `font_width_role(TEXT_READING, "abc", 18)` is positive; `font_fit_role` returns the full string when it fits and the string ends in `..` when it does not.
- A role draw with the system ready traces `FONT_SYSTEM` and the role; the wordmark traces `FONT_STENCIL`.
- With the text port's readiness override set to 0, every role draws stencil runs at its fallback scale, the fit uses the stencil advance, and a case-distinct pair folds; `test_uistate` asserts the action, editor, settings, server-start, and server-write refusals.
- A codepoint the shim lacks draws one box, not one per byte; the box sits at the role's pixel size.
- A title drawn with track 2 advances two pixels more than the same title with track 0; a path with track 0 does not.

**Verification:** `test_gfx` and `test_uistate` pass; the render suites compile against the new trace signature.

### U3. Workspace, header, and dock conversion

**Goal:** The workspace panes, header, dock, and shared keycaps draw through roles: reading for names, paths, and hosts; label for values, dock readouts, and detail; title for pane and dock words; small for the header status and legend; the wordmark stays stencil.

**Requirements:** R1, R2, R3, R5, R7, R13.

**Dependencies:** U2.

**Files:** `src/ui/workspace.c`, `src/ui/header.c`, `src/ui/dock.c`, `src/ui/parts.c`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`.

**Approach:**
- Replace every `FONT_SPLEEN` call with the matching role: names, band paths, and hosts to READING; row values, FREE, errors, `FIRST 2000`, and mark counts to LABEL; pane titles and dock words to TITLE; the header host and screen name to TITLE; header status and the server line to SMALL; dock readouts and detail to LABEL; legend keycaps and labels to SMALL.
- Track by surface: the screen name uses 1 px; panel titles, strip words, and dock words use 2 px; paths, values, hosts, and readouts use 0.
- In the font-failure state, replace the control-legend band with one SMALL line: `FONT FAILURE - NAMES UPPERCASE ONLY; NON-ASCII BOXED`.
- Replace the stencil `font_text`/`font_text_right` calls in these files with role calls; the only stencil call left is the wordmark.
- Fit with `font_fit_role`; the name budget uses the role's advance; the value column keeps its right alignment.
- The selected row text stays `C_FIELD`; the risk diamond and batch square keep their geometry.

**Patterns to follow:** the current baseline drawing in `workspace.c`; the dock's `subject_is_name` split becomes a role choice.

**Test scenarios:**
- `Covers AE1.` A long mixed-case name draws `TEXT_READING`, ends in `..`, and clears the value column; two names differing in their final character within the 35-character budget both show it.
- `Covers AE3.` The header wordmark traces `FONT_STENCIL`; the pane titles trace `FONT_SYSTEM` with TITLE and track 2; the screen name traces TITLE with track 1; the header status traces SMALL; the row values trace LABEL.
- The selected row's name and value draw `C_FIELD`; the inactive row keeps the hairline and wash.
- The dock subject and path draw READING on the 464 baseline; the dock words draw TITLE; the legend draws SMALL.
- A path that does not fit ends in `..` and never crosses the FREE readout.
- With the text port's readiness override at 0, the legend band draws the font-failure line and the row names draw the stencil fallback.

**Verification:** `test_render_workspace` and the workspace states in `test_render_screens` pass; the preview shows the converted workspace.

### U4. Sites and editor conversion

**Goal:** The sites list and site editor draw through roles: the selected-site card name in emphasis; list row names, hosts, and paths in reading; ports and labels in label; editor values in emphasis and labels in title; the legend in small.

**Requirements:** R1, R3, R5, R7, R13.

**Dependencies:** U2, U3.

**Files:** `src/ui/sites.c`, `src/ui/editor.c`, `tools/test/test_render_screens.c`.

**Approach:**
- The selected-site card name to EMPHASIS; the site list row name, host, and path strings to READING; port and protocol to LABEL; column labels and readouts to LABEL; editor field values to EMPHASIS; titles and field labels to TITLE; the preview host and screen name to TITLE; the legend to SMALL.
- The editor's field values and preview host keep their bands and baselines; only the type role changes.
- Fit the site book and editor hosts with the role's advance.

**Patterns to follow:** the sites band and editor field geometry in `sites.c`/`editor.c`.

**Test scenarios:**
- The selected-site card name draws EMPHASIS; the site list row name and host draw READING; the port and protocol draw LABEL; the editor's field value draws EMPHASIS and its label draws TITLE.
- With `font_ready = 0`, the editor save is refused and the field stays unchanged.
- A long site host truncates with `..` before the port column.
- The editor preview host draws TITLE and does not overlap the field value.
- The sites and editor legends draw SMALL.

**Verification:** the sites/editor states in `test_render_screens` pass; the preview shows both surfaces.

### U5. Server and actions conversion

**Goal:** The server status, readouts, and actions ledger draw through roles: the big server state in hero, the readouts and target values in emphasis, labels in title/label, and the legend in small.

**Requirements:** R1, R3, R5, R7, R12, R13.

**Dependencies:** U2, U3.

**Files:** `src/ui/server.c`, `src/ui/actions.c`, `tools/test/test_render_screens.c`, `tools/test/test_uistate.c`.

**Approach:**
- Server state word to HERO; PORT/CLIENTS/ACCESS labels to TITLE and values to EMPHASIS; path to READING; status/title to TITLE; legend to SMALL.
- Actions title to TITLE; the target name and values to EMPHASIS; the counts to HERO; action labels to TITLE; descriptions to LABEL; the legend to SMALL.
- The `font_ready` gate disables or refuses every write and destructive row, including NEW FOLDER and START SERVER; the ledger shows the refusal reason.
- The server's anonymous-access readout keeps its geometry; only the role changes.

**Patterns to follow:** the server readout bands in `server.c`; the actions row ledger and `action_enabled` logic.

**Test scenarios:**
- The server `ON` word draws HERO; PORT/CLIENTS/ACCESS values draw EMPHASIS; the access label draws TITLE.
- The actions counts draw HERO; the action labels draw TITLE; the descriptions draw LABEL.
- With `font_ready = 0`, COPY and REFRESH stay live; DELETE, RENAME, MOVE, PASTE, UPLOAD, DOWNLOAD, NEW FOLDER, and START SERVER are refused.
- A server path that does not fit ends in `..` before the value column.

**Verification:** the server/actions states in `test_render_screens` and `test_uistate` pass.

### U6. Confirm and text-entry conversion

**Goal:** The confirmation draws its title and warning in emphasis, choices in title, item names in reading, and sizes in label; text entry draws only the unavailable card's three strings, and the legend is small.

**Requirements:** R1, R3, R5, R7, R13.

**Dependencies:** U2, U3.

**Files:** `src/ui/confirm.c`, `src/ui/textentry.c`, `tools/test/test_render_screens.c`.

**Approach:**
- Confirm title and warning to EMPHASIS; choices and labels to TITLE; item names and paths to READING; sizes and count lines to LABEL; the legend to SMALL.
- Text entry draws only the unavailable card's three strings: `TEXT ENTRY UNAVAILABLE` to TITLE, `FIELD UNCHANGED` to LABEL, and `CIRCLE TO RETURN` to SMALL. The IME's own title and field are system-drawn and are not part of this pass.
- Delete the deprecated `FONT_SPLEEN` alias once this unit and all render suites are converted.
- The confirm's 24 px item pitch and the 16 px legend band are checked against the measured line box; if the line box clips, the unit records the smallest yielding step under the scale decision, not a geometry change.

**Patterns to follow:** the confirm bands in `confirm.c`; the text-entry field in `textentry.c`.

**Test scenarios:**
- A destructive confirm's title and warning draw EMPHASIS; each item name draws READING; each size draws LABEL; the choices draw TITLE.
- A long confirm item fits with `..` and does not collide with its size.
- The text-entry unavailable card draws TITLE, LABEL, and SMALL for its three strings; no field prompt is asserted because the IME owns it.
- The confirm legend draws SMALL.

**Verification:** the confirm/text-entry states in `test_render_screens` pass; the preview shows both.

### U7. Host preview stand-in and font-link gate

**Goal:** The host preview draws every screen with the Spleen stand-in, the app binary carries no Spleen, and a build gate proves the split.

**Requirements:** R6, R10, R11, R15.

**Dependencies:** U1, U3-U6.

**Files:** `CMakeLists.txt`, `tools/preview/vita2d.h`, `tools/preview/vita2d_soft.c`, `tools/preview/preview.c`, `tools/preview/run.sh`, `tools/check_font_link.py`, `build.sh`, `tools/test/run.sh`, `tools/test/check_font_tables.py`.

**Approach:**
- The shim's PGF calls draw the host-only Spleen table at the scale `draw.c` computes from the role's pixel target and the 18 px native height; the fallback scales are used only when the text port's readiness is 0. The trace still records the logical 960x544 geometry.
- The preview writes 47 states at 1x and 2x, adding `workspace-font-failure` to the existing 46; the base state sets `font_ready = 1`, the failure state sets it to 0. The three type proof states are `workspace-reading-face` (reading), `sites-populated` (emphasis/title), and `server-on-idle` (hero).
- `check_font_link.py --app build/vitaftpshell` asserts the PGF entry points are defined in the app ELF and `FONT_SPLEEN_GLYPHS`/`font_spleen_lookup` are absent; it runs from `build.sh`, where the ELF exists. `--preview build/preview/preview` asserts the Spleen table is present; it runs from `tools/preview/run.sh`. CI's preview job does not run the app half.
- The app CMake source list removes `src/gfx/font_spleen.c`; the host builds keep it. `check_font_tables.py` retires only its Spleen assertion and keeps the stencil-to-launcher-art check.
- The preview's labels say the type is approximate.

**Patterns to follow:** `tools/check_worker_stack.py`'s linked-binary inspection; the preview's 1x/2x runner.

**Test scenarios:**
- The preview renders all 47 states at 1x and 2x, including `workspace-font-failure`; the three named proof states show the role hierarchy.
- The app link gate passes on the ELF; a test ELF with `FONT_SPLEEN_GLYPHS` fails, and one without a defined PGF entry point fails.
- The preview link gate passes; a preview without the Spleen table fails.
- `check_font_tables.py` still catches a launcher-art/stencil drift and no longer asserts a Spleen table in the app.
- The preview's text is Spleen; a CJK sample draws tofu while the device row expects PGF.

**Verification:** `./tools/preview/run.sh build/preview 1` and `2` pass with 47 states; `python3 tools/check_font_link.py --preview build/preview/preview` passes; `./build.sh` runs `--app build/vitaftpshell` and passes.

### U8. Documentation, matrix, and freeze build

**Goal:** The design and decision record, the semantic gate, the matrix rows, and the build evidence match the shipped type system; the freeze build is packaged with the measurement sheet.

**Requirements:** R15, R16, R17.

**Dependencies:** U1-U7.

**Files:** `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/ARCHITECTURE.md`, `docs/THIRD_PARTY.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `PROJECTS.md`, `docs/design/README.md`, `docs/design/2026-12-02-pgf-type.md` (new sheet), `tools/test/check_ui_semantics.py`.

**Approach:**
- Rewrite the DESIGN type section to the role table, the measured scale, the fallback, and the wordmark exception; update the per-screen type lines.
- Pin the semantic gate to the new facts: the reading role, the 22 px name baseline and 36.5 path baseline, the risk diamond, and the absence of a site name in reading on the selected-site card. Add the new sheet's row to `docs/design/README.md`.
- Record D113's implementation status, the Spleen host-only stand-in, the PGF link, and the fallback gate. Update ARCHITECTURE and THIRD_PARTY.
- Redefine M36/M38 in `docs/VERIFICATION.md` with the native raster and ascent, each role's line box, the CJK folder's box count and loaded group, the kept-name count against the 35-character target, the tracked title, the server readouts, and the fallback. Add the measurement sheet with the exact console steps.
- Build one VPK; keep the unstripped ELF; update the plan index and the board.

**Patterns to follow:** the D105 implementation record and the b91 verification section.

**Test scenarios:**
- `check_ui_semantics.py` fails on the old two-face prose and passes on the new role prose.
- The docs guard finds no dead D/R/U references; the plan index lists this plan; the board names the freeze build.
- The build produces one `vitaftpshell-v01.00-b<N>.vpk`, increments `BUILD_NUMBER`, and keeps `build/vitaftpshell`.
- The measurement sheet names the native raster and ascent, each role's line box, the 300-codepoint folder's box count and loaded group, the kept-name count against the 35-character target, the fallback, and the M36/M38 rows.

**Verification:** `./tools/test/run.sh` and `./build.sh` pass; the VPK and ELF exist; the console rows are recorded as PENDING until the user runs the D95 pass.

## Verification Contract

| Gate | Command | Covers | Done signal |
|---|---|---|---|
| Host suites | `./tools/test/run.sh` | U1-U8 | Layering, docs, font, icon, art, semantic, stack, and all 25 suites pass |
| Preview 1x/2x | `./tools/preview/run.sh build/preview 1` and `... 2` | U3-U7 | All 47 states render, including the font-failure state; the three named proof states show the role hierarchy |
| Font link split (app) | `python3 tools/check_font_link.py --app build/vitaftpshell` | U1, U7 | PGF entry points defined; Spleen table absent |
| Font link split (preview) | `python3 tools/check_font_link.py --preview build/preview/preview` | U7 | Spleen table present |
| VPK | `./build.sh` | All | One uniquely named VPK; incremented build; unstripped ELF kept |
| Sanitizers | CI `Host tests` job | All | ASan/UBSan and TSan green |
| Docs and semantic | `python3 tools/check_docs.py --root .`; `python3 tools/test/check_ui_semantics.py` | U8 | New type facts pass; no dead references |
| Console D95 | `./send.sh <vita-ip>`; M36/M38 | U8 | Rows PASS, or the exact failing row; no `verified` before |

## Definition of Done

- U1-U8 are complete, and every unit's verification above passes.
- The app ELF defines the PGF entry points and defines no Spleen table; the preview binary defines the host-only Spleen table.
- The role table, the fallback state, and the refusal gate are exercised by host tests; no role draws the stencil except the wordmark and the failure state.
- The host preview renders all 47 states at 1x and 2x, including the font-failure state; its type is labelled approximate.
- One VPK is built with an incremented build number; the unstripped ELF is kept for the console.
- DESIGN, DECISIONS, ARCHITECTURE, THIRD_PARTY, VERIFICATION, the plan index, and the board match the shipped type system.
- M36/M38 are redefined and recorded as PENDING until the D95 console pass; `verified` is not claimed by the implementation.
- Cleanup: the app has no `FONT_SPLEEN` path, no dead PGF or Spleen call sites, and no duplicated type rule; the host-only Spleen table is the only stand-in and is not linked into the app.
