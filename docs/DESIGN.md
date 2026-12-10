# Design

**Status:** all screens are settled: WORKSPACE, SITES, SITE EDITOR, SERVER,
ACTIONS, CONFIRM, TEXT ENTRY, and TEXT EDITOR. The design phase is complete and the
architecture plan is written. The risk mark landed after the close (D31); the
high-risk confirmation was retired by D87, and the 2000-row cap's `FIRST 2000`
notice remains. The 2026-11-17 local-workspace amendment adds ALL DRIVES,
the right pane's local view, and the duplicate confirm (D96-D99); the 2026-12-09
VitaShell-parity amendment widens the mount table to the model-gated system
drives and keeps save data out.
The 2026-12-03 amendment gives the preview, the password card, and every
CONFIRM prompt one floating card shell (R35-R37). The 2026-12-09 text-editor
amendment adds the ninth surface, the six-row rail, the find/replace cards, and
the `[□] EDIT` key (D130-D136). The 2026-12-10 UI-polish amendment moves all
nine screens onto one vertical rhythm, one heading role, one two-line header
grid, and one 928 right edge (D140-D148); the text editor joins that pass as the
ninth screen. The fixed constraints below bind every screen.

## Visual authority

This document is the layout authority for vitaFTPShell. It inherits the COCKPIT
design system — palette, type scale, spacing scale, panel anatomy, and restraint
rules — restated in the fixed constraints below and in `src/gfx/theme.c`. Where
a value is not restated, the theme constants are authoritative. Any change to a
settled value is a design change and needs a numbered decision.

## Fixed now

- **Screen:** 960×544, no scaling. The Vita's display is the only target.
- **Field:** true black `C_FIELD`. Panels use `C_PANEL`.
- **Palette:** `C_FIELD`, `C_PANEL`, `C_HAIR`, `C_DIM`, `C_WHITE`, `C_YELLOW`,
  `C_CYAN`, `C_GREEN`, `C_GREEN_DIM`, `C_RED`. Yellow marks network activity,
  warnings, waiting local work, and the batch mark; cyan marks the cursor row
  and a running local job; red marks a failure, a refusal, and the high-risk
  diamond (D105).
- **Type:** D121. The UI has two zones. The fixed chrome draws the 5x7 stencil
  at the pre-D113 ladder: HERO (5.0 px: the server state and ACTIONS count),
  EMPHASIS (3.0 px: server readouts, the confirm title and warning), TITLE
  (2.0 px: panel titles, dock words, the header screen name, pane titles, and
  the card band's labels), LABEL (1.5 px: labels, values, status lines, and
  dock readouts), and SMALL (1.5 px: the legend and header status). The wordmark
  draws the stencil at 4.0 with its halo and chroma. The reading zone draws the
  console's PVF face at 18 px, the native raster, at 1.0: READING (18 px:
  names, paths, hosts, the two workspace panes, the preview card's body, and
  user-typed names). Hierarchy inside a zone comes from colour, case, tracking
  (1 px for the screen name, 2 px for panel titles and dock words), and
  placement; no fixed-copy size sits between the five steps.
  User-typed names stay on PVF 18: CONFIRM item names and user-typed context,
  SITES selected-site and row names, hosts, the LOGIN username, the SITE EDITOR
  name, host, and USERNAME value, the SERVER client path, the ACTIONS path,
  destination, target name, and the PREVIEW row's filename description, the
  dock filename subject and path, the preview card's selected-row name and
  folder line, and the header site host. The local dock badge draws `LOCAL n/m`
  on the stencil at 1.5 and never carries the local filename while both lanes
  run; the network lane already owns the subject (D147). Runtime server
  replies, the SERVER error line, the SITES footer, the dock
  line-three message, and the SERVER client address draw the stencil at their
  recorded step when every codepoint has an exact 5x7 glyph, and PVF 18 at the
  same baseline otherwise. The pane band's error line stays PVF.
  The 5x7 stencil is the fixed chrome face and the failure fallback. The PVF
  load carries a Latin group and a Japanese/CJK group, and a refused codepoint
  draws one box; M36 records the box count. The name column targets 35 kept
  characters beside a six-character value; a measured shortfall is recorded and
  accepted when the value column and the `..` fit hold (D114). The D95
  measurement records the native raster and ascent; if the ascent differs from
  the working value, the leading pass re-runs before the rows are signed off.
  The per-screen lines below record the two-zone steps; they are the ladder
  reference, not a D105-only map.
- **Provenance:** D105 landed the reading face and the icon masks; D113
  replaced the type system with the PGF port; D115 replaced D113's face and
  six-size ladder with one native PVF size at 18 px; D121 supersedes D115's
  one-size rule and D113's ladder retirement with the two-zone split, the
  user-typed name exception, the runtime per-string fallback, and the band
  retirement. D113's wordmark, failure gate, and preview rule and D114's CJK
  and kept-name gates carry forward. The D95 measurement of the native raster,
  the ascent, CJK coverage, and the kept-name count is PENDING.

## Shared rhythm

Every screen reads one token set from `src/gfx/layout.h` and one rule colour
from `src/gfx/theme.h`; no screen carries its own band height, row pitch, right
edge, or rule colour (D140).

| Token | Value | Use |
|---|---|---|
| `LAYOUT_BAND_STRIP_H` | 22 | the tinted label strip that carries a title and its metric |
| `LAYOUT_BAND_H` | 52 | the full band: strip, subject or path line, closing rule |
| `LAYOUT_BAND_COMPACT_H` | 29 | the compact band: strip, closing rule |
| `LAYOUT_ROW_H` | 32 | list rows on the panes, SITES, SITE EDITOR, and preview entry lists |
| `LAYOUT_ACTIONS_ROW_H` | 30 | one ACTIONS ledger row |
| `LAYOUT_INSET` | 14 | every run, rule, and body edge inside a panel |
| `LAYOUT_RIGHT` | 928 | the shared right edge in a full-width panel |
| `LAYOUT_FLOOR_CLEARANCE` | 8 | the minimum gap between the last list row and its panel floor |
| `LAYOUT_CARD_TITLE_H` | 34 | the floating card's filled title bar |
| `LAYOUT_CARD_BODY_INSET` | 14 | the card body's left, right, and bottom inset |
| `LAYOUT_CARD_KEYCAP_Y` | 7 | the card's right keycap inside its bar |
| `C_RULE` | `0x30333F` | the one rule colour, visibly distinct from the panel fill |

The full band draws the 22 px strip at the panel's 14 px inset, the title at
`+4` and the metric at `+4`, the subject on the 36.5 baseline (draw origin 23,
`y+23`), and the 1 px `C_RULE` at `height-1`. The compact band draws the strip
and the rule only. A panel with neither marks nor free space still draws the
strip, subject, and rule with the metric omitted. The strip wash stays the
existing 4 % white.

| Screen | Local composition | Rhythm result |
|---|---|---|
| WORKSPACE | Header `0,0,960,64`; panes `18,76,456,352` and `486,76,456,352`; dock `18,440,924,64`; legend `18,510,924,16` | Full pane band; nine 32 px rows from the body top, last bottom 416, panel floor 428, 12 px clearance |
| SITES | Selected-site card `18,76,924,110`; table `18,198,924,230` | Compact band on both; six 32 px table rows from 227, last bottom 419, floor 428, 9 px clearance |
| SITE EDITOR | Preview card `18,76,924,110`; field panel `18,198,924,230` | Compact bands; six 32 px field rows from 227, last bottom 419, floor 428, 9 px clearance |
| SERVER | Status `18,76,552,352`; client `582,76,360,352` | Compact bands; readouts right-align at 556 for the 552 px column; client facts sit on the shared inset |
| ACTIONS | Ledger `18,76,552,360`; target `582,76,360,360` | Full bands; ten 30 px rows from 128, last bottom 428, floor 436, 8 px clearance; value column ends at 556 |
| CONFIRM | Safe area `180,112,600,320`; 34 px card bar; body `202,155,556,255` | Five 28 px item rows from body `+24`; count `+166`; warning `+178`; 40 px options at body `+209` |
| PREVIEW | Safe area `18,76,924,352`; frame `26,84,908,336`; body `40,119,880,287` | 34 px band; 253 px content; nine 26 px lines |
| PASSWORD | Safe area `180,122,600,300`; body `202,165,556,235` | One 34 px field at body `+56`; footer `+148`; hint `+182` |
| TEXT EDITOR | Header `0,0,960,64`; line list `18,76,700,352`; rail `730,76,212,352` | Line list draws no band: fifteen 22 px rows from 76, last bottom 406, floor 428, 22 px clearance; rail takes the compact band and six 30 px rows from 105 |
| FLOATING CARD | Frame floats 8 px inside its safe area; shadow offset 6 px | 34 px filled bar with a 4 px leading accent edge, body inset 14, `C_RULE` hairline at frame `y+34` |

The settled off-scale values are named exceptions, not invitations:
`22` for the editor's line pitch and band strip, `26` for the preview body's
line pitch, `28` for the confirm item pitch and the hero chamfer, `30` for the
ACTIONS row and the editor rail, `34` for the card bar, `6` for the card
shadow offset, and `12` for `LAYOUT_GLOW_H`, the emission ramp above a lit
panel — a depth value, not a layout rhythm token. Every other inset and gap
stays on the 4 px scale.

## WORKSPACE

Direction A: two equal ledgers with a full-width dock (D17). The six states are
in [`design/2026-11-08-workspace-a-states.html`](design/2026-11-08-workspace-a-states.html).

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Header | 0 | 0 | 960 | 64 |
| Local pane | 18 | 76 | 456 | 352 |
| Remote pane | 486 | 76 | 456 | 352 |
| Transfer dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

Margin 18; pane gutter 12; dock gap 12; legend gap 8. Panes are satellites: a
14 px top-right chamfer, `C_PANEL` fill, 1 px outline at 45 % cyan.

### Pane

