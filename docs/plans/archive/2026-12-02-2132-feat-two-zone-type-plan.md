---
title: Two-zone UI type - Plan
type: feat
date: 2026-12-02
topic: two-zone-type
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# Two-zone UI type - Plan

## Goal Capsule

- **Objective:** The app reads as the pixel HUD it was, wrapped around a readable content surface: the fixed chrome regains the old stencil hierarchy, while the two file panes, the preview card's body, and the user-typed names keep the 18 px PVF text.
- **Means:** Split type ownership by role. Fixed chrome draws the 5x7 stencil at the pre-D113 ladder; the workspace panes, the preview card's body, and the user-typed names draw PVF at 18 px and 1.0.
- **Product authority:** `docs/DESIGN.md` owns the layout and the per-screen step map. This plan supersedes D115's one-size rule and D113's ladder retirement; D113's wordmark, failure gate, and preview rule carry forward.
- **Open blockers:** None. M36 and M38 remain PENDING until the one D95 console pass; the b106 one-size rows never ran.
- **Execution profile:** `code`.
- **Stop conditions:** stop if a restored step cannot fit a settled string without moving geometry; if the reading zone needs a second size or chrome needs a non-ladder size; if the build guard cannot tell chrome from content; or if PVF cannot stay the only content face.
- **Who finishes and ships:** the implementation lands a host-complete build and one VPK; the user runs the console pass and owns the `verified` claim.

---

## Product Contract

**Product Contract preservation:** changed: K1, K6, R2, R8, R9, R11, R12, R13, R16, R18, R19, AE5, AE10, and Success Criteria — the review resolved the name boundary to user-typed names, added the runtime per-string fallback, and replaced the unachievable per-string build check with a literal-zone manifest plus render traces. No user-facing behavior beyond the name treatment, the runtime reply fallback, and the guard mechanism changed.

### Summary

The UI returns to two faces with two jobs. The 5x7 stencil carries the fixed chrome — header, dock, legend, and the six non-workspace surfaces — at the old 1.5/2.0/3.0/4.0/5.0 ladder. PVF at 18 px carries the two workspace panes, the preview card's body, and the user-typed names. The split is by role: fixed copy is chrome, and a name or path keeps the reading face so it keeps case and non-Latin glyphs. The card is the one mixed surface: its body and its band's name and folder read, while the rest of its band and legend are fixed chrome.

### Problem Frame

b106 put every string on PVF at 18 px. That fixed the workspace: names, paths, preview text, and archive entries are readable and carry case and Japanese. It also flattened the rest. The header, dock, server state, site card, action rows, and confirm dialog now share one size, so the hierarchy that made the HUD legible at a glance is gone. The server's `ON` no longer dominates its readouts, the dock's state word no longer separates from its subject, and the confirm title and its item list look alike.

The old screens did not have this problem. They used the stencil at five steps, with the big words at 5.0 and the labels at 2.0 or 1.5. `docs/DESIGN.md` still records those steps per screen. The regression came from replacing the face everywhere instead of only where reading mattered.

### Key Decisions

- **K1. Two zones, one mixed surface, and a name exception.** The workspace panes are reading; the preview card's body is reading and its band and legend are fixed chrome; every other surface is fixed chrome, except the user-typed names in K6. (session-settled: user-directed — chosen over a data-follows-everywhere split: fixed copy regains the old chrome, and only data names and content read.) Governs R1, R2, R6.
- **K1a. The card's frame stays HUD.** The card's band labels, facts, and key hints draw stencil at ladder steps; the band's selected name and folder line, the body text, archive entries, breadcrumb, hex, and body status lines draw PVF. (session-settled: user-directed — chosen over a whole-card PVF and over deferring the card: the card keeps the HUD language while its content reads.) Governs R1, R2, R11a.
- **K2. Fixed chrome is the 5x7 stencil, not Spleen.** (session-settled: user-directed — chosen over a Spleen 6x12 chrome: the old screens were the stencil, and Spleen only ever carried names and paths.) Governs R2, R3.
- **K3. The old ladder returns per string, not per role.** Each fixed chrome string takes the step `docs/DESIGN.md` records for it. The current role fallback is not the mapping: today's `LABEL` fallback is 1.5, while the old label step was 2.0. Governs R3, R4.
- **K4. The HERO inversion band retires.** (session-settled: user-approved — chosen over keeping the band beside a restored 5.0 word: the band existed to replace size, and the old screens had neither.) Governs R5.
- **K5. The whole pane is the reading zone.** Pane title, path, host, rows, `FREE`, and in-pane status stay PVF; only the header, dock, and legend revert on the workspace screen. (session-settled: user-approved — chosen over reverting the pane title and status to stencil: the user called the workspace good as it stands.) Governs R6, R7.
- **K6. User-typed names stay on PVF 18.** This covers CONFIRM item names and user-typed context, SITES selected-site and row names, hosts, and the LOGIN username, the SITE EDITOR name, host, and USERNAME value, the SERVER client path, the ACTIONS path, destination, target name, and the PREVIEW row's filename description, the dock filename subject and path, the card band's name and folder, and the header site host. Runtime server replies, the SERVER error line, the SITES footer, and the SERVER client address draw the stencil when the string is stencil-safe and PVF 18 at the same baseline otherwise; the pane band's error line stays PVF per R1. (session-settled: user-directed — chosen over stencil 1.5, stencil 2.0/3.0, and accepting boxes: a non-Latin name and a case-only difference must stay identifiable, especially in the destructive confirm.) Governs R8.
- **K7. PVF failure stays a visible, safe degradation.** The panes, the card body, and every user-typed name fall back to the stencil at 1.5; the notice shows, every write and destructive action is refused, and fixed chrome is unaffected. Carried from D113.6 and D115. Governs R12.
- **K8. The console rows are redefined before the pass, not after.** No b106 hardware run exists, so M36 and M38 are rewritten for the two-zone render rather than superseded after evidence. Governs R16.

