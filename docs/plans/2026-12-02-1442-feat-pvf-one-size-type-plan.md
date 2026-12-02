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
- **Means:** Draw the Vita's system PVF face at 18 px, at 1.0, for all UI text; hierarchy comes from colour, case, tracking, and placement.
- **Product authority:** `docs/DESIGN.md` remains the layout authority. This plan supersedes D113's face and size ladder; D113's wordmark, font-failure gate, and preview rule carry forward. D114's CJK and name gates carry forward with PVF metrics.
- **Open blockers:** M36 and M38 are PENDING; the PVF line box, ascent, name count, and 300-codepoint coverage are measured in the console pass.
- **Execution profile:** `code`.
- **Stop conditions:** stop if a second size or a second face is needed, if a bundled font becomes necessary, if the 18 px layout cannot hold the full chrome without a geometry change, or if the PVF Japanese group cannot draw ordinary kana or kanji.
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

- R1. Every UI string draws in the system PVF face at 18 px, at scale 1.0; no other face or size reaches the UI text path.
- R2. The semantic roles stay as names but all resolve to the one size; a role may vary tracking, colour, and case, never pixels.
- R3. Text width and right alignment use the face's true advances, not a per-glyph integer truncation; a measured string and its drawn glyphs agree.
- R4. The app links the PVF system face and no PGF text path for UI strings; the Spleen table stays host-only.
- R5. A build-time guard fails when an app UI call asks for a size other than the one native, or a face other than PVF, outside the wordmark and the fallback.

**Surfaces and hierarchy**

- R6. All seven surfaces convert: workspace, sites, site editor, server, actions, confirm, and text entry; no surface keeps a second face or a second size.
- R7. Hierarchy comes from colour (white data, dim labels, cyan paths, yellow active, green and red state), uppercase tracking for section labels and the screen name, mixed case for data, and placement; no fake bold, shadow, or outline.
- R8. The settled geometry stays: 960×544, 64 px header, 456×352 panes with 30 px rows and ten visible rows, 64 px dock, and the full chrome (host identity, three-line dock, six hints). Only internal leading, keycap size, and legend height may change to fit 18 px.
- R9. The name column's kept-character count beside a six-character value is measured and recorded; the target is 35, and a lower count is accepted only when the value column, both paths, and the `..` fit hold, without shrinking the 18 px step.
- R10. Selected rows keep the white slab and dark cut-out at 18 px; text stays legible on the slab and on the panel, and the icon rail and risk mark keep their x positions.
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
- R21. No live document states the six-size ramp or the 35-character target as current; both become historical or are rewritten with the measured PVF values.

### Acceptance Examples

- AE1. **Healthy launch.** Given the app on 3.65 Enso, when it launches, every surface draws in PVF 18 at 1.0; the app ELF has no Spleen or PGF text symbols; no surface shows a second size. Covers R1, R4, R6.
- AE2. **Long name.** Given a 60-character mixed-case name and a six-character value, when the row draws, the name ends in `..` before the value column; the value is right-aligned on its measured width; the row stays one line. Covers R3, R9.
- AE3. **CJK folder.** Given the 300-codepoint folder, when it lists, every codepoint is drawn or boxed once; the box count, boxed codepoints, and loaded group are recorded; no wrong glyph appears. Covers R12.
- AE4. **Font failure.** Given the PVF face cannot load, when the app starts, the notice shows; the stencil fallback draws; every write and destructive action is refused; browsing stays available. Covers R13, R14.
- AE5. **Selected row.** Given a selected row on each surface, when it draws, the white slab and dark cut-out are legible; the icon rail and risk mark keep their x positions. Covers R10.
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
- `Deferred to Planning`: the exact advance rounding or snap strategy for true fractional advances; the atlas capacity for 300 CJK glyphs; the keycap and legend heights at 18 px; the fallback stencil scale; whether the `ScePvf_stub` link needs a sysmodule load.

### Sources and Research

- `src/gfx/type.c` — the six roles and their start sizes.
- `src/gfx/font.c` — the role draw, fitting, and fallback.
- `src/gfx/draw.c` — the PGF port and its per-glyph advance.
- `tools/preview/vita2d_soft.c` — the Spleen stand-in and its 2× preview scale.
- `docs/DECISIONS.md` D113 and D114; `docs/DESIGN.md`; `docs/VERIFICATION.md` M36 and M38.
- libvita2d's PGF and PVF atlases (`https://github.com/xerpi/libvita2d`), VitaShell's `FONT_SIZE 1.0f` and `FONT_Y_SPACE 23` (`https://github.com/TheOfficialFloW/VitaShell/blob/master/main.h`), and the VitaSDK `psp2/pvf.h` for `scePvfSetCharSize` and the language groups.