- **Root:** a local view with no folder yet shows `ALL DRIVES`, a virtual root
  that lists every mounted volume in table order: `ux0:`, `ur0:`, `uma0:`,
  `imc0:`, `gro0:`, `grw0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`,
  `tm0:`, `ud0:`, `sd0:`, `xmc0:`, `host0:`. Save data (`savedata0:`) never
  appears. The row is model-gated by the mount stat: a PCH-1000 has no
  `imc0:`, a retail console has no `sd0:`/`host0:`, and `xmc0:` appears only
  when that spelling is mounted. An absent mount is an absent row, not an
  error; the list is rebuilt on entry, so a mount inserted or removed while it
  is open appears on the next entry. Entering a volume lists its root; Circle at
  a volume root returns to `ALL DRIVES`. Neither the virtual root nor a volume
  root carries a `..` row. Copy, move, rename, and delete are unavailable at
  the virtual root; new folder is unavailable there too. A volume root is
  protected against rename and delete, but new folder is allowed inside it.
  `gro0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`,
  `sd0:`, and `host0:` are read-only: the row value reads `DRIVE RO`, and a
  write, create, paste, rename, move, delete, upload destination, extract
  destination, or download destination there is refused with `READ-ONLY
  MOUNT`; COPY, INSTALL, and reads stay live. A read-only volume refuses
  `NEW FOLDER`, `NEW TEXT FILE`, `PASTE`, `RENAME`, `MOVE`, `DELETE`,
  `EXTRACT`, and `COMPRESS TO ZIP` with the same words. Each volume row carries
  its storage class icon: a card for `ux0:`, `imc0:`, and `xmc0:`, a drive for
  `ur0:`, `uma0:`, `app0:`, and the system/dev mounts, and a game card for
  `gro0:` and `grw0:` (D105).
- **Band:** the full 52 px band. The title draws at `y+4` in `TEXT_TITLE`,
  tracked 2; the reading path draws at `y+23` (PVF 18, draw origin 23.0,
  baseline 36.5); the error line, `FIRST 2000`, and the mark counts are PVF 18;
  the 1 px `C_RULE` closes the band at `y+51`; rows start at `y+52`.
- **Row:** 32 px pitch; nine visible. A 16×16 icon at `x+14`, `y+7` (D105). Name
  at `x+42` in PVF 18, top `y+10` on the 22 px baseline. Type, size, or the
  read-only value right-aligned at `x+w-14` (PVF 18): `DIR`, `UP`, `ASIDE`,
  `DRIVE RO`, a size, or `--`. A kept `.vftp.old` or `.vtps.old` copy draws `ASIDE`
  in yellow instead of a size, so the debris is reachable and never mistaken
  for the user's file (D81, D165). The batch square is 6×6 at `x+31`, `y+18`; the red risk
  diamond is 8×8 at `x+31`, `y+4`; the scrollbar is 2 px at `x+w-6`. The name
  column starts at `x+42` on every row so names stay aligned when a risk mark
  appears. The active cursor row is a cyan slab from `x+1` to `x+w-1`, with
  near-black name and value text. On the slab the square and the diamond sit
  behind a field cutout. The inactive cursor keeps a 2 px `C_HAIR` bar at `x+8`
  and a 2.5 % wash.
- **Risk mark:** a path the shared risk table classifies high draws an 8×8
  `C_RED` diamond at `x+31`, `y+4` (D31, D105). It marks the `tai` folders and
  their contents, volume roots, the `ur0:data`, `ux0:data`, and `imc0:data`
  folders themselves, and the files that control loading. The mark never
  replaces the type or size column.
- **Truncated listing:** a directory longer than the 2000-row cap shows
  `FIRST 2000` in yellow on the band, left of the mark count. The rows shown are
  the first 2000 in the source's order.
- **Values:** a known size is white; `--`, `DIR`, `UP`, and `DRIVE RO` are dim.
  On the active cursor slab the name and value are near-black. A size the source
  does not report is never shown as zero.
- **Active pane:** one 1 px yellow outline that follows the pane chamfer, plus
  a static alpha-blended bloom just outside it; the title is yellow. The bloom
  is suppressed on a lost session. The inactive pane keeps a dim title, a
  `C_CYAN_DIM` path, a `C_HAIR` cursor bar, and a 2.5 % wash.
- **Marks:** view-scoped. Each of the three views keeps its own marks; the band
  shows the count in yellow and the total known size in white. Marks survive
  L/R and a right-pane switch; they clear when the view moves to another folder,
  at the listing begin, because a marked set belongs to the folder it was made
  in (D166). A reload of the same folder keeps them. They clear at the terminal
  of a batch that used them, on done, partial, cancelled, or failed, in both
  panes; a single-row operation leaves them untouched (D156). They also clear
  when the view's connection changes, or when the user unmarks each row. The
  clipboard is consumed by its paste: the set the paste started with is gone at
  its terminal, and a COPY set does not survive its paste (D156).
- **Identity:** the remote band shows the site and path; a local band shows the
  path and free space and is titled `LOCAL` (both local views carry the same
  title; position and the active outline tell them apart). The site identity
  also stays in the header (D19).
- **Action failure:** a refused or failed action replaces the path with the
  error in red, fitted with `..`; it clears on the next workspace key or a
  successful listing. A failed listing keeps its centered `LISTING FAILED`; a
  lost session keeps its centered detail (D68).
- **Truncation:** names and paths end in `..`. A path too deep for the band is
  shown in full in ACTIONS, which is still to be designed.

### Pane views

The left pane is always local. The right pane shows one of two views: the FTP
session (`REMOTE`) or a second local browser (`LOCAL`). Each view keeps its own
folder, cursor, scroll, marks, and listing; the switch is a view change, not a
disconnect, so the session and a running transfer survive it (D97). The right
local view opens at `ALL DRIVES` the first time and returns to its last folder
for the session; a folder that no longer exists falls back to `ALL DRIVES` when
the failure is found. Both local bands read `LOCAL`.

With both panes local, the right pane is a full peer of the left: the same
actions, marks, free space, protection, and one shared clipboard. UPLOAD is dim
on both with `NO REMOTE VIEW`, and that reason wins over `NO SELECTION`. The
mode is session state; every launch starts left local plus right remote, and
neither the mode nor the right local folder is persisted (D97). The historical
both-local sheet draws seven mounts, the right local view, and the then
seven-row ledger in
[`design/2026-11-17-local-workspace-states.html`](design/2026-11-17-local-workspace-states.html);
the live ledger counts are in ACTIONS.
The remote ledger follows the operation-class order and the counts in the
ACTIONS section, and it scrolls in place (R22, D145).

### Header

The header is a fixed two-line grid, laid out inward from the shared 928 right
edge (D142).

| Item | Position | Type |
|---|---|---|
| Wordmark `VITAFTPSHELL` | 18, 8 | stencil 4.0, yellow, COCKPIT halo and chroma |
| Screen name | 18, 42 | stencil 2.0, tracked 1, white |
| Address, line one | right 928, y 22 | host PVF 18 cyan; `:port` stencil 1.5 `C_CYAN_DIM` on the 25.5 baseline |
| State and server, line two | right 928, y 46 | both stencil 1.5: `CONNECTED` green / `NOT CONNECTED` dim, then `SERVER` dim, `ON` green / `OFF` dim, `n CLIENT(S)` white |

Line one is one address, `host:port`, ending on 928; line two carries the
connection state beside the server block. With no site selected, line one is
empty and line two carries the state alone. No element is allowed to land on
another when a host is fitted.

The wordmark is the only loud element; the halo and chroma are the only glow
allowed outside the hazard band. The screen name, port, connection state, and
server line are fixed chrome; the host is a user-typed name on PVF 18.

### Transfer dock

- **Geometry:** 64 px strip. State word at 32, 450 (stencil 2.0, tracked 2);
  subject at +16 (stencil 2.0 for a word or count, PVF 18 for a filename);
  path PVF 18 cyan; right readouts right-aligned at 928 (stencil 1.5); a 4 px
  bar at y 473 spanning 32..928; line three at 483 (runtime text: stencil 1.5
  when exact, PVF 18 otherwise). The local badge draws `LOCAL n/m` (stencil
  1.5) right-aligned on line three and drops the filename while both lanes run,
  so the line carries four runs: bytes, percentage, rate, and the count.
- **Idle:** `IDLE` dim; the active pane and path; the mark count and total on the
  right; the action hint (`△ ACTIONS TO TRANSFER`) on line three.
- **Active:** `DOWNLOAD` or `UPLOAD` yellow; filename; `n OF m`; a yellow
  continuous bar; transferred and total bytes, percentage, and rate. A download
  total comes from the listing row and is visible before the first byte. When
  the total is unknown, the total and percentage render `--`.
- **Folder phases:** `SCANNING`, `VERIFYING`, and `DELETING` in yellow; the
  folder or source name; a count (`n FOLDERS` or `n SOURCES`); no byte bar. The
  cancel confirm follows the phase: the scan says nothing has been transferred
  or deleted, the verify says the copies stay and no source is deleted, and the
  delete says the deleted sources cannot be restored and the remaining sources
  stay. A copy that reaches its terminal is `UPLOADED` or `DOWNLOADED`; a move
  is `MOVED`; a partial keeps the verb in yellow and names the reason. When the
  report was not saved, `REPORT NOT SAVED` is appended to that reason on the
  same line.
- **Install:** `INSTALL` yellow while the package extracts, with the package
  name and the `n OF m` batch count; `PROMOTING` yellow for the package
  utility's asynchronous step, with no bar, byte count, percentage, or rate;
  `INSTALLED`, `UPDATED`, or the batch summary `N INSTALLED, M FAILED` green on
  success; `FAILED` red with the reason; `CANCELLED` white with the installed
  and failed counts beside it. A self-update adds `RESTART THE APP` on line
  three after the batch (R15, R28, R40, R42, R43).