### Requirements

**Zone ownership**

- R1. In the healthy state, every string inside the two workspace panes and the preview card's body draws in PVF at 18 px and scale 1.0; no stencil text appears in those rects. The card body is the text, archive entry list, breadcrumb, hex area, and its status or message lines. The pane band's error line, `FIRST 2000`, and mark counts are reading zone.
- R2. In the healthy state, the header, dock, legend, the preview card's band and legend, SITES, SITE EDITOR, SERVER, ACTIONS, CONFIRM, and TEXT ENTRY draw their fixed copy in the 5x7 stencil; the user-typed names in R8 draw PVF.
- R3. Fixed chrome sizes are the pre-D113 ladder: 1.5, 2.0, 3.0, 4.0, and 5.0, with no step between them. The wordmark stays at 4.0 with its halo and chroma.
- R4. Each fixed chrome string takes the step `docs/DESIGN.md` records for it, except the user-typed names, which R8 governs. The old label step (2.0) and the old micro step (1.5) are distinct, and the current role fallback values are not the mapping.
- R5. The server `ON`/`OFF` and the ACTIONS count draw at 5.0 with no inversion band. The server IP and readout values stay at 3.0, the `FTP://` prefix and `:port` suffix stay at 1.5, and the readout labels stay at 2.0.
- R6. On the workspace screen the header, dock, and legend are fixed chrome; the two panes and the preview card's body are the reading zone; the card's fixed band labels and legend are chrome, while its name and folder are PVF per R8. `LOCAL`/`REMOTE`, the pane path or host, `FREE`, the row values, the in-pane states, the pane band's error line, `FIRST 2000`, and mark counts, and the card body stay PVF.
- R7. PVF keeps its role API and semantic role names inside the reading zone and for user-typed names; the healthy content size stays 18 px with the settled tracking and colour hierarchy.

**Chrome surfaces**

- R8. User-typed names draw PVF 18: CONFIRM item names and user-typed context, SITES selected-site and row names, hosts, and the LOGIN username, the SITE EDITOR name, host, and USERNAME value, the SERVER client path, the ACTIONS path, destination, target name, and the PREVIEW row's filename description, the dock filename subject and path, the preview card's selected-row name and folder line, and the header site host. The local dock badge draws its `LOCAL n/m` prefix on the stencil at 1.5 and its filename on PVF 18 as a second right-aligned run. A dock subject that is a word or count stays at 2.0. Runtime server replies, the SERVER error line, the SITES footer, the dock line-three message, and the SERVER client address draw the stencil at their recorded steps when every codepoint has an exact stencil glyph, and PVF 18 at the same baseline otherwise. The pane band's error line stays PVF per R1.
- R9. The header draws the screen name at 2.0 tracked 1, the port and server status at 1.5, and the wordmark at 4.0; the site host draws PVF 18 per R8.
- R10. The dock draws the state word at 2.0 tracked 2, the non-name subject at 2.0, and the readouts at 1.5; the filename subject draws PVF 18 per R8.
- R11. SITES, SITE EDITOR, ACTIONS, CONFIRM, and TEXT ENTRY draw their fixed copy at the steps their `docs/DESIGN.md` sections record and the user-typed names on PVF 18; no fixed-copy string keeps an 18 px size.
- R11a. The preview card's fixed band labels draw stencil at 2.0; its facts and key hints draw at 1.5. Its selected-row name and folder line draw PVF 18 per R8. No fixed card chrome string gets a size outside the ladder.

**Failure and guards**

- R12. A PVF load failure shows the existing notice, draws every PVF string — the panes, the card body, and the user-typed names — in the stencil at 1.5, leaves fixed chrome unchanged, and refuses every write and destructive action; browsing stays available.
- R13. The build refuses a role-table mismatch, a UI call site whose manifest entry disagrees with the role it passes, a direct face-selecting call in `src/ui` outside the manifest's wordmark wrapper or runtime helper, a chrome size outside the five steps, a numeric px outside the allowed locations, and a `?`, `!`, or `;` in a fixed-copy string literal. The manifest lists every UI call site that supplies a string literal or a variable, together with the role it passes; a new call site fails closed until it is classified. The guard catches the wordmark hole and classifies the card's strings by role rather than by surface.
- R14. The app still links PVF and no PGF or Spleen symbol; Spleen stays the host preview's stand-in.

**Preview and evidence**

- R15. The host preview draws fixed chrome with the real stencil (exact) and every PVF string with the Spleen stand-in (approximate). No test claims a pixel-exact PVF preview.
- R16. M36 (workspace reading face) is rewritten for the panes and the card body: the PVF 18 content, the card band/body split, D114's drawn-or-boxed CJK count with boxed codepoints and loaded language/font group, the kept-name count beside a six-character value, and the failure fallback. M38 (two-zone chrome) is rewritten for the six chrome surfaces and the user-typed names: the seven-surface 1x set, each surface's used ladder steps, the server hero without the band, the dock split, the card band's fixed labels, the runtime fallback with one safe and one unsafe reply, and the failure state's fixed chrome. Neither row passes on coverage alone.
- R17. No console row is claimed before the D95 pass; the b106 one-size rows are not merged as type evidence.

**Documentation**

