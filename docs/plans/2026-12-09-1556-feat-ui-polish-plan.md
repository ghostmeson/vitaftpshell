---
title: vitaFTPShell UI Polish - Plan
type: feat
date: 2026-12-09
topic: ui-polish
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# vitaFTPShell UI Polish - Plan

## Goal Capsule

- **Objective:** A user who opens any of the nine shipped screens sees one deliberate interface — one rhythm, one heading language, one right edge — so the app reads as finished on first contact instead of as nine screens that happen to share a palette.
- **Second objective:** The three places where the interface implies light or depth stop being built from stacked copies of a shape, so the wordmark reads as a bloom and the active pane reads as lit.
- **Means:** One shared vertical system and one panel-heading role across nine screens, four screens re-composed, and the ACTIONS ledger re-sorted into single-line rows; then two generated alpha masks, two primitives, and three changed call sites to replace the hard-offset glow.
- **Product authority:** `docs/DESIGN.md` stays the layout authority and `AGENTS.md` the safety contract. This plan moves settled values, so it produces numbered decisions in `docs/DECISIONS.md` rather than editing them silently; it adds one token, the glow ramp height.
- **Open blockers:** None at the product level.
- **Execution profile:** code, design-led, additive. Layout, copy, and documentation first; two mask primitives and three call sites second. No feature is added, removed, or reordered in behaviour, and no dependency is added at all.
- **Who implements:** the twelve units below. The text editor merges to `main` before this pass, so U8 brings its screen into the shared system on clean `main` without touching its editing interaction.
- **One branch, one flash:** every unit lands on one branch with its own commit, and the branch is flashed once, after U12, so any unit reverts without disturbing the rest.

## Product Contract

### Summary

The nine shipped screens get one vertical rhythm, one panel-heading language, one two-line header, and one right edge, with four screens re-composed where their internal layout is the problem. The ACTIONS ledger is re-sorted by operation class and rebuilt as single-line rows, and the copy that restates what is already on screen is removed. Nothing about what the app does changes.

The plan then replaces the app's three hard-offset fakes of light — four additive copies of the wordmark, two additive outlines on the active pane, and a flat strip wash — with two generated alpha masks drawn as tinted quads. It adds no library, no console prerequisite, and no texture per frame.

### Problem Frame

The app is judged in its first minute, and what costs it that minute is not capability — it already does everything it claims. Each screen was settled on its own: its own band height, its own heading face, its own right inset, its own row pitch, its own hue of rule. Individually each choice is defensible; together they produce a surface that reads as nine screens sharing a palette rather than as one product.

The cost shows up in three ways. Screens stop looking related, so the user has to re-learn the layout on every screen. Several defects are visible at rest and are the kind a user reads as unfinished rather than as wrong: a confirmation whose warning crowds its buttons, an action consequence cut mid-sentence, a legend that draws four keys as keycaps and three as bare text, a command rail whose heading floats inside its panel with no strip, and a server screen whose client panel ends after four lines. And the underlying cause is durable — because the rules live as per-screen pixel tables, the next screen inherits a precedent instead of a system.

Emission is the one visual idea in the HUD that is currently approximated rather than drawn. The approximations are cheap and they work, but they produce three specific artefacts: a wordmark with four visible ghost copies instead of a halo, a focused pane whose border looks doubled rather than lit, and a header strip that is a flat block of tint with no direction to it.

The cost is not correctness - nothing here is broken - it is that these are the pixels the eye lands on first. The wordmark is the identity and the active pane is the state the user must never misread, so a hard duplicate costs more here than anywhere else in the app.

Two cheaper-looking fixes were considered and are recorded under Scope Boundaries: enabling the SDK's MSAA, and adopting a vector drawing library. Both were declined for reasons that are specific to this app rather than general preferences, and the reasons are written down so the question is not reopened from memory.

### Key Decisions

- **One panel-heading role replaces three.** The pane titles draw in the reading face at 18 px, the panel titles draw in the stencil at 2.0, and the card headings `SELECTED SITE`, `SITE PREVIEW`, and `TARGET` draw in the stencil at 1.5 — for the same semantic heading. (session-settled: user-approved — chosen over keeping the per-screen mapping: the user confirmed that inconsistent headings are the main reason the surfaces read as unfinished.) Governs R8-R11.
- **The pane and panel band is a three-layer strip.** A tinted 22 px label strip carries the title and its metric, a subject or path line sits beneath it, and a rule that is actually visible closes it. (session-settled: user-directed — chosen over a 48 px ruled band and a 36 px tab strip: the user chose the layered version for legibility, accepting 9 px of extra band height.) Governs R1, R2.
- **The floating card keeps a filled bar with a leading accent edge.** (session-settled: user-directed — chosen over an underline-only title and a taller header block: the user chose the accent edge, which anchors the bar without consuming body height.) Governs R10, R11.
- **The two hero cards join the panel band.** The selected-site card and the site-editor preview keep their 28 px chamfer as the only hero marker; their strip, subject line, and rule are the same anatomy as every panel. (session-settled: user-directed — chosen over keeping them visually distinct and over giving them the card bar: the user chose one band language across the app.) Governs R12.
- **The header is two lines.** `host:port` draws as one address, with the connection state and the server state sharing the line beneath it, and both end on the shared right edge. (session-settled: user-directed — chosen over keeping three elements on one baseline and over leaving the header untouched: the user chose the merged address line after comparing both renders.) Governs R7.
- **Density comes from insets, reading leading, and a taller list pitch together.** List rows move from 30 px to 32 px and the reading surfaces gain leading. (session-settled: user-directed — chosen over insets-only and over lists-only: the user took both, accepting that the panes show nine rows instead of ten while SITES keeps its six.) Governs R3-R6.
- **ACTIONS rows are single-line and sorted by operation class.** Label left, description right-aligned as a value, 30 px pitch; ten rows visible instead of seven. (session-settled: user-directed — chosen over keeping the two-line row at 44 px and over 48 px: the user chose the denser row after seeing all three rendered. A folder selection is exactly ten rows and ends with DELETE visible; a text-file selection adds EDIT and puts DELETE one step below.) Governs R22-R25.
- **The two-lane badge drops its filename.** With both lanes running, the dock's third line carries `LOCAL n/m` and its rate, not the local file's name. (session-settled: user-directed — chosen over giving the badge its own dock line and over leaving the dock unchanged: the user took the smallest change that removes the five-run line, since the network lane already owns the subject.) Governs R21.
- **The idle client panel draws the facts the server already holds.** It shows the exposed volumes and the listen address instead of ending after two lines. (session-settled: user-approved — chosen over rebalancing without new facts and over collapsing the panel while idle: the user chose to draw the mounts the server is already serving.) Governs R13.
- **The pass owns all nine screens, including the text editor, which merges to `main` before the pass.** (session-settled: user-directed — chosen over leaving the editor out: the editor is a shipped screen once merged, so it joins the shared band, header grid, right edge, and legend, while its 22 px pitch, 212 px rail, and editing interaction stay pinned and its line list takes the screen header as its band.) Governs R34.
- **Interface wording may change.** Redundant or wrong strings are removed, and every changed string is re-pinned in the manifest that guards UI text. (session-settled: user-directed — chosen over deleting duplicates only and over geometry-only: the user allowed copy changes when they remove noise rather than add information.) Governs R26-R29.
- **Defects found during the render pass are fixed as part of the rhythm, not as one-offs.** Each is recorded as a requirement so it is tested rather than noticed again later. Governs R19, R20, R24.
- **Masks are textures, not geometry.** Two alpha masks generated once at init, drawn as scaled tinted quads with linear filtering. (session-settled: user-approved - chosen over per-shape outline passes and over a vector renderer: the user asked for the mask route only, having seen the cost of the alternatives.) Governs R36-R38.
- **Three sites change and nothing else, plus one reuse.** The wordmark glow, the active-pane bloom, and the band strip; the same active-pane fade is reused above the TEXT EDITOR's focused panel. Every other surface keeps its current drawing. (session-settled: user-approved - chosen over glowing every panel and over a general lighting model: the three sites are the only ones where the design already implies emission.) Governs R40, R41.
- **The host preview becomes the judge.** The shim gains bilinear sampling and tint so the falloff can be tuned at 2x on the Mac rather than through hardware round-trips. (session-settled: agent-recommended - the existing shim already blends alpha and additive, so only two gaps block parity.) Governs R39.
- **MSAA is tested once at most, and is not adopted here.** The shipped diagonals are the panel and pane chamfers, one cursor triangle, and one diamond; every other edge is axis-aligned and would be untouched. (session-settled: user-approved - the user asked for the mask pass only after seeing this arithmetic.) Recorded under Scope Boundaries rather than as a requirement.
- **The hard card shadow stays hard.** It is the design's signature, not a defect, and softening it would change the language rather than finish it. (session-settled: agent-recommended, user-approved - the mask pass must not quietly turn the floating cards into glass.) Governs R41.