- **Done:** the past-tense operation word — `COPIED`, `MOVED`, `DELETED`,
  `RENAMED`, `FOLDER CREATED`, `UPLOADED`, `DOWNLOADED` — green; filename; a
  full yellow bar; size and elapsed time; average rate. A batch names its item
  count (`3 ITEMS`) instead of `n OF m`, shows `n SKIPPED` when some were
  skipped, and keeps `n OF m ITEMS` when partial. An all-skipped set is
  `SKIPPED` in dim; a cancelled batch is `CANCELLED` in white. A partial set
  keeps the operation word in yellow and puts the reason on line three; a set
  where nothing succeeded reads `FAILED` in red, never the operation word in
  red. A single item omits the count. A download that lost its final reply
  after every byte arrived keeps the operation word in yellow and puts
  `FINAL REPLY MISSING` on line three; it is not `NO PARTIAL KEPT` (D89). A
  successful rename whose aside cleanup failed keeps the green operation word
  and puts `ASIDE CLEANUP FAILED - OLD COPY KEPT AS ...` on line three in
  yellow; the rename did happen, so the dock never reads `FAILED`.
- **Failed:** `FAILED` red; filename; `n OF m`; the bar stops at the failure
  point in dim; the reason in white; `NO PARTIAL KEPT` dim. A data failure leaves
  the item failed and is retried by running it again; a control failure leaves
  the reconnect to the pane.
- **No session:** `IDLE` dim; `REMOTE`; `NO MARKS`; `NO SELECTION`.
- **Both local:** `IDLE` dim; the active pane (`LOCAL`) and its path; the mark
  count and total; `X TO OPEN` or `NO REMOTE VIEW` on line three. The dock never
  reads `REMOTE` in this mode, and the legend's first key reads `[X] OPEN`.
- **Status:** a status message replaces the idle hint on line three until the
  next key: red for a failure or refusal, yellow for a warning. The rest of the
  idle dock does not change.
- **Focused dock:** only focusable when either lane has an active transfer or
  a queued item. Down from the last row enters it; the 1 px outline turns
  white; the legend becomes
  `[X] CANCEL  [O] TO LIST`; Cross opens the cancel CONFIRM; Circle returns to
  the last row. The dock’s state colours do not change.
- **Two lanes:** one local job may run beside one network transfer. The
  network lane keeps the word, bar, bytes, and rate; the local lane becomes a
  compact badge on line three, right-aligned, with the rate moved left. The
  badge carries `LOCAL n/m` and no filename, so line three has four runs:
  bytes, percentage, rate, and the count (D147). Badge
  colours: cyan running, yellow waiting on a held path, white `CANCELLING`
  while the cancel is in flight and `LOCAL CANCELLED` once it lands, red
  `LOCAL FAILED`, dim `LOCAL DONE` on a clean terminal. When the local lane is alone it takes the
  full dock with its own word, bar, bytes, and terminal, and that terminal
  persists until the next local item. A waiting local lane alone takes the full
  dock with the word `WAITING` in yellow, the subject `LOCAL`, and no bar; a
  waiting network lane shows the same panel with the subject `NETWORK`. The
  badge is drawn over every screen that draws the dock. A focused dock with both lanes asks `KEEP`, `CANCEL NETWORK`,
  `CANCEL LOCAL` (KEEP focused first); a single lane keeps the two-choice
  cancel. The single-lane cancel says the transferred file is removed and that
  KEEP leaves it running; a folder job's cancel names its phase instead: SCAN
  says nothing has been transferred or deleted, VERIFY says the copies stay and
  no source is deleted, and DELETE says the deleted sources cannot be restored
  and the remaining sources stay (R3, R14). The two-lane cancel says cancelled
  transfers remove their files. An explicit cancel discards a download even when
  every byte arrived, so the confirm never calls the file partial (D89). A
  server-mode transfer is not cancelled here; it ends through the server-stop
  confirm, so a server transfer plus a local job offers only KEEP and CANCEL
  LOCAL.
- The terminal state stays until the next transfer starts (R67). The dock is
  never modal and never covers a row.

### Pane states

- **Connecting:** the remote pane shows `CONNECTING` in yellow and `PLEASE
  WAIT` in PVF 18 while the worker resolves and connects. The SITES card says
  `CONNECTING...` in cyan. A success replaces it with the remote listing; a
  failure shows the existing not-connected/login-failed state.
- **Reading:** `READING` white PVF 18, centred in the list area. The band keeps
  the path being read. A command that fails before a listing begins (busy
  client, refused CWD, not connected) clears `READING` and returns the pane to
  the previous folder with the reason in the status/dock.
- **Empty:** `EMPTY FOLDER` dim PVF 18, centred.
- **Session lost:** `SESSION LOST` yellow PVF 18; the mapped reason in PVF 18
  dim; `X RECONNECT  O DISMISS` in PVF 18 with the keys white and the words
  dim. The block is centred; the band keeps the last path dim, the remote view's
  listing, selection, marks, and cursor memory clear, the site identity clears,
  the header reads `NOT CONNECTED`, and the dock keeps the failed transfer.
  ACTIONS offers only reconnect and switch-to-local, and a reconnect returns to
  the last path at the top of its listing.
- **Data-channel failure with a healthy control channel:** the rows stay; the
  dock shows FAILED and says the item is retried by running it again; the
  session stays connected.

### Input

- L1 selects the left local pane and R1 selects the right slot's current view,
  absolutely, in every handler; a repeated key is a no-op (D157).
- Up and Down move the active pane's selection one row. The d-pad wraps: Up on
  the first row selects the last, and Down on the last selects the first.
- D-pad Left goes to the parent and Right enters the selected folder; Right on
  a file does nothing (D157).
- The left stick is a second list control: one row per tilt, repeating every
  140 ms and accelerating to 50 ms after 600 ms held. It clamps at the first and
  last row and never wraps; the view scrolls to keep the selection visible
  (D158).
- Each folder remembers its cursor by row name. Entering by Cross or the d-pad
  restores the row, leaving puts the parent cursor on the folder row, and each
  pane holds eight folders with the least recently used evicted. The memory is
  session-scoped and clears on session loss, a volume-root change, and a view
  switch (D157).
- Down from the last row enters the dock instead of wrapping only when either
  lane has an active transfer or a queued item.
- Cross opens a directory, or opens the selected file's preview card. A package row reports the install refusal; transfers are the ACTIONS DOWNLOAD and UPLOAD rows (D116).
- Circle goes to the parent; at a volume root or `/` it says so.
- Square marks; Triangle opens ACTIONS; Start opens SERVER; Select opens SITES.
- On the session-lost state, Cross reconnects and Circle dismisses.

### Legend