- R18. A new numbered decision supersedes D115's one-size rule and D113's ladder retirement; it records the two zones, the five-step fixed-copy ladder, the user-typed name PVF exception, the runtime per-string fallback, the band retirement, the failure behavior, and the preview rule.
- R19. `docs/DESIGN.md`'s type section, `docs/ARCHITECTURE.md`'s renderer note, `docs/THIRD_PARTY.md`'s font note, `docs/FIXES.md`, the b97 PGF section under the heading `## PGF UI type pass (b97, host)` in `docs/VERIFICATION.md` marked as historical rather than current, `AGENTS.md`'s UI-type bullet, `README.md`'s renderer row, the card plan's two D115 citations at `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` (R9 and its assumptions), the semantic pin in `tools/test/check_ui_semantics.py`, and the shared status blocks update in the same pass. The same pass rewrites the WORKSPACE row, band, and pane-state lines, the dock subject and path lines (filename PVF 18, word or count 2.0), the CONFIRM item-name and context lines, the SITES card and table name and host lines, the SITE EDITOR name, host, and field-value lines, the ACTIONS path and target-name lines, and the header site-host line to the two-zone steps; the type section records the runtime per-string fallback; and the "supersedes the face and size" disclaimer is removed. The completed one-size plan moves to the plans archive under its index's archive rule with its inbound citations rewritten, and its PVF type sheet and design-index row are marked historical.
- R20. No live document calls PVF 18 the only UI size or calls the stencil fallback-only.

### Acceptance Examples

- AE1. **Healthy launch.** Given PVF loads, when each surface draws, the workspace panes, the card body, and the user-typed names are PVF 18, while the fixed copy, including the card's band labels and legend, is stencil at a ladder step. Covers R1, R2, R8.
- AE2. **Server hero.** Given SERVER is open, when it draws, `ON`/`OFF` is a plain 5.0 word with no inversion band; the IP and readout values are 3.0, and the `FTP://` prefix and `:port` suffix are 1.5. Covers R5.
- AE3. **Workspace boundary.** Given the workspace is open, when it draws, `LOCAL`/`REMOTE`, the path, `FREE`, and the rows are PVF; the header, dock fixed copy, and legend are stencil. Covers R6.
- AE4. **Long name in the reading zone.** Given a 60-character mixed-case name, when a row draws, it fits in PVF 18, ends in `..` before the value column, and keeps case. Covers R1, R7.
- AE5. **Long name outside the workspace.** Given a 60-character mixed-case name and a Japanese name in CONFIRM, when the list draws, both are PVF 18, keep case and glyphs, and fit with `..` before the size column; a Japanese site name in SITES keeps its glyphs. Covers R2, R8.
- AE6. **PVF failure.** Given PVF cannot load, when the app starts, the notice shows, every PVF string draws stencil 1.5, fixed chrome is unchanged, and writes are refused. Covers R12.
- AE7. **Guard.** Given fixed chrome copy calls PVF, or a pane or user-typed name calls the stencil in the healthy path, when the build runs, it fails and names the call. Covers R13.
- AE8. **Preview.** Given the host preview renders a chrome screen and the workspace, when they draw, the fixed chrome matches the design sheet and the content is approximate. Covers R15.
- AE9. **Card frame.** Given the preview card is open, when it draws, the band labels, facts, and key hints are stencil at ladder steps, and the band name, folder, text, entry list, breadcrumb, hex, and body status lines are PVF 18. Covers R1, R2, R11a.
- AE10. **Runtime reply.** Given an all-caps ASCII server reply or error, when it draws, it uses the stencil at its recorded step; given a reply with lowercase, an accent, or Japanese, when it draws, it uses PVF 18 at the same baseline and never a box. Covers R8, R13.
- AE11. **Unsupported reply codepoint.** Given a reply carrying a codepoint above the BMP or an invalid UTF-8 byte, when it draws, the string uses PVF 18 and that codepoint draws one box while every other codepoint draws normally. Covers R8, R13.

### Success Criteria

- On hardware at 1x, the seven surfaces show the old chrome hierarchy and the b106 workspace readability without a clipped string or a moved rect.
- The five-step ladder is the only fixed-copy scale, and the guard proves the table, the call path, and every manifest entry; the render traces prove each string's face.
- A runtime reply draws no box for any valid UTF-8 codepoint the PVF face can render: a stencil-safe reply uses the ladder, any other reply uses PVF 18 at the same baseline, and a codepoint outside the BMP or an invalid byte still draws one box.
- The host preview keeps every preview state, renders chrome exactly, and keeps the reading zone approximate.
- `./tools/test/run.sh`, the docs gate, the semantic gate, and the link gate pass.
- M36 and M38 pass on hardware; the full matrix still gates `verified`.

### Scope Boundaries

- **Deferred for later:** Spleen returning to the device, a third face, a user-selectable type theme, changing the PVF size or tracking, reflowing pane geometry, and a per-screen font preference.
- **Outside this product's identity:** a new layout or palette, a bundled branding typeface, FTPS or SFTP, and a PC-first UI.
- **Not this work:** the preview card's implementation and the plan at `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md`; this plan fixes only the card's type split. Launcher and LiveArea art, the icon rail, and the rest of the v1 plan are unchanged.

### Dependencies and Assumptions

- b110 is the base; b106 landed the PVF port, the role API, and the size guard, and b110 added the preview card and the host preview. This plan's PVF rule applies to the card body and the card band's name and folder.
- The stencil table and its fallback ladder stay in the app; PVF stays the only CJK-capable face.
- `docs/DESIGN.md`'s per-screen step lines are the ladder reference, and the type section is rewritten to match them. R8 overrides those lines for the user-typed names, and the b91 tree at `2bfe158` resolves a string the per-screen lines do not size.
- A string rewritten to fit 18 px can return to its old step without moving geometry; if it overflows, the existing fit and `..` truncation win, not a new size.
- The b106 console pass has not run, so no hardware evidence is discarded.
- Fixed chrome copy stays uppercase ASCII and avoids `?`, `!`, and `;`. Runtime replies are not constrained; the runtime helper falls back per string. User-typed names use PVF and keep case and non-Latin glyphs.

