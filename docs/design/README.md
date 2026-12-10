# Design documents and mockups

This folder holds the screen-by-screen design pass for vitaFTPShell. The visual
phase is complete; the sheets below are the record. `docs/DESIGN.md` is the
settled layout authority.

## What belongs here

- rough wireframes and direction-only mockups;
- screen-by-screen notes from the user review;
- settled layout decisions that update `../DESIGN.md`;
- reference images or rendered states that are worth keeping.

## Naming

- Notes: `YYYY-MM-DD-<screen-or-topic>.md`
- Images: `YYYY-MM-DD-<screen-or-topic>-<state>.png`

## Process

1. Use `frontend-design` to create rough options.
2. Label them as direction-only; do not imply final colors or pixel geometry.
3. Review one screen at a time with the user.
4. Record the chosen direction in `../DESIGN.md` and, when it is a real decision,
   in `../DECISIONS.md`.
5. Hand the settled geometry to the implementation plan.

## Constraints

The visual language is the COCKPIT design system, restated in
[`../DESIGN.md`](../DESIGN.md) and `src/gfx/theme.c`. The project inherits its
palette, type scale, spacing scale, panel chrome, and restraint rules. Do not
invent a second alert colour, a new type size, or a decorative icon.

## Index

| Date | File | State |
|---|---|---|
| 2026-11-08 | [WORKSPACE directions](2026-11-08-workspace-directions.html) | Three direction-only compositions; A was chosen |
| 2026-11-08 | [A — two ledgers](2026-11-08-workspace-a.png) | Direction A render, 1920×1088 |
| 2026-11-08 | [B — one instrument](2026-11-08-workspace-b.png) | Direction B render, 1920×1088 |
| 2026-11-08 | [C — focus](2026-11-08-workspace-c.png) | Direction C render, 1920×1088 |
| 2026-11-08 | [A states](2026-11-08-workspace-a-states.html) | Six WORKSPACE states; direction A, settled |
| 2026-11-08 | [A idle](2026-11-08-workspace-a-idle.png) | Two marked, dock idle |
| 2026-11-08 | [A transferring](2026-11-08-workspace-a-transferring.png) | Download at 42% |
| 2026-11-08 | [A done](2026-11-08-workspace-a-done.png) | Batch complete, destination refreshed |
| 2026-11-08 | [A failed](2026-11-08-workspace-a-failed.png) | Data channel timed out, session healthy |
| 2026-11-08 | [A disconnected](2026-11-08-workspace-a-disconnected.png) | Control channel lost, reconnect offered |
| 2026-11-08 | [A empty and reading](2026-11-08-workspace-a-empty-reading.png) | Empty local folder, remote listing loading |
| 2026-11-08 | [SITES directions](2026-11-08-sites-directions.html) | Three compositions; direction C chosen, A and B rejected |
| 2026-11-08 | [SITES A](2026-11-08-sites-a.png) | Ledger + detail + password note |
| 2026-11-08 | [SITES B](2026-11-08-sites-b.png) | Single ledger + summary strip |
| 2026-11-08 | [SITES C](2026-11-08-sites-c.png) | Hero site card + full table |
| 2026-11-08 | [SITES C states](2026-11-08-sites-c-states.html) | First run, populated, empty, login failed, save unavailable |
| 2026-11-08 | [SITES C first run](2026-11-08-sites-c-first-run.png) | Seeded FTP.GNU.ORG |
| 2026-11-08 | [SITES C populated](2026-11-08-sites-c-populated.png) | Six sites, HOME NAS selected |
| 2026-11-08 | [SITES C empty](2026-11-08-sites-c-empty.png) | No sites |
| 2026-11-08 | [SITES C login failed](2026-11-08-sites-c-login-failed.png) | 530 reply on the card |
| 2026-11-08 | [SITES C save unavailable](2026-11-08-sites-c-save-unavailable.png) | In-memory list |
| 2026-11-08 | [SITE EDITOR directions](2026-11-08-site-editor-directions.html) | Three field layouts; direction A chosen, B and C rejected |
| 2026-11-08 | [SITE EDITOR A](2026-11-08-site-editor-a.png) | Preview card + field table |
| 2026-11-08 | [SITE EDITOR B](2026-11-08-site-editor-b.png) | Single tall form |
| 2026-11-08 | [SITE EDITOR C](2026-11-08-site-editor-c.png) | Two-column form |
| 2026-11-08 | [SITE EDITOR A states](2026-11-08-site-editor-a-states.html) | New, clean edit, invalid, first save |
| 2026-11-08 | [Editor new anonymous](2026-11-08-site-editor-a-new-anonymous.png) | Default new site |
| 2026-11-08 | [Editor clean edit](2026-11-08-site-editor-a-edit-clean.png) | Existing site, no changes |
| 2026-11-08 | [Editor invalid](2026-11-08-site-editor-a-invalid.png) | Empty required name |
| 2026-11-08 | [Editor first save](2026-11-08-site-editor-a-first-save.png) | Password warning before saving |
| 2026-11-08 | [SERVER directions](2026-11-08-server-directions.html) | Three compositions; direction A chosen, B and C rejected |
| 2026-11-08 | [SERVER A](2026-11-08-server-a.png) | Console: status, warning, client |
| 2026-11-08 | [SERVER B](2026-11-08-server-b.png) | Bands: status, warning, client |
| 2026-11-08 | [SERVER C](2026-11-08-server-c.png) | Instrument: one panel |
| 2026-11-08 | [SERVER A states](2026-11-08-server-a-states.html) | Off, starting, on, browsing, transferring, bind failure |
| 2026-11-08 | [Server off](2026-11-08-server-a-off.png) | Launch state |
| 2026-11-08 | [Server starting](2026-11-08-server-a-starting.png) | Listener binding |
| 2026-11-08 | [Server on, no client](2026-11-08-server-a-on-idle.png) | Running alone |
| 2026-11-08 | [Server browsing](2026-11-08-server-a-browsing.png) | One client browsing |
| 2026-11-08 | [Server transferring](2026-11-08-server-a-transferring.png) | One client uploading |
| 2026-11-08 | [Server bind failed](2026-11-08-server-a-bind-failed.png) | Port in use |
| 2026-11-08 | [ACTIONS directions](2026-11-08-actions-directions.html) | Three compositions; direction A chosen, B and C rejected |
| 2026-11-08 | [ACTIONS A](2026-11-08-actions-a.png) | Action ledger + target |
| 2026-11-08 | [ACTIONS B](2026-11-08-actions-b.png) | Single action table |
| 2026-11-08 | [ACTIONS C](2026-11-08-actions-c.png) | Pane-mode actions |
| 2026-11-08 | [ACTIONS A states](2026-11-08-actions-a-states.html) | Local single, local multi, remote single, protected root |
| 2026-11-08 | [Actions local single](2026-11-08-actions-a-local-single.png) | No marks, copy/move dim |
| 2026-11-08 | [Actions local multi](2026-11-08-actions-a-local-multi.png) | Three marks, copy/move to this folder |
| 2026-11-08 | [Actions remote single](2026-11-08-actions-a-remote-single.png) | Download to the local pane |
| 2026-11-08 | [Actions protected](2026-11-08-actions-a-protected.png) | Volume root, destructive actions dim |
| 2026-11-08 | [CONFIRM directions](2026-11-08-confirm-directions.html) | Three placements; direction A chosen, B and C rejected |
| 2026-11-08 | [CONFIRM A](2026-11-08-confirm-a.png) | Centered interrupt |
| 2026-11-08 | [CONFIRM B](2026-11-08-confirm-b.png) | Bottom sheet |
| 2026-11-08 | [CONFIRM C](2026-11-08-confirm-c.png) | Full screen |
| 2026-11-08 | [CONFIRM A states](2026-11-08-confirm-a-states.html) | Short delete, long delete, conflict, cancel, stop, discard |
| 2026-11-08 | [Confirm delete 3](2026-11-08-confirm-a-delete-3.png) | Short list |
| 2026-11-08 | [Confirm delete 12](2026-11-08-confirm-a-delete-12.png) | Five-row scrolling list |
| 2026-11-08 | [Confirm conflict](2026-11-08-confirm-a-conflict.png) | Three options |
| 2026-11-08 | [Confirm cancel](2026-11-08-confirm-a-cancel-download.png) | Cancel a transfer |
| 2026-11-08 | [Confirm stop](2026-11-08-confirm-a-stop-server.png) | Stop during a write |
| 2026-11-08 | [Confirm discard](2026-11-08-confirm-a-discard-changes.png) | Discard editor changes |
| 2026-11-08 | [TEXT ENTRY](2026-11-08-text-entry.html) | IME contract, cancelled, unavailable |
| 2026-11-08 | [Text entry open](2026-11-08-text-entry-open.png) | System keyboard contract |
| 2026-11-08 | [Text entry cancelled](2026-11-08-text-entry-cancelled.png) | Field unchanged |
| 2026-11-08 | [Text entry unavailable](2026-11-08-text-entry-unavailable.png) | Inline fallback |
| 2026-11-15 | [Launcher icon](2026-11-15-launcher-icon.md) | Superseded by D103; two-arrow mark record |
| 2026-11-15 | [Launcher icon render](2026-11-15-launcher-icon.png) | 4× record, true black field |
| 2026-11-15 | [Launcher icon with bubble mask](2026-11-15-launcher-icon-bubble.png) | 4× record, 26 px corner cut |
| 2026-11-17 | [Launcher and LiveArea art](2026-11-17-launcher-art.md) | Settled: file stack, workspace banner, boot frame (D103, D104) |
| 2026-11-17 | [Launcher art record](2026-11-17-launcher-art.html) | The four shipped assets at true size |
| 2026-11-17 | [Local workspace states](2026-11-17-local-workspace-states.html) | Both-local workspace, seven-mount ALL DRIVES, seven-row ACTIONS |
| 2026-12-01 | [UI type and assets](2026-12-01-ui-type-assets.md) | Before/after, row anatomy, tofu box, and the 19 masks; D105 as built |
| 2026-12-02 | [PGF type system](2026-12-02-pgf-type.md) | Role scale, per-call track, and the host result; the device measurement is pending; D113 |
| 2026-12-02 | [PVF type system](2026-12-02-pvf-type.md) | Historical: D115's one native 18 px size, the load ladder, and the measurement sheet; superseded by D121 |
| 2026-12-02 | [Two-zone type sheets](two-zone-type/index.html) | D121: the fixed-chrome stencil ladder and the PVF reading zone, with before/after screen records |
| 2026-12-02 | [Preview card — image](2026-12-02-preview-card-image.png) | Direction only: 3:2 photo fitted, local |
| 2026-12-02 | [Preview card — text](2026-12-02-preview-card-text.png) | Direction only: UTF-8 text, scroll rail |
| 2026-12-02 | [Preview card — archive](2026-12-02-preview-card-archive.png) | Direction only: entry list, breadcrumb, entry cursor |
| 2026-12-02 | [Preview card — folder](2026-12-02-preview-card-folder.png) | Direction only: peeking into a folder without entering it |
| 2026-12-02 | [Preview card — hex](2026-12-02-preview-card-hex.png) | Direction only: hex and ASCII fallback |
| 2026-12-02 | [Preview card — remote](2026-12-02-preview-card-remote.png) | Direction only: progressive fill on the network lane |
| 2026-12-02 | [Preview card — VPK](2026-12-02-preview-card-vpk.png) | Direction only: a VPK listed as the ZIP it is |