### Requirements

**Shared vertical system**

- R1. Every panel closes its heading with a 1 px rule: a surface carrying a path or subject draws the full band (tinted 22 px strip with the title and its metric, the subject line, then the rule), and a surface with neither draws the compact band (strip then rule). The TEXT EDITOR's line list is the one surface that draws no band, because the screen header above it is its heading.
- R2. The rule draws from a named token visibly distinct from the panel fill, so the strip separates from the rows on the console's display.
- R3. List rows use a 32 px pitch on the panes, SITES, and SITE EDITOR; ACTIONS uses a 30 px single-line row; the TEXT EDITOR's line list keeps its 22 px pitch and its rail uses 30 px; CONFIRM items use a 28 px pitch; the preview body uses a 26 px line pitch.
- R4. Every list clears its panel's bottom edge by at least 8 px, including the last row.
- R5. Every inset and gap comes from the existing 4 px spacing scale; a value that is not on the scale is recorded as a named exception in `docs/DESIGN.md`.
- R6. Every run right-aligns to the 14 px inset of the region that contains it, so the rightmost panel, the dock, and the TEXT EDITOR's header share 928 and a side-by-side 552 px panel closes at 556.
- R7. The header's right block draws two lines: the site address as `host:port`, then the connection state beside the server state. The TEXT EDITOR's header keeps its own content — the path, the line position, and the unsaved state — on the same two lines and the same right edge.

**Panel headings**

- R8. The same semantic heading never draws in two different faces or sizes across screens.
- R9. A panel's metric draws on the strip, right-aligned, and is not repeated inside the panel body.
- R10. The card bar is a filled strip with a leading accent edge, sized in proportion to the panel strip.
- R11. A card's title and its warning never draw at the same size and weight, and the warning clears the option row by at least 12 px.
- R12. The selected-site card and the site-editor preview use the panel band anatomy and keep the 28 px chamfer as their only distinguishing treatment.

**Screen composition**

- R13. SERVER: readout values align to the same right inset as every other panel in a 552 px column, and the idle client panel states the served volumes, drawn from the live mount set, and the listen address.
- R14. ACTIONS: the action name, its consequence, and its note form one block with consistent spacing, and no line truncates mid-word.
- R15. SITES: the card's content is vertically balanced inside it, and its empty state does not repeat the dock's hint verbatim.
- R16. SITE EDITOR: exactly one field row reads as focused, and SAVE is not offered while the editor is clean.
- R17. PREVIEW: the card's legend carries only the keys its state accepts, and never a single orphaned word.
- R18. PREVIEW: the card band holds at most two rules, and the body starts clear of the second.
- R19. CONFIRM: the option row, including its focus ring, sits inside the card body.
- R20. The legend uses one affordance per key on every screen; a key drawn as a keycap is never also drawn as bare text.
- R21. When both transfer lanes are active, the dock's local badge reads `LOCAL n/m` without a filename, so the third line never carries more than three runs.

**ACTIONS ledger**

- R22. Rows are ordered by operation class, in this order: transfer out (COPY, MOVE, UPLOAD or DOWNLOAD), create (NEW FOLDER, RENAME, COMPRESS TO ZIP), package (INSTALL, INSTALL ALL), inspect (PREVIEW, EDIT, EXTRACT), destructive (DELETE), session (REFRESH, DISCONNECT), view (SWITCH TO LOCAL or SWITCH TO REMOTE).
- R23. An armed clipboard puts PASTE, COPY, MOVE, CLEAR at the head of the ledger, ahead of the tail R22 defines.
- R24. A row draws its label at the left and its description or disabled reason right-aligned as a value; a description too wide for the column is fitted with `..` while the selected row's reason stays readable.
- R25. Ten rows are visible at rest in the 552 x 360 action panel, and the ledger scrolls in place for the remainder. A folder selection is exactly ten rows, so DELETE is the last visible row; a text-file selection adds EDIT and puts DELETE one step below the fold.

**Wording**

- R26. Copy that restates information already on screen is removed, including the third `LOCAL` on ACTIONS and the `SELECTED SITE` label above the site name.
- R27. A legend entry names one action per key.
- R28. The server address reads as `host:port`; a protocol prefix the address does not carry is removed.
- R29. Empty-state and dock hints use the same key notation as the legend.

**Documentation, tests, and the ninth screen**

- R30. `docs/DESIGN.md` replaces its per-element y-tables with one rhythm table plus named exceptions, keeping each screen's settled composition.
- R31. Every changed value lands under a numbered decision in `docs/DECISIONS.md`.
- R32. Every exact-position and exact-count test carries the new geometry, and the UI-string manifest is regenerated.
- R33. Each screen's new render is recorded as a dated sheet under `docs/design/` and indexed.
- R34. The TEXT EDITOR is polished with the rest: its command rail takes the compact band and the shared rule, its header adopts the two-line grid and the 928 right edge, its legend draws every key as a keycap, and its line list clears the floor at fifteen lines. Its 22 px pitch and 212 px rail are unchanged, and its line list draws no band because the screen header is its band.
- R35. A floating card fills its own rect before drawing its body, so no pane text shows through it, and the render suite proves it.

**Emission and depth**

- R36. Every emission or depth cue is a tinted mask drawn as a scaled quad, not a stack of offset copies of the shape it lights.
- R37. A mask's alpha reaches zero at the quad's edge and its peak additive coverage stays at or below 0.18, so no glow shows a rectangle boundary and no glow lifts body text off its field.
- R38. Both masks are created once during init and released at shutdown; no frame allocates a texture, and a mask that fails to create degrades (a glow draws nothing, a fade falls back to a flat wash) instead of crashing.
- R39. The host preview samples a mask bilinearly and honours its tint, so the falloff judged on the Mac is the falloff the console draws.
- R40. A mask draws beneath the text it lights, so no run's colour is blended with a glow drawn after it.
- R41. The card shadow stays a hard offset: this plan changes no shadow constant and adds no soft shadow.

### Visualizations

The band anatomy every panel shares, and the two variants it takes:

```mermaid
flowchart TB
  subgraph Panel["Panel band (every screen)"]
    direction TB
    S["22 px tinted strip · title left · metric right"]
    P["Subject or path line"]
    R["1 px rule · named token"]
    L["Rows · 32 px pitch · clears the floor by 8 px"]
    C["Compact band · no subject · strip then rule"]
    S --> P --> R --> L
  end
  subgraph Card["Card bar (CONFIRM, PREVIEW, PASSWORD)"]
    direction TB
    A["Filled strip · 4 px accent edge · title"]
    H["Hairline"]
    B["Body · inset 14 px"]
    A --> H --> B
  end
  Panel --- Card
  P -.->|no subject| C
```