- Standard: `[X] OPEN` on a folder, an up row, or a non-VPK file (a `.pkg`
  row opens its install refusal), and `[X] INSTALL` on a `.vpk` file (the
  reducer's Cross action for the cursor row; a mark never changes it), then
  `[O] UP  [□] MARK  [△] ACTIONS  L/R PANE  START SERVER  SELECT SITES`.
- Both local: `[X] OPEN`, or `[X] INSTALL` on a `.vpk`; the rest of the
  standard legend is unchanged.
- Reconnect: `[X] RECONNECT  [O] DISMISS  L/R PANE  START SERVER  SELECT SITES`.

## FLOATING CARD

The preview card, the password card, and every CONFIRM prompt draw in one
floating shell (R35-R37). The shell draws the offset shadow, the raised frame,
the 34 px filled title bar with its accent edge, the hairline, and the inset; it
returns the body rect and holds no state. The chrome is one system for every
surface: a cyan frame and a yellow stencil title. Only the title string, its
role, the optional right keycap, and the body change (D143).

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Preview safe area | 18 | 76 | 924 | 352 |
| Preview frame | 26 | 84 | 908 | 336 |
| Preview title bar | 26 | 84 | 908 | 34 |
| Preview body | 40 | 119 | 880 | 287 |
| Preview shadow | 32 | 90 | 908 | 336 |
| Confirm safe area | 180 | 112 | 600 | 320 |
| Confirm frame | 188 | 120 | 584 | 304 |
| Confirm title bar | 188 | 120 | 584 | 34 |
| Confirm body | 202 | 155 | 556 | 255 |
| Confirm shadow | 194 | 126 | 584 | 304 |
| Password safe area | 180 | 122 | 600 | 300 |
| Password frame | 188 | 130 | 584 | 284 |
| Password title bar | 188 | 130 | 584 | 34 |
| Password body | 202 | 165 | 556 | 235 |
| Password shadow | 194 | 136 | 584 | 284 |

- **Shadow:** one solid `C_FIELD` rectangle at 72 % alpha, offset 6 px right and
  6 px down from the frame, drawn behind it. The safe area is the surface rect;
  the frame floats 8 px inside it, so the shadow ends 2 px inside the safe area
  and the workspace stays visible around the card.
- **Frame:** the satellite frame: `C_PANEL` fill, a 14 px top-right chamfer, and
  a 1 px outline at 45 % of `C_CYAN`. The frame is the safe rect inset 8 px.
  The frame fill is one opaque rectangle drawn before the bar and body, so the
  pane text beneath the card is covered (R35, AE8).
- **Title bar:** 34 px tall. The bar fills inside the outline with `C_HAIR`,
  stops at the chamfer, and carries a 4 px `C_YELLOW` leading accent edge. The
  title draws at frame `x+14` on the frame `y+24` baseline: `PREVIEW` and
  `PASSWORD` on stencil TITLE 2.0, a confirm on stencil EMPHASIS 3.0, all in
  `C_YELLOW`. The title keeps at least 96 px and stops 12 px before the right
  keycap; a wider title ends in `..`. The `C_RULE` hairline at frame `y+34`
  runs from frame `x+14` to frame `x+w-14`.
- **Right keycap:** an 18 px keycap and its TEXT_SMALL label, right-aligned to
  frame `x+w-14` and vertically centred at frame `y+7`. The preview and the
  password card supply one; a confirm supplies none. A label too wide for the
  bar truncates so the run stays inside the bar.
- **Inset and body rows:** the frame floats 8 px inside the safe area; the body
  is inset 14 px from the frame's left, right, and bottom, and its top is frame
  `y+35`, one pixel below the title hairline. The shell draws no rows: a
  surface draws its own band or rows inside the returned rect. The preview's
  one-line band keeps its path on PVF 18 per D121: a 24 px baseline and a
  33 px closing rule measured from the body top. A confirm keeps its 28 px item
  pitch and its context, count, warning, and choice rows inside the 255 px body
  (D144).

## PREVIEW

The card is workspace state, not a screen (D116). Its safe area is the pane
region `{18, 76, 924, 352}`; the frame floats 8 px inside it, so the panes show
around the card, and the dock and control legend stay visible. It is drawn
above the panes and below the dock. It draws in the floating shell (see
FLOATING CARD): the title bar reads `PREVIEW` at the left and the current Circle
keycap and label at the right.

- **Band:** one line, `LOCAL: <full path>` or `REMOTE: <full path>`; the right
  local view reads `LOCAL`. The stencil label is white, the path is dim, and
  the row's size and type (`--` when unknown) sit at the right edge. A long
  path keeps its tail and gains a leading `..` so the prefix and the leaf stay
  visible. The band keeps one 24 px baseline and one rule at +33 from the body
  top; content begins at +34. Inside an archive the band names the archive
  path and the current entry's size and type, and the breadcrumb on the body's
  first line carries the entry name; there is no `ROW n OF m` or subject row.
  The Circle keycap stays in the title bar, and only `CLOSE` draws its label
  red.
- **Body:** one of the R21 states: `DECODING`, `READING`, `WAITING FOR NETWORK
  LANE`, a fetching prefix or `FETCHING n OF m`, `TRUNCATED AT 5 MB`, the fitted
  image, wrapped text, hex at 16 bytes per line, `EMPTY FILE`, a folder peek
  with entries, `EMPTY FOLDER`, an archive listing with the entry slab, an
  archive entry rendering, `EMPTY ARCHIVE - 0 ENTRIES`, `PACKAGE CONTENTS
  CANNOT BE LISTED`, `NETWORK BUSY`, or the failure reason. Content begins at
  +34 inside the shell body, so the 287 px body leaves 253 px for it: nine
  26 px text lines, or eight with the truncated footer. The worker wraps text
  and bounds a decoded image to that 880 × 253 content rect, and the scroll
  clamp uses the same nine-line window.
- **Legend:** only the keys that still act. The Circle action for the state
  draws in the title bar (`CLOSE`, `CANCEL`, or `BACK`) and is not repeated in
  the legend. `[X] OPEN` for a folder, a listable package, or a refused peek;
  `[X] UP` for `..`; `[X] OPEN` inside an archive subfolder. A text-file
  preview adds `[□] EDIT` when the path check allows the edit; a refused text
  preview omits it and the ACTIONS row carries the reason. `[□] EXTRACT`
  appears on the archive root and subfolder listings, the entry render, and a
  listable `.vpk`; it is absent on the empty archive, a folder peek, a refusal,
  a failure, and an unsafe row. `STICK SCROLL` appears only when the body
  overflows.
- **Input:** the d-pad moves the pane selection and rebinds (an archive listing
  moves its entry cursor instead); the stick scrolls; Cross acts only where the
  legend names it; Circle closes or ascends one archive level; L/R cancels a
  fetch, switches slots, and rebinds; Square is the card's extraction key and
  never marks while the card is open; Triangle/Start/Select close first; Down
  on the last row enters an active dock.
- **Extraction:** `[□] EXTRACT` unpacks the focused entry, or a folder row's
  subtree, into the archive's wrapper. The command carries the archive path,
  the focused row's flat archive index, the card level, and the pane; the card
  closes before the job starts. A remote archive card shows the key and refuses
  with `DOWNLOAD FIRST`.
- **Remote:** a file above 5 MB or with an unknown size asks in CONFIRM, CANCEL
  first and `PREVIEW` second. Text and hex stream from the worker's mirror; an
  image appears after the commit rename. The dock reads `PREVIEW`/`PREVIEWED`,
  `n OF 1`, and the spool is removed on close, rebind, cancel, failure, session
  loss, and at launch.
- **Package:** `.vpk` lists as a ZIP; `.pkg` states that its contents cannot be
  listed. The card never installs or promotes either.
- **No card** is drawn over the ALL DRIVES root.

### Password origin

When the card's focused archive entry needs a passphrase, the preview stays
bound and open behind the password card. The prompt's origin is the preview
pane and archive path; Circle on the prompt returns to the preview card with
`PASSWORD REQUIRED` on the card, and no entry read starts. A wrong value
returns to the same origin and reopens the prompt with `WRONG PASSWORD`.

## PASSWORD

The one-field read prompt for an encrypted archive (R25-R28, D123). It uses the
floating shell (see FLOATING CARD) at its settled 600 × 300 card size, centred
over the preview card or the workspace. The title bar reads `PASSWORD` at the
left on stencil TITLE 2.0 and the current Circle keycap and label at the right;
a confirm keeps EMPHASIS 3.0. The archive name is the band/context on PVF 18,
and the chrome labels are stencil (D121).

- **Band:** `ARCHIVE` in stencil TITLE 2.0 at body `+4`; the archive's display
  name on PVF 18 with its baseline at body `+36.5`, fitted to the body width.
  A rule at body `+43` closes the band.
- **Field row:** one row at body `+56`, 34 px tall, with a 6 % white wash and a
  2 px white bar at its left edge. The label column reads `PASSWORD` in stencil
  TITLE at `x+14`, `+9` inside the row. The value is right-aligned at
  `x+w-14`, `+10` inside the row: a fixed ten-dot `..........` mask on PVF 18
  when a value is held, `NOT SET` in stencil TITLE when it is empty. The mask
  does not reveal the value or its length. There is no second field and no
  d-pad focus; the one row is always the focused row.
- **Footer:** one stencil LABEL line at body `+148` for the state word. The
  four settled words are `PASSWORD REQUIRED` in yellow, `WRONG PASSWORD` in
  red, `ENCRYPTION UNAVAILABLE` in red, and `TEXT ENTRY UNAVAILABLE` in red.
  `X  TYPE PASSWORD` in stencil SMALL at body `+182` is the only other body
  hint; the Circle action is only in the title bar.
- **Origin and return:** the prompt opens over the preview card (a preview
  entry) or the workspace (an extraction). Circle cancels and returns to that
  origin; the extraction keeps `PASSWORD REQUIRED` and starts no wrapper, and
  the preview card keeps the same word. The preview card is never closed by
  the prompt.
- **Input:** Cross opens the system IME for the one field; the IME's masked
  mode is used and cancellation keeps the field and the card. Circle cancels
  the read. No d-pad, Square, Triangle, Start, or Select starts anything.
- **Security:** the value is held for the app session, never written to disk,
  never logged, and never part of a command title. Every copy the card, the
  IME response, the command slot, the job, and the remembered entry hold is
  zeroed on clear, on a wrong value, and at quit. An AES entry this build
  cannot decrypt ends with `ENCRYPTION UNAVAILABLE` or `ENCRYPTED -
  UNSUPPORTED` and never reopens the prompt (D123).

## SITES

Direction C: a hero card for the selected site above a full table (D20). The
five states are in
[`design/2026-11-08-sites-c-states.html`](design/2026-11-08-sites-c-states.html).

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Header | 0 | 0 | 960 | 64 |
| Selected-site card | 18 | 76 | 924 | 110 |
| Site table | 18 | 198 | 924 | 230 |
| Dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

### Card

- 28 px hero chamfer, brackets on the two square corners; the chamfer is the
  only hero marker (D146).
- The compact band draws its 22 px strip and the `C_RULE` at `y+28`; the
  redundant `SELECTED SITE` label is removed. The site name is the subject at
  32, 113 (PVF 18); the host:port is at 32, top 137, baseline 151.5 (PVF 18,
  cyan).
- `LOGIN` label at 600, 113; the username is fitted between the label's right
  edge plus 12 px and 928 and right-aligned there in PVF 18, or
  `ANONYMOUS`/`--` in stencil 2.0. `PASSWORD` at 600, 137; its fixed value is
  right-aligned at 928 in stencil 2.0 and white.
- Footer at 167.5: a login site says `PASSWORDS ARE STORED UNENCRYPTED`; an
  anonymous site says `NO PASSWORD STORED`; a failed login says
  `LOGIN FAILED  -  <reply>` in red. The fixed copy is stencil 1.5; the reply
  is runtime text (stencil when exact, PVF 18 otherwise). `SQUARE TO EDIT` is
  right-aligned in stencil 1.5 on the same line.
- The card is a preview; editing happens on SITE EDITOR.

### Table

- `ALL SITES` at 32, 202 (stencil 2.0, tracked 2); the count right-aligned at
  928 (stencil 1.5, dim): `n SAVED`, or `n IN MEMORY` when saving is
  unavailable.
- The compact band closes with the `C_RULE` at 226; six 32 px rows start at
  227 and clear the 428 floor by 9 px.
- Each row: name at `x+32`, top `y+8` (PVF 18, white), fitted to 256 px so
  the `x+300` host column keeps a 12 px gutter; host:port at `x+300` (PVF 18,
  `C_CYAN_DIM`); `ANON` (dim) or `LOGIN` (cyan) right-aligned at `x+w-14`,
  `y+11.5`, in stencil 1.5. The selected row is a cyan slab with near-black
  name, host, and badge. A scrollbar appears only when the book exceeds six
  rows.
- Up and Down wrap the selection at both ends: Down on the last site selects
  the first and resets the six-row window to the top, and Up on the first
  selects the last. The stick moves the selection by its deflection with the
  same wrap and window reset.
- Long names and hosts end in `..`; the editor holds the full values.

### States

- **First run:** one seeded `FTP.GNU.ORG` row, selected, anonymous. Nothing
  auto-connects.
- **Empty:** the card is not drawn; the table becomes a full-height panel
  (18, 76, 924, 352) with `ALL SITES`, `0 SAVED`, and a centred
  `NO SITES` + `[△] ADD YOUR FIRST SITE`, which does not repeat the dock hint.
- **Connecting:** the card footer says `CONNECTING...` in cyan while the
  worker resolves and connects; the selected row stays. A success shows the
  remote listing; a failure replaces the footer with the login-failed reply.
- **Login failed:** the card footer carries the server reply in yellow; the site
  stays selected and editable; the table is untouched; the header stays
  `NOT CONNECTED`.
- **Save unavailable:** `SAVE UNAVAILABLE` in red at 32, 202 beside the count,
  and the count reads `n IN MEMORY`. The book works; it will not persist.

### Dock and legend

- Dock: `READY` dim stencil 2.0; the selected site name in PVF 18; its
  host:port in PVF 18 cyan; `LOGIN` or `ANON` on the right in stencil 1.5;
  `X TO CONNECT` on line three as runtime text. The empty state uses `IDLE`,
  `NO SITES`, and `TRIANGLE TO ADD A SITE`.
- Legend: `[X] CONNECT  [□] EDIT  [△] NEW  SELECT DELETE  [O] CLOSE
  START SERVER`.
- Deletion is confirmed on CONFIRM; SITES stays behind it.

## SITE EDITOR

Direction A: the SITES card as a live preview above six field rows (D22). The
four states are in
[`design/2026-11-08-site-editor-a-states.html`](design/2026-11-08-site-editor-a-states.html).

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Header | 0 | 0 | 960 | 64 |
| Preview card | 18 | 76 | 924 | 110 |
| Field panel | 18 | 198 | 924 | 230 |
| Dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

### Card

- The SITES card, titled `SITE PREVIEW` at 32, 80 on the compact band; the
  `C_RULE` closes the band at 104.
- The name at 32, 113 (PVF 18); the host:port at 32, top 137, baseline 151.5
  (PVF 18, cyan). `LOGIN` and `PASSWORD` at 600, 113 and 600, 137, in stencil
  2.0; the username is PVF 18, the fixed
  `ANONYMOUS`/`NOT NEEDED`/`SET`/`STORED` values are stencil 2.0, all
  right-aligned at 928.
- Footer at 167.5: the password note or validation error in stencil 1.5. The
  right side says `UNSAVED` (white) or `NO CHANGES` (dim) in stencil 1.5.
- A new login site shows `PASSWORD  SET`; a saved one shows `STORED`.

### Fields

- `SITE FIELDS` at 32, 202; the compact band's `C_RULE` at 226; six 32 px rows
  from 227: NAME, HOST, PORT, ANONYMOUS, USERNAME, PASSWORD. The last row
  clears the 428 floor by 9 px.
- Label at 50, top `y+8` (stencil 2.0); value right-aligned at 928, top
  `y+8`. NAME, HOST, and USERNAME values draw PVF 18 and are fitted between
  the label's right edge plus 12 px and 928; PORT, ANONYMOUS, and the password
  dots draw stencil 2.0. The focused row has a 2 px white bar at 26, a 6 %
  wash, and a white label.
- Values: white normally; `--` dim for an empty field; `NOT USED` dim when
  anonymous disables the credential rows; `ON` green and `OFF` dim on the
  anonymous row; an error turns the field label and value red.
- Passwords are ten dots; the 5×7 face has no asterisk. The value is never shown.
- Anonymous `ON` disables USERNAME and PASSWORD and skips them in the focus
  order. Cross on the anonymous row toggles it.

### States

- **New site:** anonymous by default; NAME and HOST empty; PORT 21; the
  credential rows `NOT USED`; the card previews `NEW SITE` and `--`.
- **Edit existing, clean:** the saved values; `NO CHANGES`; the dock offers only
  `O TO CLOSE`.
- **Invalid field:** saving focuses the first invalid field, turns it yellow,
  and puts the reason on the card footer (`NAME IS REQUIRED`); nothing is
  written.
- **First save with a password:** the card footer states
  `PASSWORDS ARE STORED UNENCRYPTED` in red before the first save. It is a
  statement, not a gate; Square still saves.

### Dock and legend

- Dock: `EDITING` in yellow stencil 2.0; the site name in PVF 18, or `NEW SITE`
  in stencil 2.0; line three says `SQUARE TO SAVE  -  O TO CANCEL`, or
  `O TO CLOSE` when clean.
- Legend: `[X] EDIT FIELD  [□] SAVE  [O] CANCEL`, with SAVE omitted while the
  editor is clean (then the last key reads `[O] CLOSE`).
- Triangle and Start are not offered while editing, so an unsaved edit cannot be
  lost by opening another screen.

**Settled after review:** Circle on a dirty editor opens CONFIRM
`DISCARD CHANGES` (`KEEP EDITING` / `DISCARD`); a clean editor closes
immediately. A login site may save with an empty password: the card shows
`PASSWORD  NOT SET`, the footer `NO PASSWORD STORED`, and the server reply
reports a refused login.

## SERVER

Direction A: the console layout (D25). The six states are in
[`design/2026-11-08-server-a-states.html`](design/2026-11-08-server-a-states.html).

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Header | 0 | 0 | 960 | 64 |
| Status panel | 18 | 76 | 552 | 352 |
| Client panel | 582 | 76 | 360 | 352 |
| Dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

### Status

- `STATUS` at 32, 80. The big state at 32, 108 (stencil 5.0): `OFF` dim,
  `STARTING` yellow, `ON` green, with no inversion band.
- Address: the host at 32, 156 in stencil 3.0 (`C_CYAN` when listening, dim
  otherwise); `:port` follows the host at its measured right edge with no
  x gap, at 166.5 in stencil 1.5, sharing the host's baseline. `:port` uses
  `C_CYAN_DIM`; the address carries no protocol prefix (R28), and the STATUS
  and CLIENT LISTEN runs use the same `host:port` form (R10).
- Error line at 32, 190 (runtime text: stencil 1.5 when exact, PVF 18
  otherwise).
- Readouts at 32, 214 / 244 / 274: PORT, CLIENTS, ACCESS. Labels stencil 2.0
  dim; values stencil 3.0 white, right-aligned at 556, the shared 14 px inset
  of the 552 px column (R13). The PORT row takes a 2 px white bar and a 4 %
  wash at 210, 30 px high, when focused.
- The slab is 32, 340, 488 × 40: `START SERVER` yellow when OFF; `STOP SERVER`
  and `CANCEL` dark. A 2 px white outline offset 4 marks focus.

### Client

A 582, 76, 360 × 352 panel. `CLIENT` at 596, 80; `CONNECTED` green at the
right, 928, when a client is on. With no client, `NO CLIENT` at 108 and
`UP TO 4 CLIENTS` at 130; the panel then states `SERVING` at 160, the exposed
volume names from the live mount set at 182, `LISTEN` at 210, and
`host:port` at 232 (R13, AE5). An absent mount is an absent name. With a
client: the IP at 108 (runtime text: stencil 2.0 when exact, PVF 18
otherwise), fitted to the panel's right edge at 928,
the operation at 130 in stencil 2.0 and its path on the 144 baseline in PVF 18,
the bytes or `NO TRANSFER` at 150 in stencil 1.5, and `UP TO 4 CLIENTS` at 170
in stencil 1.5.

### Dock and legend

- `IDLE` + `SERVER OFF` + `PORT 1337` + `X TO START`; with the port focused
  the hint reads `X TO EDIT PORT`.
- `STARTING` + `SERVER` + `PORT 1337` + `X TO CANCEL`; port-focused:
  `X TO EDIT PORT`.
- `RUNNING` + `n CLIENTS` + `PORT 1337` + `X TO STOP`; port-focused:
  `X TO EDIT PORT`.
- A server transfer takes the dock: `UPLOAD` or `DOWNLOAD`, the file, the bar,
  bytes, percentage, and rate.
- Legend: `[X] EDIT PORT` when the port is focused; otherwise
  `[X] START SERVER` / `STOP SERVER` / `CANCEL` by run state, plus `[O] CLOSE`
  and `UP/DOWN PORT` or `UP/DOWN START`.

### States

- **OFF at launch:** the client panel shows `NO CLIENT`; the address is dim;
  the start slab is focused; the header says `SERVER OFF`.
- **Starting:** `STARTING` yellow; a cancel slab; the address dim; the header
  says `SERVER STARTING`.
- **ON, no client / browsing / transferring:** the stop slab is focused; the
  address is live; the client panel fills as the client acts.
- **Bind failure:** the error line draws red and names the port; the port row
  takes focus; the start slab stays available; the header says `SERVER OFF`. A
  successful start or a port change clears the line (D163).
- **No network:** `NO NETWORK - CONNECT TO WI-FI` uses the same line; the
  address reads `--`; the start slab keeps focus. A successful start clears the
  line.
- **Client limit:** the first four clients connect; a fifth receives a busy
  reply. The panel names the most recent peer.
- **Stop during a write:** CONFIRM names the in-flight write before the session
  closes.
- **Upload overwrite:** a file received in server mode replaces an existing file
  of the same name without a console prompt (D41).

The header repeats the server state on every screen: `SERVER OFF`,
`SERVER STARTING`, or `SERVER ON n CLIENT(S)`.

## ACTIONS

Direction A: the action ledger with the target panel (D26). COPY/MOVE on
either pane freeze the marks on one origin-tagged clipboard (D106, D107);
PASTE runs them into the folder the user navigated to (D60), and a same-folder
paste asks CANCEL or SAVE DUPLICATES (D98). A remote set pastes as a download
into a local view and is refused on the remote pane (D108); a paste consumes the
set it started with, COPY or MOVE, at its terminal (D156); a remote set dies
with its session (D110). Remote row actions run over the FTP session; the
remote ledger adds REFRESH and DISCONNECT (D64/D65). The four early states are in
[`design/2026-11-08-actions-a-states.html`](design/2026-11-08-actions-a-states.html);
the both-local state and the local ledger counts are in
[`design/2026-11-17-local-workspace-states.html`](design/2026-11-17-local-workspace-states.html);
the rhythm and the re-sorted ledger are in the 2026-12-10 UI-polish sheet.

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Action panel | 18 | 76 | 552 | 360 |
| Target panel | 582 | 76 | 360 | 360 |
| Dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

### Action panel

- `LOCAL ACTIONS` or `REMOTE ACTIONS` at 32, 80 (stencil 2.0, tracked 2); the
  path is the subject at 32, top 99 (PVF 18, cyan); the band state
  right-aligned at 556: `n ITEM(S)`, `n MARKED`, `COPY n`, `MOVE n`,
  `NO SELECTION`, `VOLUME ROOT`, or `PROTECTED PATH`, in stencil 1.5. The full
  band closes with the `C_RULE` at 127.
- Rows are one line at the shared 30 px pitch from 128; ten fit inside the
  panel and the last bottom clears the floor by 8 px. Rows are ordered by
  operation class (R22, D145): transfer out (COPY, MOVE, UPLOAD or DOWNLOAD),
  create (NEW FOLDER, NEW TEXT FILE, RENAME, COMPRESS TO ZIP), package (INSTALL,
  INSTALL ALL), inspect (PREVIEW, EDIT, EXTRACT), destructive (DELETE), session
  (REFRESH, DISCONNECT), and view (SWITCH TO LOCAL or SWITCH TO REMOTE). An
  armed clipboard puts PASTE, COPY, MOVE, CLEAR at the head, ahead of that tail.
- At rest a text-file selection is twelve rows at left-local (COPY, MOVE,
  UPLOAD, NEW FOLDER, NEW TEXT FILE, RENAME, COMPRESS TO ZIP, INSTALL, PREVIEW,
  EDIT, EXTRACT, DELETE), thirteen at right-local (SWITCH TO REMOTE last), and
  thirteen on the remote pane (DOWNLOAD first; DELETE, REFRESH, DISCONNECT,
  SWITCH TO LOCAL after PREVIEW and EDIT). A folder selection drops EDIT, so the
  counts are eleven, twelve, and twelve. A local view with more than one marked
  VPK adds INSTALL ALL between INSTALL and PREVIEW, making the left-local
  thirteen at rest and fifteen armed, and the right-local fourteen at rest and
  sixteen armed. A text-file selection therefore reads twelve/thirteen/thirteen
  at rest and fourteen/fifteen/fourteen armed; each count drops by one on a
  folder selection. Every ledger scrolls in place by
  whole rows; the window starts at the top and follows the selection, and a
  2 px scroll indicator at the panel's right edge appears when the set
  overflows.
- Each row: label at 50 on the `y+22` baseline (stencil 2.0); the description
  or disabled reason right-aligned at 556 on the same baseline (PVF 18), fitted
  with `..` when it is too wide. Disabled rows are dim and carry the reason
  (`NO SELECTION`, `PROTECTED PATH`, `VOLUME ROOT`, `READ ONLY`,
  `READ-ONLY MOUNT`, `SAME FOLDER ONLY`, `NOT AN ARCHIVE`, `NOT A VPK`,
  `SAME SERVER`, `TRANSFER IN PROGRESS`, `INSTALL IN PROGRESS`).
  `INSTALL` follows the cursor VPK; `INSTALL ALL` is the marked set, ignores
  the cursor and non-VPK marks, and appears only when more than one VPK is
  marked. Both are read-only-source actions: a `.vpk` on `app0:` stays
  installable because staging is on `ux0:` (R32, R37, R59).
  `EDIT` sits immediately after `PREVIEW` and is absent on a directory, `..`,
  the ALL DRIVES root, a package, and an archive. It dims with `BOOT CONFIG
  DENIED`, `PROTECTED PATH`, `READ-ONLY MOUNT`, or `RECOVERY COPY` on local,
  and `READ ONLY` on remote (D135).
  `NEW TEXT FILE` sits after `NEW FOLDER` and follows its gating: it is absent
  at the ALL DRIVES root and dim with the pane's reason (`READING`,
  `READ-ONLY MOUNT`, `NOT CONNECTED`, `READ ONLY`) (D161).
  A destructive row’s description is yellow (`CANNOT BE UNDONE`). The selected
  row is a cyan slab from `x+1` to `x+w-1`; its label, description, and disabled
  reason are near-black.