The HTML sheets draw at 1:1 with the real 5×7 face; open them in a browser. The
PNGs are the same canvases at 2× for records.

**2026-11-15 amendments:** the SERVER client panel reads `UP TO 4 CLIENTS` and
the server accepts four sessions with one data transfer at a time (D86). The
2026-11-15 amendment
removes the SERVER warning panel and gives the client panel the full right
column (D88). The 2026-11-08 SERVER sheets remain the historical one-client and
warning record.

**2026-11-17 amendment:** the local workspace adds the right pane's second local
view, the seven user mounts with `DRIVE RO` on `app0:` and `gro0:`, and the
right ACTIONS ledger's seventh switch row at a 360 px panel height (D96-D99).
The 2026-11-08 WORKSPACE and ACTIONS sheets remain the historical three-mount,
six-row record.

**2026-11-18 amendment:** D105 moves the workspace row to a 16×16 file icon at
`x+14`, the batch square and the red risk diamond to the `x+31` rail, the name to
`x+42`, and filenames to Spleen 6×12 at 1.5. The 2026-11-17 local-workspace
sheet and the earlier workspace sheets predate the row; they remain the layout
record.

**2026-12-02 preview card (settled by D116):** the six sheets below render the
preview card over the shipped workspace, through the real draw and font
primitives. They are the directional record of the card now settled by D116:
the card covers the pane region at `{18, 76, 924, 352}`, the header, dock, and
legend are the shipped chrome, and the card's own legend replaces the workspace
legend while it is open. The sheets still read `[X] OPEN/SEND` and
`X TO UPLOAD`; the shipped chrome now reads `[X] OPEN` and
`△ ACTIONS TO TRANSFER`. The live layout is `../DESIGN.md` § PREVIEW.

