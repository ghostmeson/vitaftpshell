---
title: vitaFTPShell UI Regression Fix - Plan
type: fix
date: 2026-12-10
topic: ui-polish-fix
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-plan-bootstrap
execution: code
---

# vitaFTPShell UI Regression Fix - Plan

**Status:** executed. U1-U8 are complete on `main`; the b136 console pass (M88)
passed on a PCH-1000 on 2026-12-10.

**Target repo:** vitaFTPShell. The fix targets the polished release tree (`feat/readme-release-v010`); the research head was `b21955c`, and the branch moves, so the implementer branches from its current head (or its `origin/main` merge). The plan is committed on the polished tree; the implementer branches from `origin/main` and keeps the plan's repo-relative paths.

## Goal Capsule

- **Objective:** A user on the console sees the interface the host renders — the wordmark sitting in a soft pool, the active pane lit with one 1 px stroke, the band strips as faint washes, the editor's focused panel glowing, and every legend, focus field, count, and address naming what it does.
- **Means:** Correct the mask blend and the shim that hid it, fix the confirmed focus/legend/count/copy/address defects and the latent text fits, and add the host and console gates that keep them fixed (KTD1-KTD9).
- **Authority:** `docs/DESIGN.md` is the layout authority; the UI polish Product Contract (D140-D153) is the settled design; `AGENTS.md` is the safety contract; this plan's Problem Frame and Sources are the regression evidence.
- **Execution profile:** One branch from the polished release tree; one commit per unit; the host suite green at each unit; one fix-build flash after U8 (b136 at writing; if another source-changing build lands first, use its number); a tint-alpha fallback needs a second build and flash; the release session owns the v0.1.0 tag.
- **Stop conditions:** A unit that would change settled product behavior, the palette, the type ladder, or the layout rhythm; a missing mask that crashes or allocates per frame; an unrecorded decision; a console pass that shows the emission still solid.
- **Who finishes and ships:** The implementer lands U1-U7 and the host half of U8; the operator flashes the fix build and records the console evidence; the release session publishes.

---

## Product Contract

### Summary

Restore the UI polish's intended emission on the console and correct the confirmed focus, legend, count, copy, address, and text-fit defects. No behavior, feature, palette, type, or layout-rhythm change is included.

### Problem Frame

The UI polish pass moved the app onto a shared rhythm and mask-backed emission, and the host previews show the result as finished. On the console it is not. The band strips are solid white bars, the wordmark is a yellow rectangle, and the active-pane and editor focus blooms are solid bars. The cause is the console's additive path ignoring the mask's alpha. The upstream `libvita2d` source confirms the mechanism: `blend_info_add` sets every source and destination factor to `SCE_GXM_BLEND_FACTOR_ONE`, so the tint's full RGB is added and both the tint alpha and the texture alpha are discarded. The host shim multiplies additive by source alpha, so the preview and the host tests agreed with each other and not with the hardware. The same bug affects the fade's missing-mask flat-wash fallback, which is also drawn additively.

Several defects sit on top and are visible in the same screenshots: the active pane carries two yellow strokes, the workspace legend says `SEND` where Cross opens the preview, the server's port focus is invisible and the legend never says `EDIT PORT`, the confirm count says `1 ITEMS`, the local COPY/MOVE consequence is ungrammatical and orphans `PASTE.`, and the STATUS and LISTEN address formats disagree. Two latent fits matter even though the current photos do not show them: a long SITES name can touch its host column, and a long SITE EDITOR host, card LOGIN name, or server client address can leave its panel.

The b135 D95 matrix recorded M9 ("active pane outline and bloom") as PASS, but the console photos show the operator passed the doubled outline and the solid bloom. That PASS is not evidence for the corrected visual; the fix-build pass must carry a new observation. The app is otherwise verified, and the fix should make the console match the design the host already shows and keep the host from signing off on a console it cannot draw.

### Key Decisions

- **The pass restores the polished design; it does not reopen the settled composition.** (session-settled: user-approved — chosen over moving the settled spacing values in this pass: the user confirmed the regression-fix scope and left those values as follow-ups.) Governs R15, R16.
- **The console is the arbiter for the emission.** (session-settled: user-approved — chosen over a host-only verdict: the failure is console-only, and the host already passed.) Governs R1-R4, R14.
- **The pass corrects confirmed defects and latent text fits but changes no behavior.** (session-settled: user-approved — chosen over a broader UI re-composition: the user confirmed the diagnosis scope.) Governs R5-R12, R16.

### Requirements

**Emission and preview parity**

- R1. Every band strip, the wordmark pool, the active-pane bloom, the editor focus bloom, and the fade's missing-mask fallback render a falloff or the settled flat wash on the console, not a solid quad; the strip keeps its settled 4% mean tint and the bloom and glow peaks stay at 0.12.
- R2. A mask's alpha reaches zero at its quad edge, so no glow shows a rectangle boundary, and every text run draws over its light rather than being blended by it.
- R3. A missing mask degrades: the glow draws nothing and the fade falls back to the flat wash under normal blending; no frame allocates a texture; both masks release at shutdown and a second shutdown is idempotent.
- R4. The host shim models the console's additive textured path separately from its alpha path, and the render trace records whether a quad is additive, so a host test can prove the mask quads are not additive; the host preview alone is not the fix evidence because it already shows the intended falloff today.

**Focus, legends, and copy**