### Sources / Research

- `docs/DESIGN.md` type section and per-screen step lines; `docs/DECISIONS.md` D113-D115.
- `src/gfx/type.h`, `src/gfx/type.c`, `src/gfx/font.h`, `src/gfx/font.c`, `src/gfx/draw.c`.
- `tools/test/check_text_size.py`, `tools/test/check_ui_semantics.py`, `tools/check_font_link.py`, `tools/test/check_font_tables.py`.
- The b86 tree at `9b17ab7` for the stencil ladder, and the b91 tree at `2bfe158` for the Spleen step map and representative chrome calls; the design sheets under `docs/design/`.
- `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` for the card's existing type assumptions.

---

## Planning Contract

### Key Technical Decisions

- KTD1. **Face ownership is a role property, not a per-call choice.** `TypeSpec` carries the face, the draw size, and the fallback size; the role table owns each role's face and size. The only selectors are the call site's fixed role, the wordmark wrapper's fixed 4.0 stencil, and the runtime helper's glyph-coverage choice between a stencil role and `READING`. The role API stays the single call path and the trace records the face and size actually used. A free per-call face argument would let a call site cross zones and turn the guard into a surface classifier; a role-owned face makes the split structural and testable, and it closes the current guard hole where `font_stencil_text` bypasses the direct-draw check. Governs R1, R2, R7, R13.
- KTD2. **Five stencil roles and one PVF role.** `HERO`, `EMPHASIS`, `TITLE`, `LABEL`, and `SMALL` are stencil at 5.0, 3.0, 2.0, 1.5, and 1.5. `READING` is PVF at 18.0 with a 1.5 fallback. The old label step (2.0) is `TITLE`; the old micro step (1.5) is `LABEL` or `SMALL`. The wordmark wrapper draws the stencil at 4.0. Reusing `READING` for the content zone keeps the role API stable and makes "panes, card body, and user-typed names are `READING`" the executable form of R1 and R8. Governs R3, R4, R7, R8.
- KTD3. **The dispatch is role-driven and the fallback lives inside the role.** A stencil role draws the stencil even when PVF is ready; `READING` draws PVF at its draw size when ready and the stencil at its fallback size otherwise. `font_width_role`, `font_advance_role`, `font_fit_role`, and `role_ascent` use the same choice, so measurement and drawing agree. One decision point prevents a width/draw split and keeps chrome independent of PVF readiness. Governs R1, R2, R7, R12.
- KTD4. **The guard validates the table, the call path, and a literal-zone manifest.** `tools/test/check_text_size.py` becomes the role-table guard: the five stencil roles are 5.0/3.0/2.0/1.5/1.5; 4.0 is the wordmark wrapper's step; `READING` must be system 18 with a 1.5 fallback; `src/ui` may call only the role API; and no numeric px may appear in `src/ui` or outside the role table, the PVF native constant, and `PX_HERO` for the wordmark. The wordmark gets a dedicated wrapper, so `font_stencil_text`, `font_text`, and every `font_*_face` entry point are banned in `src/ui`. A sidecar manifest lists every UI call site that supplies a literal or a variable together with the role it passes; the guard fails closed on an unlisted call site or a role mismatch. `check_ui_semantics.py` pins the new DESIGN type text; the link gate stays. The table check is deterministic; the manifest enforces the string zones without a per-call face argument. Governs R13, R14.
- KTD5. **The design authority is rewritten per string, not rescaled.** DESIGN's type section states the two role groups and the ladder; its WORKSPACE row, band, and pane-state lines, dock subject and path lines, CONFIRM item-name and context lines, SITES card and table name and host lines, SITE EDITOR name, host, and field-value lines, ACTIONS path and target-name lines, and header site-host line are rewritten to the two-zone steps; the b97 PGF section is marked historical; a new numbered decision supersedes D115. No new scale or interpolated size. The current DESIGN mixes D115's one-size rule with D105 per-screen steps, so leaving both makes "DESIGN is the authority" ambiguous. Governs R18, R19, R20.
- KTD6. **The host preview keeps the Spleen stand-in for PVF; fixed chrome is exact.** The software PVF implementation continues to draw Spleen 6x12 at 1.5 for every system-face call; the stencil path is the real bitmap at the ladder sizes. The 68-state preview stays a density and state check, not a pixel-exact type check. Chrome fidelity improves because the real stencil is now the chrome face; PVF still cannot render on the host without a new asset. Governs R15, R16.
- KTD7. **Runtime text falls back per string, not per screen.** A helper group (`font_text_runtime`, its right and fit variants, and `font_width_runtime`) checks whether every codepoint has an exact glyph in the 5x7 table. A stencil-safe string draws its stencil role at the recorded step; any other string draws `READING` at 18 on the same baseline. The helper and its variants take a baseline, so each face derives its top from its own ascent instead of sharing a top origin. The role table stays static; the helper is the only place a runtime string's face is chosen, and the manifest lists the runtime call sites. A whole-screen theme switch would make the UI flip with content; a per-string fallback boxes nothing and keeps the old look for all-caps replies. Governs R8, R13.

### High-Level Technical Design

The type path has one owner and one dispatch. A UI string names a role; the role table decides the face and the size; the draw back end is already size-agnostic in `src/gfx/draw.c`.