The rhythm changes, concept by concept:

| Concept | Today | After |
|---|---|---|
| Panel band height | 43 px | 52 px full (strip 22 + subject + rule) or 29 px compact (strip + rule) |
| TEXT EDITOR | sixteen lines; `COMMANDS` floats at y 84 with no strip | fifteen lines; the header is the list's band; the rail takes the 29 px compact band |
| Panel title | PVF 18 on panes, stencil 2.0 on panels, stencil 1.5 on card headings | one stencil role |
| Rule | `C_HAIR`, invisible on the panel fill | named token, clearly visible |
| Rule inset | 14 px left, 26 px right on the ledger | 14 px both ends |
| Right edge | header content 942, panel content 928, server values 538 | 928 outer / 556 in a 552 px column, all from one 14 px inset |
| List pitch | 30 px | 32 px on panes, SITES, and SITE EDITOR; the TEXT EDITOR keeps 22 px |
| ACTIONS row | 44 px, two lines | 30 px, one line, ten visible |
| CONFIRM item pitch | 24 px | 28 px |
| Preview line pitch | 22 px | 26 px |
| Panel floor clearance | 2-4 px | at least 8 px |
| CONFIRM card | 300 px, 24 px items | 320 px, 28 px items |
| Card bar | 32 px plain | 34 px with a leading accent edge |
| Header right block | three elements on three baselines | two lines, one right edge |

The emission sites, concept by concept:

```mermaid
flowchart LR
  M["64x64 radial mask"] --> G["draw_glow · tinted quad · additive"]
  V["8x64 vertical ramp"] --> F["draw_fade · tinted quad"]
  G --> W["wordmark pool · 0.12"]
  F --> P["active-pane bloom · 12 px"]
  F --> S["band strip · 0.06 to 0.02"]
```

| Site | Today | After |
|---|---|---|
| Wordmark glow | four additive offset copies at 10 % | one radial mask at 0.12 |
| Active pane | two additive outline passes at 22 % and 14 % | one 12 px vertical fade at 0.12 |
| TEXT EDITOR focus | a cyan slab on the cursor row and rail, no bloom | the same fade above the focused line list or rail |
| Band strip tint | flat 4 % wash | vertical fade from 6 % to 2 % |
| Card shadow | hard 6 px offset at 72 % | unchanged, deliberately |

### Acceptance Examples

- AE1. A full list clears the floor.
  - **Covers R3, R4.**
  - **Given:** a pane holding ten or more rows, a SITE EDITOR with all six fields, or the TEXT EDITOR's line list.
  - **When:** the screen draws.
  - **Then:** nine rows are visible on a pane, six fields on the SITE EDITOR, and fifteen lines in the TEXT EDITOR, each list clears its panel's bottom edge by at least 8 px, and the remainder scrolls.
- AE2. A long description fits its column.
  - **Covers R24.**
  - **Given:** a row whose description exceeds the ledger's value column.
  - **When:** the row draws unselected.
  - **Then:** the description ends in `..`, and focusing the row still shows its reason in full.
- AE3. Focus is unambiguous on the site editor.
  - **Covers R16.**
  - **Given:** the editor is open with HOST focused.
  - **When:** the field panel draws.
  - **Then:** exactly one row carries the focus bar and wash, every other label draws dim, and SAVE is absent while the editor is clean and present once a field changes.
- AE4. A wrapped context never breaks the card.
  - **Covers R11, R19.**
  - **Given:** a CONFIRM whose context path is wider than one line.
  - **When:** the card draws.
  - **Then:** the context occupies at most two lines, the option row and its focus ring stay inside the card body, and the warning clears the option row by at least 12 px in the 320 px card.
- AE5. An idle server panel is complete.
  - **Covers R13.**
  - **Given:** the server is off at launch, starting, or on with no client connected.
  - **When:** the SERVER screen draws.
  - **Then:** the client panel states the served volumes, named from the live mount set so an absent mount is an absent name, and the listen address.
- AE6. One legend system.
  - **Covers R20, R29.**
  - **Given:** any screen showing a legend or a footer hint.
  - **When:** it draws.
  - **Then:** every key on every legend, including the multi-character `L/R`, `START`, `SELECT`, and `UP/DOWN`, draws the same keycap affordance, and no key appears as bare text.
- AE7. The header reads as two lines at every host length.
  - **Covers R7.**
  - **Given:** a connected site, including one whose host name is long enough to need fitting.
  - **When:** any screen draws the header.
  - **Then:** the address occupies one line, the state and server line occupies the next, both end on the shared right edge, and no element overlaps another; with no site selected, line one is empty and line two carries the state alone.
- AE8. A card never shows the text beneath it.
  - **Covers R35.**
  - **Given:** the password card over a pane whose row names are wider than the card's left edge.
  - **When:** the card draws.
  - **Then:** the card's fill covers its whole frame, no pane text shows through it, and pane text outside the frame stays visible as the floating shell intends.

- AE9. The wordmark reads as a bloom.
  - **Covers R36, R37, R40.**
  - **Given:** the workspace screen at rest, rendered at 2x.
  - **When:** the header draws.
  - **Then:** the wordmark sits on one soft pool of its own colour, no offset copy of a letter is visible beside the letter, and the pool has no visible edge where its quad ends.
- AE10. The active pane reads as lit rather than doubled.
  - **Covers R36, R37, R40.**
  - **Given:** a pane with focus and a pane without it, side by side, and a TEXT EDITOR with the line list focused and then the rail focused.
  - **When:** both draw.
  - **Then:** the focused pane carries a bloom above its top edge that fades out into the header gap, its outline is a single 1 px line, and its row text is not tinted by the bloom. The editor draws the same bloom above whichever panel has focus and none above the other.
- AE11. A mask degrades instead of failing.
  - **Covers R38.**
  - **Given:** a build where mask creation returns failure.
  - **When:** a glowing screen draws a frame.
  - **Then:** the glow draws nothing, the strip still draws its flat wash, the screen is legible, and nothing crashes.

### Success Criteria

- All nine screens render from `./tools/preview/run.sh` with no text outside a panel rect and no list crossing its panel floor.
- One band height, one heading face, one right edge, and one rule token are visible across the nine renders, and a reader comparing any two screens can name the shared rhythm without opening `docs/DESIGN.md`.
- The ACTIONS ledger shows ten rows at rest; a folder selection ends with DELETE visible, and a text-file selection puts DELETE one step below it.
- The server screen has no panel that ends after two lines with an empty body.
- The exact-position and exact-count suites, the UI-string manifest, and the docs guard all pass with the new geometry.
- No behaviour changes: every existing keyboard path, refusal reason, and state name is unchanged.
- The four additive offset wordmark copies and the two additive offset outlines are gone from the source, each replaced by one mask quad.
- A 200x200 glow at 2x shows no rectangle edge, no banding, and no visible source texel.
- Each of the three sites costs one quad rather than a growing stack, so the frame's draw-call count does not rise.
- The 91-state render set still renders at the settled rhythm with only these three sites different.
- No new library, no new header outside the existing allowed list, and no VPK growth beyond the roughly 18 KB the two masks occupy.

### Scope Boundaries

**Deferred for later**

- Re-composing the TEXT EDITOR's interaction: its 22 px pitch, 212 px rail, and editing behaviour stay as the editor plan settled them. The one capacity move is the visible window, sixteen lines to fifteen, for the shared floor rule.
- Any change to the palette, the type ladder, or the icon set.
- Motion, transition, or animation of any kind, including a pulsing or fading glow.
- Any glow or depth treatment beyond the three named sites.