- R5. The active pane draws exactly one 1 px focused stroke; the cyan base stroke is not doubled, and the bloom sits above the pane's top edge.
- R6. The workspace legend's Cross key follows the cursor row: `OPEN` for a directory, a local file, an up row, and both-local; `INSTALL` for a remote `.vpk` row, whose Cross starts the gated download-and-preflight; the mark does not change the Cross verb. The dock hints agree, including the marked-set hint, and the reducer's behavior is unchanged.
- R7. The server's port field shows its focus with the settled 2 px bar and 4% wash whenever it is the focused control; the legend's first key reads `EDIT PORT`, and the dock hint reads `X TO EDIT PORT`; while ON or STARTING, a confirmed port edit surfaces the worker's `STOP THE SERVER FIRST` in the dock status. With the button focused, the key and dock hint name `START SERVER`, `STOP SERVER`, or `CANCEL` by run state. A bind-failure focus is out of scope because the server-state event carries no error or refusal.
- R8. The confirm count singularizes through the existing `fmt_count`: one item reads `1 ITEM` and `1 ITEM - <size> KNOWN`; the title remains `DELETE 1 ITEM`.
- R9. The local COPY and MOVE consequence is grammatical, states that the marks or the cursor item go to the clipboard and that paste follows, and wraps without a one-word final line.
- R10. The SERVER STATUS address and the CLIENT LISTEN address use the same `host:port` format, with the colon attached to the host; the design's 166.5 y baseline stays; the DESIGN.md STATUS address bullet records the attached x, and the 6 px x gap in the code and in `docs/design/2026-11-08-server-a-states.html`'s `:port` text is removed.

**Fit and spacing**

- R11. The SITES table's name column reserves a 12 px gutter before the host column; a long name ends in `..` before the host, and the two runs never overlap.
- R12. The SITE EDITOR's user values — NAME, HOST, and USERNAME — the SITES and SITE EDITOR card LOGIN value, and the SERVER CLIENT's address are fitted to their regions; no value leaves its panel or crosses its label.
- R13. Every changed string is re-pinned in the UI-string manifest; every changed test carries the new expected behavior; no test sets a state the production reducer cannot produce.
- R14. The docs record the superseding emission decision, the fixed defects, and the fix-build console evidence, including a correction to M9's b135 visual claim; the historical UI polish plan is not rewritten, and its R36-R39/D149-D150 mechanism is superseded by the new decision.
- R15. The settled composition values left alone by this pass are recorded as explicit follow-ups: server button width, ACTIONS panel/dock gap, legend keycap height, editor `UNSAVED`, empty SITES card band, confirm background, server client panel lower void, and bind-failure port focus.
- R16. No behavior changes: the input map, screen transitions, copy semantics, transfer lanes, server protocol, and safety refusals are unchanged.

### Scope Boundaries

**In scope**

- The mask blend and the host shim; the active-pane stroke; the workspace Cross verb; the server port focus, `EDIT PORT` legend, and address format; the confirm singular; the local COPY/MOVE consequence; the SITES name gutter; the SITE EDITOR value fit; the server client address fit; the tests, manifest, docs, sheet, and fix-build console pass.

**Deferred to Follow-Up Work**

- **Server button width.** `src/ui/server.c` still draws the settled 488 px slab, 36 px short of the 556 px readout edge; moving it to 524 is a design decision, not a regression.
- **ACTIONS panel/dock gap.** The 360 px ACTIONS/TARGET panels leave a 4 px gap to the dock where every other screen has 12 px; the 8 px bought the tenth ledger row and the R4 floor clearance.
- **Legend keycap height.** `UI_KEYCAP_SIZE` is 18 px, the legend region is 16 px, and `LAYOUT_LEGEND_H` is an unused 22 px token; reconcile the three deliberately.
- **Editor `UNSAVED`.** The header draws the dim word when clean while the dock says `NO CHANGES`; DESIGN.md line 1177 settles it, but a wording pass is a design decision.
- **Empty SITES card band.** The selected-site card's 22 px strip carries no title or metric by DESIGN.md line 573; give it a title only as a design change.
- **CONFIRM background.** The confirm card draws on a blank field; the floating-card text and the 2026-11-08 sheet disagree about whether the workspace stays visible.
- **Server client panel void.** The idle facts end at y 244 in a 352 px panel; balancing the block is composition, not a regression.
- **Bind-failure port focus.** DESIGN.md line 766 says a bind failure focuses the port, but the server-state event carries no error or refusal and `UiServer.error` is never written; adding that signal is a separate job. The two server states sheet's bind-failure preview states render the documented focus with `focus_start = 0` and a caveat until the signal lands.
- **`theme_panel` cleanup.** The old `theme.c` panel helper is unused after the `ui_band` pass; it is a separate cleanup.
- **Release packaging.** The v0.1.0 tag, release notes, and CI workflow belong to the release session. If the tag is still open, the fix lands before it so the release does not ship the solid-emission build; if the tag is already cut, the fix is a follow-up build and the release note names it.

**Outside this product's identity**

- A new rendering library, MSAA adoption, a soft card shadow, palette or type changes, motion, decorative effects, and the declined vector-renderer route stay outside. The UI polish plan's D151 reasoning is not reopened.
- No SFTP, FTPS, HTTP, WebDAV, or PC-first surface. No VitaShell feature-parity work.

**Considered and not built**

- A general "no text outside its owning surface" render assertion. The per-field fit tests cover the two known gaps; the UI polish plan already considered the general assertion and found no current failures outside the card occlusion it fixed.
- A shim-only fix that leaves the masks additive. It would make the preview show the failure but leave the app broken.
- A hardware CI loop. The one fix-build pass plus the host shim model is the proportionate gate.