- The switch row: `SWITCH TO LOCAL` on the right remote view, `SWITCH TO REMOTE`
  on the right local view, described `THE RIGHT PANE`. Its target reads `PANE`,
  its destination `--`, and its consequence `THE OTHER VIEW KEEPS ITS PLACE.`
  The left pane never offers a switch. The row stays live while the remote view
  is lost or disconnected.

### Target panel

- `TARGET` at 596, 80; its full band carries the destination as the subject at
  596, top 99, and closes with the `C_RULE` at 127. The summary below the band
  begins at 596, 148; the switch shows `PANE`.
- Multi: the count at 596, 148 in stencil 5.0 with no inversion band; `MARKED`
  sits beside the count at `596 + count width + 14`, 169, in stencil 1.5, and
  the total is right-aligned at 169. Single: the name at 596, 148 in PVF 18 and
  the size at 178 in stencil 2.0. Protected: the root at 148 in PVF 18 and
  `VOLUME ROOT` at 178 (stencil 2.0, yellow). No selection: `--` at 148 and
  `NO SELECTION` at 178 (stencil 2.0, dim). PASTE: the clipboard count at 148
  in stencil 5.0 with `CLIPBOARD` beside it in stencil 1.5.
- A hairline at 210; `DESTINATION` at 224 with the value right-aligned at 928.
  COPY on either pane, and a local MOVE, show `CLIPBOARD`; PASTE shows the
  current folder, whatever the origin; the other actions show the current
  folder (or the remote pane for upload). A remote MOVE shows the left local
  view's path, like DOWNLOAD. REFRESH shows `--` at 148 and `FOLDER`
  at 178; DISCONNECT shows `--` at 148 and `SESSION` at 178; the switch shows
  `--` at 148 and `PANE` at 178, with `--` as the destination.