**Considered and not built**

- A general "no text outside its owning surface" assertion in the render harness. The overlap audit found no run outside the content bounds across the 84 states it covered, and the TEXT EDITOR's seven states join the same audit, so the failure it guards is visible on the dated render sheet the pass already produces; it would be cheap to add later if a bleed ever appears.
- **MSAA 4x through `vita2d_init_advanced_with_msaa`.** The shipped diagonals are the panel and pane chamfers, one cursor triangle, and one diamond; everything else is axis-aligned rectangles and horizontal or vertical 1 px rules, which MSAA does not change. It would smooth exactly those few edges while leaving the 1 px rules of the same panel outline pixel-hard, so line weight would become inconsistent inside one panel. It also cannot be judged on the host, because the shim does not simulate multisampling. One build may compare it; this plan does not adopt it.
- **NanoVG, including the direct-GXM port.** It is the only surveyed library that adds capability rather than opinion: anti-aliased paths, real gradients, and stroked joins. It would still replace the primitive set wholesale, and it would force the system PVF text path to be reimplemented, because the system face is what carries CJK (D114). Deferred, not rejected.
- **LVGL, raylib, Nuklear, and Dear ImGui.** Each replaces the composition rather than the edges. LVGL and Nuklear raster in software at a cost this app does not need to pay for nine fixed screens; raylib needs vitaGL and therefore a shader-compiler extraction on the console, which is a large price for an FTP utility; Dear ImGui is C++ in a C project. The layering rule also stands: only `src/gfx/draw.c` may include the renderer, and none of them changes that.
- **A soft card shadow, a general gradient system, and a theme system.** The first contradicts the design language, and the other two are surface area without a user.

**Outside this product's identity**

- A second alert colour or an alternate HUD layout.
- A desktop-style layout or a VitaShell parity pass.
- Decorative elements that carry no information, including bloom that reacts to input, a scanline or CRT overlay, and any effect that is a cue for nothing.

### Dependencies / Assumptions

- `docs/DESIGN.md` is the layout authority and `src/gfx/layout.h` mirrors it; both must move together or the guard fails.
- The exact-position render tests currently assert the values this plan changes, so they are part of the work rather than a regression signal.
- The host preview harness is the review surface for every decision here; it is assumed to render all shipped states after the change.
- The text editor merges to `main` before this pass, so the plan starts from clean `main` and the ninth screen exists before U8 touches it.
- The audit behind this plan read the shipped code and the 84-state render set, and the TEXT EDITOR's seven states were added to it after the editor merged; where a value was observed rather than measured, `docs/DESIGN.md` remains the tiebreaker.
- `draw_image_upload` already proves the texture path on hardware, so a second texture needs no new platform call.
- VitaSDK 2026.08 exposes `vita2d_draw_texture_tint_scale` and `vita2d_texture_set_filters`; both are in the linked header today.
- The host shim already alpha-blends and already supports additive, so masks composite correctly in previews; only sampling and tint are missing.
- The three emission sites are measured against the render sheet, not against taste alone, and every judgement is made at 2×.

### Outstanding Questions

- **Resolve before implementation:** none.
- **Settled here:** the rule token (`0x30333F`), the card bar height (34 px), the header's two-line grid (line two at y 46), the metric-less band (strip, subject, and rule with the metric omitted), the TEXT EDITOR's fifteen-line viewport and no-band line list, and the rhythm table's form (KTD8).
- **Deferred to implementation:** the glow's peak and the bloom's height, bounded here at 0.18 by R37 and 12 px by the measured header gap, and settled on the render sheet in U12.

### Sources / Research

- `docs/DESIGN.md` — the layout authority this plan amends; its geometry tables are the source of every "today" value.
- `docs/DECISIONS.md` — D113, D115, and D121 record the type history, and D121 records the per-screen type mapping this plan's heading role departs from; D103, D104, D105, and D116 record the other visual decisions the app's current look rests on.
- `src/gfx/layout.h`, `src/gfx/layout.c`, `src/gfx/theme.h`, `src/gfx/theme.c` — the settled constants and the 4 px spacing scale.
- `src/ui/*.c` — the per-screen float constants the audit inventoried.
- `tools/preview/run.sh`, `tools/preview/preview.c` — the host renderer used to judge every option in this plan.
- `tools/test/test_render_screens.c`, `tools/test/test_render_workspace.c`, `tools/test/test_gfx.c`, `tools/test/text_zone_manifest.txt` — the exact-position, exact-count, and exact-string gates.
- `docs/plans/2026-12-09-1036-feat-text-editor-plan.md` — the ninth screen's settled geometry, which R34 adopts and moves onto the shared rhythm.
- Render evidence from this pass: 84 states at 2× through the software vita2d shim, plus the TEXT EDITOR's seven states once it merged, three ACTIONS row variants, and two header compositions built from the shipped screen code.
- An overlap audit instrumented the font trace and checked every pair of text runs in all 84 states. It found no visible text-on-text overlap and no run drawn outside the 14..944 content bounds across those 84 states; the seven geometric overlaps it did report are pane row names drawn beneath the password card, hidden by the card's own fill. That occlusion is why R35 exists rather than being assumed.

---
- `src/ui/header.c` — the four additive offset wordmark copies, and the chromatic pair that sits beside them.
- `src/ui/workspace.c` — the two additive offset outline passes on the active pane.
- `src/gfx/draw.c` — the existing texture upload and scale path the masks reuse.
- `tools/preview/vita2d_soft.c` — the shim's alpha and additive paths, and the nearest-neighbour sampler this plan corrects.
- Surveyed for the record and declined: nanoVG (zlib) and its direct-GXM port, Clay (zlib, layout only), LVGL (MIT), raylib (zlib), Nuklear (MIT), vitaGL (LGPLv3), and the CPU vector libraries.

---

## Planning Contract

**Product Contract preservation:** one contract and one recorded scope addition. The text editor merges to `main` before the pass, so it owns nine screens: R34 changes from a pin to a unit, and R1, R3, R6, R7, R20, R22, and R25 name the ninth screen. No R-ID was renumbered or weakened. The review's arithmetic corrections landed in place: R1 names both band heights, R3 moves the ACTIONS row to 30 px, R6 states the inset rule instead of a literal 928, R13 draws volumes from the mount set, R25 reads ten rows, and R35 keeps only the occlusion guarantee. AE1-AE8 were clarified to match. R36-R41 and AE9-AE11 were added as a second group.

### Key Technical Decisions