### Dependencies

- The polished release tree (`feat/readme-release-v010`) is the base; the research head was `b21955c`, and the branch may have moved. The current checkout is behind and carries no implementation work.
- If the v0.1.0 tag is still open, the fix lands before it, so the release does not ship the solid-emission build. If the tag is already cut (the release branch may have moved beyond the research head), the fix is a follow-up build and the release note names it.
- The operator can flash the fix build and capture the seven screen states plus the port-focus state.
- The UI polish Product Contract (D140-D153) and its render sheets are the intended result.

### Acceptance Examples

- AE1. **The workspace at rest.** The wordmark is legible over one soft yellow pool, the band strips are dark with a faint top wash, the active pane has one yellow stroke and a soft bloom above it, and the legend reads `X OPEN`. Covers R1, R2, R5, R6.
- AE2. **The server with the port focused.** After Down on the SERVER screen, the port row shows its 2 px bar and 4% wash, the START slab loses its focus ring, the legend and dock hint read `EDIT PORT` / `X TO EDIT PORT`, and the STATUS and LISTEN addresses both read `--:1337` (or the same live `host:port`). Covers R7, R10.
- AE3. **A one-item delete.** The card title reads `DELETE 1 ITEM` and the count reads `1 ITEM`, not `1 ITEMS`; the options stay inside the card body. Covers R8.
- AE4. **The local ACTIONS screen on a file.** The COPY consequence is a grammatical sentence with a full final line, PREVIEW and EDIT stay enabled, and the ledger order is unchanged. Covers R9.
- AE5. **A long site name.** The name ends in `..` before the host column; the name and host runs do not intersect. Covers R11.
- AE6. **A long SITE EDITOR host and a long server client address.** Both stay inside their panels and end at the shared right edge. Covers R12.
- AE7. **The host preview.** A 50% alpha mask over a mid-gray field reads as a half blend, while an additive textured quad reads as the full tint; the preview cannot show a falloff the console cannot draw. Covers R4.

### Success Criteria

- The fix build's on-device screenshots show the host render's falloff at the wordmark, the band strips, the active pane, and the editor focus, with no solid emission quad.
- The seven original photos' confirmed defects are absent on the fix build: one pane stroke, `X OPEN`/`X INSTALL`, `EDIT PORT`, `1 ITEM`, the grammatical consequence, and one address format.
- The new host tests fail on the pre-fix code and pass after; the old tests no longer set `port_focus` directly or pin `SEND`, `1 ITEMS`, or the displaced consequence sentence.
- `./tools/test/run.sh`, `./tools/preview/run.sh`, `python3 tools/check_docs.py --root .`, and `./build.sh` all pass.
- The settled composition and the input map are unchanged; the follow-ups are recorded.
- The fix-build VERIFICATION row and the FIXES HW rows carry the console evidence.

### Sources