- The selected action at 300 in stencil 2.0 and its consequence at 318 in
  stencil 1.5; a wrapped consequence takes its second whole-word line at 336.
  The note sits at 354 in stencil 1.5, under the consequence block (R14).
- The target is the single source of truth for where an action goes. EXTRACT
  reads the cursor archive even while a marked set is armed: its 148 row names
  that archive and its size. COMPRESS TO ZIP reads the marks in the current
  folder, or the cursor file or folder: one source shows its name and size,
  several show the count in stencil 5.0 with `MARKED` beside it. Its
  `DESTINATION` row names the derived ZIP (`GAME copy.ZIP`, `data.zip`, or
  `ARCHIVE.zip`), never the folder it lands in.

### States

- **No selection:** the cursor is on `..` or the folder has no rows. Copy, move,
  upload, rename, and delete are dim with `NO SELECTION`, and so is a remote
  COPY; the target panel says `NO SELECTION`. New folder and new text file are
  the live actions and create in the current folder. Marks count as a selection
  for copy, move, and delete.
- **Local single, no marks:** copy and move use the cursor row; upload, new
  folder, rename, and delete use the cursor; the upload destination is the
  remote pane.
- **Local multi:** copy and move put the marks on the clipboard (`TO
  CLIPBOARD`); rename is dim (`ONE ITEM ONLY`); delete is flagged; the marks
  clear at the operation's terminal (D156).
- **Local archive:** EXTRACT reads the cursor file, never the marks, and
  unpacks the whole archive into the wrapper beside it. Its row is dim with
  `NOT AN ARCHIVE` on another file, `FOLDER` on a directory, `NO SELECTION` on
  `..`, `ROOT` on the ALL DRIVES root, `READ-ONLY MOUNT` on a read-only volume, and
  `READING` while the pane loads. The worker still opens the file for the
  authoritative refusal.
- **Local ZIP creation:** COMPRESS TO ZIP takes the marks in the current
  folder, or the cursor file or folder. The marks always belong to the current
  folder: moving to another folder clears them (D166). The volume row, the ALL
  DRIVES root, `..`, a `READING` pane, and a read-only volume refuse it. A pane
  folder at a volume root stays allowed with marks and derives `ARCHIVE.zip`.
  The row is never offered on the remote pane. The job asks only the
  target/overwrite question and writes an unprotected archive; there is no
  password card or `SET PASSWORD` choice (D164).
- **Clipboard armed:** the order is PASTE, COPY, MOVE, CLEAR, then the pane's
  remaining rows, on both panes (D111). COPY and MOVE stay live and replace the
  set silently (D112). The target reads `n CLIPBOARD`; the destination is the
  current folder.
  - **Local origin:** PASTE executes one COPY or MOVE per clipboard path into
    that folder. A same-folder MOVE is dim (`ALREADY HERE`). A same-folder COPY
    is allowed and asks `ITEMS ALREADY HERE` with CANCEL / SAVE DUPLICATES; SAVE
    DUPLICATES uses the free copy name (`A copy.TXT`, then `A copy 2.TXT`) and
    never touches the original. On the remote pane PASTE uploads the set into
    the current remote folder and holds DOWNLOAD's slot, so DOWNLOAD is absent
    while a set is armed. A paste consumes the set it started with, so both a
    COPY and a MOVE paste leave the clipboard empty at the terminal (D156).
  - **Remote origin:** PASTE downloads every frozen entry into the current local
    folder, recursing a folder and merging an existing destination (D108). On
    the remote pane PASTE is dim with `SAME SERVER`; that reason is applied last,
    so it wins over `READ ONLY` and `TRANSFER IN PROGRESS`. CLEAR discards the
    set from either pane. A disconnect, a session loss, or a reconnect clears a
    remote set (D110).
- **Remote single:** DOWNLOAD copies to the left local view; MOVE downloads,
  verifies the copy, and then deletes the source (R12). COPY freezes the row on
  the clipboard as a remote set, and a later PASTE in a local pane downloads it
  (D106-D108). RENAME, DELETE, NEW FOLDER, NEW TEXT FILE, REFRESH, and
  DISCONNECT follow. The
  MOVE row reads `TO LOCAL PANE`, names the left local view as its destination
  (`actions->other`), and its consequence is `DELETES THE SOURCE AFTER THE COPY
  VERIFIES.` Row actions are dim while the pane is disconnected or reading.
  DISCONNECT stays live while reading and closes the session; it is the escape
  from a listing that is taking too long. While `READING` the ledger's row
  actions read `READING`, and a disconnected pane reads `NOT CONNECTED`.
- **Remote folder:** DOWNLOAD recurses the whole subtree under a folder of the
  same name in the left local view; MOVE does the same and deletes the source
  after verification (R1, R12). COPY arms the folder as one remote entry, and
  the paste walks it into the local destination. A marked set may mix files and
  folders and becomes one plan, so one job and one conflict question cover it.
  The one folder job owns the network lane from SCANNING to its terminal, and a
  second folder transfer is dim (`TRANSFER IN PROGRESS`).