| 2026-12-09 | [TEXT EDITOR](2026-12-09-text-editor.html) | Ninth surface: line list, six-row rail, find/replace cards, dirty close, queued cancel, ACTIONS counts |
| 2026-12-10 | [UI polish](2026-12-10-ui-polish.html) | The 91-state host render set on the shared rhythm: all nine screens, the two-line header, the re-sorted ledger, and the editor's seven states (D140-D148) |
| 2026-12-10 | [UI emission before and after](2026-12-10-ui-emission.html) | The mask emission pass at 2×: wordmark glow, active-pane bloom, strip falloff, and editor focus, with the declined MSAA and vector routes (D149-D153) |
| 2026-12-10 | [Emission before — workspace](2026-12-10-emission-before-workspace.png) | Pre-polish 2×: four wordmark offset copies, two pane outline passes, flat strip wash |
| 2026-12-10 | [Emission after — workspace](2026-12-10-emission-after-workspace.png) | Post-polish 2×: one 0.12 wordmark glow and one 12 px active-pane bloom |
| 2026-12-10 | [Emission before — two lanes](2026-12-10-emission-before-two-lanes.png) | Pre-polish 2×: flat band strips and the five-run local badge |
| 2026-12-10 | [Emission after — two lanes](2026-12-10-emission-after-two-lanes.png) | Post-polish 2×: 0.06-to-0.02 strip falloff and the `LOCAL n/m` badge |
| 2026-12-10 | [Emission before — editor](2026-12-10-emission-before-editor.png) | Pre-polish 2×: no focus bloom and an unbanded rail heading |
| 2026-12-10 | [Emission after — editor](2026-12-10-emission-after-editor.png) | Post-polish 2×: one cyan focus fade, the rail's compact band, and the two-line header |
| 2026-12-10 | [UI regression fix console evidence](2026-12-10-ui-fix-console.md) | The seven pre-fix console photos of the solid emission and confirmed defects; the fix-build after states passed on 2026-12-10 (PCH-1000); the after photos are not attached |