- KTD1. **One token set owns the rhythm; screens stop carrying their own floats.** `LAYOUT_BAND_STRIP_H`, `LAYOUT_BAND_H` (52), `LAYOUT_BAND_COMPACT_H` (29), `LAYOUT_ROW_H` (32), `LAYOUT_ACTIONS_ROW_H` (30), `LAYOUT_INSET` (14), and `LAYOUT_FLOOR_CLEARANCE` live in `src/gfx/layout.h`; the existing `LAYOUT_CARD_TITLE_H` grows to 34; `C_RULE` joins `src/gfx/theme.h` as the only rule colour. Every screen reads them, so a future screen cannot reintroduce a per-screen 43/48/52. `src/ui/dock.c`'s duplicated `DOCK_X/Y/W/H` copies are replaced by the layout constants in the same pass. Governs R1-R6.
- KTD2. **The band is one helper, not nine copies.** `ui_band()` in `src/ui/parts.c` takes the title, an optional strip metric, an optional subject, an optional subject-line value, and a full/compact flag; it draws the strip, the title, the metric, the subject, and the closing rule, and returns the body rect. A null metric or subject simply omits that run, which is what the metric-less pane and the compact panels need. Panels, the two hero cards, the preview band, and the TEXT EDITOR's command rail call it; the card shell keeps its own bar because R10 gives it a different anatomy, and the editor's line list draws no band because the screen header is its heading. Governs R1, R2, R9, R12, R34.
- KTD3. **Every heading draws `TEXT_TITLE`.** The pane title moves off the PVF reading face to the stencil at 2.0, joining the panel titles and the two hero cards. This is the deliberate departure from D121's per-screen mapping that R8 requires; the reading face keeps names, paths, values, and body text. Governs R8.
- KTD4. **The header is a fixed two-line grid.** Line one draws the host on the PVF reading face with the port on the stencil sharing its baseline, right-aligned at `LAYOUT_RIGHT`; line two draws the connection state and the server block on one baseline. Both are laid out from the right edge inward with measured widths, so no element can land on another when a host is fitted. The TEXT EDITOR uses the same grid for its path and line position, without drawing the site address. Governs R7.
- KTD5. **ACTIONS becomes a two-column row and the fit is computed, not constant.** The label draws left, the description or reason right-aligned, both on one 30 px row; `UI_ACTIONS_VISIBLE` becomes 10 and stays the single value both the drawn window and the reducer's reveal step read. `LOCAL_ORDER` and `REMOTE_ORDER` in `src/core/uistate.c` are re-sorted per R22, with EDIT immediately after PREVIEW and the armed head in `uistate.c` unchanged per R23. Governs R21-R25.
- KTD6. **The render harness gains two invariants instead of a new tool.** The render suites in `tools/test/` install the font trace through `tools/test/render_trace.h`; the plan adds a body-containment assertion for the CONFIRM option row (R19) and an occlusion assertion for the floating card (R35). Both run in the existing host suite, so the 6 px overflow cannot return silently. Governs R19, R35.
- KTD7. **One branch, per-unit commits.** Every unit ends with `./tools/test/run.sh` green, so the exact-position suites are updated alongside the screen they pin rather than in one sweep at the end. U1-U2 land first, U3-U7 may land in any order, and U8 follows them; the branch is flashed once, after U12.
- KTD8. **`docs/DESIGN.md` becomes a rhythm table plus per-screen deltas.** The per-screen y-tables are replaced by one table of the shared tokens, and each screen keeps only what is genuinely local to it (its regions, its row composition, its states). The numbered decisions that record each changed value live in `docs/DECISIONS.md`, and the two defects get `docs/FIXES.md` entries: the CONFIRM option row drawn 6 px outside its card body, and the ACTIONS rule inset 14 px on one end and 26 px on the other. Governs R31-R33.
- KTD9. **Two generated masks own every falloff.** A 64x64 radial mask whose alpha is `(1 - r)^2` and an 8x64 vertical ramp whose alpha is `1 - t`, both white with alpha, both linear min/mag filtered, both created in `draw_init` and freed in `draw_shutdown`. Governs R36-R38.
- KTD10. **Two primitives cover all three sites.** `draw_glow(x, y, w, h, color, alpha)` and `draw_fade(x, y, w, h, color, alpha_top, alpha_bottom)`, each one tinted scaled quad under additive blending, both in `src/gfx/draw.c` behind `draw.h`. A site that needs a different shape is a design change, not a new primitive. Governs R36.
- KTD11. **The shim gains sampling and tint, not a second renderer.** `vita2d_draw_texture_scale` moves from nearest to bilinear, and `vita2d_draw_texture_tint_scale` is added; the existing per-draw trace entry stays, so no current assertion moves. Governs R39.
- KTD12. **Three sites, three deletions, one reuse.** The wordmark's four additive copies become one glow; the active pane's two offset outlines become one fade above the pane; the strip's flat wash becomes one fade. The TEXT EDITOR's focused panel draws the same fade, reusing the active-pane site rather than adding a fourth primitive. Rows, panels, dock, cards, preview, and confirm chrome are not touched. Governs R40, R41.

### Assumptions

- The rule token is `0x30333F`, about a quarter of the way from `C_HAIR` (`0x1C1D24`) to `C_DIM` (`0x6E707E`), so it separates the strip without competing with body text.
- The band strip's tint is the existing 4 % white `ui_wash`, so the strip needs no new palette entry.
- The card bar reuses the existing `LAYOUT_CARD_TITLE_H`, which grows from 32 px to 34 px; `LAYOUT_CARD_BODY_TOP` derives from it and moves with it, so no second constant is introduced.
- The band has two settled heights: `LAYOUT_BAND_H` (52 px: strip, subject, rule) and `LAYOUT_BAND_COMPACT_H` (29 px: strip, rule).
- The vertical budgets, checked against the settled regions: panes 52 + 9×32 = 340 of 352; ACTIONS 52 + 10×30 = 352 of 360; SITES and SITE EDITOR 29 + 6×32 = 221 of 230; the hero cards 29 + 81 = 110; the TEXT EDITOR's line list 15×22 = 330 of 352 and its rail 29 + 6×30 = 209 of 352. Each clears its floor by 8-22 px.
- The CONFIRM safe area grows from 300 px to 320 px at y 112, keeping its five-row viewport: body 257, items 24..164, count 166, warning 178, options 211..251.
- The preview body at 26 px pitch shows seven lines in its 207 px content rect.
- A pane with neither marks nor free space still draws the strip, subject, and rule with the metric omitted, so `ui_band()` accepts a null metric.
- The header's second line sits at y 46, 24 px below the first; with no site selected, line one is empty and line two carries the state alone. The TEXT EDITOR's path takes line one and its `LINE n OF m` takes line two, so it shares the grid without drawing the site address.
- The TEXT EDITOR's line list drops from sixteen visible lines to fifteen so its last row clears the floor by 22 px; `UI_TEXTEDITOR_LINES` and the two-slot window record move together.
- `tools/test/text_zone_manifest.txt` is regenerated from the shipped call sites rather than hand-edited.
- 64x64 is enough resolution for a falloff stretched to roughly 400x100, because linear filtering hides the source size and the mask has no detail to lose.
- The gap between the header and the pane tops is 12 px, so a 12 px bloom fits exactly and a larger one would cross the header rule.
- Additive coverage at 0.12 over the field raises a channel by about 30, which is visible on the OLED without lifting a 2 px stencil stroke.
- The two masks cost roughly 18 KB of texture memory and are resident for the app's lifetime.
- The wordmark's peak is 0.12 to start, bounded at 0.18 by R37, and settled on the render sheet.

### Sequencing

1. U1 (tokens) first; every later unit reads them.
2. U2 (band + header + legend) follows U1 and is the only unit that changes all nine screens at once.
3. U3-U7 each follow U2 and can land in any order; they touch disjoint screen files.
4. U8 (TEXT EDITOR) follows U2, U6, and U7, and is the only unit that changes the ninth screen's own file.
5. U9 (documentation, tests, render sheet, manifest) closes the documentation and test work and depends on U2-U8.
6. U10 (masks and host parity) follows U9, because the emission values are tuned against the finished rhythm and the preview must be able to show a falloff before either is judged.
7. U11 (the three sites) follows U10 and is the only unit that changes a screen's emission.
8. U12 (decisions and sheet) closes the plan and depends on U11.
9. The branch is flashed once, after U12, carrying the whole plan.

**Execution.** One branch, one flash, per-unit commits. Three checkpoints keep a twelve-unit run stoppable:

- **After U2:** host suite green and the preview renders, so a band or header mistake is caught before it is repeated across nine screens.
- **After U9:** the full host suite and the 91-state audit, which makes the rhythm shippable on its own if the run stops there.
- **After U12:** one console run and one combined render sheet.