- **Remote read-only folder:** read-only is per folder and per permission bit
  (D162). The remote band's value slot shows `READ ONLY` in red only when the
  folder's known permissions grant none of write, create, delete, or mkdir;
  unknown permissions show no badge. Upload, paste, EDIT, and NEW TEXT FILE need
  write/create; new folder needs mkdir; rename needs write; delete needs delete,
  and MOVE follows the delete bit its source deletion needs. A withheld bit
  dims only the rows that need it, with `READ ONLY`; DOWNLOAD, COPY, and REFRESH
  stay live while the clipboard is empty, because arming writes nothing and the
  paste's destination is chosen later. With a local clipboard armed, PASTE holds
  DOWNLOAD's row and reads `READ ONLY`, and CLEAR restores DOWNLOAD (R19). With
  a remote clipboard armed, PASTE reads `SAME SERVER`, applied after the
  `READ ONLY` block so it wins.
- **Folder job running:** while the dock carries a folder phase, a remote folder
  open, NEW FOLDER, RENAME, DELETE, REFRESH, MOVE, PASTE, and a folder DOWNLOAD
  are dim with `TRANSFER IN PROGRESS`. The cursor, the marks, the view switch,
  COPY, and a file DOWNLOAD stay live; a file download queues behind the job
  (R3).