- The seven on-device photos in `logs/ui-bugs/` (local; committed with this plan) are the problem evidence: `2026-12-10-082821.jpg` workspace, `-082935` sites, `-082938` server on, `-083723` actions, `-083903` editor, `-083912` server off, `-083926` confirm.
- The intended result is visible in `build/preview-gate/`, `docs/design/ui-polish/`, and `docs/design/2026-12-10-emission-after-*.png`. The host preview already shows the intended falloff today, so it is the regression check, not the proof of the fix.
- The upstream `libvita2d` source's `blend_info_add` sets `colorSrc`, `colorDst`, `alphaSrc`, and `alphaDst` to `SCE_GXM_BLEND_FACTOR_ONE`; this vendor source and the console photos together establish the solid-quad mechanism.
- `src/gfx/draw.c`, `tools/preview/vita2d_soft.c`, `tools/test/test_draw_masks.c`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`, and `tools/test/text_zone_manifest.txt` hold the current mechanism and its gates.
- `docs/plans/2026-12-09-1556-feat-ui-polish-plan.md` (U10-U12) and `docs/DECISIONS.md` D149-D150 record the mechanism this plan corrects; `docs/DESIGN.md` line 725 records the STATUS address, and the 6 px x offset appears only in `docs/design/2026-11-08-server-a-states.html`, which this pass updates with the code.
- `docs/VERIFICATION.md` records b135 (`5a562f4`, PR #12 merge `10fbe33`) and the D95 pass; M9's b135 PASS covers the old pixels and cannot sign off the corrected visual.
- The VitaSDK 2026.08 `vita2d.h` declares the tint and scale path; the upstream `libvita2d` source supplies the blend factors.

---

## Planning Contract

### Key Technical Decisions

- KTD1. **The mask quads and the fallback draw with normal alpha blending.** Draw `draw_glow`, `draw_fade`, and `draw_flat_wash` without the additive blend; the mask alpha and the tint alpha then multiply, and the settled visual intent is unchanged. (session-settled: user-approved — chosen over premultiplying the mask and keeping additive: alpha makes the mask and tint alphas behave directly, and the fallback probe is cheaper.) Governs R1-R3. Delete `draw_set_additive` once no caller remains; the shim's additive test calls the shim's blend entry directly. If the fix-build probe shows the console ignores the tint alpha under normal blending, bake the glow's 0.12 into the mask or the tint for that site; do not return to additive.
- KTD2. **The shim models GXM's ONE/ONE additive path for both textures and rectangles, and the trace records the blend state.** A textured or rectangle additive draw adds the source RGB with the alpha discarded, matching `blend_info_add`; the shim test proves it over a mid-gray field. `PreviewTrace` gains an `additive` flag so a host test can assert the mask quads are not additive. This is what stops a future preview from signing off on a solid quad; the preview image alone cannot, because today's shim already shows the intended falloff. Governs R4.
- KTD3. **The active pane keeps one stroke.** Remove the second `pane_outline` at offset 1; keep the 0-offset yellow stroke over the cyan base. The trace and a pixel column assert one line. Governs R5.
- KTD4. **The Cross verb is `OPEN`.** `open_verb` returns `OPEN` for every pane state; the `both_local` parameter disappears if unused; the reducer is untouched. Governs R6.
- KTD5. **The server port focus is derived, not stored.** Remove `UiServer.port_focus`; render the bar/wash and the `EDIT PORT` legend from `!focus_start`, the same field the reducer toggles. The render test drives Up/Down through `ui_state_handle`. Governs R7.
- KTD6. **The address is one format.** A shared `host:port` helper feeds the STATUS run and the LISTEN run; the colon attaches to the host, and the port keeps its stencil 1.5 on the STATUS. Governs R10.
- KTD7. **The count and copy corrections are text-only.** The confirm count singularizes in both branches; the local COPY/MOVE consequence is rewritten and the wrap is asserted; no behavior changes. Governs R8, R9.
- KTD8. **Fit the columns, not the panels.** The SITES name fit is 256 px (a 12 px gutter) before the host at 318; the SITE EDITOR user values fit between the label's right + 12 and 928; the server client address uses the runtime fit to the panel's right. Reuse the existing fit helpers. Governs R11, R12.
- KTD9. **The gates move with the code.** The tests, trace flag, manifest, render evidence, docs, and fix-build row are part of the change, not a follow-up. The new tests must fail on the pre-fix code once the shim models GXM; the trace assertion is the crisp blend-mode guard. Governs R13, R14.

### High-Level Technical Design

The emission has one owner, one texture path, and two consumers that must agree. The fix moves the mask quads to the alpha path, corrects the shim's model of the console's additive path, and proves the result on the console.

```mermaid
flowchart LR
  UI["ui_band · header · bloom"] --> P["draw_glow / draw_fade"]
  P --> M["fade + radial masks (alpha)"]
  M --> A["console: normal alpha blend"]
  M --> S["host shim: alpha + modeled additive"]
  A --> T["fix-build screenshot + D95 row"]
  S --> H["host pixel tests"]