The glow's values are tuned last, because the earlier units brighten the luminance budget across the app: a tinted 22 px strip on every panel, a brighter rule token, and larger headings. A 0.12 calibrated before U2 is not the 0.12 that is right after it, so U10-U11 must not settle that number until U9 is committed.

### System-Wide Impact

- **Every screen's draw code, including `src/ui/texteditor.c`,** reads new tokens; no screen keeps a literal band or right edge.
- **`src/core/uistate.c`** carries the new ledger order, the derived visible count, and the editor's fifteen-line window and page step, so `test_uistate`'s exact counts move with it.
- **The host preview** is the review surface and gains the two invariant checks; the design sheet records all nine screens at the new rhythm, including the editor's seven states.
- **Documentation** absorbs the largest share of the change: `DESIGN.md` is restructured, `DECISIONS.md` gains the numbering that legitimises the move, and `FIXES.md` indexes the two defects.
- **`src/gfx/draw.c`** gains two primitives and two resident masks; no screen reaches past the port.
- **The host shim** gains bilinear sampling and tint, which also makes the existing image preview match the hardware.

### Risks & Dependencies

| Risk | Mitigation |
|---|---|
| A screen's content does not fit the shared band and drifts back to a local value | R5 requires any off-scale value to be a named exception in `DESIGN.md`; the render sheet is reviewed screen by screen |
| Moving the pane title off the reading face weakens the D121 hierarchy | The change is recorded as its own numbered decision; the reading face keeps every name, path, and value |
| The exact-position suites are updated carelessly and stop proving anything | Each unit updates only the assertions its screen owns, and U9 adds the new invariants rather than deleting assertions |
| The ledger re-sort silently changes which row is focused after an action | `test_uistate` gains a scenario for the new order's first row and for the armed head |
| The editor merge and this pass touch the same files | This plan starts from clean `main` after the merge; U8 touches only `src/ui/texteditor.c` and the window count, and the editor's interaction stays pinned |
| Reducing the editor's viewport to fifteen lines costs a line | The floor rule is the same one the panes take (ten rows to nine); the alternative is a list that touches its panel's bottom edge |
| A 0.12 glow is too dim to read on the OLED | The sheet is the arbiter and R37 allows up to 0.18; the value moves once, on evidence |
| A 64x64 mask bands when stretched far | Linear filtering hides it; if the sheet shows bands, the mask moves to 128x128 rather than the primitive growing |
| A bloom above the pane crosses the header rule | 12 px fits the measured gap; anything larger needs a layout exception under R5 |
| Moving the shim to bilinear softens the existing image preview | That is the hardware behaviour and the more accurate preview; no test pins image pixel values |
| A glow drawn after text washes a run | R40 makes draw order a requirement, and the trace records the order |

---

## Implementation Units

### U1. Rhythm tokens

- **Goal:** One token set owns band height, row pitch, right edge, floor clearance, and the rule colour, and every screen stops defining its own.
- **Requirements:** R1-R6.
- **Dependencies:** none.
- **Files:** `src/gfx/layout.h`, `src/gfx/layout.c`, `src/gfx/theme.h`, `src/gfx/theme.c`, `src/ui/parts.c`, `src/ui/dock.c`.
- **Approach:**
  - Add the band and row tokens to `layout.h` next to the existing region constants; keep the region rects unchanged.
  - Add `C_RULE` to `theme.h` and switch `ui_hair()` in `src/ui/parts.c` to it, so every existing rule brightens at once.
  - Replace `dock.c`'s local `DOCK_X/Y/W/H` copies with the layout constants (KTD1).
- **Test scenarios:**
  - The dock's drawn rect still matches `LAYOUT_DOCK_*` after the constants replace the copies.
  - A hairline drawn through `ui_hair` traces as `C_RULE`.
  - `test_gfx`'s region assertions still pass unchanged.
- **Verification:** `./tools/test/run.sh` green, the dock's drawn rect still matches `LAYOUT_DOCK_*`, and `test_gfx` passes unchanged.

### U2. Shared band, two-line header, one legend

- **Goal:** Every panel draws the same band through one helper, the header reads as two lines, and the legend uses one affordance per key.
- **Requirements:** R1, R2, R7, R8, R9, R20, R27, R29.
- **Dependencies:** U1.
- **Files:** `src/ui/parts.c`, `src/ui/parts.h`, `src/ui/header.c`, `src/ui/workspace.c`, `src/ui/dock.c`, `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/editor.c`, `src/ui/preview.c`, `src/ui/sites.c`, `src/ui/server.c`, `tools/test/test_render_workspace.c`, `tools/test/test_gfx.c`.
- **Approach:**
  - Implement `ui_band()` per KTD2 and route the pane band plus the panel headers through it.
  - Move every heading to `TEXT_TITLE` per KTD3 (KTD3 governs R8).
  - Rebuild `ui_header_identity` and `server_line` per KTD4, both measured from `LAYOUT_RIGHT`.
  - Unify every legend so each key gets the same keycap plate, including a wide plate for multi-character keys (`L/R`, `START`, `SELECT`, `UP/DOWN`, `STICK`); `OPEN/SEND` becomes the state's single verb (R27, R29).
- **Test scenarios:**
  - The header draws `host:port` ending at 928 and a second line whose runs never intersect, at a short and a fitted host.
  - A pane band draws its strip, title, metric, subject, and rule at the token offsets.
  - Every key on the workspace legend (X, O, SQUARE, TRIANGLE, L/R, START, SELECT) draws the same keycap affordance, with no bare-text key; the editor legend takes the same helper in U8.
  - `Covers AE7, AE6.`
- **Verification:** `test_render_workspace` and `test_gfx` pass with the new geometry; the render sheet shows the two-line header on every screen.

### U3. Workspace panes and dock

- **Goal:** Pane rows, floor clearance, and the two-lane badge follow the rhythm.
- **Requirements:** R3, R4, R21.
- **Dependencies:** U2.
- **Files:** `src/ui/workspace.c`, `src/ui/dock.c`, `src/core/uistate.h`, `tools/test/test_render_workspace.c`, `tools/test/test_uistate.c`.
- **Approach:**
  - Rows move to `LAYOUT_ROW_H`; `UI_ROWS_VISIBLE` falls to 9 so the drawn window and the reducer's scroll step stay one value, and the tenth row scrolls.
  - The last row clears the panel floor by `LAYOUT_FLOOR_CLEARANCE`.
  - The badge drops its filename when both lanes are active.
- **Test scenarios:**
  - Nine rows draw; `F09` is absent and the scrollbar appears.
  - The last row's bottom is at least 8 px above the panel floor.
  - With both lanes active the dock's third line carries at most three runs.
  - `Covers AE1.`
- **Verification:** `test_render_workspace` passes; the two-lane render shows no run crowding.

### U4. SITES and SITE EDITOR

- **Goal:** Both hero cards join the band, their content balances, and the field focus is unambiguous.
- **Requirements:** R12, R15, R16, R26, R29.
- **Dependencies:** U2.
- **Files:** `src/ui/sites.c`, `src/ui/editor.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Both cards call `ui_band()` with the compact band and keep the 28 px chamfer; the `SELECTED SITE` label above the site name is removed (R26).
  - Table and field rows move to the shared pitch, with the last field clearing the floor.
  - Only the focused field draws a white label; SAVE is suppressed while clean.
- **Test scenarios:**
  - The selected-site card draws its strip, subject, and rule; its content is inset equally top and bottom.
  - Six field rows draw; the last clears the floor by the token.
  - With HOST focused, NAME draws dim; a clean editor omits SAVE and a dirty one offers it.
  - The empty state's hint differs from the dock line and names its key as a keycap (R29).
  - The `SELECTED SITE` label is absent from the card.
  - `Covers AE3.`
- **Verification:** `test_render_screens` passes; both renders show balanced cards.

### U5. SERVER

- **Goal:** The readouts cluster and the idle client panel states what the server serves.
- **Requirements:** R13, R28.
- **Dependencies:** U2.
- **Files:** `src/ui/server.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Readout values align to the panel's 14 px inset (556) rather than the panel-local 538.
  - The idle client panel lists the served volumes from the same policy table the server uses, so an unmounted volume is absent rather than named, plus the listen address.
  - The address line drops the `FTP://` prefix (R28).