```mermaid
flowchart TB
  UI[UI string] --> Role[TextRole]
  Role --> Spec["TypeSpec: face, px, fallback_px"]
  Spec -->|FONT_STENCIL| Stencil["5x7 stencil at 5 / 3 / 2 / 1.5 / 1.5"]
  Spec -->|FONT_SYSTEM| Ready{"PVF ready?"}
  Ready -->|yes| Pvf["PVF at 18.0"]
  Ready -->|no| Fallback["stencil at 1.5, one box per refused codepoint"]
  Wordmark["Wordmark"] --> Direct["font_stencil_text at 4.0"]
  Runtime["Runtime reply / error / client address"] --> Safe{"every codepoint has an exact stencil glyph?"}
  Safe -->|yes| Stencil
  Safe -->|no| Pvf
  Fallback --> Notice["failure notice on TEXT_SMALL 1.5"]
  Guard["check_text_size.py"] -. validates table and call sites .-> Spec
```

| Role | Face | Draw px | Fallback px | Zone |
|---|---|---|---|---|
| `HERO` | stencil | 5.0 | 5.0 | fixed chrome |
| `EMPHASIS` | stencil | 3.0 | 3.0 | fixed chrome |
| `TITLE` | stencil | 2.0 | 2.0 | fixed chrome |
| `LABEL` | stencil | 1.5 | 1.5 | fixed chrome |
| `SMALL` | stencil | 1.5 | 1.5 | fixed chrome |
| `READING` | PVF | 18.0 | 1.5 | panes, card body, user-typed names |

### Assumptions

- The 5x7 table covers fixed chrome copy; chrome copy stays uppercase ASCII and avoids `?`, `!`, and `;`.
- PVF's 18 px raster is fixed; the 13.5 px ascent is b106's `[C]` working value, so the D95 pass may re-run the leading pass and move the PVF baselines. The stencil roles use their own ascent.
- The preview card is built and its band and body strings can be remapped without moving the card geometry.
- Runtime server replies, the SERVER error line, the SITES footer, and the client address are stencil-safe only when every codepoint has an exact glyph; a natural-language, accented, lowercase, or Japanese value draws PVF 18 at the same baseline.
- DESIGN's per-screen lines plus the b91 tree at `2bfe158` resolve every string's old step; a string the lines do not size takes the role nearest its old usage.
- No geometry, palette, icon, or asset change; `TEXT_PX` stays 18 as the reading size while the chrome sizes live in the role table.
- The preview card landed in `2e4ead7` (b110) and touched `src/gfx/draw.*`, `src/gfx/layout.*`, and `src/ui/{actions,confirm,dock,preview,workspace}.c`; it did not touch `src/gfx/type.*` or `src/gfx/font.*`, and U2 and U3 build on the merged tree.

### Sequencing

U1 lands first and brings the guard with it, so the table is enforced from the first commit. U1's own verification is the type test and the guard self-test; the full host suite is green after U3, because the render traces still expect the one-face world until the surfaces convert. U2 lands next. U3 follows U2 because both edit `tools/test/test_render_screens.c`; U3 rebases its trace additions on U2's. U4 and U5 follow U3; U4 owns the documentation and the console-row rewrite, U5 owns the host preview. Screens may look wrong between U1 and their conversion unit; the final build must pass every gate.

---

## Implementation Units

### U1. Role table, dispatch, and guard

- **Goal:** The role table is the single owner of face and size; a role draws its face at its draw size; `READING` falls back to the stencil at 1.5; the runtime helper falls back per string; the guard enforces the table, the call path, and the manifest.
- **Requirements:** R1, R2, R3, R4, R7, R8, R13.
- **Dependencies:** None.
- **Files:** `src/gfx/type.h`, `src/gfx/type.c`, `src/gfx/font.h`, `src/gfx/font.c`, `src/ui/header.c`, `tools/test/test_gfx.c`, `tools/test/check_text_size.py`, `tools/test/text_zone_manifest.txt`.
- **Approach:**
  - Extend `TypeSpec` with `FontFace face`, `float px`, and `float fallback_px`. Move the `FontFace` enum into `src/gfx/type.h` so the struct can name it without the cycle through `font.h`, and have `font.h` include it from there.
  - Set the table from KTD2. Keep `TEXT_PX` at 18.0 as the reading size; the chrome sizes are role data.
  - Dispatch `font_text_role` on `spec->face`. A stencil role draws the stencil; `READING` draws PVF when ready and the stencil fallback otherwise.
  - Make `role_system_text` take the draw size from the spec instead of hard-coding `TEXT_PX`.
  - Apply the same face/size choice in `font_width_role`, `font_advance_role`, `font_fit_role`, and `role_ascent`, including the fallback ascent.
  - Keep the trace hook recording the face and px actually used.
  - Add a `font_height_role` accessor so panel chrome can size from a role's line height, and a `font_wordmark` wrapper; convert the header's wordmark calls to the wrapper in this unit so the new guard passes from its first commit.
  - Add `font_stencil_supports_exact` and the runtime helper group (`font_text_runtime`, its right and fit variants, and `font_width_runtime`). The helper draws the stencil role when the string is stencil-safe and `READING` at the same baseline otherwise; the width and fit variants choose the same face. The group takes a baseline rather than a top origin, so each face derives its top from its own ascent.
  - Rewrite `check_text_size.py` around the table contract and close the `font_stencil_text` hole. Allow numeric px only in the role table, the PVF native constant, and `PX_HERO`; add self-test fixtures for a bad table, a direct stencil call, and a numeric px.
  - Add the literal-zone manifest and make the guard fail closed, keyed on the call site plus the role it passes: every `src/ui` call that supplies a literal or a variable, together with its role argument, is listed, so a helper that forwards a role parameter is checked at its caller and an unlisted call or a mismatched role fails the build.