```

The smaller fixes follow the same shape: the UI state is the source, the screen reads it, and the test drives the state through the reducer rather than setting a field the production path never writes. The server port focus and the workspace `OPEN` verb are the two places where the old test had become the source of truth instead of the design.

### Assumptions

- The console's `vita2d_draw_texture_tint_*` under normal alpha blending honors the texture alpha and the tint alpha. U1 includes a fix-build probe; KTD1 records the fallback.
- The fade's negative y scale (the bloom's base-bright direction) draws on the console as the shim mirrors it. The fix-build screenshot is the first hardware confirmation; if it is inverted, the fallback is to draw the bloom with a forward ramp.
- The upstream `libvita2d` `blend_info_add` is `ONE/ONE`; the diagnosis is vendor-source plus the console photos, not a `[V]` console instrumentation. D155 records that evidence class.
- The fix-build flash is available after the release session; if the release is frozen, the fix lands after the tag and the console row remains PENDING until the operator runs it.
- The current checkout is behind the polished release tree; the fix starts from the polished head.
- The seven photos are from b135 (`5a562f4`), and the code in the polished tree still matches the defects; the line references in this plan are from that tree.
- The fix build is the next source-changing build; b136 at the research head, and a later number if the release branch has built a source change since.
- The settled composition items in Scope Boundaries are not part of this pass; the user confirmed that scope.

### Risks & Dependencies

| Risk | Mitigation |
|---|---|
| The console ignores the tint alpha under normal blending | The U1 fix-build probe; KTD1's bake-into-mask fallback, never a return to additive |
| The negative-scale fade draws inverted on the console | The fix-build visual row names the bloom's bright end; the forward-ramp fallback |
| The host preview cannot demonstrate the fix because it already shows the intended falloff | The trace-level non-additive assertion, the shim unit test, and the console photos are the evidence; no before/after host sheet is claimed |
| M9's b135 PASS still reads as if the doubled outline and solid bloom were accepted | U8 adds the fix-build observation or a new UI row and scopes the b135 claim to the old pixels |
| The fix-build flash is blocked by the release session | The fix bases on the polished tree; the console row is PENDING until the operator runs it; the preferred order is before the tag |
| A test continues to pin the old behavior | U8 sweeps for outdated `SEND` hints, `1 ITEMS`, the displaced consequence sentence, direct `port_focus` writes, and the old additive semantics |
| The docs decision numbering collides with the release session | Add the next unused decision after D154; the docs gate catches a duplicate |
| The current checkout is behind the fix base | The plan states the polished head; the implementer pulls it first |
| The alpha blend changes the strip's mean tint | The settle value is 4%; the tests assert the absolute faint value, not only the direction |
| The tint-alpha fallback is per-site and the primitive's alpha argument becomes unusable for a later second glow | U1 and KTD1 record the fallback; a second glow site would need a second mask or a mask scale, and that is a design decision at that time |
| The fit changes the long-name/long-host layout | The new fixtures assert the runs stay inside and the host starts at 318 |

### System-Wide Impact

- All nine screens read the corrected emission through `ui_band` and the two primitives; the workspace, editor, server, actions, confirm, sites, and site-editor screens carry the smaller fixes.
- `src/gfx/draw.c` is the only graphics file changed; the allowed platform include list and the layering guard are untouched.
- `src/core/uistate.c` and `uistate.h` lose the dead `port_focus` field; the reducer's focus behavior is unchanged.
- The host shim, the render trace tests, the UI-string manifest, and the render sheet move with the code.
- The docs, FIXES, VERIFICATION, PROJECTS, and plans index carry the pass and the fix-build evidence.
- No dependency, no new texture per frame, no VPK growth beyond the existing masks; the build's stack gate is unchanged.

### Alternatives Considered

- **Keep additive and premultiply the mask RGB.** It can express the falloff only if every per-draw alpha is baked into a different mask or a different encoding; the alpha path is direct, and the console is the one place the current additive path fails. Rejected.
- **Fix only the shim and leave the masks additive.** The preview would show the solid blocks, but the app would still draw them. Rejected.
- **Verify on the host only.** The failure is console-only; the host already passed. Rejected.
- **Move the settled composition values in this pass.** The user's confirmed scope leaves them as follow-ups; moving them would reopen D140-D153 without evidence. Rejected.
- **Adopt MSAA or a vector renderer.** The UI polish plan declined both after measuring the shipped diagonals; this plan does not reopen that.

---

## Implementation Units

### U1. Correct the mask blend and the host shim

- **Goal:** The mask-backed emission draws the settled falloff on the console, and the host shim models the console's additive path so a future preview can prove the masks are not additive.
- **Requirements:** R1, R2, R3, R4.
- **Dependencies:** None.
- **Files:** `src/gfx/draw.c`, `src/gfx/draw.h`, `tools/preview/vita2d_soft.c`, `tools/preview/vita2d.h`, `tools/test/test_draw_masks.c`, `tools/test/test_render_workspace.c`.
- **Approach:**
  - Correct the shim first: make both the textured and rectangle additive paths add the source RGB with the alpha discarded (matching `blend_info_add` ONE/ONE). Add the `additive` flag to `PreviewTrace` and populate it from the shim's blend state.
  - Add the gray-field glow/fade tests, the textured/rect additive tests, and the absolute strip/wordmark bounds; confirm the mask tests fail against the still-additive primitives under the corrected shim.
  - Draw `draw_glow`, `draw_fade`, and `draw_flat_wash` with normal alpha blending; keep the tint arguments exactly (the glow's `draw_alpha(color, alpha)`, the fade's `draw_alpha(color, 1.0f)`, the fallback's mean) so the trace colours and pixel expectations stay.
  - Delete `draw_set_additive` from `draw.h`/`draw.c` once no caller remains; update the `draw.h` and `tools/preview/vita2d.h` prose. The shim's additive test calls the shim's blend entry directly; no production rectangle additive caller remains.
  - The committed host PNGs stay valid; do not plan a before/after host sheet as fix evidence. The host preview already shows the intended look today.
  - Probe the console in U8; if the tint alpha is ignored, apply KTD1's fallback rather than restoring additive. A fallback that changes the mechanism costs a second build and flash.
- **Patterns to follow:** The existing `draw_fade`/`draw_glow`/`draw_flat_wash` and mask lifecycle; the shim's `draw_texture_quad` and `put`; the `test_draw_masks` suite.
- **Test scenarios:**
  - The glow and fade trace records carry `additive = 0`, and their tint colours are unchanged.
  - A glow at 0.12 over a mid-gray field: the center is the tint blend at the mask alpha, not the full tint; the four corners equal the field.
  - A fade 1.0 to 0.0 and a fade 0.06 to 0.02 over a mid-gray field: the ends match the requested pair; the ramp is monotonic; no banding.
  - A 50% alpha textured quad drawn additively: the shim adds the full tint, matching GXM.
  - A 50% alpha rectangle drawn additively: the shim also adds the full tint; no production rectangle additive caller remains after the fix.
  - The missing-mask flat wash draws 4% under normal blending; the live texture count stays two; a second shutdown is idempotent.
  - The workspace band strip's top pixel is a faint wash below 64 on the red channel, not white; the top is brighter than the bottom; a point inside the wordmark glow clear of the glyphs is a faint yellow, not the full tint.
  - `Covers AE7`.
- **Verification:** `test_draw_masks` and `test_render_workspace` pass; the new blend and absolute tests fail against the pre-fix masks once the shim is corrected; the console falloff is U8's observation, not a U1 exit condition. A failed tint-alpha probe costs a rebuild and flash.
- **Execution note:** Correct the shim and add the failing tests first; run them against the still-additive masks to prove the guard, then switch the primitives to alpha.

### U2. Collapse the active-pane focus stroke

- **Goal:** The active pane carries one 1 px yellow stroke and the bloom above it, with no doubled outline.
- **Requirements:** R5.
- **Dependencies:** U1.
- **Files:** `src/ui/workspace.c`, `tools/test/test_render_workspace.c`.
- **Approach:** Remove the `pane_outline(r, C_YELLOW, 1.0f)` pass; keep the 0-offset yellow stroke over the cyan base. The pane geometry and the bloom are unchanged.
- **Patterns to follow:** The existing `pane_frame`/`pane_outline` and the `test_active_pane` trace assertions.
- **Test scenarios:**
  - With the LOCAL pane active, exactly one yellow top line runs at y=76; no yellow line runs at y=77 and no offset yellow left line at x=19.
  - The pixel column at the pane's left edge shows one yellow run, not two.
  - With the REMOTE pane active, the same assertion mirrors; the inactive pane keeps its single cyan-dim stroke.
  - `Covers AE1`.
- **Verification:** `test_render_workspace` passes; the preview's active pane border is one pixel; the fix-build workspace shows the single stroke.

### U3. Correct the workspace Cross verb

- **Goal:** The legend and the dock hints name the Cross action the reducer will run for the cursor row, including the remote VPK install path and the marked-set hint.
- **Requirements:** R6.
- **Dependencies:** None.
- **Files:** `src/ui/workspace.c`, `src/ui/dock.c`, `tools/test/test_render_workspace.c`.
- **Approach:** Return `OPEN` for a directory, a local file, an up row, and both-local, and `INSTALL` for a remote `.vpk` row; the mark does not change the verb. Change both dock hints — the plain file-cursor `X TO SEND` and the marked-set `X TO SEND n ITEM(S)` — to the same cursor-row verb; leave the reducer's Cross behavior unchanged.
- **Patterns to follow:** The existing `legend_standard`, `open_verb`, the dock's idle hint, and `test_open_verb`.
- **Test scenarios:**
  - A remote folder, a local folder, and the both-local workspace: the first legend key reads `OPEN`.
  - A remote non-VPK file and a local file: the first key reads `OPEN`, `SEND` is absent, and the dock hint reads `X TO OPEN` in both panes.
  - A remote `.vpk` file: the first key and the dock hint read `INSTALL`; the reducer still starts the gated download-and-preflight.
  - An armed marked set over a folder: the first key and dock hint read `OPEN`, not `X TO SEND n ITEM(S)`; over a remote VPK they read `INSTALL`.
  - `Covers AE1`.
- **Verification:** `test_render_workspace` passes; the workspace render reads `X OPEN` or `X INSTALL` by row; the legend and the dock agree.

### U4. Show the server port focus and unify the address

- **Goal:** The port field's focus is visible, the legend names `EDIT PORT`, and the STATUS and LISTEN addresses read the same.
- **Requirements:** R7, R10.
- **Dependencies:** None.
- **Files:** `src/ui/server.c`, `src/core/uistate.c`, `src/core/uistate.h`, `tools/preview/preview.c`, `tools/test/test_render_screens.c`, `docs/DESIGN.md`, `docs/design/2026-11-08-server-a-states.html`.
- **Approach:**
  - Remove `UiServer.port_focus`; draw the port row's 2 px white bar and 4% wash when `!focus_start`, which the reducer already toggles. Update `tools/preview/preview.c`'s `server-bind-failed` states so they compile without the field; render the documented port focus by setting `focus_start = 0`, and record that the production bind-failure focus remains unmodelled until the separate signal job lands.
  - The legend's first key and the dock's left hint: `!focus_start` -> `EDIT PORT` / `X TO EDIT PORT`; otherwise the run state's `START SERVER`, `STOP SERVER`, or `CANCEL`. The bind-failure focus stays out of scope because the event has no error field.
  - Collapse the STATUS host/port x gap and format the STATUS and LISTEN addresses through one `host:port` path. Keep the design's 166.5 y baseline; record the attached colon and its x in DESIGN.md's STATUS address bullet (line 725), and set the server states sheet's `:port` offset and the test's literal `+6.0f` to zero.
- **Patterns to follow:** `handle_server_key`'s focus toggle, `status_draw`'s existing focus wash, `dock_server`, and the `ui_keycap` legend.
- **Test scenarios:**
  - A Down event on the SERVER screen moves focus to the port: the 2 px bar and wash draw, the START slab loses its white ring, and the legend and the dock hint read `EDIT PORT` / `X TO EDIT PORT`.
  - An Up returns focus to the button: the ring returns and the legend and dock hint name the run state.
  - While ON or STARTING with the port focused, a confirmed edit surfaces `STOP THE SERVER FIRST` in the dock status; the refusal is unchanged.
  - OFF, STARTING, and ON each draw the address and port as `host:port`; the STATUS and LISTEN strings match, including the absent `--` case; the port's 166.5 y is unchanged.
  - The existing readout alignment at 556 is unchanged.
  - `Covers AE2`.
- **Verification:** `test_render_screens` passes; the fix-build server-off and server-on photos show the port focus, the `EDIT PORT` legend and dock hint; the focus state is reachable without setting a dead field; the preview renders the two bind-failure states as design evidence with the documented caveat.

### U5. Singularize the confirm count

- **Goal:** A one-item confirm reads `1 ITEM` in the count line, and the title keeps its singular.
- **Requirements:** R8.
- **Dependencies:** None.
- **Files:** `src/ui/confirm.c`, `tools/test/test_render_screens.c`.
- **Approach:** In both the known-size and unknown-size branches, use the existing `fmt_count` helper to singularize `1 ITEM`; leave the plural and the title format unchanged. Do not add a second inline `? "" : "S"` branch.
- **Patterns to follow:** `fmt_count` in `src/core/fmt.h` (tested by `test_fmt.c`); the install and archive-conflict branches in `confirm.c`, which already singularize.
- **Test scenarios:**
  - A one-directory delete: the title reads `DELETE 1 ITEM`, the count reads `1 ITEM`, and `1 ITEMS` is absent.
  - A one-file delete with a known size: the count reads `1 ITEM - 1.0 KB KNOWN`.
  - A three-item delete: the count still reads `3 ITEMS - ... KNOWN`.
  - `Covers AE3`.
- **Verification:** `test_render_screens` passes; the fix-build confirm photo shows `1 ITEM`.

### U6. Rewrite the local COPY and MOVE consequence

- **Goal:** The local COPY and MOVE note is a grammatical sentence about the marked set or the cursor item, the clipboard, and the following paste, and it does not leave a one-word last line.
- **Requirements:** R9.
- **Dependencies:** None.
- **Files:** `src/ui/actions.c`, `tools/test/test_render_screens.c`, `tools/test/text_zone_manifest.txt` if the string is classified there.
- **Approach:** Replace both local strings with one grammatical form — `COPIES THE MARKS OR THIS ITEM TO THE CLIPBOARD. THEN PASTE.` for COPY and `MOVES THE MARKS OR THIS ITEM TO THE CLIPBOARD. THEN PASTE.` for MOVE — and verify the 332 px wrap; keep the remote strings and the marked-set note unchanged.
- **Patterns to follow:** The existing `action_consequence` and `font_wrap_role`; the note at 318/336 and the marked-set note at 354.
- **Test scenarios:**
  - A local COPY on a file: the consequence draws as the grammatical string; if it wraps, the final line carries at least two words; no `PASTE.` orphan.
  - A local MOVE on a file: the same assertion with `MOVES`.
  - A marked set: the lines read as phrases, and `MARKS STAY AFTER THE OPERATION` keeps its 354 position.
  - The remote COPY and MOVE strings are unchanged.
  - `Covers AE4`.
- **Verification:** `test_render_screens` passes; the fix-build actions photo shows the corrected note.

### U7. Fit the SITES, card LOGIN, editor, and server columns

- **Goal:** A long site name ends before its host, a long card LOGIN name stops before its label, and long SITE EDITOR and server client values stay inside their panels.
- **Requirements:** R11, R12.
- **Dependencies:** None.
- **Files:** `src/ui/sites.c`, `src/ui/parts.c`, `src/ui/editor.c`, `src/ui/server.c`, `tools/test/test_render_screens.c`.
- **Approach:**
  - Fit the SITES row name to 256 px so the 318 px host column keeps a 12 px gutter; leave the card's 540 px fit unchanged and record the row budget in DESIGN.
  - Fit the card LOGIN value in `ui_login_value` between the `LOGIN` label's right edge + 12 and 928, so a long username does not land on the label.
  - Fit the SITE EDITOR NAME, HOST, and USERNAME values between the label's right + 12 and 928; leave PORT, ANONYMOUS, and PASSWORD as fixed short values.
  - Fit the server client address with the runtime fit to the panel's right edge.
- **Patterns to follow:** `font_fit_role` in `sites.c` and `actions.c`; `font_text_runtime_fit` in `sites.c`; the existing field/row geometry.
- **Test scenarios:**
  - A 40-character site name: the fitted name ends in `..` at or before 306, and the host starts at 318.
  - Six normal site rows: the name and host positions are unchanged.
  - A long LOGIN username on the SITES card and on the SITE EDITOR preview: the value ends at 928 and starts after the `LOGIN` label's right edge + 12; it does not touch the label.
  - A 128-character SITE EDITOR host: the value ends at 928, starts after the label's right + 12, and the full row stays inside the panel.
  - A short name/host pair: the values still right-align at 928 with no movement.
  - A 45-character IPv6 client address: the fitted run stays inside 596..928 and no text leaves the client panel.
  - `Covers AE5, AE6`.
- **Verification:** `test_render_screens` passes with the long fixtures; the host preview shows no overlap; the fix-build server/site-editor states confirm.

### U8. Record the pass and prove it on the console

- **Goal:** The decisions, design, fix index, verification record, plan index, string manifest, console evidence, board, and status block all match the code.
- **Requirements:** R13, R14, R15.
- **Dependencies:** U1-U7.
- **Files:** `docs/DECISIONS.md`, `docs/DESIGN.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, `docs/plans/README.md`, `docs/design/README.md`, a dated `docs/design/2026-12-10-ui-fix-console-*.png` set, `docs/design/2026-11-08-server-a-states.html`, `tools/preview/preview.c`, `tools/test/text_zone_manifest.txt`, `tools/test/check_ui_semantics.py` if a pinned string changes, `PROJECTS.md`, `README.md`, `docs/PROJECT.md`, `AGENTS.md` (the status block), and `BUILD_NUMBER`.
- **Approach:**
  - Update D155 (added with the plan): the alpha-blended mask quads and fallback, the shim's ONE/ONE model (textures and rectangles), the trace flag, and the evidence class (vendor source plus the console photos). Leave D149-D150 as history; D149 points 2 and 5 are the superseded mechanism and host-parity claim.
  - Update DESIGN.md's emission wording at line 198, the standard legend at 392 for the remote VPK `INSTALL` and the corrected dock hints, the server Dock and legend bullet for `X TO EDIT PORT`, the STATUS address bullet (line 725) for the attached colon and its x, the confirm count at 1025, and the SITES row budget; the one-outline text already matches the fix. Set the server states sheet's `:port` x offset to zero.
  - Add FIXES rows for the mask blend, the pane stroke, the workspace verb and dock hints, the port focus, the confirm singular, the actions copy, the address format, the SITES/card/editor fits, each with its HW/HOST status. Add the fix build as the current artifact in the FIXES current-state block and demote b135.
  - Update VERIFICATION: M9's b135 PASS covers the old pixels; add a console observation or a new UI row that names the falloff, the one stroke, `X OPEN`/`X INSTALL`, `EDIT PORT`, the singular, and the address, so the fix does not sit under a stale PASS.
  - Regenerate the manifest with `python3 tools/test/check_text_size.py --write-manifest` after the font-call changes; run the UI-semantics gate; keep the `docs/design/ui-polish/` PNGs untouched.
  - Build the fix (b136 at writing; if another source-changing build lands first, use its number), flash it, capture the seven original screen states plus the server port-focus state, and record the VPK, SHA-256, commit, console, and the observations. The host preview is a regression check, not the fix evidence; the console photos and the trace/blend test are the evidence. A tint-alpha fallback that changes the mechanism needs a second build and flash; record both.
  - Update the status block across README/AGENTS/PROJECT (the docs gate syncs them), the plans index, the design index, and the PROJECTS board; keep the `verified` claim scoped to the b135 functional matrix and add the regression fix and the fix-build evidence rather than silently reusing b135's visual claim.
  - Sweep for the outdated `SEND` hints, `1 ITEMS`, the displaced `MARKS OR THIS ITEM TO CLIPBOARD. THEN PASTE.` sentence, direct `port_focus` writes, `tools/preview/preview.c`'s old field, the old `+6.0f` port offset, and the dead `draw_set_additive`; remove what the units left.