- **Test scenarios:**
  - Readout values end at 556 for PORT, CLIENTS, and ACCESS, inside the 552 px panel.
  - With no client, the panel names the three volumes and the port.
  - With a client, the panel keeps its peer block and adds nothing.
  - `Covers AE5.`
- **Verification:** `test_render_screens` passes; the idle and connected renders both fill their panels.

### U6. ACTIONS ledger and target panel

- **Goal:** The ledger is sorted by operation class, drawn as single-line rows, and its target panel reads as one block.
- **Requirements:** R14, R22-R26.
- **Dependencies:** U1, U2.
- **Files:** `src/ui/actions.c`, `src/gfx/font.c`, `src/gfx/font.h`, `src/core/uistate.c`, `src/core/uistate.h`, `tools/test/test_uistate.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Re-sort `LOCAL_ORDER` and `REMOTE_ORDER` per R22, keeping EDIT immediately after PREVIEW; the armed head stays as it is (R23).
  - Draw one line per row: label left, description or reason right-aligned, fitted with `..` (KTD5).
  - Draw ten rows at rest on a 30 px pitch, keeping `UI_ACTIONS_VISIBLE` as the single drawn-and-scrolled value.
  - Re-space the target panel's name, consequence, and note as one block, and wrap the consequence to at most two lines at its own role rather than fitting it, so it never ends mid-word; remove the third `LOCAL` from the screen (R26).
- **Test scenarios:**
  - With a folder selected, the left-local ledger is COPY, MOVE, UPLOAD, NEW FOLDER, RENAME, COMPRESS TO ZIP, INSTALL, PREVIEW, EXTRACT, DELETE: ten rows, so DELETE is the last visible row.
  - With a text file selected, EDIT follows PREVIEW and the ledger is eleven rows, so ten draw and DELETE scrolls one step.
  - The right-local ledger adds SWITCH TO REMOTE last (eleven rows on a folder, twelve on a file); the remote ledger is DOWNLOAD, COPY, MOVE, NEW FOLDER, RENAME, INSTALL, PREVIEW, EDIT, DELETE, REFRESH, DISCONNECT, SWITCH TO LOCAL (eleven on a folder, twelve on a file).
  - An armed ledger leads with PASTE, COPY, MOVE, CLEAR; on a text-file selection the left-local armed ledger is thirteen rows, the right-local fourteen, and the remote thirteen, and each drops by one on a folder selection.
  - A multi-VPK selection adds INSTALL ALL between INSTALL and PREVIEW: left-local twelve at rest and fourteen armed, right-local thirteen and fifteen; the remote ledger does not carry INSTALL ALL.
  - Ten rows draw; an overlong description fits with `..` and the focused row's full reason draws on the dock's third line.
  - The third `LOCAL` is absent from the ACTIONS screen.
  - The consequence fits without truncating mid-word.
  - `Covers AE2.`
- **Verification:** `test_uistate` and `test_render_screens` pass with the new counts.

### U7. CONFIRM, PREVIEW, and PASSWORD

- **Goal:** The card bar gets its accent edge, the option row stays inside the body, and the preview's band and legend lose their noise.
- **Requirements:** R3, R10, R11, R17, R18, R19.
- **Dependencies:** U1, U2.
- **Files:** `src/ui/card.c`, `src/ui/confirm.c`, `src/ui/preview.c`, `src/ui/password.c`, `tools/test/test_render_screens.c`, `tools/test/test_gfx.c`.
- **Approach:**
  - The card shell draws the filled bar with the leading accent edge at the new height (R10).
  - CONFIRM's safe area grows to 320 px at y 112, items move to the 28 px pitch, and the option row moves inside the body with the warning clearing it (R11, R19).
  - The preview body moves to the 26 px pitch and shows seven lines (R3).
  - The preview band keeps two rules and drops the orphaned legend word (R17, R18).
- **Test scenarios:**
  - The card bar draws its fill and the accent edge, and the title baseline sits inside the bar.
  - The option row plus its focus ring stays inside the card body; the warning clears it by 12 px.
  - A wrapped context occupies at most two lines and does not run into the item list.
  - The preview band draws at most two rules, its body shows seven lines, and the legend is empty or names a key that acts.
  - `Covers AE4.`
- **Verification:** `test_render_screens` and `test_gfx` pass; the confirm renders show a clear title/warning hierarchy.

### U8. TEXT EDITOR

- **Goal:** The ninth screen joins the shared rhythm: the command rail takes the panel band, the header matches the two-line grid and the 928 right edge, the legend uses one keycap per key, and the line list clears the floor.
- **Requirements:** R1, R3, R4, R5, R6, R7, R20, R34.
- **Dependencies:** U1, U2, U6, U7; it reads their results but changes neither.
- **Files:** `src/ui/texteditor.c`, `src/core/uistate.h`, `src/core/uistate.c`, `src/core/handoff.h`, `src/app/worker.c`, `tools/test/test_render_screens.c`, `tools/test/test_uistate.c`, `tools/test/test_handoff.c`, `tools/preview/preview.c`, `tools/test/text_zone_manifest.txt`.
- **Approach:**
  - The command rail calls `ui_band()` with `COMMANDS`, no metric, no subject, and the compact flag; its title and row labels move to the 14 px inset (744) and its six rows keep the 30 px pitch but start at the returned body top (105), not 112.
  - The line list draws no band, because the screen header above it is its heading; it starts at the region top (76), keeps the 22 px pitch, and drops from sixteen visible lines to fifteen so the last row clears the floor by 22 px. `UI_TEXTEDITOR_LINES` and the two-slot window record move together, and the reducer's page step reads the same fifteen.
  - The header keeps the path, `LINE n OF m`, and `UNSAVED`, and moves onto the shared two-line grid: the path and `UNSAVED` at 22, `LINE n OF m` and `SESSION LOST` at 46. `EDITOR_HEADER_RIGHT` moves from 942 to 928.
  - The legend draws `L/R` and `STICK` through `ui_keycap`, so the editor has no bare-text key; the labels stay `MATCH`/`PAGE` and `PAN`.
  - The FIND, REPLACE, and dirty-close cards inherit U7's shell unchanged; no editor-specific card geometry is added.
- **Test scenarios:**
  - The rail draws its strip, `COMMANDS` at 744, and its closing rule; the six row labels share 744, the rows start at 105, and the last clears the floor.
  - The line list draws fifteen rows from 76 with no strip or rule of its own, and the fifteenth row's bottom is at most 406, clear of the 428 floor by 22 px.
  - The header's path and `UNSAVED` sit at 22, `LINE n OF m` and `SESSION LOST` at 46, and the right facts end at 928.
  - Every editor legend key, including `L/R` and `STICK`, draws a keycap plate, and no key is bare text.
  - The FIND, REPLACE, and dirty-close cards keep their options inside the 320 px body.
  - The window lane and the worker publish fifteen slices, and a page step moves by fifteen.
  - `Covers AE1, AE6.`
- **Verification:** `test_render_screens`, `test_uistate`, and `test_handoff` pass; the editor renders at 2× with no text outside its panels.

### U9. Documentation, tests, and render sheet

- **Goal:** The design authority, the numbered decisions, the fix index, the render sheet, and the string manifest all reflect the pass.
- **Requirements:** R30-R35.
- **Dependencies:** U2-U8.
- **Files:** `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/FIXES.md`, `docs/design/README.md`, a dated UI-polish sheet under `docs/design/`, `tools/test/text_zone_manifest.txt`, `tools/test/check_text_size.py`, `tools/test/check_ui_semantics.py`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Restructure `DESIGN.md` per KTD8 and keep each screen's local geometry, including the TEXT EDITOR's rail band, its no-band line list, its fifteen lines, and its header grid.
  - Add the numbered decisions for the band (both heights), the heading role, the header grid, the card bar, the CONFIRM card growth, the ledger order and row, the hero cards, the dock badge, and the ninth screen's inclusion.
  - Index the two defects in `FIXES.md` with their host status: the CONFIRM option row 6 px outside its body, and the ACTIONS rule inset 14 left / 26 right.
  - Add the CONFIRM body-containment and card-occlusion assertions per KTD6, then regenerate the manifest and any literal the UI-semantics gate pins, including the editor's legend labels.
  - Sweep for a remaining literal band height, right edge, or rule colour now that every screen has moved; this is the end-state check U1 cannot make.
- **Test scenarios:**
  - Every new UI string is classified; the manifest check fails on an unclassified or stale entry before it passes on the regenerated file.
  - The body-containment assertion fails on the pre-change option row and passes after U7.
  - No screen file still reads a literal band height, right edge, or rule colour.
  - The 91-state sheet includes the editor's seven states, and the ACTIONS counts in `DESIGN.md` read eleven/twelve/twelve at rest and thirteen/fourteen/thirteen armed.
  - `Covers AE8.`
- **Verification:** `./tools/test/run.sh`, `./tools/preview/run.sh`, and `python3 tools/check_docs.py --root .` all pass; the sheet is indexed.

---

### U10. Mask primitives and host parity

- **Goal:** Two mask-backed primitives draw on the console and in the host preview, so every later judgement happens on the Mac.
- **Requirements:** R36-R39.
- **Dependencies:** U9.
- **Files:** `src/gfx/draw.h`, `src/gfx/draw.c`, `tools/preview/vita2d_soft.c`, `tools/preview/vita2d.h`, and a new host suite under `tools/test/`.
- **Approach:**
  - Generate both masks in `draw_init` (radial falloff, vertical ramp), set linear filters, and free them in `draw_shutdown` (KTD9).
  - Add `draw_glow` and `draw_fade` to the port (KTD10), each a no-op or a documented fallback when its mask is missing (R38).
  - Move the shim's texture draw to bilinear and add the tint entry point (KTD11), keeping the single trace record per draw so current assertions hold.
- **Test scenarios:**
  - A glow stretched to 200x200 has its centre pixel at the tint and its corner pixel at the field colour, which proves the falloff reaches zero (R37).
  - A fade stretched to 400x400 steps monotonically, with no repeated source texel large enough to band (R39).
  - `draw_glow` with no mask draws nothing and does not crash (R38).
  - `draw_shutdown` releases both masks, and a second shutdown is idempotent (R38).
  - `Covers AE11.`
- **Verification:** `./tools/test/run.sh` green; `./tools/preview/run.sh` shows a soft quad where a hard rect used to be.

### U11. The three emission sites

- **Goal:** The wordmark, the active pane, and the band strip are drawn with falloff, every hard-offset duplicate is deleted, and the editor's focused panel reuses the pane's fade.
- **Requirements:** R36, R40, R41.
- **Dependencies:** U10.
- **Files:** `src/ui/header.c`, `src/ui/workspace.c`, `src/ui/parts.c`, `src/ui/texteditor.c`, `src/gfx/layout.h`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - The wordmark: delete the four additive offset copies, draw one glow at 0.12 behind the stencil, and keep the chromatic pair and the solid run (KTD12).
  - The active pane: delete the two `pane_outline` passes at -2 and -1, and draw one 12 px fade above the pane, 0.12 at its base to zero at its top (KTD12).
  - The TEXT EDITOR: draw the same 12 px fade above the focused panel only — the 700 px line list or the 212 px rail — so focus reads as lit there too (KTD12).
  - The band strip: replace the flat wash with a fade from 0.06 to 0.02, which keeps the strip's mean tint.
  - Add `LAYOUT_GLOW_H` (12) next to the other tokens rather than inlining it.
- **Test scenarios:**
  - The header traces one glow and three wordmark runs, with no offset copy (R36).
  - The active pane traces one fade above it and no offset outline pass (R36).
  - With the line list focused, the editor traces one fade above the 700 px panel; with the rail focused, above the 212 px panel; only the focused one draws.
  - The strip's fade has a higher alpha at its top than at its bottom (R36).
  - The glow trace precedes the wordmark trace, so text draws over light (R40).
  - The card shadow constants are unchanged (R41).
  - `Covers AE9, AE10.`
- **Verification:** the render sheet is reviewed at 2x; `test_render_workspace` and `test_render_screens` pass with the new site assertions.

### U12. Decisions and render sheet

- **Goal:** The work is recorded where a future reader looks, and the sheet shows what changed.
- **Requirements:** R36-R41.
- **Dependencies:** U11.
- **Files:** `docs/DESIGN.md`, `docs/DECISIONS.md`, `docs/design/README.md`, a dated sheet under `docs/design/`.
- **Approach:**
  - Add the numbered decisions: the mask-backed emission layer and its bound, the three sites, the declined MSAA and library routes with their reasons, the ninth screen's inclusion and its four local values (rail band, header grid, fifteen lines, no list band), and the EDIT row's inspect position.
  - Record `LAYOUT_GLOW_H` in the rhythm table's exceptions.
  - Draw a before-and-after sheet at 2x for the header, the workspace, and the editor.
- **Test scenarios:**
  - The docs guard passes and the sheet has an index row.
  - The declined routes are recorded with the reason, so the question is not reopened from memory.
- **Verification:** `python3 tools/check_docs.py --root .` and `./tools/preview/run.sh` both pass.

---

---

## Verification Contract

| Command | Proves |
|---|---|
| `./tools/test/run.sh` | Layering, docs, text-size, UI semantics, worker-stack self-test, and every host suite, including the render invariants and the mask tests |
| `./tools/preview/run.sh` | All 91 states render at the new rhythm with no text outside its surface, and the three emission sites show a falloff with no rectangle edge, judged at 2× |
| `python3 tools/check_docs.py --root .` | The design authority, decisions, and fix index stay linked and consistent |
| `./build.sh` | One uniquely named VPK still builds against the changed layout, with no new header outside the allowed list |

## Definition of Done

- All nine screens draw from the shared tokens; no screen carries a literal band height, right edge, or rule colour.
- The nine-row pane, six-field SITE EDITOR, fifteen-line TEXT EDITOR, six-row site table, and ten-row ledger are the asserted truth in the host suites.
- The CONFIRM body-containment assertion fails on the pre-change option row, and the card-occlusion assertion holds across all 91 states.
- The four offset wordmark copies and the two offset outlines are deleted, not disabled.
- No frame allocates a texture, and both masks are released at shutdown.
- A missing mask degrades to nothing or to a flat wash, and never crashes.
- `docs/DESIGN.md` reads as one rhythm table plus per-screen deltas; `docs/DECISIONS.md` records every moved value including the card bar, both card growths, and the declined emission routes; `docs/FIXES.md` indexes both named defects.
- The render sheet exists and is indexed; the string manifest is regenerated.
- The TEXT EDITOR's rail band, header grid, legend keycaps, and fifteen-line viewport are the ninth screen's part of the pass; its 22 px pitch, 212 px rail, and editing interaction are unchanged.
- The card shadow is unchanged.
- No abandoned experiment, dead helper, or superseded constant survives in the diff.