- **Unsafe remote name:** the row keeps the red risk diamond; DOWNLOAD, COPY,
  MOVE, RENAME, and DELETE are dim (`UNSAFE NAME`), and Square refuses marking.
  Cross refuses an unsafe **file** without building a local path, but an unsafe
  **directory** still opens: the Vita server's own volume roots are `UX0:`,
  `UR0:`, and `UMA0:`, and navigation builds no local path (D67). A name is
  unsafe when it is empty, `.`/`..`, or contains `/`, `\`, or `:`. The COPY
  refusal is load-bearing: splitting a frozen name such as `UX0:` for the local
  destination would canonicalize the paste onto that Vita volume root.
- **Protected root:** copy, move, rename, and delete are dim with their reasons;
  new folder and new text file are the only actions. The remote root dims COPY
  with `REMOTE ROOT`.
- **Both panes local:** the right pane is a second local browser with the same
  actions and marks as the left. UPLOAD is dim on both with `NO REMOTE VIEW`,
  and that reason wins over `NO SELECTION`; the switch row stays live. The idle
  hint reads `X TO OPEN` on a folder or volume and `NO REMOTE VIEW` on a file or
  marked set, and the legend's first key reads `[X] OPEN`.

### Dock and legend

- Dock: `READY`, the selected action and its target, the size or destination on
  the right, and `X TO RUN`. A disabled action's reason replaces `X TO RUN` in
  yellow until the next key.
- An archive job reads `EXTRACT` / `EXTRACTED` or `COMPRESS` / `COMPRESSED` on
  the local lane and reports `n OF m` where both count files and directories
  the job attempted. It never enters the transfer metric.
- Running an action returns to WORKSPACE so the transfer dock shows its progress
  and result. A confirmation also returns to WORKSPACE after its run.
- The workspace idle dock shows `COPY n - TRIANGLE TO PASTE` or `MOVE n -
  TRIANGLE TO PASTE` while a clipboard is armed. With a remote set armed on the
  remote pane it reads `COPY n - PASTE IN A LOCAL PANE`, because that pane's
  PASTE row is the refused one. A local delete runs as `DELETE`, not `MOVE`.
- Legend: `[X] RUN  [O] CLOSE  UP/DOWN ACTION`.

## CONFIRM

The one interrupt: the centered 600 × 320 panel (D28, D144). The item list is a
fixed five-row viewport; a longer set scrolls (D29). It draws in the floating
shell (see FLOATING CARD) with the confirm's title in the title bar and no right
keycap. The original six states are in
[`design/2026-11-08-confirm-a-states.html`](design/2026-11-08-confirm-a-states.html);
the later questions (duplicate, move, preview size, install, and the three
archive kinds) are described below.

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Safe area | 180 | 112 | 600 | 320 |
| Frame | 188 | 120 | 584 | 304 |
| Title bar | 188 | 120 | 584 | 34 |
| Body | 202 | 155 | 556 | 255 |
| Context | 210 | 163 | 540 | 11 |
| Item list | 210 | 179 | 540 | 140 |
| Count and warning | 210 | 321 / 333 | 540 | 22 |
| Options | 260 / 500, or 210 / 395 / 580 | 364 | 200 or 170 | 40 |

### Panel

- The title draws in the shell's title bar at 202 on the 144 baseline, stencil
  3.0 in yellow; the bar carries no right keycap. The `C_RULE` hairline at 154
  runs from 202 to 758. The context keeps its 30 px column inset from the safe
  area (8 px inside the shell body) at 163: stencil 1.5 for a label and PVF 18
  for user data, in `C_CYAN_DIM`.
- The item list is five rows at a 28 px pitch, the first row at 179. Item
  names draw PVF 18; the sizes are right-aligned at 750 at `y+3.5` in stencil
  1.5; an already-here item in a mixed batch reads `STAYS` there instead
  (R19). A 2 px scrollbar sits at 758 when the set overflows. A long set
  scrolls; the count, known size, warning, and options never move. A prompt
  with no list draws its body copy from 188 on 24 px copy lines.
- The total is stencil 1.5 dim (`12 ITEMS - 3.7 KB KNOWN`); a one-item total
  singularizes (`1 ITEM`, `1 ITEM - 1.0 KB KNOWN`). The warning is stencil 1.5
  yellow, and its last glyph row clears the option row by at least 12 px
  (R11).
- The options: two 200 px slabs at 260 and 500 with a stencil 2.0 label, or
  three 170 px slabs at 210, 395, and 580 with a stencil 1.5 label to keep
  padding. The 40 px row sits at 364, inside the 255 px body, so the focus
  ring and the option row stay inside the card (R19, AE4).
- The safe option is dark and focused first; the destructive or committing
  option is the yellow slab. The focus outline is 2 px white, offset 4.

### Input

- Up and Down scroll the item list when it overflows.
- Left and Right choose an option; Cross confirms the focused option; Circle
  cancels from anywhere.

### States

- **Delete:** three or many items; the item list shows the **full path** of every
  source; the count and known size,
  `THIS CANNOT BE UNDONE.`, CANCEL / DELETE. The retired high-risk warning no
  longer changes this panel (D87); `boot_config.txt` is refused before the panel
  opens.
- **Batch conflict:** `2 DESTINATIONS EXIST`; the batch count; CANCEL / SKIP
  EXISTING / OVERWRITE ALL; the replace warning. A download checks the local
  destination; an upload checks the remote destination with MLST when the server
  advertises it. CANCEL ends the batch. An item already in the destination is
  named in the list with `STAYS` in the size column: it is not a replacement and
  the count names only the destinations that would be replaced (R19).
- **Items already here:** a paste whose items all live in the destination.
  `ITEMS ALREADY HERE`; the destination folder in the context line; the item
  list; `SAVE DUPLICATES KEEPS THE ORIGINAL.` in the warning slot; CANCEL
  focused first and SAVE DUPLICATES as the yellow slab. CANCEL changes nothing;
  SAVE DUPLICATES creates the free copy name and never overwrites the source
  (R16, R17).
- **Move:** a cross-pane move asks once, after the walk and any conflict
  question. The title is `MOVE`; the context is the walk's real entry count
  (`4 ENTRIES`); the item list names the roots; the warning is `IF ANY ENTRY IS
  SKIPPED OR UNVERIFIED, NO SOURCE IS DELETED.` CANCEL is focused first and
  MOVE is the yellow slab. A list-less fallback says the copy is checked before
  any source is deleted (R15).
- **Cancel a transfer:** the item, the progress, the partial removed; KEEP
  DOWNLOADING / CANCEL. A folder job's warning follows its phase instead: SCAN
  says nothing has been transferred or deleted, VERIFY says the copies stay and
  no source is deleted, and DELETE says the deleted sources cannot be restored
  and the remaining sources stay (R3, R14). An archive job uses its own copy:
  `CANCEL THE EXTRACTION` says `COMPLETED ENTRIES STAY.`, and `CANCEL THE
  COMPRESSION` says `ONLY THE PARTIAL ZIP IS REMOVED.` An install extraction
  says `CANCEL THE INSTALL` and `THE PARTIAL PACKAGE IS REMOVED.`; Circle
  during `PROMOTING` reports `CANNOT CANCEL` and opens nothing (R17, R18).
  The transferred-file wording describes neither.
- **Archive conflict:** `FILES ALREADY EXIST`; the wrapper name in the context
  line; the five-row scrolling list names only the entries the job would
  replace and the count reads `n FILES WOULD BE REPLACED.`;
  `THE REPLACED FILES CANNOT BE RESTORED.` in the warning slot; CANCEL
  (first), SKIP ALL, OVERWRITE ALL. One answer covers the whole job (R5).
- **Archive target exists:** `TARGET EXISTS`; the target path in the context
  line; `REPLACE SWAPS ONLY WHEN THE JOB SUCCEEDS.` and `KEEP BOTH USES A COPY
  NAME.` in the body; CANCEL (first), REPLACE, KEEP BOTH. REPLACE commits
  through the aside rule, so the old archive survives a failed or cancelled
  job; a target that is a directory is refused before this panel (R16).
- **Install:** `INSTALL PACKAGE` or `UPDATE PACKAGE`; the package title in the
  context line; a remote `.vpk` downloads to the active local destination
  first, and the card opens only from the completed local file (R10-R13); one dedicated body of eight label/value rows — app name, title
  ID, version (installed to package for an update), category, unpacked size,
  permissions, state, and source path. `FULL` draws the pane's red diamond
  before a red `FULL`; `STANDARD` does not. CANCEL is focused first and the
  committing slab reads `INSTALL` or `UPDATE`. A `.pkg` or a refused preflight
  is the separate one-CLOSE card and names the failed check (R4-R9, R21,
  R22).
- **Install batch:** `INSTALL N PACKAGES`; the count in the context line; up to
  sixteen package names, each full-permission package marked `FULL` in the
  value column, and the `N FULL` count; CANCEL first and INSTALL ALL second.
  The lane holds 32 packages; a larger marked set is refused with `MAX 32 PER
  BATCH` before the card opens. A batch containing VFTPSHELL runs it last and
  shows `RESTART THE APP` after the batch (R37-R43).
- **Stop the server during a write:** the client’s write and the partial removed;
  KEEP RUNNING / STOP SERVER.
- **Discard editor changes:** the site, the lost changes; KEEP EDITING / DISCARD.
## TEXT ENTRY

The system IME is a Vita surface. The app supplies a contract and never draws the
keyboard. The three states are in
[`design/2026-11-08-text-entry.html`](design/2026-11-08-text-entry.html).

### Contract

- The app opens the IME with a title, an initial value, a password flag, and a
  maximum length; the IME returns UTF-8 or cancellation.
- Cancellation keeps the previous value and the caller’s focus; no error is
  shown.
- A password uses the IME’s masked mode and never reaches the session log.

| Context | IME title | Masked | Max |
|---|---|---|---|
| Site name | `SITE NAME` | No | 64 |
| Host | `HOST` | No | 255 |
| Port | `PORT` | No | 5 |
| Username | `USERNAME` | No | 64 |
| Password | `PASSWORD` | Yes | 128 |
| New folder | `NEW FOLDER NAME` | No | 255 |
| Rename | `RENAME` | No | 255 |

The port is validated by the app at 1024–65531, so no session slot's data port
exceeds 65535 when the server derives it from the control port and the slot
index (D92). Names and hosts follow the field rules; an empty password is
allowed (D24).

### States

- **Open:** the calling screen stays behind; the IME owns the lower area and its
  own OK / CANCEL.
- **Cancelled:** the field keeps its previous value and the caller returns with
  the same focus.
- **Unavailable:** the open fails; the card footer says
  `TEXT ENTRY UNAVAILABLE` in stencil 3.0 with `FIELD UNCHANGED` in stencil
  2.0; the previous value is kept; Circle backs out on the stencil 1.5 hint.
  The password card draws the notice in its own footer instead, so it keeps
  one shell and one Circle action (see PASSWORD).

## TEXT EDITOR

The ninth full-screen surface (D130-D137), polished with the rest of the pass
(D148). The preview card stays read-only; `EDIT` leaves it for this screen. The
worker owns the document and the claim; the screen draws a bounded window and
sends commands.

### Geometry

| Region | x | y | w | h |
|---|---|---|---|---|
| Header | 0 | 0 | 960 | 64 |
| Line list | 18 | 76 | 700 | 352 |
| Command rail | 730 | 76 | 212 | 352 |
| Dock | 18 | 440 | 924 | 64 |
| Control legend | 18 | 510 | 924 | 16 |

The line list uses a 22 px pitch and fifteen visible lines; it draws no band,
because the screen header above it is its heading. A line never wraps; a tab
expands to four display columns. The rail takes the compact band and has six
30 px rows: FIND, REPLACE, SAVE, REVERT, INSERT, DELETE.

### Header

- The path at 18, 22 in PVF 18, cyan; a fitted path ends in `..` before the
  right facts.
- `LINE n OF m` at 18, 46 in stencil 1.5, dim.
- `UNSAVED` right-aligned at 928 on line one in stencil 2.0, white when dirty
  and dim when clean; `SESSION LOST` takes line two at 928 in red.
- An off-screen cursor marker sits at the line list's top or bottom edge when
  the cursor is outside the window.

### Line list

- Line numbers right-aligned in a 44 px gutter at 18, stencil 1.5, dim. The
  cursor line's number is white and its row is a cyan slab from 62 to 718.
- The line text starts at 70 in PVF 18, white; the current line's text is near
  black on the cyan slab. A match span is a yellow underline; the current match
  is a yellow slab.
- An overlong line draws its visible prefix, a red `>` at 700, and pans; only
  its IME edit refuses `LINE TOO LONG`. The 5x7 stencil alphabet has no `!`, so
  `>` is the settled marker.
- No text leaves the 700×352 body; the slice is measured and drawn from a byte
  offset.

### Command rail

- `COMMANDS` at 744, 80 in stencil 2.0, cyan; a bare white `△` draws at its
  left as the Triangle target, without a keycap plate. The compact band closes
  with the `C_RULE` at 104. Six rows start at 105 at 30 px and share the 744
  left edge: FIND, REPLACE, SAVE, REVERT, INSERT, DELETE. The focused row is a
  cyan slab; its label is near black.
- The rail never changes while a save is running. A clean SAVE reports
  `NO CHANGES`; a dirty REVERT opens the revert confirm.

### FIND and REPLACE cards

- Both use the floating card shell and the three-choice anatomy.
- FIND: `TERM`, a `MATCH CASE` toggle default off, `FIND` and `CANCEL`.
- REPLACE: `TERM`, `REPLACE WITH`, the toggle, `REPLACE`, `REPLACE ALL`, and
  `CANCEL`. Up/Down moves between fields; Cross edits the focused field through
  the IME; Square toggles; Left/Right moves to the slabs; Circle cancels.
- The term is literal. FIND does not wrap; L/R steps matches while it is
  active. REPLACE advances and keeps the find; an empty term changes nothing.

### States

- `OPENING` and `QUEUED`: the origin stays; a queued remote open shows
  `WAITING FOR NETWORK LANE` in the preview card body or the workspace dock.
- `OPEN`: the line list and rail; the dock's third line owns `NOT FOUND`,
  `LINE TOO LONG`, `SAVE CANCELLED`, `SAVING`, `SAVED`, and `SAVE UNCONFIRMED`.
- `SESSION_LOST`: the buffer stays, the header adds `SESSION LOST`, and SAVE
  offers `RECONNECT` and `CANCEL`.
- `REFUSED`: the editor never opens; the origin carries the reason.
- Dirty close: `SAVE`, `DISCARD`, `CANCEL` with CANCEL first. A close with a
  save in flight is refused `SAVE IN PROGRESS`.

### Input

- Line list: Up/Down moves the cursor, Cross opens the IME on the current line,
  Triangle focuses the rail, Circle closes (or asks when dirty), L/R pages.
- Rail: Up/Down moves, Cross runs the row, Triangle returns to the line list.
- D-pad Left/Right pans horizontally; the left or right stick pans both axes
  and the left wins ties. Start and Select do nothing.
- While a find is active, L/R steps matches instead of paging.

### Legend

`[X] EDIT  [△] RAIL  [O] CLOSE  L/R PAGE  STICK PAN` on the line list;
`[X] RUN  [△] LINES  [O] BACK` on the rail. Every key, including `L/R` and
`STICK`, draws the same keycap plate as X, Triangle, and Circle (R20, R34).

### Queued cancel

A remote open or save that waits for the network lane shows the queued word and
cancels with Circle before its transfer starts. Once the transfer starts, Circle
is refused `SAVE IN PROGRESS`.

## Screen inventory

The requirements plan fixes these screens; the design phase decides how they
look and how focus moves.

| Screen | Purpose | Required states |
|---|---|---|
| WORKSPACE | Two live panes, transfer dock, header | local and remote, both local, connected, disconnected, transferring, empty folder, error |
| SITES | Saved site list | empty, populated, selected, deleting |
| SITE EDITOR | Name, host, port, user, password, anonymous | new, edit, invalid field, password warning |
| SERVER | Start/stop, port, IP, client count, access | OFF, starting, ON, client connected, stop, error |
| ACTIONS | Context actions for the active pane | local, remote, multi-select, read-only, archive extract, ZIP creation |
| CONFIRM | Destructive confirmation or batch conflict | delete, overwrite all, skip existing, items already here, cancel, archive conflict/target |
| TEXT INPUT | System IME for paths, names, and fields | open, cancelled, unavailable |
| TEXT EDITOR | Full-screen line editor over one local or remote UTF-8 file | opening, queued, open, saving, session lost, refused, dirty close, find/replace |
| PASSWORD | One-field archive read prompt | required, wrong, encryption unavailable, text entry unavailable |
| ERROR / RECONNECT | Inline failure and reconnect | network lost, login failed, transfer failed, server failed |

## Launcher icon and LiveArea

The home-screen icon is not a screen. It is a 128×128 true-black tile carrying a
stack of three sheets: dim back, yellow middle, cyan front, each 60×60 with a
12 px top-right chamfer and a 3 px field keyline. The front sheet is the
document — `VTPS` down its left margin in the 5×7 face, four ruled lines on the
right. The mark is 83×83, centred, and never reaches the bubble's corner cut.
There is no frame, glow, or background art: the launcher cuts its corners and
supplies its own bevel.

The LiveArea page is the workspace: the wordmark, the descriptor, the two
chamfered ledgers with a cyan cursor row, and the served drives above the gate.
`pic0` is the same mark and wordmark on a black boot frame. Geometry, the
gate-safe band, and the mask check are in
[`design/2026-11-17-launcher-art.md`](design/2026-11-17-launcher-art.md); the
decisions are D103 and D104.

## Design phase complete

The screen inventory is settled. The planning questions that were deferred here
are answered in the plan: UNSAFE authid, the passive data port, the threading
model, the 2000-row cap, the site and settings format, the log format, MLSD, the
server foundation, and the local `tai` policy.

Two amendments landed after the close, both user-directed:

- **Risk marks (D31, amended by D87 and D105).** The local manager and the
  server may write inside `ur0:tai` and `ux0:tai`; a high-risk row still draws
  its red diamond. The extra high-risk confirmation was retired by D87.
  `ur0:tai/boot_config.txt` stays denied.
- **`FIRST 2000` (KTD7).** A directory longer than the cap says so on the band
  instead of pretending the list is complete.

## Process

1. Use `frontend-design` to create rough, direction-only mockups.
2. Put them in `docs/design/` with dated filenames.
3. Review one screen at a time with the user.
4. Record the settled choices here and in `docs/DECISIONS.md`.
5. Only then hand geometry to the implementation plan.

## Non-goals

- A desktop client layout.
- A VitaShell clone.
- A second alert colour.
- Decorative animation or a value that pulses.
- A theme system or alternate HUD layouts.
- Pixel-perfect mockups before the behavior is settled.

## Open design questions

None for the screens. The architecture and implementation plan owns the planning
and product questions listed under Design phase complete.