- **Patterns to follow:** The b135 VERIFICATION row, the D140-D154 decision format, the FIXES HW/HOST/PENDING index, the `docs/design/README.md` sheet index, and the `./build.sh`/`send.sh` artifact rules.
- **Test scenarios:**
  - The docs gate passes; every new string is classified in the manifest; the manifest check fails on a stale entry before it passes on the regenerated file.
  - The console sheet shows the before photos and the fix-build after states; its index row resolves.
  - The fix-build VPK is the only artifact in `build/`, its build number is the next one, and the SHA/commit are recorded.
  - The seven console states plus the port focus match the acceptance examples; the FIXES rows move from PENDING/HOST to HW.
  - The sweep finds no outdated `SEND` hint, `1 ITEMS`, displaced consequence sentence, direct `port_focus` write, old preview field, or unused `draw_set_additive`.
  - The status block, plans index, design index, and PROJECTS board carry the fix and the fix-build evidence; the two bind-failure preview states render with the documented caveat.
  - `Covers AE1-AE6` on the console; AE7 is the host shim test from U1.
- **Verification:** `./tools/test/run.sh`, `./tools/test/asan.sh`, `./tools/test/tsan.sh`, `python3 tools/check_docs.py --root .`, and `./build.sh` pass; the fix-build flash produces the evidence; the plan, FIXES, VERIFICATION, and status block are updated.