- **Patterns to follow:** the current `role_system_text`, `role_stencil_text`, `role_ascent`, and `font_set_trace` paths in `src/gfx/font.c`; the guard's existing self-test structure in `tools/test/check_text_size.py`.
- **Test scenarios:**
  - The role table returns stencil 5.0/3.0/2.0/1.5/1.5 for the chrome roles and system 18.0 with a 1.5 fallback for `READING`.
  - With the system face ready, `font_text_role(TEXT_HERO, "ON")` traces `FONT_STENCIL` at 5.0.
  - With the system face ready, `font_text_role(TEXT_READING, "Readme.md")` traces `FONT_SYSTEM` at 18.0.
  - With the system face unavailable, `READING` traces `FONT_STENCIL` at 1.5 and a CJK codepoint draws one box.
  - `font_width_role` equals the advances the draw path uses at the same face and size.
  - The guard self-test rejects a table with `READING` at 1.5, a direct `font_stencil_text` call in a non-wordmark file, a literal missing from the manifest, and a literal whose role disagrees with its manifest entry; it accepts the wordmark wrapper.
  - `font_height_role(TEXT_TITLE)` returns the 14 px stencil line height, and the wordmark wrapper still draws the 5x7 face at 4.0.
  - `font_text_runtime(TEXT_LABEL, "NO SUCH FILE")` traces `FONT_STENCIL` at 1.5; `font_text_runtime(TEXT_LABEL, "no such file")` traces `FONT_SYSTEM` at 18 on the same baseline; a Japanese reply traces `FONT_SYSTEM` and draws no box.
  - `font_width_runtime` matches the face and size the draw path uses.
  - The manifest rejects a runtime call site that calls `font_text_role` directly instead of the helper.
- **Verification:** `tools/test/test_gfx.c` passes; `python3 tools/test/check_text_size.py --self-test` and the guard pass.

### U2. Fixed chrome surfaces