**2026-12-03 README renders (host renders, source `5a562f4`, regenerated
2026-12-10 from the UI-polish review-fix tree):** fourteen 1920×1088 renders
from `tools/preview/run.sh <dir> 2` for the public README. They are host renders
through the preview shim — the reading-zone type is the Spleen stand-in, not
the shipped PVF raster — and are not hardware screenshots. Re-render from the
released commit before tagging a release (see `../RELEASING.md`); this set was
regenerated after the UI polish merge.

| 2026-12-03 | [README workspace active](2026-12-03-readme-workspace-active.png) | Host render: workspace with an active transfer dock |
| 2026-12-03 | [README workspace two lanes](2026-12-03-readme-workspace-two-lanes.png) | Host render: both transfer lanes running |
| 2026-12-03 | [README workspace local-local](2026-12-03-readme-workspace-local-local.png) | Host render: second local view in the right pane |
| 2026-12-03 | [README folder-transfer conflict](2026-12-03-readme-confirm-conflict.png) | Host render: folder-transfer conflict prompt |
| 2026-12-03 | [README preview text](2026-12-03-readme-preview-text.png) | Host render: preview card over a text file |
| 2026-12-03 | [README remote clipboard armed](2026-12-03-readme-actions-remote-armed.png) | Host render: ACTIONS ledger with an armed remote clipboard |
| 2026-12-03 | [README server on](2026-12-03-readme-server-on-client.png) | Host render: FTP server on with a client |
| 2026-12-03 | [README archive compress](2026-12-03-readme-actions-local-compress.png) | Host render: COMPRESS TO ZIP on a marked set |
| 2026-12-03 | [README archive extract card](2026-12-03-readme-preview-archive-root.png) | Host render: floating card EXTRACT over an archive listing |
| 2026-12-03 | [README install card](2026-12-03-readme-confirm-install.png) | Host render: single VPK install confirmation, FULL permission |
| 2026-12-03 | [README install batch](2026-12-03-readme-confirm-install-batch.png) | Host render: INSTALL ALL batch confirmation |
| 2026-12-03 | [README full drive list](2026-12-03-readme-workspace-drives-full.png) | Host render: model-gated ALL DRIVES rows with DRIVE RO |
| 2026-12-03 | [README install dock](2026-12-03-readme-dock-promoting.png) | Host render: install dock in PROMOTING |
| 2026-12-03 | [README text editor](2026-12-03-readme-text-editor-dirty.png) | Host render: text editor with an edited local file and dirty marker |