---

## Verification Contract

| Command | Proves |
|---|---|
| `./tools/test/run.sh` | The layering, docs, text-size, UI-semantics, worker-stack, and host suites, including the new mask blend, shim, trace, stroke, legend, port-focus, confirm, copy, address, and fit tests |
| `./tools/test/asan.sh` and `./tools/test/tsan.sh` | The project's sanitizer convention for a build handed to hardware; the changed draw path has no new allocation or thread surface |
| `./tools/preview/run.sh` | All 91 states still render without a visual regression; it is a regression check, not the evidence that the console blend is fixed |
| `python3 tools/check_docs.py --root .` | The decisions, design, fixes, verification, plan index, design index, and links stay consistent |
| `./build.sh` | The fix build builds one uniquely named VPK through the stack gate with no new header outside the allowed list |
| The fix-build console pass | The seven screen states plus the port focus show the falloff, one stroke, `X OPEN`/`X INSTALL`, `EDIT PORT`, `1 ITEM`, the corrected consequence, and one address format; the FIXES rows carry the HW evidence |

## Definition of Done

- The console shows the wordmark pool, the band strip, the active-pane bloom, the editor focus, and the missing-mask fallback as falloffs or the settled flat wash, not solid quads.
- The host shim models the console's ONE/ONE additive paths and the alpha path; the trace records the blend state; a gray-field test distinguishes them; the tests no longer assert the old additive semantics.
- The active pane has one 1 px stroke; the workspace legend says `OPEN` or `INSTALL` by row; the server port focus, `EDIT PORT`, and dock hint are reachable through the reducer; the confirm count singularizes; the COPY/MOVE consequence is grammatical; the STATUS and LISTEN addresses match.
- The SITES name gutter and the SITES/card/editor/server value fits hold for the long fixtures.
- The settled composition values in Scope Boundaries are untouched and recorded as follow-ups; the palette, type ladder, rhythm, and input map are unchanged.
- The docs, decisions, FIXES, VERIFICATION, plans index, design index, string manifest, status block, and PROJECTS board carry the pass and the fix-build evidence; M9's b135 visual PASS is corrected or superseded.
- The fix build is the one artifact in `build/`, its number is the next source-changing number (b136 at writing; a different number if another build lands first), and the unstripped ELF is kept for the console run.
- No abandoned experiment, dead `port_focus` field, unused `draw_set_additive`, stale `SEND` hint, `1 ITEMS`, displaced consequence sentence, or new dead helper remains in the diff.
- The host suite, sanitizers, preview, docs gate, and build pass; the console row is PASS on the fix build, or PENDING with the operator's reason if the release session blocks the flash.