- **Goal:** Every fixed chrome copy draws the stencil at its old ladder step, no fixed chrome copy uses PVF, a runtime value outside the stencil's coverage takes PVF 18 at the same baseline, and the HERO inversion band is gone.
- **Requirements:** R2, R3, R4, R5, R8, R9, R10, R11, R13.
- **Dependencies:** U1.
- **Files:** `src/ui/header.c`, `src/ui/dock.c`, `src/ui/server.c`, `src/ui/sites.c`, `src/ui/editor.c`, `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/textentry.c`, `src/ui/parts.c`, `src/ui/workspace.c`, `src/gfx/theme.c`, `tools/test/check_text_size.py`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Map each fixed string to the role at its DESIGN step: old 5.0 to `HERO`, 3.0 to `EMPHASIS`, 2.0 to `TITLE`, 1.5 to `LABEL` or `SMALL`.
  - Keep the user-typed names on `READING`: CONFIRM names and user-typed context, SITES selected-site and row names, hosts, and the LOGIN username, the SITE EDITOR name, host, and USERNAME value, the SERVER client path, the ACTIONS path, destination, target name, and the PREVIEW row's filename description, the dock filename subject and path, and the header site host. Fixed field values such as PORT, ANONYMOUS, and the password dots stay at their ladder steps.
  - Remove the `draw_rect` inversion band in `server.c` and `actions.c`; draw the server word in `state_color(server)` and the ACTIONS count in `C_WHITE`, the colours the no-band branches already use, so the 5.0 word is visible without the band. Place the ACTIONS `MARKED` and `CLIPBOARD` labels beside the count at the settled design's offset, `596` plus the count width plus 14, so the 5.0 glyph rows never cover the label.
  - Size the panel title bar from the `TITLE` role's height through `font_height_role`, not `TEXT_PX`, and give `ui_slab` a role so the two 200 px slabs keep `TITLE` while the three 170 px slabs keep `LABEL` 1.5, as DESIGN's CONFIRM section requires to keep padding.
  - Rewrite the two fixed-copy strings that contain a semicolon, `SKIP DROPS THIS ITEM; CANCEL ENDS THE SET.` and `FONT FAILURE - NAMES UPPERCASE ONLY; NON-ASCII BOXED`, as two sentences. Add a guard fixture for `?`, `!`, and `;` in UI string literals.
  - Split the dock subject into two fixed-role branches by `subject_is_name`: a filename takes `READING`, a word or count takes `TITLE`, and no call site passes a computed role. Set the flag on the SITES and SITE EDITOR dock subjects as well, so a stored site or editor name draws `READING`.
  - Use `font_text_runtime` for `server->error`, the SITES footer, the SERVER client address, and the dock's line-three message; the helper takes their recorded baseline and chooses the face by glyph coverage, deriving each face's top from its own ascent. The pane band's error line is not a runtime site; U3 keeps it on `READING`.
  - Split the local dock badge: draw `LOCAL n/m` stencil at 1.5 and the filename on `READING` 18 as a second right-aligned run. The badge's left edge follows the name width, and the name keeps case and non-Latin glyphs.
  - Keep the settled positions, row pitch, and panel rects, and give each mixed line one baseline: a reverted small run takes the offset the b91 tree used (the header `:port` at 25.5 beside the host at 22, `FTP://` and `:port` at 166.5 beside the IP at 156, the SITES badge at `y + 11.5`, the CONFIRM size at `y + 3.5`, and the card facts on the subject's baseline). Assert those y values in the render traces.
- **Patterns to follow:** the b91 per-screen calls at `2bfe158` for the step per string; the b86 ladder at `9b17ab7` for the five stencil sizes; the per-screen lines in `docs/DESIGN.md`; the existing `ui_slab`, `ui_center`, and `ui_legend_right` helpers in `src/ui/parts.c`.
- **Test scenarios:**
  - SERVER: `ON`/`OFF` is stencil 5.0, draws in `state_color(server)`, and no band rectangle is drawn; the IP is 3.0; `FTP://` and `:port` are 1.5; readout labels are 2.0.
  - ACTIONS: the count is stencil 5.0 in `C_WHITE` with no band, and the `MARKED` or `CLIPBOARD` label sits beside it without overlapping its glyph rows.
  - The panel title bar uses the `TITLE` role's 14 px line height, not 18; the two-option slabs draw their label on `TITLE` and the three-option slabs on `LABEL`.
  - No UI string literal contains `?`, `!`, or `;`.
  - Header: screen name is 2.0 tracked 1; site host is `READING` 18; port and server status are 1.5; the wordmark is stencil 4.0.
  - Dock: state word is 2.0 tracked 2; a filename subject is `READING` 18; a count subject is 2.0; path is `READING` 18; the local badge draws `LOCAL n/m` stencil 1.5 and its filename `READING` 18; an all-caps ASCII line-three draws stencil 1.5 and a line-three that carries a path or a non-Latin name draws `READING` 18 at the same baseline; readouts are 1.5.
  - CONFIRM: item name and user-typed context are `READING` 18; the conflict and server context labels are 1.5; size is 1.5; title is 3.0.
  - SITES: selected and row names, hosts, and the LOGIN username are `READING` 18; labels are 2.0.
  - ACTIONS: target name, path, destination, and the PREVIEW row's filename description are `READING` 18; the other descriptions are 1.5.
  - SITE EDITOR: name, host, and USERNAME are `READING` 18; labels and the fixed values (PORT, ANONYMOUS, the password dots) are 2.0.
  - SERVER: the client address draws the stencil at 2.0 for an all-caps ASCII value and PVF 18 at the same baseline for a lowercase or non-Latin value; the client path is `READING` 18.
  - An all-caps ASCII error or footer draws the stencil at its recorded step; a lowercase, accented, or Japanese value draws PVF 18 at the same baseline and no box.
  - In the healthy state, no fixed-copy chrome trace uses `FONT_SYSTEM` and no user-typed name trace uses `FONT_STENCIL`; the runtime helper's unsafe-string fallback and the PVF-failure state are the named exceptions.
- **Verification:** `tools/test/test_render_screens.c` passes; the seven surfaces render at their recorded steps.

### U3. Workspace panes and preview card

- **Goal:** The two panes stay wholly PVF, the card body and the band's name and folder stay PVF, and the card's fixed band labels and hints are stencil.
- **Requirements:** R1, R6, R7, R8, R11a, R12.
- **Dependencies:** U1, U2 (U2 first because both units edit `tools/test/test_render_screens.c`).
- **Files:** `src/ui/workspace.c`, `src/ui/preview.c`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Move every pane string still on `TITLE`, `LABEL`, or `SMALL` to `READING`: pane title, path or host, `FREE`, row values, in-pane states, and the pane band's error line, `FIRST 2000`, and mark counts.
  - Move the card body text, entries, breadcrumb, hex, status lines, and the band's name and folder to `READING`.
  - Keep the card band's fixed labels at `TITLE` 2.0, facts at `LABEL` 1.5, and key hints at `SMALL` 1.5.
  - Use `role_ascent` for a baseline the face change moves; do not move pane rects, row pitch, or card geometry.
- **Patterns to follow:** the current role calls in `src/ui/workspace.c` and `src/ui/preview.c`; the card band fields in `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` R3.
- **Test scenarios:**
  - Workspace: every traced pane string is `FONT_SYSTEM` at 18, including `LOCAL`, the path, `FREE`, row name and value, `EMPTY FOLDER`, `FIRST 2000`, and mark counts.
  - Card: band labels and facts are `FONT_STENCIL` at 2.0 or 1.5; the band name, folder, body text, entries, breadcrumb, hex, and status are `FONT_SYSTEM` at 18.
  - A Japanese name in a pane and in the card traces `FONT_SYSTEM` at 18 on the host; the drawn-or-boxed result is M36's hardware check.
  - With PVF unavailable, pane and card strings trace `FONT_STENCIL` 1.5 and a CJK codepoint traces one box; the notice is shown.
  - No pane or card body string traces `FONT_STENCIL` in the healthy state.
- **Verification:** `tools/test/test_render_workspace.c` and the preview cases in `tools/test/test_render_screens.c` pass.

### U4. Documentation and the decision

- **Goal:** The design authority, decision record, and live docs describe the two-zone rule, the ladder, and the user-typed name exception; the historical PGF section is marked.
- **Requirements:** R16, R17, R18, R19, R20.
- **Dependencies:** U2, U3.
- **Files:** `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/ARCHITECTURE.md`, `docs/THIRD_PARTY.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `docs/PROJECT.md`, `AGENTS.md`, `README.md`, `PROJECTS.md`, `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md`, `docs/plans/archive/README.md`, `docs/plans/archive/2026-12-02-1442-feat-pvf-one-size-type-plan.md`, `docs/design/2026-12-02-pvf-type.md`, `docs/design/README.md`, `tools/test/check_ui_semantics.py`.
- **Approach:**
  - Add the next numbered decision with the two zones, the role table, the user-typed name PVF exception, the runtime per-string fallback, the band retirement, the failure behavior, and the preview rule; keep D115 as superseded history with its status line.
  - Rewrite DESIGN's type section, the WORKSPACE row, band, and pane-state lines, the dock subject and path lines, the CONFIRM item-name and context lines, the SITES card and table name and host lines, the SITE EDITOR name, host, and field-value lines, the ACTIONS path and target-name lines, and the header site-host line; the type section records the runtime fallback; remove the "supersedes the face and size" disclaimer.
  - Mark the b97 PGF section historical by its heading.
  - Rewrite M36 as the workspace reading row and M38 as the two-zone chrome row per R16; the seven-surface set and the runtime safe/unsafe reply pair belong to M38.
  - Update the semantic pin's DESIGN role-line needles, keeping the 22 px baseline, path baseline, risk-diamond, and D114 needles.
  - Update `AGENTS.md`, `README.md`, `docs/PROJECT.md`, `docs/ARCHITECTURE.md`, `docs/THIRD_PARTY.md`, `docs/FIXES.md`, the plans index, and both of the card plan's D115 citations; keep the three shared status blocks identical.
  - Archive the completed one-size plan under `docs/plans/archive/` with its index row, rewrite its inbound citations, and mark the PVF type sheet and its design-index row historical so no live document calls 18 px the only size.
  - Update `PROJECTS.md` after the build with the new build number and the PENDING console rows.
- **Patterns to follow:** D113-D115's entry shape; the docs guard's headings; the current M36/M38 rows in `docs/VERIFICATION.md`.
- **Test scenarios:**
  - `tools/check_docs.py --root` reports no broken link, unindexed plan, or odd fence.
  - `check_ui_semantics.py` matches the new DESIGN type text and keeps its baseline, path, risk-diamond, and D114 needles.
  - No document outside `docs/plans/archive/` calls PVF 18 the only UI size; the PVF type sheet is marked historical.
  - `README.md`, `AGENTS.md`, and `docs/PROJECT.md` carry the same status block.
  - The b97 PGF section is marked historical; both card-plan citations name the new decision.
  - M36 and M38 remain PENDING; no console row is claimed before the D95 pass.
- **Verification:** the docs guard and the semantic pin pass.

### U5. Host preview

- **Goal:** The host preview renders the two-zone split, the runtime fallback, and every preview state, with the real stencil for chrome and the Spleen stand-in for PVF.
- **Requirements:** R15, R16.
- **Dependencies:** U2, U3.
- **Files:** `tools/preview/vita2d_soft.c`, `tools/preview/preview.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Confirm the stencil path handles all five sizes and the PVF path uses the Spleen stand-in at 18.
  - Add or update preview states for the server hero without the band, the workspace boundary, the card band/body split, and the failure state.
  - Keep the preview a density and state check; add no pixel-exact type claim.
- **Patterns to follow:** the current `tools/preview/vita2d_soft.c` stencil and Spleen paths; the state list in `tools/preview/preview.c`.
- **Test scenarios:**
  - `./tools/preview/run.sh` renders every state with no crash.
  - A chrome screen renders the stencil at its ladder step; the workspace and card body use the Spleen stand-in.
  - The card band splits stencil labels from PVF name and folder; the runtime fallback renders a safe reply on the stencil and an unsafe reply on the PVF stand-in.
  - The failure state draws the notice and the stencil fallback.
- **Verification:** `./tools/preview/run.sh` renders the full state set.

---

## Verification Contract

| Check | Command | Applies to | Done signal |
|---|---|---|---|
| Host suite | `./tools/test/run.sh` | U1-U3, U5 | layering, docs, semantic, text-size, and all host suites pass |
| Type guard self-test | `python3 tools/test/check_text_size.py --self-test` | U1 | the table and call-site fixtures pass |
| Semantic pin | `python3 tools/test/check_ui_semantics.py` | U4 | the new DESIGN text matches |
| Docs guard | `python3 tools/check_docs.py --root "$PWD"` | U4 | no link, index, or fence issue |
| Font link gate | `python3 tools/check_font_link.py --app build/vitaftpshell` and `python3 tools/check_font_link.py --preview build/preview/preview` | U1, U5 | app has PVF and no PGF or Spleen; preview has Spleen |
| Host preview | `./tools/preview/run.sh` | U5 | every preview state renders |
| Build | `./build.sh` | all | one VPK, the stack gate, a new build number |
| Console | M36/M38 1x set on the Vita | all | PENDING until the user's D95 pass |

## Definition of Done

- R1-R20 are satisfied; in the healthy state, no fixed chrome copy draws PVF and no pane, card body, or user-typed name draws the stencil; the runtime per-string fallback and the PVF-failure state are the named exceptions.
- The role table is the only face and size owner; the guard catches a bad table, a wrong manifest entry, an unlisted literal, a direct stencil call, and a numeric px.
- A runtime reply never draws a box; the runtime helper is the only place a runtime string's face is chosen, and the manifest lists its call sites.
- `./tools/test/run.sh`, the type guard, the semantic pin, the docs guard, the link gate, and `./build.sh` pass.
- One uniquely named VPK with a new build number is produced; the unstripped ELF is kept.
- The next numbered decision, DESIGN, ARCHITECTURE, THIRD_PARTY, FIXES, VERIFICATION M36/M38, AGENTS, README, `docs/PROJECT.md`, the plans index, the card plan, the archived one-size plan, and PROJECTS are updated.
- M36 and M38 stay PENDING; no `verified` claim is made without the console pass.
- Cleanup: no retired `PX_*` tokens, no temporary face override, and no direct `font_text` or `font_stencil_text` call in `src/ui`; the wordmark uses `font_wordmark`, and `PX_HERO` stays as its scale.
