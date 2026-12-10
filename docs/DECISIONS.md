# Decisions

Numbered records. Add a new entry when a choice would surprise a future reader.
If a decision is reversed, add a superseding entry; do not rewrite the old one.

## D1. The console is a peer, not a remote endpoint

**Date:** 2026-11-08
**Status:** accepted

**Context:** VitaShell serves the card but cannot connect out; a PC client sees
the Vita as a remote device. Either shape keeps the PC in the middle.

**Decision:** Local files and a saved FTP site are two live panes on the Vita.
Moving a file is one action on the console.

**Consequences:** The UI is designed around a two-pane workspace, not a tabbed
single pane. A desktop-client port and a server-only VitaShell clone are both
ruled out.

## D2. v1 ships client, local manager, and server

**Date:** 2026-11-08
**Status:** accepted

**Context:** The strategy calls the server a compatibility surface, but the
first release is meant to replace VitaShell's transfer role.

**Decision:** The client, local file manager, and anonymous FTP server ship in
v1.

**Consequences:** v1 is a replacement release, not a client MVP. The server
shares the FTP engine but adds a listener, a LAN trust boundary, and its own
screen. The server remains secondary to the workspace in design priority.

## D3. The server is anonymous read-write on the three Vita volumes

**Date:** 2026-11-08
**Status:** accepted

**Context:** VitaShell's server is simple and anonymous. Requiring an account
would add a credential surface the product does not otherwise need.

**Decision:** The server exposes `ux0:`, `ur0:`, and `uma0:` without login and
with read-write access. It is OFF at launch.

**Consequences:** Anyone on the LAN can change files while it is ON. The UI must
keep the ON state and client count visible, warn before the first start, and
deny protected paths. This is not a secure-server feature.

## D4. Passwords are always remembered, unencrypted

**Date:** 2026-11-08
**Status:** accepted

**Context:** Saved sites are meant to reconnect like FileZilla. A prompt on
every connect would make the saved-site list half-useful.

**Decision:** Each login site stores its password. The site file is not
encrypted, and the editor states that before the first save.

**Consequences:** Credentials on the card are readable by anything that can read
`ux0:data`. The app must not claim encryption, must mask the password in the UI,
and must never write it to the session log.

## D5. Multi-select and recursive folders are v1

**Date:** 2026-11-08
**Status:** accepted

**Context:** A file manager that moves one file at a time is a downloader with a
list. Homebrew transfers are usually folders, not single files.

**Decision:** Multi-select, recursive folder copy/move/delete, recursive upload,
and recursive download are v1.

**Consequences:** The queue, conflict prompt, progress, cancel, and partial-file
cleanup must handle a batch. The local operation planner needs a recursion and
copy-into-itself guard.

## D6. GPLv3, with VitaShell as the local-manager foundation

**Date:** 2026-11-08
**Status:** accepted

**Context:** VitaShell is GPLv3 and already contains a proven Vita file manager.
A permissive rewrite would cost more and lose that work.

**Decision:** vitaFTPShell is GPLv3 and may reuse VitaShell code in the local
manager. Reused code keeps its notices and stays inside this project.

**Consequences:** This project is an island in the MIT workspace. Its code must
not be copied into the MIT projects. A future permissive fork would require
replacing the reused code.

## D7. Plain FTP only in v1

**Date:** 2026-11-08
**Status:** accepted

**Context:** The day-one target is `ftp.gnu.org`, and the anonymous public sites
are plain FTP. FTPS and SFTP add crypto, key handling, and compatibility work.

**Decision:** v1 supports plain FTP only. FTPS, SFTP, HTTP, and WebDAV are out.

**Consequences:** Credentials and data cross the network in clear. The site
editor should not imply otherwise. A site that requires TLS or SSH fails with a
clear not-supported message.

## D8. No background daemon or kernel component

**Date:** 2026-11-08
**Status:** accepted

**Context:** The workspace has already paid for a shell plugin that failed on
hardware. A boot-time transfer daemon adds a bootloop risk for a convenience.

**Decision:** Transfers and the server run only while the app is open. v1 ships
no kernel plugin, `*KERNEL` entry, or boot component.

**Consequences:** Closing the app ends its transfers and server. The user must
keep the app open. This is a deliberate boundary, not a temporary limitation.

## D9. One active transfer, one server client

**Date:** 2026-11-08
**Status:** accepted; the one-transfer clause is superseded by D72 and D82, the
one-client clause by D86.

**Context:** Concurrent writers make the state model and the error model much
harder to prove on a console with one screen and one user.

**Decision:** One transfer is active at a time and additional items queue FIFO.
A server-side transfer occupies the same slot. The server accepts one client at
a time and refuses a second with a busy reply.

**Consequences:** The dock is the single place where transfer state lives. The
one-client context is historical: D86's four-session rule and R50 govern, and a
second server client is an accepted session, not a future feature.

## D10. First run seeds an anonymous example site

**Date:** 2026-11-08
**Status:** accepted

**Context:** The primary flow starts with an anonymous public archive. A first
launch with an empty site list makes the user type a host before seeing value.

**Decision:** First run includes an editable `ftp.gnu.org` anonymous site. It is
not auto-connected.

**Consequences:** The example can go stale or be removed by the user. It is a
starting point, not a directory service.

## D11. Visual design is a separate phase

**Date:** 2026-11-08
**Status:** accepted

**Context:** The requirements fix screens, behavior, and input. Pane geometry,
row density, and focus order are easier to judge as mockups than as prose.

**Decision:** Screen-by-screen design and mockups are deferred to a design phase
using `frontend-design`, with the user reviewing each screen. This contract does
not fix layout.

**Consequences:** No implementation may invent geometry before that pass. The
design phase can change layout without reopening product requirements.

## D12. Protected paths and boot-config denial

**Date:** 2026-11-08
**Status:** accepted; the server's app-data and `tai` write denials are
superseded by D87. The volume-root protection and the `boot_config.txt` denial
stand.

**Context:** The app can reach every mounted volume, and the server can be
anonymous read-write. A wrong delete or a boot-config write can cost the console.

**Decision:** Volume roots, `ur0:tai`, and `ux0:tai` cannot be renamed, moved, or
deleted. The server denies all access to `ur0:tai/boot_config.txt` and the app's
own data folder under `ux0:data`, and denies every write, create, rename, and
delete inside `ur0:tai` and `ux0:tai`. The local manager and downloads never
write, rename, or delete `boot_config.txt`.

**Consequences:** The file manager is not a raw root shell. A refused operation
names the protection and changes nothing. The server's path resolver must check
the normalized path, and a remote-supplied filename is validated before a local
path is built.

## D13. Persistence on ux0:, with an in-memory fallback

**Date:** 2026-11-08
**Status:** accepted

**Context:** The memory card can be absent, and the app must still browse `ur0:`
or run a first session.

**Decision:** Sites and settings live under `ux0:data`. If `ux0:` is unavailable,
the app runs with an in-memory list and says saving is unavailable.

**Consequences:** The app never creates a directory on a missing volume. The
user can test locally but loses saved sites at exit.

## D14. Passive FTP only

**Date:** 2026-11-08
**Status:** accepted

**Context:** The Vita is behind a home router; active mode requires the Vita to
accept inbound connections for the client role, which is the wrong default.

**Decision:** The client uses passive mode only. The server offers passive data
connections only.

**Consequences:** A server that requires active mode is out of scope. The server's
passive port strategy is an implementation-plan decision.

## D15. No PC-first workflow and no VitaShell parity

**Date:** 2026-11-08
**Status:** accepted

**Context:** The market already has desktop clients and VitaShell. Matching
either feature for feature would lose the console-first bet.

**Decision:** The product does not design around a desktop client and does not
chase VitaShell parity. Server mode is compatibility, not a feature race.

**Consequences:** Archive extraction, USB mounting, media playback, and every
VitaShell utility stay out. A feature request that only makes sense at a desk is
a candidate for refusal, not a roadmap item.

## D16. The session log is local and password-free

**Date:** 2026-11-08
**Status:** accepted

**Context:** The strategy metrics need transfer completion, crash-free sessions,
connect-to-first-listing, and server-matrix outcomes. There is no telemetry.

**Decision:** The app writes a bounded local session log with connection,
transfer, and server outcomes. Passwords never enter it.

**Consequences:** The log is evidence for the user and the release checklist, not
an analytics channel. Its format and rotation are deferred to planning.

## D17. The workspace uses two equal ledgers

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three WORKSPACE compositions were drawn at 1:1 with the real 5×7
face: A, two equal panels; B, one hero frame around both lists and the dock; C,
one expanded list with the other collapsed to a context strip. The product's
core claim is that both sides are live and a transfer is one action.

**Decision:** The WORKSPACE uses A: two equal 456 px panes with their own title
bands, a 12 px gutter, and a full-width transfer dock below them.

**Consequences:** Both trees are always visible and comparable, which is the
strongest reading of the console-as-peer bet. The active side is carried by a
2 px yellow left edge and a yellow title. B and C remain in
`docs/design/2026-11-08-workspace-directions.html` as rejected alternatives.
The state refinements are in
`docs/design/2026-11-08-workspace-a-states.html`; the settled geometry lands in
`docs/DESIGN.md` after review.

## D18. Marks persist after a completed batch

**Date:** 2026-11-08
**Status:** accepted

**Context:** R9 makes marks pane-scoped and persistent across directory changes
and pane switches, but it does not say what a completed transfer does. Clearing
on success would prevent an accidental repeat; keeping them preserves the set
the user built.

**Decision:** A completed batch does not clear the marks. They stay until the
user unmarks each row, or until the pane's connection or volume root changes.

**Consequences:** The dock's `DONE` state is the signal that the batch finished;
the marked rows remain selected, so pressing Cross again repeats the batch only
by the user's choice. Clearing a large set is one Square press per row in v1; a
bulk clear would be a new action, not a hidden behavior.

## D19. The site identity appears in the header and the remote pane

**Date:** 2026-11-08
**Status:** accepted

**Context:** R4 requires the remote pane to show the site name and host:port;
R66 requires the header to show the connection identity. On WORKSPACE both would
repeat the same string.

**Decision:** Keep both, with different roles. The header is the global status,
present on every screen; the remote pane's copy is local context and is dim.
The header's site is cyan; the pane's site is dim and its path is cyan.

**Consequences:** The identity appears twice on WORKSPACE. The pane copy is
quiet and small; if it proves noisy on hardware, amend R4 rather than drop the
header identity.

## D20. SITES uses a hero site card and a full table

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three SITES compositions were drawn: A, a 552 px ledger with a
selected-site detail and a password note; B, a single 924 px ledger with a
one-line summary strip; C, a compact hero card for the selected site above a
full-width table. The site book is a launcher, and the selected site's login
state is what the user checks before connecting.

**Decision:** SITES uses C: a 924 × 110 hero card for the selected site above a
924 × 230 table that lists every site in 30 px one-line rows.

**Consequences:** The selected site is unmistakable and its login and password
state are readable without opening the editor. The selected site appears twice
(card and table); the card is a preview, not a second list. The unencrypted
password warning stays in the editor; the card shows only `STORED` or
`NOT NEEDED`. The states are in
`docs/design/2026-11-08-sites-c-states.html`; the geometry lands in
`docs/DESIGN.md` after review.

## D21. The SITES card discloses unencrypted password storage

**Date:** 2026-11-08
**Status:** accepted

**Context:** D4 stores passwords unencrypted and the editor warns before the
first save. D20 left the card showing `STORED` without the risk, so the site book
was the one place credentials are listed without the disclosure.

**Decision:** A login site's card footer says
`PASSWORDS ARE STORED UNENCRYPTED`; an anonymous site says `NO PASSWORD STORED`.
`SQUARE TO EDIT` stays right-aligned on the same line. A failed login replaces
the note with the error.

**Consequences:** The risk is visible wherever credentials are listed, without a
new panel or an alert colour. This supersedes D20's consequence that the warning
stays in the editor; the editor still states it before the first save.

## D22. SITE EDITOR uses the preview card above the field table

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three editor layouts were drawn: A, the SITES card as a live
preview above six 30 px field rows; B, a single tall form with the site name as
its title; C, a two-column identity/login form. The editor changes the same
fields the SITES card displays.

**Decision:** SITE EDITOR uses A. The SITES card is the live preview; six field
rows sit below it; the card footer carries the password note or the validation
error; Square saves and Circle cancels.

**Consequences:** The site looks the same before and after editing, and the
password disclosure stays on the card. The editor's legend is only
`EDIT FIELD`, `SAVE`, `CANCEL`; Triangle and Start are not offered while editing,
so an unsaved edit cannot be lost by opening another screen. The states are in
`docs/design/2026-11-08-site-editor-a-states.html`; the geometry lands in
`docs/DESIGN.md` after review.

## D23. Leaving a dirty editor asks first

**Date:** 2026-11-08
**Status:** accepted

**Context:** Circle cancels the editor. A typed host or password is easy to lose
and the editor has no undo.

**Decision:** Circle on a dirty editor opens a CONFIRM prompt,
`DISCARD CHANGES`, with `KEEP EDITING` and `DISCARD`. A clean editor closes
immediately.

**Consequences:** One extra press protects typed credentials. The prompt belongs
to CONFIRM; the editor itself stays a single screen. The dock says
`CIRCLE TO CANCEL` only while the form is dirty.

## D24. A login site may have no password

**Date:** 2026-11-08
**Status:** accepted

**Context:** Some FTP servers accept a username with an empty password. Requiring
a password would reject those servers; allowing it leaves a login that may fail.

**Decision:** A login site may save with an empty password. The card shows
`PASSWORD  NOT SET`, the footer says `NO PASSWORD STORED`, and a refused login is
reported by the server reply through R15.

**Consequences:** The editor does not reject a valid server, and an empty
credential is visible rather than hidden. D4 still applies: any entered password
is stored unencrypted and the footer says so.

## D25. SERVER uses the console layout

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three server compositions were drawn: A, a status panel with a
dedicated warning panel and a client panel; B, status, warning, and client
bands; C, one instrument. The server is a control surface with a safety-critical
warning and one client slot.

**Decision:** SERVER uses A: a 552 px status panel with the state, address,
port, clients, access, and start/stop/cancel slab; a 360 px warning panel; a
360 px client panel.

**Consequences:** The warning has its own surface and cannot be mistaken for a
readout; the address and controls are one block. The client panel carries the
client identity, operation, path, and bytes; the dock carries the server status
or the active server transfer. The states are in
`docs/design/2026-11-08-server-a-states.html`; the geometry lands in
`docs/DESIGN.md` after review.

## D26. ACTIONS uses the action ledger and target panel

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three ACTIONS layouts were drawn: A, a 552 px action ledger beside a
360 px target panel; B, one full-width action table; C, the active pane replaced
by the actions with the other pane visible. The copy/move destination has to be
unambiguous.

**Decision:** ACTIONS uses A. The target panel states the current item or marked
set, the path, the destination, and the selected action’s consequence.

**Consequences:** The action list carries a description and a disabled reason
per row; the target panel carries the destination and consequence; the dock
repeats the selected action. C remains a rejected pane-mode alternative. The
states are in `docs/design/2026-11-08-actions-a-states.html`.

## D27. Local copy and move use the marks as the source and the current folder as the destination

**Date:** 2026-11-08
**Status:** accepted

**Context:** R29 and R31 require copy and move across volumes, but the
requirements never say how the destination is chosen. A destination picker would
add a screen and more presses. R9 marks persist across directory changes.

**Decision:** Copy and move act on the marked set; the active local folder is the
destination. The user marks items, navigates to the destination folder, opens
ACTIONS, and chooses COPY or MOVE `TO THIS FOLDER`. Copy and move need at least
one mark; rename and delete use the cursor. A copy into the same folder
duplicates; a move into the same folder is refused. A marked folder cannot be
copied or moved into itself or a descendant (R31).

**Consequences:** No picker; the marks, count, and destination path are visible
in ACTIONS; the marks stay after the operation (D18). A single-item copy or move
is one mark and a navigation.

## D28. CONFIRM uses the centered interrupt panel

**Date:** 2026-11-08
**Status:** accepted

**Context:** Three placements were drawn: A, a 600 × 300 centered panel; B, a
924 × 184 footer sheet; C, a 924 × 352 full screen. A destructive confirm is the
one interrupt the product allows.

**Decision:** CONFIRM uses A. The panel carries the title, context, item list or
consequence, the count, the warning, and the options. The safe option is focused
first; the destructive or committing option is the yellow slab; Circle cancels
from anywhere.

**Consequences:** The field behind stays quiet and the panel is the only focus.
The item list is a fixed five-row viewport; a longer set scrolls rather than
growing the panel. The states are in
`docs/design/2026-11-08-confirm-a-states.html`.

## D29. A long confirm list scrolls in a five-row viewport

**Date:** 2026-11-08
**Status:** accepted

**Context:** A delete or a batch conflict can name many items. The 600 × 300 panel
cannot grow, and the options must not cover a name.

**Decision:** The item list is a fixed five-row viewport. When the set is longer,
Up/Down scrolls it, a 2 px scrollbar shows the position, and the count, known
size, warning, and options stay fixed. The panel stays 600 × 300. The CONFIRM
input row gains Up/Down scrolling.

**Consequences:** Three items or three hundred share one panel; the options never
move; the count and known size state the whole set; every name is reachable by
scrolling. R58’s naming requirement is satisfied by the list plus the count and
size. The plan’s input table carries the added scroll.

## D30. The local manager may write inside the tai folders, behind a high-risk confirmation

**Date:** 2026-11-08
**Status:** accepted; the write permission stands, but the high-risk confirmation
and the server's blanket `tai` denial are superseded by D87. It supersedes D12's
consequence that the file manager is not a raw root shell.

**Context:** D12 forbids renaming, moving, or deleting `ur0:tai` and `ux0:tai`,
and R53 makes the server deny every write inside them. It never said what the
local manager may do to the files inside: `config.txt`, `plugins.txt`, a
`*.suprx`. A file manager that refuses the files its owner selects is not doing
the job, and the user directed that everything editable stay editable with the
risk carried by the interface.

**Decision:** The local manager may write, create, rename, and delete inside
`ur0:tai` and `ux0:tai`, after a high-risk confirmation that names the path and
says a bad edit can stop the console booting. `ur0:tai/boot_config.txt` remains
denied outright (R34). The `tai` directories themselves and the volume roots still
cannot be renamed, moved, or deleted (R33). The server keeps its blanket denial
(R53).

**Consequences:** The local and server rules differ on purpose: the person holding
the console is not the anonymous client on the LAN. The refusal for
`boot_config.txt` is a denial, not a warning, and it is the one path the app never
mutates. The risk table is shared policy, so a new high-risk path is one entry.

## D31. High-risk paths carry a row mark and a warning confirmation

**Date:** 2026-11-08
**Status:** accepted for the row mark; the warning confirmation is retired by
D87.

**Context:** D30 allowed the write, so the risk had to be visible before the act
rather than only inside the dialog. The design system allows a mark only when it
encodes something.

**Decision:** A high-risk row draws a 6×6 yellow diamond at `x+27` and its name
starts at `x+40`; every row reserves that column so names stay aligned. ACTIONS
names the risk on its target panel. The confirmation uses a high-risk body titled
`WRITE INSIDE <PATH>` with the boot warning and `CANCEL` / `CONTINUE`.

**Consequences:** The change is one glyph and one CONFIRM body, recorded in
`docs/DESIGN.md`; no new screen. The mark and the dialog say the same thing, which
is the point: the mark makes the user look, the dialog makes them decide.

## D32. The app ships one UNSAFE eboot

**Date:** 2026-11-08
**Status:** accepted

**Context:** R51 and R52 require the server to browse and write `ux0:`, `ur0:`,
and `uma0:`. A safe eboot has restricted filesystem access; COCKPIT's D42 records
that even reading `uma0:` capacity through `sceIoDevctl` returns `0x80010030`
under the safe authid and works under `UNSAFE`, confirmed on hardware.

**Decision:** One eboot, built with `UNSAFE`, with no safe variant.

**Consequences:** Installing requires "Enable Unsafe Homebrew" and the install
flow warns. The app runs with system-wide permissions it does not otherwise need.
That cost is accepted because a server that cannot write two of its three volumes
is not the product. The permission level is not used for anything beyond file
access.

## D33. Transfer success is judged by attributed cause class

**Date:** 2026-11-08
**Status:** accepted

**Context:** A raw completion rate punishes the app for the network and for the
remote server. A WiFi drop, a 421, or a peer that closes mid-transfer is not an
app defect, and counting it as one makes the metric useless for judging a release.

**Decision:** Every started transfer records an outcome and one cause class —
`app`, `server`, `network`, `storage`, or `user` — plus the stage it reached. The
release gate is zero app-class failures, and at least 95% completion over
transfers that were neither user-cancelled nor network-interrupted, minimum 20
attempts. Every failure still appears in the report with its class.

**Consequences:** The strategy's transfer completion rate is computed over the
attributable subset and published with the class breakdown beside it. A single
unexplained failure blocks the release, which is stricter than a percentage alone.
The class is assigned where the failure is mapped, in the protocol engine, not by
the UI.

## D34. Every remote delete confirms

**Date:** 2026-11-08
**Status:** accepted

**Context:** R24 required a confirmation only for a recursive remote delete. A
single remote file deleted by a mis-press is just as unrecoverable, and the local
pane already confirms every delete.

**Decision:** Every remote delete opens the same CONFIRM the local delete uses,
naming the items and saying it cannot be undone. A recursive delete also names the
count and total known size.

**Consequences:** One destructive rule for the whole app. A remote clean-up costs
one more press per item.

## D35. A failed data-channel transfer offers one-press retry

**Date:** 2026-11-08
**Status:** accepted; superseded in part: one-press retry is retired for v1, and
a failed item is retried by running it again.

**Context:** R26 distinguishes a dropped data channel from a dropped control
channel. Without resume, the useful recovery for the first is to run the item
again.

**Decision:** After a data-channel failure with a healthy control channel, the
dock offers `X TO RETRY` and re-queues only the item that failed. A control-channel
failure routes to reconnect instead.

**Consequences:** The dock gains one transition; resume stays out of v1. A retry
of a large file starts from zero and says so.

**Superseded (2026-11-16):** One-press retry is retired for v1. No retry command
was built, and the dock no longer offers `X TO RETRY`; a failed item is retried
by running it again. The decision above stays as the record of what was chosen
at the time.

## D36. A cross-volume move is all-or-nothing

**Date:** 2026-11-08
**Status:** accepted

**Context:** A move across volumes is a copy, a rename into place, and a delete of
the source. If the delete fails, the two volumes disagree about whether the file
moved, and the user is left to work out which copy is real.

**Decision:** If the source delete fails, the destination is removed as well, so
the operation leaves nothing changed. If that rollback also fails, the dock names
both paths and reports `MOVE INCOMPLETE`. Free space is checked before the copy
when the platform reports it.

**Consequences:** R42 carries the rule. A failed move costs a second full copy in
the worst case, which is the price of never leaving a duplicate the user did not
ask for.

## D37. The server stops and reports when the network drops

**Date:** 2026-11-08
**Status:** accepted

**Context:** With WiFi down the server has no address to advertise and no client
can reach it. Staying ON would claim a state the app cannot back.

**Decision:** A network loss while the server is ON stops the listener and the
session, returns to OFF, and names the reason: `NETWORK LOST - SERVER STOPPED`.

**Consequences:** The port is free for a restart, and the ON state always means a
listening socket. A user who reconnects starts the server again.

## D38. One worker thread owns every long operation

**Date:** 2026-11-08
**Status:** accepted

**Context:** A single cooperative loop would keep the model simple, but name
resolution is a bounded blocking call and would freeze the frame; R70 forbids a
stalled UI. Thread-per-role would put two writers near the one transfer slot.

**Decision:** One worker thread owns the client session, the server listener and
its slot, the transfer queue, and the local batch job. The main thread owns the UI
and draws. Commands and events cross fixed-capacity rings; listing snapshots are
published by a single index write.

**Consequences:** Each piece of shared state has exactly one writer, and the one
transfer slot is enforced by the thread that runs it. The cost is two structures
to hand off and no direct call from the UI into the engine.

## D39. The server's passive data port is the control port plus one

**Date:** 2026-11-08
**Status:** accepted; the port rule is superseded by D92, and the entry stays as
history.

**Context:** The server runs one data transfer at a time, so a single data
port cannot collide with itself. An ephemeral port would work on the LAN but makes
router forwarding impractical, and the screen edits only one port.

**Decision:** The data listener binds the control port plus one, on the LAN
address, and is advertised in the PASV reply. The port editor accepts 1024–65534
so the pair stays valid.

**Consequences:** A home router needs two rules, not a range. A bind failure on
either port is reported on the same error line, naming both.

**Superseded (2026-11-16):** D92 replaces the single-port rule. The server binds
only the control port at start and gives each session slot its own data port on
that slot's first PASV; a control-port bind at start leaves the server OFF, and
a data-port bind at PASV answers 425 and leaves the server ON.

## D40. The FTP server is written in the core; nothing is vendored

**Date:** 2026-11-08
**Status:** accepted

**Context:** VitaShell's server is GPLv3 and proven on hardware, and libftpvita is
an MIT server library. Either could be reused. Both are whole implementations
with their own path handling and their own globals, and this project's safety
rules live in one path table that the client, the server, and the local manager
must share.

**Decision:** Both roles are written in `src/core/ftp/` against RFC 959 and RFC
3659, sharing the reply parser, the listing formatter, the path table, and the
transfer planner. VitaShell and libftpvita are behavioral references only. The
project stays GPLv3 by choice, and COCKPIT's MIT graphics layer is adapted with
its notice.

**Consequences:** One path-rule source of truth, so R53's denials cannot drift
from the client's checks. The server command loop is new code and is proven by
the scripted-client tests and the M5–M7 hardware rows. `docs/THIRD_PARTY.md`
records that nothing is vendored.

## D41. A server-side upload overwrites without a console prompt

**Date:** 2026-11-08
**Status:** accepted

**Context:** R41 asks before overwriting an existing destination. In client mode
the person at the console answers. In server mode the writer is an anonymous PC
and the console may be unattended, so a console CONFIRM would hold the one
transfer slot with no one to answer it while the PC waits for a reply.

**Decision:** A file received in server mode overwrites an existing destination
through the templed write, with no console prompt. The SERVER warning says that
uploads replace files of the same name. Client-side and local transfers keep the
R41 prompt.

**Confirmed by the user** in the planning session that wrote this plan.

**Consequences:** The one slot is never parked on a question nobody can answer.
The overwrite is disclosed where the server is started, not at the moment it
happens. If the disclosure proves insufficient on hardware, the alternative is a
550 refusal, recorded here so it is one decision away.

## D42. The server's trust boundary is canonical paths, two rename operands, and a peer-checked data socket

**Date:** 2026-11-08
**Status:** accepted; extends D12's protected set.

**Context:** The server takes paths from an anonymous LAN client, and the exposed
volumes are case-insensitive. A denial table matched against the client's spelling
is defeated by `UR0:/TAI/./BOOT_CONFIG.TXT`, a repeated separator, or a different
case, and a rename that checks only its destination can move a file out of the
load path. The data listener is reachable by any host on the LAN, not only by the
control client.

**Decision:** Denial, protected, and risk checks run on one canonical form:
`.` and empty segments removed, separators collapsed, `..` clamped, and the volume
and every segment compared case-insensitively while the original bytes go to the
filesystem. `ur0:data` and `ux0:data` join the protected set for every role. A
rename is refused when either operand is denied. A data connection is accepted
only from the control connection's peer address, and the backlog is drained when
PASV arms. Any server command that mutates a path takes the transfer slot, so a PC
cannot delete what the Vita is writing.

**Confirmed by the user** in the planning session that wrote this plan, including
the peer-address rule and the wider 450.

**Consequences:** The remote control and the local pane enforce the same table,
and a case variant can no longer reach a denied file. A PC whose data connection
comes from a translated address (a second NAT) is refused; that is the correct
trade for not handing the file to a stranger. The slot now covers mutating commands
as well as data commands, which is a wider 450 than R38 previously stated.

## D43. One shared FTP core, event callbacks, explicit deadlines, and an ABOR grace

**Date:** 2026-11-09
**Status:** accepted; implementation shape for U6/U7.

**Context:** The plan named `client.c` and `server.c`, but both roles need the
same control-line cap, the same remote path normalizer, and the same templed
write. Duplicating them would let a fix to the 4096-byte line cap or the
`.vftp.part` discipline drift between the client and the server. The client also
has to tolerate both legal ABOR reply orders (`426` then `226`, or `226` then a
late `426`) without letting the trailing reply become the next command's answer.

**Decision:** `src/core/ftp/ftp.c` owns the shared line reader, remote path
normalizer, cause/stage names, and templed write. `client.c` and `server.c` own
their state machines and report through one event callback each; they own no UI,
no listing arena, and no queue. The client budget is 10 s total with 3 s resolve,
3 s connect, 2 s greeting/login, and 2 s first listing caps; a control command has
5 s and a data operation a 15 s idle deadline. After an abort the client keeps a
250 ms drain grace: a `225`/`226` starts it, a trailing `426` is consumed, and a
new command is refused during it rather than allowed to claim the stale reply.
Recursive folder planning, the conflict gate, and the transfer queue remain
U8/U16/U17; U6 proves the single-file transfer and the high-risk gate that the
planner consumes.

**Consequences:** The engine is three files, not two, and the host suite drives
both roles through scripted peers. A cancel can report the transfer done and
still refuse the next command for up to 250 ms; that is the cost of not shifting
the reply stream. A server that answers ABOR with one definitive refusal ends
the grace immediately and keeps the session. A listing name that does not fit the
256-byte entry is dropped, not truncated, so a later action cannot target a
different file. The adapters and the worker still own the sockets, files, rings,
and listing generations.

## D44. vitaFTPShell is a standalone public repository

**Date:** 2026-11-09
**Status:** accepted; supersedes the workspace-boundary language in D6.

**Context:** vitaFTPShell was built inside a multi-project workspace whose other
projects are MIT-licensed. The project now has its own public repository,
[`ghostmeson/vitaftpshell`](https://github.com/ghostmeson/vitaftpshell), with its
own history, issue tracker, and release artifacts. It no longer shares a source
tree or a repository with those projects.

**Decision:** vitaFTPShell is a standalone GPLv3 project. Its repository contains
only this app, its tests, and its documentation. The project remains GPLv3 by
choice (D6, D40) and may still reuse VitaShell code under the same license. The
COCKPIT-derived graphics files keep their MIT notice in
[`LICENSES/COCKPIT-MIT.txt`](../LICENSES/COCKPIT-MIT.txt). The "MIT workspace"
boundary language in D6 is retired; D6's choice of GPLv3 and its reuse allowance
stand.

**Consequences:** Contributions, issues, and releases happen in one repository.
No cross-repository copying rule is needed, but every third-party notice stays
with the code. The COCKPIT-derived files remain identifiable so the MIT notice is
never lost.

## D45. A cross-volume move is atomic per file, not per batch

**Date:** 2026-11-09
**Status:** accepted; narrows R42's all-or-nothing wording for a multi-file batch.

**Context:** R42 and D36 call a cross-volume move all-or-nothing. U17 showed that
a whole-plan rollback cannot keep that promise for a folder or batch: once a
file's source is deleted, removing its destination to "undo" a later failure
deletes the only surviving copy. The executor reproduced that loss with two
moves and with a folder move.

**Decision:** Each file move is copy, rename, delete source. If the source delete
fails, a destination the plan created is removed; if that removal also fails the
operation reports `MOVE INCOMPLETE: <source> -> <destination>`. A destination
that already existed is left with the new bytes and reports
`MOVE FAILED - DESTINATION KEPT`, because its old bytes were replaced at commit
and removing the new file would leave neither. A batch that fails after some
moves leaves the completed moves and reports `MOVE FAILED - n OF m MOVED`; no
rollback removes a moved file. A copy rollback removes only a destination the
plan created, never one that existed before it.

**Consequences:** R42's guarantee is per file, not per batch. The dock can show a
partial batch with a moved count; the user can retry the remainder. The local
manager never deletes the only copy to fake an all-or-nothing batch. The plan's
U17 scenario is updated to say so.

## D46. Planner and handoff caps are finite and refuse, never truncate

**Date:** 2026-11-09
**Status:** accepted; implementation shape for U8/U15/U16/U17.

**Context:** A recursive plan and a cross-thread ring both need a bound before
the Vita memory measurement in U14. A truncated plan or a silently dropped
record is worse than a refusal: it can leave a folder half-copied or a stop
command unseen.

**Decision:** The planner uses a 256 KiB path arena, 2048 steps, and 2048
rollback records. A plan that would exceed any of them is refused with
`PLAN TOO LARGE`; it is never truncated. The transfer queue holds 64 descriptors.
The command ring holds 64 records, the event ring 128, and the bulk lane 8 KiB;
a normal command that overflows is counted in `lost`, while `SERVER STOP` and
`CANCEL` have dedicated slots and are never dropped. Progress is a one-record
seqlock latch; the server state is latched separately. Each pane has three
listing generations.

**Consequences:** A batch larger than 64 transfers or a plan larger than 2048
steps must be split into runs; the UI reports the refusal rather than silently
dropping items. The numbers are measured again in U14 and can be raised only with
a decision and a memory measurement.

## D47. UI commands carry explicit paths; ACTIONS uses the cursor or the marks

**Date:** 2026-11-09
**Status:** accepted; implementation shape for U9.

**Context:** The first reducer pass stored the active folder in the ACTIONS target
and emitted one TRANSFER command with a mark count. The worker cannot read
`UiState`, so it would have transferred the cursor item instead of the marked set
and could delete the folder the user was standing in instead of the cursor row.

**Decision:** The ACTIONS source is the cursor row for rename, delete, and new
folder, and the marked set for copy, move, and delete when marks exist. The
current folder is the copy/move destination; the other pane is the transfer
destination. Cross on a file with marks emits one `TRANSFER` command per mark;
without marks it emits one for the cursor. A high-risk action confirmed inside
the reducer emits `RUN_ACTION` with the approval flag; only a confirm requested by
the worker returns a `CONFIRM` command. The worker's save result clears the
editor's dirty flag through its own event. Commands carry paths, never pointers
into `UiState`.

**Consequences:** A marked batch uses one command per item and is bounded by the
command ring and the queue. The worker never infers a source from the current
folder. The reducer remains the only writer of `UiState`.

## D48. Adapters are constructed once; the net address is host-order bits

**Date:** 2026-11-10
**Status:** accepted; implementation shape for U12 and U13.

**Context:** The composition root must construct each platform adapter once and
the policy must not learn a Sce type. The NetPort contract said "network byte
order", which is ambiguous for a uint32 on a little-endian ARM: the fake and the
socket adapter could disagree on how to print the same address.

**Decision:** Each adapter exposes one plain-C constructor (`psp2_net_port`,
`psp2_fs_port`, `psp2_input_port`, `psp2_ime_port`, `psp2_clock_port`,
`psp2_log_port`). `main` calls each once and passes the ports to `app_create`.
`NetAddress.addr` holds host-order bits (octet 1 in bits 31..24); the net adapter
converts with `htonl`/`ntohl` at the socket boundary. The FS adapter reports
`mtime` unknown, uses the `0x3001` devctl free-space call and the
`sceAppMgrGetDevInfo` fallback only for `ux0:`, and returns
`rename_replaces() == 0` so KTD12 always uses the aside fallback. The app target
compiles the real core/gfx/ui/app/adapter sources and links `vita2d`, the SDK
stubs the adapters call, `m`, and `pthread`.

**Consequences:** A new adapter is a new constructor plus a new file on the
allowlist; it never changes `main`'s policy. Printing a peer is now exact on
hardware and on the fake. The aside fallback costs one extra rename on every
overwrite until a hardware session proves `sceIoRename` replaces.

## D49. One worker thread; inline worker stepping for the host test

**Date:** 2026-11-10
**Status:** accepted; implementation shape for U13.

**Context:** The product needs a worker that never blocks the frame loop, while
the integration gate needs deterministic, single-threaded observation of the
same code. Two implementations would let the tested one drift.

**Decision:** `worker_step` is the only unit of work. In the product, `app_start`
runs it on a POSIX thread with an 8 ms sleep; `app_create(..., 0)` leaves the
thread off and `app_tick` calls the same `worker_step` inline. Commands, events,
the confirm latch, listings, and the site snapshot all use `src/core/handoff.c`.
The site book snapshot is 16 KiB, carries no passwords, and is read with a
generation number; the save result is a separate event; the worker emits a full
site only for the editor. `worker->done` is atomic and `worker_step` returns
before ticking when it is set.

**Consequences:** A host test exercises the real worker and reducer without a
thread. The product's only concurrency is the handoff and the atomic done flag.
The 16 KiB bulk lane is part of D46's cap; raising it needs a memory measurement
and a new decision.

## D50. The renderer reads state; 36 preview states are the evidence

**Date:** 2026-11-10
**Status:** accepted; implementation shape for U10/U11.

**Context:** U10/U11 require every settled state to render from state alone and
the geometry to be asserted without a golden image. Glyph rectangles cannot name
the string that was drawn, so the draw-call trace alone cannot prove the copy.

**Decision:** `src/ui/render.c` dispatches the current screen and draws the
shared header; every screen reads `const UiState` and returns nothing. A
`font_set_trace` hook records each string, position, size, and colour for the
host suites; the app leaves the hook NULL. `tools/preview` builds 36 fixtures
from `UiState` and writes one PNG per settled state. Two settled-composition
amendments are recorded here: the SERVER warning uses ten micro lines so the
D41 upload-overwrite disclosure fits without shrinking the panel, and the
TEXT ENTRY unavailable notice sits on a black scrim, never the selection wash.
The sites table has a `first` row so the selected row stays visible past six.

**Consequences:** The render suites assert the DESIGN geometry and copy, and the
preview is evidence rather than a golden image. A new screen state needs a
fixture, a draw-call assertion, and a preview file.

## D51. High-risk writes and the one slot are enforced in the worker too

**Date:** 2026-11-10
**Status:** accepted; the one-slot and external-busy clauses are superseded by
D72, D82, and D85; the high-risk confirmation is retired by D87. The hard
protected-path and boot_config enforcement stands.

**Context:** A reducer-only risk check cannot see the final name of a new folder
or rename, and a marked batch can contain a high-risk item that is not the
cursor. A reducer-only slot check cannot see a PC's server transfer.

**Decision:** The reducer checks the destination and every marked source before
it emits a local write, and opens `UI_CONFIRM_HIGH_RISK` when any result is
`PATH_RISK_HIGH`. The worker re-checks the built plan, asks for the same
confirmation when the final path is high risk, and refuses a plan whose fact
scan overflowed `WORKER_FACTS_MAX` or `WORKER_REMOTE_DEPTH` with `PLAN TOO
LARGE` instead of copying a prefix. The worker gates the client pump on
`ftp_server_busy`, and sets `ftp_server_set_external_busy` while an app
transfer or queued item owns the slot, so a server data command answers 450.
A local action refuses while a transfer or server data command is active.
Same-folder copy candidates are statted before planning so a second copy does
not silently overwrite the first.

**Consequences:** Safety no longer depends on the screen that emitted the
command. A local batch waits for the slot instead of running beside a transfer.
A batch larger than the fact cap is refused, not partially executed.

## D52. IME initialization stays an adapter-owned hardware claim

**Date:** 2026-11-10
**Status:** accepted; implementation shape for U12.

**Context:** The IME init order is an open decision. The app needs UTF-8 in and
UTF-8 or cancellation out, and the password must never reach a log.

**Decision:** `psp2_ime.c` configures the common dialog once before the first
dialog, initializes the IME dialog per open, and converts bounded UTF-8 to
UTF-16 and back inside the adapter. Every step that has not run on hardware
carries a `[C]` comment naming the claim. The reducer keeps the previous value
and focus on cancellation; the app draws no keyboard. If `begin` fails, the
app reports `TEXT ENTRY UNAVAILABLE` and the field is unchanged.

**Consequences:** U14 may need to change the init order or load the IME module;
that change stays in the adapter and never reaches policy.

## D53. The local pane opens at ALL DRIVES; Triangle/Select swap

**Date:** 2026-11-10
**Status:** accepted; supersedes R2's default local path for the v1 workspace and
the DESIGN input table's Triangle/Select bindings.

**Context:** The first hardware session showed that starting inside `ux0:data`
made the console feel like a folder view rather than a file manager, and the
user asked for VitaShell's all-drives root. The same session found the settled
Triangle/Select bindings backwards for the user's hands.

**Decision:** The local pane always opens at a virtual root that lists the
mounted `ux0:`, `ur0:`, and `uma0:` volumes. Entering a volume shows its root;
Circle from a volume root returns to `ALL DRIVES`. The virtual root disables
copy, move, rename, delete, and new folder; a volume root keeps new folder as
its only action. Triangle opens ACTIONS and Select opens SITES in the
WORKSPACE; the SITES screen's own Triangle (new site) and Select (delete) are
unchanged. The workspace legend follows the new bindings. A download whose
local destination is the virtual root lands in `ux0:data` when it exists,
otherwise the first mounted volume root.

**Consequences:** The last local path is still saved but is not the startup
view. The local pane shows a `DRIVE` value for a volume row. A transfer from
the remote pane at the virtual root has a real destination instead of a
synthetic path. R2's "last local path" startup rule is deferred until a
settings surface exists.

## D54. The session log is always-on, structured, and diagnostics-first

**Date:** 2026-11-10
**Status:** accepted; supersedes the 64 KiB, one-generation log in D39.

**Context:** The first hardware session produced a 9-line log that could not
explain a folder listing, a failed connection, or a server start. The user
asked for a log that records the app, its actions, button presses, what they
did, and every error, so a user can upload it for diagnosis.

**Decision:** The log is always on and records structured events for:
app start/stop with version and build; screen changes; every button edge (not
repeat ticks); every command emitted and received; IME begin/result/cancel
with field name and masked flag, never the value; local and remote listing
begin/open/read/end with path and count; queue enqueue/depth; transfer
start/done/fail with bytes, total, cause, and stage; connect/login/failure with
stage and cause; server start/stop/client; site/settings saves; and every
error with a mapped reason. The log keeps 256 KiB per file and three
generations: `session.log`, `session.old.log`, `session.old2.log`.

The app never writes the log directly. It pushes fixed `HandoffLogRecord`
entries to the worker, which is the one writer; a full log ring counts the lost
entries and writes a `log` event with the count. Passwords, IME values, and raw
server reply text never enter a record. A server-class error logs
`server reply withheld` instead of the reply text. Paths, site names, and hosts
remain, because they are the diagnostic context the user asked for.

**Consequences:** A normal session writes more often to `ux0:data`; the log is
unencrypted and contains paths and site names. The session log is now three
files; a user should upload all three. A button sequence that is not in the
current file may be in `session.old.log` or `session.old2.log`.

## D55. Listings apply inside the begin/end pair; actions report in the workspace

**Date:** 2026-11-10
**Status:** accepted; governs the listing handoff and the file-manager action
feedback.

**Context:** The first b18 hardware session showed folders and files, but every
file action appeared dead. The host integration test found two independent
causes. First, the action ledger treated the *pane path* as the protected item,
so at `ux0:` every selected child inherited `VOLUME ROOT` and copy, move,
rename, and delete were disabled. Second, a run stayed on ACTIONS, which has no
status line, so a refused plan, a failed delete, and a successful operation all
looked identical. While reproducing this, the test also exposed a listing race:
the worker publishes rows on one channel and events on another, so the app
could apply a new listing before draining its begin event; the later begin then
cleared the rows and left an EMPTY folder.

**Decision:** The action lock follows the selected item, not the folder, so a
child of a volume root is actionable while the root itself is not. Running an
action leaves ACTIONS for WORKSPACE, where the transfer dock shows progress and
the result; a confirmation returns to WORKSPACE after its run. The idle dock's
third line shows `state->status` in yellow until the next key, on both
WORKSPACE and ACTIONS. A published listing is applied when its end event is
drained, after the begin event that cleared the pane and before the end event
that clears `READING`; the rows and the event therefore stay in one order.

**Consequences:** The local pane no longer disables every file action at a
volume root. A disabled action or a worker error is visible without leaving the
ledger, and an action that runs is visible in the dock. The listing handoff has
one apply point; a future second apply path would reintroduce the empty-folder
race and needs a new decision.

## D56. The IME follows the SDK sample, and its failure code is logged

**Date:** 2026-11-11
**Status:** accepted; closes the IME initialization order left open in AGENTS.md.

**Context:** The b18 session log shows five `command cmd=open_ime` entries each
followed by `ime cmd=begin detail=unavailable`. New folder and rename cannot
work without the system text entry. The adapter had four differences from the
IME sample shipped in `vitasdk/share/gcc-arm-vita-eabi/samples/ime`:

- it did not call `sceAppUtilInit` before `sceCommonDialogSetConfigParam`;
- it left `SceImeDialogParam.supportedLanguages` at zero and `languagesForced`
  false;
- it did not call `sceCommonDialogUpdate` (the sample uses
  `vita2d_common_dialog_update`) every frame, so the dialog cannot advance;
- it treated `SCE_COMMON_DIALOG_STATUS_NONE` immediately after init as an error.

**Decision:** The IME adapter follows the sample: apputil init first, a
common-dialog config with a concrete English/CROSS value instead of the
`MAX_VALUE` sentinels, `SCE_IME_LANGUAGE_ENGLISH` with `languagesForced`, and a
short NONE grace. `draw_present` calls `vita2d_common_dialog_update` every
frame. `TextInputPort` gains `last_error`, a plain integer the app writes to
the session log; policy never interprets it. The typed value, the password
flag, and the field title still follow the D54 rules: no value is logged.

**Consequences:** `SceAppUtil_stub` is linked. `src/gfx/draw.c` remains the only
file that includes `vita2d.h`; the IME adapter does not reach into the renderer.
The sample sequence and the NONE grace are `[C]` until the b20 run proves them;
the raw error code makes the next failure classifiable instead of another
`unavailable`.

## D57. The worker runs on a 128 KiB stack and fsop_run keeps a small frame

**Date:** 2026-11-12
**Status:** accepted; fixes the b20 rename crash.

**Context:** The complete b20 core shows the app worker thread, named `pthread`,
stopping with `0x30004` (data abort) at `fsop_run+0x16`, called from `run_plan`.
The `STACK_INFO` note gives the worker stack `0x4d2c` (19,756 bytes); the b20
`fsop_run` frame was `0x4c54` (19,540 bytes). The compiler had inlined
`run_copy_file`'s 8 KiB buffer into `fsop_run`, so a rename that copies nothing
still reserved most of the worker stack. The host tests ran `fsop_run` on the
main test thread's large stack, so they could not see it.

**Decision:** The worker is created with a 128 KiB stack through
`pthread_attr_setstacksize`; if the attribute or the size is refused, the app
falls back to the pthread default. `run_copy_file` is `noinline`, so its copy
buffer exists only during an actual copy. The rollback-index array uses
`uint16_t` because `FSOP_ROLLBACK_MAX` is 2048. The resulting b21 frames are
about 5,476 bytes for `fsop_run` and 11,324 bytes for `run_copy_file`.

**Consequences:** The worker costs 128 KiB of memory, which is small against the
listing arena. The stack-size request is a `[C]` platform claim until the b21 run
shows it; the fallback keeps the app starting if the Vita refuses it. The
`fsop_run` frame is now a budgeted resource: a future 8 KiB local array in that
function would reintroduce the bug, and the copy buffer must stay in its own
function. Host tests still do not reproduce a small worker stack; the core dump
is the evidence for this class of defect.

## D58. "No selection" is not the current folder

**Date:** 2026-11-12
**Status:** accepted; supersedes the implicit fallback in D55's action source.

**Context:** The b21 run made rename work, then showed that inside a folder the
ACTIONS ledger still offered copy, move, upload, rename, and delete with the
cursor on `..`. `ui_actions_prepare` fell back to `pane->path` when there was no
row, so those actions targeted the folder the user was standing in. In an empty
folder this made the folder itself the delete/rename target.

**Decision:** `UiActions` carries `has_selection`, true for any selected row
other than `..` or for any marked item. With no selection, copy, move, upload,
download, rename, and delete are disabled with `NO SELECTION`; NEW FOLDER is the
only live action and still creates in the current folder. The ledger path names
the current folder for context, but the target panel says `NO SELECTION` and the
dock shows the selected action's reason. `handle_actions_key` refuses a
non-new-folder action if `has_selection` is false, even if an enabled flag was
forced.

**Consequences:** The cursor on `..` no longer makes the current folder a file
target. Marks remain a selection for copy, move, and delete even when the cursor
is on `..` (D18/D27). NEW FOLDER keeps the current folder as its destination, so
it remains available in an empty folder. A future action that needs the current
folder without a selection must be added to the explicit NEW FOLDER exemption.

## D59. The advertised address is host order; free space is a device query

**Date:** 2026-11-12
**Status:** accepted; fixes the b22 server-address and card-warning defects.

**Context:** The b22 SERVER panel showed `192.29.168.192` while the console's
system TTY recorded `192.168.29.192`; the PC `nc` and FileZilla both timed out.
`psp2_net.c` stored `inet_pton`'s network-order result directly in
`NetAddress.addr`, but the port's convention is host order everywhere else
(`net_connect` applies `htonl`). In the same run the Vita warned about the memory
card after the server started. The worker was calling `sceIoDevctl(0x3001)` for
free space on every subfolder, including `ur0:` and `uma0:`. VitaShell's FTP
library uses `INADDR_ANY`, a 128-connection backlog, and a 4 MiB net pool; its
file browser queries free space on the device entry, not each folder.

**Decision:** `net_link` converts the resolver result with `ntohl` before it
becomes a `NetAddress`. The net pool is 4 MiB and the listener backlog is 128,
matching `ftpvitalib`. Free space is a per-volume value: the worker caches it,
queries at the volume root or on first use, and the adapter queries only `ux0:`
(devctl `0x3001`, then `sceAppMgrGetDevInfo`); `ur0:` and `uma0:` report unknown
and the UI renders `--`.

**Consequences:** The SERVER panel shows the address the console actually has,
so a PC can reach the control port. Other volumes lose a free-space number but
no longer trigger repeated card-slot devctl calls. Each session now has its own
PASV data listener (D92), where the old rule was one listener on `control+1`;
VitaShell creates an ephemeral PASV socket per command. If
the control connection works but PASV does not, that is the next server change.
The control accept still uses the non-blocking `select` on the worker; if it
does not accept at the corrected address, the fallback is `ftpvitalib`'s
blocking accept on a dedicated thread.

## D60. Local COPY/MOVE use a clipboard and PASTE

**Date:** 2026-11-12
**Status:** accepted; supersedes D27's same-folder destination for local
COPY/MOVE.

**Context:** The b23 run made FTP work and exposed the file-manager actions.
COPY/MOVE always used the current folder as the destination. A MOVE therefore
targeted the folder the source was already in, and a COPY offered to overwrite
its own source. The user could not choose a destination at all. VitaShell's file
manager solves this with a copy/cut list and a paste action.

**Decision:** COPY and MOVE do not touch the filesystem. They freeze the marked
paths (maximum 64) into a local clipboard and return to WORKSPACE. The user
navigates to the destination; ACTIONS then shows PASTE first and CLEAR second
instead of COPY/MOVE. PASTE runs one COPY or MOVE command per clipboard path
into the current folder. A same-folder MOVE is disabled with `ALREADY HERE`; a
same-folder COPY is allowed and uses a free copy name. The clipboard is
independent of the marks and survives volume changes. CLEAR discards it.

**Consequences:** Local copy/move is a two-step action, as in VitaShell. The
67th mark cannot be armed; the UI reports `TOO MANY ITEMS`. Cross-pane movement
remains UPLOAD/DOWNLOAD, not COPY/MOVE. A clipboard source that is deleted before
PASTE fails safely with `SOURCE NOT FOUND`. The marks remain the visible
selection; the clipboard is a separate frozen list.

## D61. Destructive confirmations name every full path and are the only gate

**Date:** 2026-11-12
**Status:** accepted; hardens the DELETE flow.

**Context:** The DELETE confirmation could list already-deleted marks because
marks survived a completed delete. It showed bare names, so marks from different
folders were ambiguous. A high-risk delete replaced the item list with a
path-only high-risk dialog, so the user approved a set they could not see.

**Decision:** Marks are pruned against the listing that replaces them: a mark
whose parent is the listed folder and whose row is gone is removed; marks in
other folders survive (D18). DELETE always opens one `UI_CONFIRM_DELETE` with the
full path of every source, `high_risk` set if any source is high-risk, the risk
path, and the full list. The choice focus starts on CANCEL; the DELETE choice
sets `value=1` for the worker so the approved high-risk plan runs without a
second confirmation. `boot_config.txt` and protected paths are refused before
the dialog; the worker repeats the check. The dock direction for a delete is
`DELETE`.

**Consequences:** The next delete cannot silently include a previous one. A
cross-folder marked set is named by full path. A high-risk delete still requires
the DELETE choice but shows the items. A delete of a folder shows `DIR` for that
row and the full path; the worker's recursive plan remains the authority, and
the warning says the operation cannot be undone.

## D62. The FTP client gets a real connect window and names its failure

**Date:** 2026-11-12
**Status:** accepted; first FTP-client diagnostic decision.

**Context:** The only seeded site, `ftp.gnu.org:21`, is healthy: from the Mac,
`nc -vz ftp.gnu.org 21` succeeds and `curl ftp://ftp.gnu.org/` receives
`220 GNU FTP server ready.` followed by anonymous `230`. The b18 Vita log failed
at `stage=connect` after about 3.4 s, which is the old 3 s connect deadline. The
log carried neither the resolved IPv4 address nor the raw `NetResult`, and the
UI showed `NOT CONNECTED` while the worker was trying, so a network block and a
client bug looked identical.

**Decision:** The client connect deadline is 12 s, the greeting/login window
5 s, and the session budget 25 s. On `FTP_CLIENT_CONNECTING` the worker logs
`connect` with the resolved IPv4, port, and `stage=begin`; on failure it logs
`connect_fail` with the same address, port, mapped detail, and raw `NetResult`
value. The resolver result is rejected when it is `0.0.0.0`, falling back to
`gethostbyname`. SITES and the remote pane show `CONNECTING` until the session
succeeds or fails. The seeded site is unchanged; it is not the defect.

**Consequences:** A slow Vita WiFi handshake has room to complete. A failure now
has a location and a class: `value=2` at the correct address means the Vita's
network path drops port 21; `4` is a refusal; `9` is the socket/select layer.
If `value=2` appears at `209.51.188.20`, the next test is a LAN FTP server on the
PC, because no client change can open a blocked external port. The worker may
block for up to 12 s during the connect; the main thread keeps drawing the
CONNECTING state.

## D63. PASV uses the control peer's address, not the advertised host

**Date:** 2026-11-12
**Status:** accepted; supersedes the foreign-PASV refusal rule.

**Context:** The b27 localhost log shows the control connection, greeting, and
login succeeding, then `connect_fail stage=data cls=server value=0`: the server
advertised its LAN address in the 227 reply, the client's control peer was
`127.0.0.1`, and `reply_parse_pasv` refused the different host. The server
accepted one client and lost it immediately. The older external
`ftp.gnu.org` run failed at the first listing after the old 2 s window.

**Decision:** A 227 reply contributes only its data port. The client connects
to the control peer's IP with that port, ignoring the advertised host. This is
the FTP-bounce-safe choice because the untrusted server cannot redirect the
data connection to a third host, and it makes localhost, NATed servers, and
servers with multiple addresses work. The first-listing window is 10 s, command
10 s, data idle 20 s, and the session 35 s. A data connect failure stores its
`NetResult`, so `connect_fail ... value=` names the data-layer result too.

**Consequences:** Localhost no longer fails at `PASSIVE REFUSED`. A server whose
227 host is private while the control host is public now works. The app's own
server still advertises its LAN address; the client ignores it and connects to
the control peer, which is correct for both `127.0.0.1` and the LAN IP. If an
external data connection still times out at the advertised port, the network is
blocking the passive data port; test a LAN FTP server before changing the
client again. The server's data listener is a per-session port (D92), not an
ephemeral PASV port, so the port a transfer connects to is the one the 227
reply named.

## D64. Remote sessions are explicit, refreshable, and self-healing

**Date:** 2026-11-13
**Status:** accepted.

**Context:** b27/b28 proved the FTP control/login and PASV data paths, but the
remote pane still failed in use:

- Opening a remote folder left the pane on `READING` forever. The client's CWD
  completion fired `OPERATION_DONE` while the operation slot was still held; the
  worker's immediate `remote_list` saw `BUSY`, emitted `LIST FAILED`, and the UI
  had no path that cleared the eager `loading` flag.
- `REMOTE ACTIONS` listed NEW FOLDER, RENAME, and DELETE, but the worker sent
  them to the local `FsPort` planner. A remote path has no volume token, so the
  actions failed or were refused as `INVALID PATH`; remote DELETE never reached
  a confirmation.
- There was no way to close a session. Selecting another site while the client
  was `READY` returned `CONNECT REFUSED` because the old session was still held.
- A half-open control channel (server killed without a FIN, NAT expiry) kept the
  header on `CONNECTED` indefinitely; only an operation would notice.
- Remote marks never pruned after a listing because `prune_marks` used the Vita
  `path_parent`, which rejects `/`-rooted remote paths.

**Decision:**

1. **Deferred refresh.** A completed remote command sets a worker
   `refresh_remote` flag. The listing starts on the next worker step, after the
   client has released its operation slot. `OPERATION_DONE` is documented as
   non-reentrant; a consumer must not start the next operation inside it.
2. **Remote actions are real FTP commands.** NEW FOLDER, RENAME, DELETE, and
   directory DELETE go through `ftp_client_mkdir`, `rename`, `delete`, and
   `rmdir`, one command at a time through a small worker queue. `UiMark` carries
   the row type so a marked directory uses RMD. The actions are not routed to
   the local filesystem and skip the local protection table; those rules are
   for Vita paths only.
3. **DISCONNECT is a remote action.** The remote ledger is DOWNLOAD, NEW
   FOLDER, RENAME, DELETE, DISCONNECT. It closes the control and data sockets
   immediately (no QUIT round trip), clears the worker queue and pane, clears
   the site identity, and returns to WORKSPACE with `DISCONNECTED`. It is live
   while the pane is `READING` (the escape from a hung listing) and disabled
   only during an actual client transfer.
4. **Connecting always starts a new session.** Selecting a site tears down any
   existing client session first. A pre-existing `READY` session can no longer
   cause `CONNECT REFUSED`.
5. **Idle keepalive.** A `READY` client with no activity for 20 s sends `NOOP`
   and declares the session `LOST` after 5 s without a reply. A half-open
   control channel therefore cannot stay `CONNECTED`. The keepalive is an
   operation, so a user command in that short window returns `BUSY` and the UI
   clears `READING` with `BUSY - TRY AGAIN`.
6. **Row actions need a settled, connected pane.** While the remote pane is
   disconnected or `READING`, DOWNLOAD, NEW FOLDER, RENAME, and DELETE are dim
   with `NOT CONNECTED`/`READING`. The row arena is not read while loading; a
   remote error clears the eager `READING` flag so a failed CWD returns to the
   previous folder with the error in the status/dock.
7. **A lost session clears identity, keeps rows.** The site name/host and the
   remote band's site are cleared on a drop; the rows remain, marks clear, and
   the pane offers RECONNECT. The header switches to `NOT CONNECTED`. A new
   session's first listing clears the old rows even when the root path matches.

**Consequences:** Navigation, refresh after upload/mutation, remote rename and
delete, manual disconnect, and site switching all have one serialized FTP path.
A dead server is detected within 25 s even if the transport never reports the
close. Remote DELETE still requires the existing full-path confirmation; a
non-empty directory returns the server's refusal. Remote folder *transfer* is
recursive by R22 but is not part of this decision; the current engine still
downloads/uploads one file per queue item. R21's refresh command remains
unbound to an action.

## D65. Remote refresh, unsafe names, upload preflight, and the folder-transfer limit

**Date:** 2026-11-13
**Status:** accepted; items 2, 4, 5, and 6 stand. **Superseded 2026-11-17 by
D100 for item 1's six-row maximum and item 3's folder refusal:** the folder
transfer is built on the host and its console rows are PENDING.

**Context:** The b32 remote pane fixed navigation, disconnect, and remote
mutations. Four gaps remained: R21 had a `UI_CMD_REFRESH` with no action, R44
allowed a remote listing name with `/` or `:` to be flattened into a local
name, a download showed no total until the transfer finished, and an upload
silently overwrote an existing remote file. A recursive folder transfer
(R22/R23) was also still open; the user chose not to implement it in this pass.

**Decision:**

1. **REFRESH is a remote action.** The remote ledger is DOWNLOAD, NEW FOLDER,
   RENAME, DELETE, REFRESH, DISCONNECT (six rows, the settled maximum). REFRESH
   emits `UI_CMD_REFRESH`; the existing worker path lists the current remote
   folder. It is dim while the pane is disconnected or `READING`.
2. **Unsafe remote names are refused.** A listed name is unsafe when it is
   empty, `.`/`..`, or contains `/`, `\`, or `:`. The row stays visible with the
   yellow risk diamond; DOWNLOAD, RENAME, and DELETE show `UNSAFE NAME`, and
   Cross/Square return `UNSAFE NAME` without building any local path. The worker
   repeats the name check before a single-file download as a backstop.
3. **Folder transfers are refused by the current build; remote recursion is
   planned v1.** R22/R23 require a local folder UPLOAD and a remote folder
   DOWNLOAD to transfer recursively. That behavior is planned under its own
   design and not built yet. Until it lands, the current build refuses a folder
   source: those two actions are dim with `FOLDER NOT SUPPORTED`; a marked set
   containing a folder refuses the whole transfer with the same status, and the
   worker refuses a `UI_ROW_DIR` source as a backstop. A file transfer still
   works.
4. **Uploads preflight the remote destination.** When FEAT advertises MLST, the
   client sends `MLST <destination>` before a STOR. A file that exists asks
   OVERWRITE ALL / SKIP EXISTING / CANCEL once per batch; SKIP drops each
   existing file, OVERWRITE applies to the rest, and CANCEL clears the batch. A
   directory destination fails with `DESTINATION IS A FOLDER`. A server without
   MLST is not probed and keeps the prior overwrite behavior; this limit is
   named in the docs. On the Vita server and any MLST server, the prompt is the
   R41 behavior.
5. **Download totals come from the listing.** The selected row or mark size
   rides on the transfer command, the worker's `XferItem`, and the client's
   `FtpClientTransfer`; the dock shows the total before the first byte. An
   unknown size remains `--`.
6. **CANCEL at a batch conflict ends the batch.** The queue is cleared and the
   dock reports `CANCELLED`; it no longer advances to the next item.

**Consequences:** Remote browsing now has a refresh path, unsafe names cannot
become local paths, uploads ask before replacing an existing file on an MLST
server, and a partly-known download shows its size. Remote recursion is a v1
requirement, not a deferred one: R22/R23 own the behavior, it is planned under
its own design, and the UI refuses a folder instead of sending it as one
RETR/STOR until that behavior lands. The implementation should reuse the same
name, total, and conflict rules.

## D66. A session teardown owns the batch, and the queue pump iterates

**Date:** 2026-11-13
**Status:** accepted; closes the Phase 6 review pass.

**Context:** The review found that DISCONNECT and CONNECT cleared the queue
and the batch counters but not the OVERWRITE ALL / SKIP EXISTING latch, so an
answer given on one site could silently replace files on the next. It also
found `pump_queue` calling itself once per skipped or failed item; with a
2.4 KiB frame and a 128 KiB worker stack, a 64-item SKIP batch could overflow.
A local folder that stopped at the 2000-row cap was emitted as a failed
listing, the truncation flag reached the pane one listing late, and a
high-risk delete confirmation lost the console-boot sentence.

**Decision:**

1. Every path that ends a remote session (DISCONNECT, CONNECT, and
   LOST/FAILED/STALLED) calls one `reset_remote_session`: the transfer queue,
   the batch counters, the conflict answer, the remote action queue, and the
   upload preflight state are dropped together. A batch never resumes across
   a login.
2. `pump_queue` iterates; after releasing a skipped or failed item it loops to
   the next item instead of calling itself. The worker step already calls it
   every frame.
3. A listing that stops at `WORKER_LIST_CAP` is a successful truncated listing
   (`ok=1`, `truncated=1`); only a real `list_next` failure is a failed
   listing. The truncation flag is stored before the rows are applied, so the
   badge belongs to the same listing.
4. A high-risk DELETE confirmation carries the full boot warning, not only the
   ordinary "cannot be undone" line.

**Consequences:** A stale overwrite answer cannot cross a session; the queue
can no longer exhaust the worker stack; a 2000+ entry folder browses as a
truncated success; and the destructive confirmation says what is at risk. The
plan's R2, R19, R21-R23, R26, R36, R41, and M1 now describe the shipped
behavior.

## D67. The unsafe-name rule guards transfers, not navigation

**Date:** 2026-11-13
**Status:** accepted; fixes the b38 regression.

**Context:** b36/b37 marked every remote listing row containing `/`, `\`, `:`,
or a dot segment as unsafe and refused Cross on it. The Vita server's own volume
roots are `UX0:`, `UR0:`, and `UMA0:`, so the client could no longer enter any
drive while FileZilla could. R44 exists to keep a remote-supplied name out of a
local path; a CWD builds no local path.

**Decision:** A directory row opens even when its name is unsafe. Files still
refuse Cross, DOWNLOAD/RENAME/DELETE still show `UNSAFE NAME`, and Square still
refuses marking an unsafe row. The risk diamond stays on the row because its
transfer and destructive actions are restricted.

**Consequences:** The volume roots are reachable again. The unsafe check is now
scoped to the operation that can actually be harmed by the name, so a future
navigation path cannot inherit the transfer refusal by accident.

## D68. A refused action reports inside the pane, not only in the dock

**Date:** 2026-11-13
**Status:** accepted; b39.

**Context:** The b37 volume-root regression refused Cross with only the small
dock status line, and a refused CWD kept the old rows while setting a pane error
the pane never drew. The user read the silence as a software bug. The settled
error surface is inline (R65), and a recoverable refusal does not justify a
modal interrupt (R67).

**Decision:** A refused or failed action sets the pane's inline error and the
dock status. The pane band replaces its path line with the error text in yellow,
fitted with `..`. The notice clears on the next workspace key or a successful
listing. A failed listing keeps its centered `LISTING FAILED` state, and a lost
session keeps its centered detail; neither is cleared by a key.

**Consequences:** The user sees the reason next to the rows they acted on
instead of guessing. The path is temporarily hidden while the notice is up; the
dock status and the next successful listing restore it.

## D69. COPY and MOVE use the marked set or the cursor row

**Date:** 2026-11-14
**Status:** accepted; b40.

**Context:** COPY and MOVE were enabled only after a Square mark, while DELETE,
UPLOAD, and DOWNLOAD already fell back to the cursor row. With nothing marked,
the local ACTIONS list showed COPY and MOVE unavailable with `MARK TO COPY` /
`MARK TO MOVE`, which read as a connection or permission fault. R29 already
covers one item or a multi-selection.

**Decision:** When the marked set is non-empty it is the source; otherwise the
row under the cursor is the single source. Marks still win when the cursor is
elsewhere. A folder under the cursor is a valid COPY or MOVE source. The root,
protected-path, and no-selection refusals stay.

**Consequences:** One item no longer needs a mark before it can be copied or
moved, and UPLOAD is the only local action gated on the remote session.

## D70. Cyan cursor, yellow activity and risk, red failure

**Date:** 2026-11-14
**Status:** accepted; b40. Supersedes the palette sentence in D68 and the
"red is not an alert" rule.

**Context:** The report asked for a prominent selection. A yellow row with
white text would have about 1.1:1 contrast on this palette, and yellow already
means activity, marks, risk, and warnings. The theme already defined `C_RED`
without using it.

**Decision:** The active cursor row is a cyan slab with near-black text. The
mark square and risk diamond stay yellow behind a 1 px dark keyline. Yellow
continues to mean network activity, risk, warnings, and a waiting local job;
red means a failure or a refusal. Neutral messages such as `CANCELLED`,
`DISCONNECTED`, and `READING` stay white or dim. Failures and refusals use red
in the pane band, the dock failed state, the editor, SERVER, SITES, and the text
entry notice. Risk and destructive warnings stay yellow.

**Consequences:** Selection and failure no longer compete for the same colour.
The inactive pane keeps its thin bar and faint wash so only the driven pane
shows the slab.

## D71. The dock names the operation and reports one terminal per batch

**Date:** 2026-11-14
**Status:** accepted; b40.

**Context:** The dock hard-coded `DONE`, RENAME and NEW FOLDER reported as COPY,
and local multi-item work ran as `1 OF 1` per item. A batch with a failed middle
item could end green on the last item.

**Decision:** The terminal word is the past tense of the operation. A batch
reports once, with its item count, skipped count, and cancelled count. A clean
or mixed-but-successful set is green; an all-skipped or cancelled set is
neutral; a partial failure is yellow with the reason; a total failure or an app
shortfall is red. A single item omits the count and never shows `1 OF 1`. The
local pane refreshes once at the terminal.

**Consequences:** The dock answers "what happened" instead of "something ended".
The batch protocol carries a batch id, item index, total, and last flag so the
terminal can be emitted once.

**Amended 2026-11-14 (b41):** a terminal with no success at all reads `FAILED`,
not the past-tense operation word in red. `COPIED` in red beside a failure reason
claims the opposite of what line three says. A partial batch keeps the operation
word, in yellow.

## D72. One local job may run beside one network transfer

**Date:** 2026-11-14
**Status:** accepted; b49 ships the lanes, b55 the corrected local guard.

**Context:** R38 and D9 gave one slot to the client, the server, and local work.
A local copy therefore stalled or was refused while a transfer ran, although the
two usually touch different files.

**Decision:** One network transfer and one local filesystem job may run at once
when their canonical paths do not overlap. Two network transfers, two local
jobs, and any overlapping read/write pair still serialize. A reservation covers
the path and its temp/aside siblings; an ancestor/descendant conflict applies to
a tree delete, rename, or recursive move, not to a directory listing. The server
answers 450 on a held path, and disarms the data connection. (The "or while an
app transfer occupies the network lane" clause was removed by D85; the
path-scoped guard is the only exclusion.) The worker interleaves the local executor with
the client, server, and queue; there is no second worker thread.

**Amended 2026-11-14:** the containing directory is deliberately **not** reserved
by a file transfer. While `ux0:data/big.iso` transfers, copy, move, delete, and
rename of unrelated files in `ux0:data`, and NEW FOLDER inside it, all remain
allowed. Deleting, renaming, or moving `ux0:data` itself conflicts only because
it is an ancestor of a held path — that is the existing ancestor/descendant rule,
not a folder lock. A folder-wide lock was considered and rejected: it would
freeze the pane the user is most likely working in and disable unrelated work.

**Consequences:** Unrelated local work no longer waits for a transfer. The
single-slot sentence in `AGENTS.md` and `docs/PROJECT.md` is superseded; the
reservation table owns mutual exclusion.

## D73. A path collision is a confirm, not a silent refusal

**Date:** 2026-11-14
**Status:** accepted; b49 ships the lanes, b55 the corrected local guard. Supersedes the R67 interrupt
list.

**Context:** With two lanes, a later operation can target a path the first one
holds. A plain refusal loses the batch; continuing would risk data loss.

**Decision:** The later operation asks once per batch with WAIT, SKIP, or
CANCEL, naming the blocker. WAIT holds it head-of-line and resumes when the
blocker releases, re-applying the existing-destination rule if a destination
appeared. A server client cannot answer a prompt, so it receives 450 and the
data connection is disarmed. Destructive confirms, a path collision, and
unrecoverable errors are the only interrupts.

**Consequences:** A recoverable collision joins the interrupt set. The confirm
is once per batch, not once per item.

## D74. The active pane glows

**Date:** 2026-11-14
**Status:** accepted; b40. Supersedes the "only the wordmark glows" restraint.

**Context:** The active pane was a 2 px left edge and a yellow title; with the
cursor row now cyan, the pane needed a stronger cue that did not rely on the
row.

**Decision:** The active pane draws a full yellow outline that follows the chamfer
plus a static additive bloom just outside it. Only the lost pane loses its
bloom; a healthy active pane keeps it. The inactive pane keeps its dim cyan
outline and 2.5 % wash.

**Consequences:** Yellow now identifies the pane being driven as well as network
activity and risk. The glow is static; no pulse or animation is added.

## D75. A local batch can be cancelled mid-file

**Date:** 2026-11-14
**Status:** accepted; b40.

**Context:** R35 requires local operations to be cancellable, but the worker
passed `NULL` as the executor's cancel callback. The dock offered CANCEL while
the worker was blocked inside the copy, so the command could not arrive until
the operation finished.

**Decision:** The cancel confirm emits `UI_CMD_CANCEL_TRANSFER` on the dedicated
cancel slot. The executor polls a peek of that slot at every chunk and step; it
removes the partial and rolls back. The popped command is consumed once and
does not reach the next job. A between-item cancel ends the batch. The terminal
is `CANCELLED n OF m`; completed items stay.

**Consequences:** CANCEL now stops a local copy at the next chunk. A single
slow filesystem call can still delay the stop; the 5 s ceiling is measured on
hardware in M11.

## D76. A refused sync is not a failed commit

**Date:** 2026-11-14
**Status:** accepted; b43. Refines KTD12.

**Context:** b40's local copy reported `DESTINATION COMMIT FAILED` after all
253,379 bytes had been written. `ftp_temp_finish` treated the durability sync of
the temp file and the post-rename sync of the destination as commit conditions,
collapsing sync, close, and rename into one message. The post-rename sync opens
the committed file read-only and calls `sceIoSyncByFd`; nothing in the operation
needs that call to succeed, and the file is already visible under its final name.
Failing the whole copy at that point leaves a correct file reported as failed
and invites the user to retry a completed operation.

**Decision:** The temp data is still synced before the close and the destination
is still synced after the rename, but a refused sync is recorded (`sync_failed`,
logged as `sync skipped`) and does not fail the operation. `close` and `rename`
decide the commit. A close failure removes the temp; a rename failure keeps or
restores the previous destination. `ftp_temp_finish` reports which of those two
steps failed so the dock names it.

**Consequences:** A platform that refuses sync-by-fd no longer breaks every copy,
download, and upload. The durability property is "old or new, never neither"
against a process kill; power-loss durability still needs the directory-sync gap
in D48 closed. A genuine close or rename failure is now distinguishable in the
dock and the log.

## D77. The worker stack is a build-enforced budget

**Date:** 2026-11-14
**Status:** accepted; b43. Supersedes the b21 stack-size note.

**Context:** b20 overflowed the worker stack on a rename; b21 raised the stack to
128 KiB and moved the copy buffer out of `fsop_run`. b40 reintroduced the class:
`local_batch_preflight` declared `Path existing[UI_CONFIRM_MAX]` (64 × 1024
bytes), which the compiler folded into `handle_action` for a 71,680-byte frame,
and `local_batch_execute` called `handle_action` recursively. The b40 core dumps
show the worker at 158,472 bytes of a 128 KiB stack (stop `0x10006`, stack
overflow), deepest chain `handle_action → execute_action → fact_tree → fs_stat`.

**Decision:** Large per-operation arrays live in the heap-owned `Worker`, never
in a worker-path stack frame. A batch preflights once, then advances exactly one
item per `worker_step`; `handle_action` never calls itself. The worker stack is
192 KiB, and `build.sh` runs `tools/check_worker_stack.py` against the linked ELF:
`handle_action` must stay under 16 KiB, the fixed copy chain under 64 KiB, and
`handle_action` must not branch to itself. A build that breaks the budget fails
before a VPK exists.

**Consequences:** The b40 crash class is caught on the host build, not by a
console run and a core dump. A future local buffer that would cost more than a
few KiB has to be a `Worker` member and is visible in one place.

## D78. The dock shows both lanes, network first

**Date:** 2026-11-14
**Status:** accepted; b48/b49 (b41 stage).

**Context:** U25 lets a local job and a network transfer run together, but the
dock had one set of slots. A progress event from the local copy overwrote the
network transfer, and the cancel confirm could not say which lane to stop.

**Decision:** `UiState` keeps a network dock and a local dock. While both run,
the network lane keeps the word, bar, bytes, and rate, and the local lane is a
compact badge on line three (cyan running, yellow waiting, white `CANCELLING`,
red failed, dim terminal). When only one lane runs it owns the full dock; the
local terminal persists until the next local item. Events route by their
direction (`XFER_DIR_LOCAL_*` is the local lane). A focused dock with both lanes
asks `KEEP / CANCEL NETWORK / CANCEL LOCAL`, KEEP focused first; a single lane
keeps the two-choice confirm. A server-mode transfer is never cancelled from the
dock: it ends through the server-stop confirm, so when a server transfer and a
local job run together the prompt offers only KEEP and CANCEL LOCAL.

**Consequences:** Both lanes are visible without stealing focus or blanking each
other. `UI_CMD_CANCEL_NETWORK` and `UI_CMD_CANCEL_LOCAL` target one lane; the
old `UI_CMD_CANCEL_TRANSFER` still means "the running lane" for the two-choice
prompt.

## D79. The UI thread gets a stack budget

**Date:** 2026-11-15
**Status:** accepted; b51.

**Context:** The b49 review measured the UI dispatch at 183,424 bytes of stack.
The command buffer held 64 `UiCommand` values at 2,832 bytes each, and the
dispatch could re-enter itself through the IME-unavailable and command-ring-full
paths, so two frames reserved 362,496 bytes. The main-thread stack is 256 KiB:
the workspace fact-check note records the COCKPIT dumps with the stack base at
`+0x3f000`, and the project sets no `sceUserMainThreadStackSize`. D77 gated
worker frames only, so nothing would have caught this.

**Decision:** The command buffer is a heap-owned member of `App`. The two
synthetic events raised from inside the dispatch are deferred to the next frame
instead of re-entering it. `tools/check_worker_stack.py` also checks the UI
dispatch frame (4 KiB ceiling, no self-call) and the recursive folder scan
(its frame times `WORKER_REMOTE_DEPTH + 1`, 8 KiB ceiling). With the move the
dispatch frame is 80 bytes; the scan product is 1,188 bytes.

**Consequences:** A large local in the UI dispatch or in the folder scan fails
the build instead of the console. The 256 KiB figure is recorded in
`docs/VERIFICATION.md` beside the gate numbers.

## D80. A silent server session is closed

**Date:** 2026-11-15
**Status:** accepted; b53.

**Context:** The b49 review rejected the missing control-session timeout as
pre-existing, but one peer that connects and sends nothing holds the only
client slot until the user restarts the server. The review's tradeoff is real:
a client that idles mid-browse loses its session.

**Decision:** A control session with no received bytes and no active data
transfer for 30 seconds receives `421 Idle timeout.` and is closed, with one
session log line. Any received byte and any active transfer refresh the
deadline. Recovery is a reconnect; the server keepalive is not a substitute
because it is a client-side timer.

**Consequences:** A passive desktop client that browses slowly reconnects. The
panel shows the connected client until the close, so the state is visible.
M7 records the idle close.

## D81. The transfer sidecar has one owner

**Date:** 2026-11-15
**Status:** accepted; b53.

**Context:** `.vftp.part` and `.vftp.old` were built in four places, the
reservation module carried an unused recogniser, neither listing filtered the
debris, and a user file whose name ended in the suffix could be deleted by the
next write to its base name.

**Decision:** `core/path.c` owns the suffixes, the builder, and the two
predicates. The executor, the FTP temp write, and the reservation pair test use
them. `path_check_write` and a rename destination refuse a sidecar name, so the
app never creates one. `.vftp.part` is hidden from the local pane and the server
listing because it is never a valid file; `.vftp.old` stays visible so a kept
copy is reachable and is never mistaken for the user's file. The store keeps its
private `.old` and `.tmp` names inside the app data folder.

**Consequences:** Changing the convention is one edit. A file that arrives from
outside the app with a sidecar name is still removed by the next write to its
base name; that open risk is recorded in `docs/FIXES.md`. The local pane can
still show the store's `.old` debris.

## D82. The local lane starts beside the network lane

**Date:** 2026-11-15
**Status:** accepted; b55.

**Context:** D72 says a local job and a network transfer may run together, but
the worker still refused every local action while a network transfer or server
data command was active. The refusal also began a local batch before refusing
it, so a later CANCEL reported a job that never started.

**Decision:** `handle_action` refuses only when a local run or a held local plan
owns the lane. It begins the batch after that guard. Cross-lane overlap is the
reservation table's decision: a colliding item asks WAIT/SKIP/CANCEL on either
lane, and a WAIT holds the item head-of-line with a visible WAITING state.

**Consequences:** The last single-slot refusal is gone; D9 and D51's matching
clauses are superseded. The network lane can wait on a local hold and the local
lane on a network hold, and neither stops the other.

## D83. A confirm carries the prompt it answers

**Date:** 2026-11-15
**Status:** accepted; b55.

**Context:** The worker latched one pending prompt and consumed any
`UI_CMD_CONFIRM`, ignoring which dialog the answer came from. A site-delete or
stop-server answer arriving while a transfer prompt was deferred cleared the
wrong state and neither action applied.

**Decision:** Every worker confirm request carries a sequence. `PendingWork`
remembers it, the reducer echoes it on the emitted command, and the worker
accepts only its own id. A mismatch falls through to the local branches and
leaves the deferred prompt latched, so the app shows it when the screen frees.

**Consequences:** A local dialog can no longer satisfy a transfer prompt, and
the same-kind ambiguity between the three transfer prompts is closed. UI-owned
dialogs emit id 0.

## D84. The launcher icon is a centred two-arrow mark

**Date:** 2026-11-15
**Status:** accepted; b56. Superseded by D103.

**Context:** `sce_sys/icon0.png` was a placeholder. The Vita bubble launcher
masks icon art with a rounded square, so a border or an edge-to-edge panel is
clipped and reads as a broken shape. The product's settled shape is two live
panes, one network and one local, exchanging files.

**Decision:** The icon is a 128×128 true-black tile with one centred mark: a
yellow arrow pointing right above a cyan arrow pointing left, drawn in
`C_YELLOW` and `C_CYAN` with no frame, panel, glow, or text. The mark occupies a
centred 70×60 box, inside the bubble's straight edge. It ships as an indexed
8-bit PNG because `tools/check_assets.sh` and the installer require that format.

**Consequences:** The launcher icon no longer clips at the bubble mask and reads
at small size. LiveArea art remains open; a change to the mark is a new decision.
Red and green stay out of the icon so it can never be mistaken for a failure or
a server alert.

## D85. The server is not globally busy while the app transfers

**Date:** 2026-11-15
**Status:** accepted; b58.

**Context:** D72 and D82 made the canonical-path reservation table the only
cross-lane exclusion, but the server still carried the one-slot
`external_busy` gate. The worker set it from the whole network lane, so the
server refused `PASV`, `STOR`, `RETR`, and every mutating command with 450
whenever the app had a transfer active, regardless of path. The b57 trace
proved the self-deadlock: the app's own client sent `PASV` after `transfer_start`
and the server answered `450 Transfer in progress`; the transfer failed with
zero bytes. A PC client was also refused for unrelated paths.

**Decision:** Remove `ftp_server_set_external_busy` and the global 450 gate.
The server refuses a data or mutating command only when the path guard reports
a held path, or when the server itself already has a data transfer active.

**Consequences:** The app's client and its local server can transfer between
different paths, and a PC can work in unrelated paths while the console
transfers. A same-path collision still answers 450 through the reservation
table. D51's external-busy clause and D72's "or while an app transfer occupies
the network lane" clause are superseded; the held-path clause stands.

## D86. The server accepts four clients, one data transfer at a time

**Date:** 2026-11-15
**Status:** accepted; b60, hardware-observed.

**Context:** FileZilla opens a separate control connection for transfers and
keeps another for browsing. The one-client server refused the second connection
with `450 Busy`, so an upload from FileZilla could not start even though the
app's own client and its server worked. The user chose to allow multiple clients.

**Decision:** The server accepts up to four control sessions
(`SERVER_MAX_CLIENTS`). Each session owns its login, current directory, line
reader, reply buffer, idle deadline, last command, and rename state, plus its own
passive data port, bound on that slot's first PASV and held until stop (D92).
One data transfer runs at a time; a second session's data or `PASV` command
answers 450 `Another client is transferring`, and closing a non-owner session
does not abort the owner's transfer. A fifth control connection gets `450 Busy`
and is closed. The SERVER panel shows the client count and the most recent peer.

**Consequences:** FileZilla can hold its browse and transfer connections, and
the app's own client can stay connected while a PC browses. Concurrent file
transfers still serialize on the one data slot; that is the next extension if
it is needed. D9's one-client clause and R50's "one client at a time" text are
superseded. The single passive-port sentence above is amended by D92; the
four-session and ownership rules stay in force.

## D87. Access is unrestricted except boot_config and system roots

**Date:** 2026-11-15
**Status:** accepted; b61/b62, warning panel removed by D88.

**Context:** The v1 safety posture kept the app data folder out of the FTP
server, made the `tai` folders read-only to it, and asked for a second high-risk
confirmation before local writes to `tai` or boot-critical file types. The user
asked to remove those restrictions and accepted the exposure: an anonymous LAN
client can read stored sites and logs, and can write plugins into `tai`.

**Decision:** The server may read, write, create, rename, and delete in
`ux0:data/vitaFTPShell` and under `ur0:tai`/`ux0:tai`. The local manager no longer
opens the high-risk confirmation. The hard denials remain: `ur0:tai/
boot_config.txt` for every role, and the volume roots, `ur0:data`, `ux0:data`,
`ur0:tai`, and `ux0:tai` themselves cannot be renamed, moved, or deleted. The
ordinary destructive confirmation stays. `path_is_high_risk` still classifies
paths for the yellow row mark and the action target, but it no longer gates an
operation.

**Consequences:** D30's high-risk prompt, D31's confirmation, D51's high-risk
worker gate, and the server's app-data/`tai` write denials are superseded. The
SERVER warning was trimmed in b62 and removed entirely by D88;
`boot_config.txt` remains the one file every role refuses.

## D88. The SERVER warning panel is removed

**Date:** 2026-11-15
**Status:** accepted; b63; user-directed.

**Context:** The SERVER warning panel carried the anonymous read-write notice,
the `boot_config.txt` denial, the overwrite note, and the launch/stop lifecycle.
The user asked to remove the warning; the b62 trim kept the notice and the boot
denial.

**Decision:** Remove the warning region from LAYOUT_SERVER. The client panel
takes the full right column at 582, 76, 360 × 352. SERVER keeps the STATUS
readouts `ACCESS READ-WRITE`, `CLIENTS`, the ON/OFF state, the client panel, and
the header's `SERVER ON n CLIENT(S)` repetition. The `boot_config.txt` denial
and the overwrite behavior remain path and transfer rules.

**Consequences:** SERVER no longer discloses anonymous read-write or the
`boot_config.txt` denial; those remain in the README, the project docs, and the
path policy. The layout table has five regions. D87's warning sentence is
superseded. The user accepted the reduced disclosure.

## D89. A transfer that loses its final reply keeps a complete download

**Date:** 2026-11-15
**Status:** accepted; host-tested; console pending.

**Context:** A server can send every payload byte and then go silent before the
final 226. The client had no deadline in that state, so the lane latched until
the user cancelled, and cancelling deleted a complete file. Removing the data
deadline was deliberate; the payload is finished, only the reply is missing.

**Decision:** Arm a deadline equal to the command timeout when the data socket
reaches EOF, for RETR and STOR alike. On expiry, keep a download only when the
expected size is known and met: commit the temp to its final name and report
`FINAL REPLY MISSING` with the file kept. A short or unknown-size download is
removed. An explicit cancel still discards (KTD8). The control session ends so a
late reply cannot be read by the next command; remaining queued items are named
in the terminal. An upload that loses the reply ends with nothing kept.

**Consequences:** The dock keeps the operation word in yellow for a kept
download and drops `NO PARTIAL KEPT`. The terminal records a network cause, so
D33 counts it as network-interrupted, not app-class.

## D90. A session may read metadata for the path it is transferring

**Date:** 2026-11-15
**Status:** accepted; host-tested; console pending.

**Context:** The path reservation guard answered 450 for the exact file a
session was uploading, so a PC's `SIZE`/`MLST` of its own destination looked
busy. The guard is lane-aware only by lane, and four sessions share one lane.

**Decision:** The server lets the owning session read `SIZE`, `MDTM`, and `MLST`
for the path of its active or pending transfer. An upload destination answers
550 because the new file does not exist until the commit; the old entry's size
is never returned. Every write, delete, rename, listing, and every other session
stays guarded. The reservation check stays lane-blind by design; per-session
exclusion is the server's job.

**Consequences:** FileZilla can probe its own upload without a false busy. A
foreign session still gets 450, and no cross-session read is opened.

## D91. The upload preflight falls back from MLST to SIZE

**Date:** 2026-11-16
**Status:** accepted; host-tested; console pending. Supersedes D65 section 4.

**Context:** D65 section 4 and R41 said a server without MLST is never probed,
so an upload to such a server kept the stale-overwrite behavior. Servers that
do not advertise MLST often still answer SIZE, which is enough to detect an
existing destination and to report its size. The user asked this pass to close
that gap without changing D86-D90.

**Decision:** The upload preflight prefers MLST when the server advertises it.
If MLST is refused with 500/501/502/504, the worker asks SIZE once for the same
destination; 213 means the file exists (and carries its size), 550 means it is
missing, and 500/501/502/504 means the server cannot report it. A server that
offers neither probe starts the STOR directly, as before. The probe choice
sticks for the session and resets with the session; a result whose destination
no longer matches the active item is discarded. A SIZE-only probe cannot report
a type, so a destination the current remote listing shows as a folder is still
refused with `DESTINATION IS A FOLDER`; a destination outside that listing
relies on the server's STOR refusal.

**Consequences:** A PC or NAS server with SIZE but no MLST now gets the
one-per-batch overwrite prompt instead of a silent replace. D65 section 4 is
superseded; D65's other clauses and D41's server-side overwrite stay in force.
R41 is amended to name both probes.

## D92. The server gives each session slot its own passive data port

**Date:** 2026-11-16
**Status:** accepted; host-tested; console pending. Supersedes D39's port rule
and amends the single-port sentences in D59, D63, and D86; their other rules
stay in force.

**Context:** The server held one passive listener on the control port plus one
and told its sessions apart only by the control peer's address. Two sessions
from one PC (FileZilla's browse and transfer connections) share that address,
so a data connection arriving on the shared port could not be attributed to the
session that armed it. The port editor also accepted 65534 as a control port,
which leaves no room for four consecutive data ports.

**Decision:** The server binds only the control port at start. Each of the four
session slots owns `control + 1 + slot`, bound on that slot's first PASV and
held until the server stops. A PASV reply advertises the arming session's own
port, and a data connection is attributed by the port it arrives on. When a
slot's data-port bind fails, that PASV answers 425 and the server stays ON with
no session armed; a control-port bind failure at start leaves the server OFF.
The SERVER port editor and the settings loader accept 1024–65531, so the last
slot's port cannot exceed 65535.

**Consequences:** A router forward for the server becomes four ports, one per
slot; session slot 0 keeps the old port, one above the control port, so a
single-client setup is unchanged. The port identifies the owner while a session
holds its slot: a slot's listener outlives its session, so a stale data
connection from the previous session's PASV that arrives after the slot is
reused can still match the new owner's control peer by address. Closing that
window needs the deferred ephemeral-per-PASV listener. A data-port conflict costs that one PASV
instead of stopping the server. D39 is superseded, and D59's and D63's port
clauses and D86's single-PASV-port sentence are amended; the address,
client-PASV, four-session, and ownership rules in those entries stand.

## D93. One fact, one home

**Date:** 2026-11-16
**Status:** accepted; user-directed.

**Context:** Status prose was copied into every summary, each copy pinned to a
different build, so a build left at least two of them false. The scope statements
drifted the same way. A fact written twice is a fact with two versions.

**Decision:** Each kind of fact has exactly one owner: `PROJECTS.md` the board,
`docs/VERIFICATION.md` the hardware evidence, `docs/FIXES.md` the defect index,
`docs/DECISIONS.md` the choices, the v1 plan the behavior, `STRATEGY.md` the
direction, and `docs/DESIGN.md` the layout. `docs/README.md` carries the
ownership table. Every other document links to the owner and carries only a
short current state. History stays in git, dated plans, and the evidence and
fix records.

**Consequences:** A summary that copies a volatile fact is a defect, not an
update. Changing a fact edits its owner and the links to it. Structural drift is
checkable, and `tools/check_docs.py` reports a markdown file missing from the
ownership table.

## D94. The documentation gate is the mechanical check on the docs

**Date:** 2026-11-16
**Status:** accepted; user-directed.

**Context:** The only link and fence check lived in the workspace-root
instructions and ran by hand; the host suite checked layering, tests, previews,
and assets, never prose. Nothing caught a summary drifting from its owner.

**Decision:** `tools/check_docs.py` is authoritative for broken markdown links
and cited `docs/` paths, unbalanced fences, plan and design indexing, the
ownership table, R/U/KTD/D references and whole-set ranges, build tokens outside
their owners, the shared status block, the traceability table, and the
retired-phrase list. It runs from `tools/test/run.sh` and CI and fails on a
finding. While the sweep was in progress, a baseline file recorded the violations
that predate the gate: entries key on file, check, and matched text,
may only be removed, and a regeneration that would add one fails; the file is
deleted when the count reaches zero. Archived files, dated plan bodies, and
historical evidence rows are exempt from the phrase check, and the decision
record keeps its own wording so superseded history survives.

**Consequences:** A documentation change is checked like code, and the baseline
is a count of remaining drift that the sweep drives to zero before deleting the
file. The gate proves structure and known wording, not the truth of prose nobody
has written; a new scope claim still needs review, and the gate does not claim
otherwise.

## D95. v1 verification is one console pass at code freeze

**Date:** 2026-11-16
**Status:** accepted; it supersedes the board's install-and-run step, not any
product rule.

**Context:** b74 is packaged and host-tested, and the matrix still carries rows
written for earlier builds. The owner chose not to run a console row per build:
the v1 code is not complete, so a row that passes now proves a build that will
change. The matrix is the test script for the finished product, and it should be
read as one.

**Decision:** `docs/VERIFICATION.md` is the one home for the matrix. A row is
added or amended when the behavior it proves lands, names what the user does,
and states what pass means. The matrix is executed once on the v1 code-freeze
build, as a test user would; that pass promotes rows from PENDING or PART. No
interim build claims a console row, and host evidence never becomes `HW`. A row
is PASS only with its observed result and evidence. A defect found in the final
pass is fixed, and the affected rows run again on the new build.

**Consequences:** b74 stays host-only and every row stays PENDING or PART. The
board's next action is the remaining code, not a console run. The matrix grows
as v1 completes, including the remote-recursion rows when R22/R23 land, and the
plan points at the matrix instead of duplicating it, so a new row cannot drift.

## D96. The local panes list every user-accessible mount

**Date:** 2026-11-17
**Status:** accepted; user-directed. It supersedes D53's three-volume list and
the three-volume local-manager scope in `AGENTS.md`, `README.md`, and
`docs/PROJECT.md`. The FTP server's exposure is not superseded.

**Context:** The local side was narrower than the console. `ALL DRIVES` offered
`ux0:`, `ur0:`, and `uma0:` only, so a user with an internal card, a game card,
or a reason to inspect the app folder needed another tool. A file manager that
cannot reach the console's storage is a transfer tool with a browser attached,
which is not the product's reason to exist. An anonymous server, however, must
not gain new writable surfaces because the local list grew.

**Decision:** One volume table in `src/core/path.c` serves every role. The local
panes list `ux0:`, `ur0:`, `uma0:`, `imc0:`, `gro0:`, `grw0:`, and `app0:` in
that order when mounted. An absent mount is an absent row, not an error, and
the list is built on entry so a mount inserted or removed while it is open
appears on the next entry. Save data (`savedata0:`) and the protected system
partitions (`vs0:`, `os0:`) are not in the table and never appear.

`gro0:` and `app0:` are read-only. Their row value reads `DRIVE RO`; a write,
create, paste, rename, move, delete, or download destination there is refused
with `READ-ONLY MOUNT` and changes nothing, while a copy from the mount and a
read stay allowed. The mount spelling decides, so the install tree stays
writable through its `ux0:` spelling (D99).

Every listed volume root is protected from rename, move, and delete. `ux0:data`,
`ur0:data`, and `imc0:data` are protected as system data roots; the `ur0:tai`
and `ux0:tai` rules are unchanged. Free space is queried at the volume root and
cached per volume (D59); a value the platform cannot report renders `--`.

The FTP server keeps a fixed three-mount allowlist, `ux0:`, `ur0:`, and
`uma0:`, independent of the local list. It filters the same table in both its
path mapping and its root listing, so a server path on `imc0:`, `gro0:`,
`grw0:`, or `app0:` is refused and creates nothing.

**Consequences:** The local workspace reaches every user-accessible mount while
the anonymous server's writable surface is unchanged. A read-only destination
fails before a plan exists instead of surfacing an adapter error. `gro0:` is
assumed read-only and `grw0:` is assumed writable; both are `[C]` until the
console confirms them, and a refused `grw0:` write surfaces the platform reason
rather than a read-only promise. The PCH-1000 cannot mount `imc0:`, so that
volume's matrix leg is BLOCKED and the host fakes are its only coverage.

## D97. The right pane has local and remote views over one session

**Date:** 2026-11-17
**Status:** accepted; user-directed. It extends D53's start view and supersedes
its single-local-pane assumption. It does not change the FTP session rules.

**Context:** Moving files between two folders forced the single local window to
walk back and forth, losing the source selection and the place in the list. A
second FTP session or a switchable left pane would double the remote state the
UI and the worker have to keep coherent. The user asked for a right-pane switch
that keeps the session and its work alive.

**Decision:** The UI has three views: the left local view, the right remote
view, and a right local view. The left view is always local and is the stable
anchor; the right pane shows one of its two views, selected by `right_view`.
`UiPane` is the view key, so each view owns its folder, cursor, scroll, marks,
and listing. The left-local value stays at index 0.

The switch is a view change, not a disconnect. The FTP session, its folder,
cursor, scroll, marks, and any running transfer are preserved, and switching
back restores the view. The right local view opens at `ALL DRIVES` the first
time and returns to its last folder for the session; a view whose folder no
longer exists falls back to `ALL DRIVES` when the failure is discovered. The
mode is session state: every launch starts left local plus right remote, and
the mode and the right local folder are not persisted.

The right local view is a full peer of the left: the same actions, marks, free
space, protection, and one shared clipboard. A download targets the left local
view; an upload targets the remote view only while it is shown. With both panes
local, UPLOAD is dim on both with `NO REMOTE VIEW`, Cross on a file starts no
transfer, the idle hint is row-aware (`X TO OPEN` on a folder or volume,
`NO REMOTE VIEW` on a file or marked set), and the dock never prints `REMOTE`.

The switch is an ACTIONS row only on the right pane: `SWITCH TO LOCAL` on the
remote view, `SWITCH TO REMOTE` on the local view. The right panel grows to
seven rows and both panels grow to 360 px, with the 44 px pitch kept and the
target panel aligned. A switch is handled in the reducer, emits no worker
command, and stays live while the remote view is lost or disconnected.

A successful connection started from SITES closes SITES, returns to the
WORKSPACE, and activates the remote view; when the user has already left SITES,
the view switches but the current screen and focus stay put. A failed connection
stays on SITES with its reason.

A local operation reloads any other local view whose folder is the exact parent
of a changed path, restores the cursor by name, and prunes marks for names that
are gone; a view showing an unaffected folder stays as it is.

**Consequences:** A user copies between two local folders without losing either
place, and one FTP session stays singular. Three row arenas total about 5.04 MB
against the named 6 MB listing-arena budget, asserted by a host test; a fourth
view is not planned. The ACTIONS panel is 8 px taller than before and still
clears the dock by 4 px. A hidden view can lose its folder; the fallback happens
when the view is next listed or shown, not by polling.

## D98. A same-folder paste asks duplicate or cancel

**Date:** 2026-11-17
**Status:** accepted; user-directed. It supersedes D60's silent same-folder copy
and its "cross-pane movement remains UPLOAD/DOWNLOAD, not COPY/MOVE" clause.

**Context:** Copying a file into the folder it came from is the sharpest paste
case: the destination already exists and is the source, so overwrite cannot mean
anything. The build silently created `A copy.TXT` without telling the user,
which looks like the copy did nothing or that the original changed. A mixed
batch made it worse: a prompt that counted already-here items as replacements
would ask about destinations that can never be replaced.

**Decision:** A paste whose items all already live in the destination asks
`ITEMS ALREADY HERE` with CANCEL and SAVE DUPLICATES. CANCEL changes nothing.
SAVE DUPLICATES names each item with the copy rule (`A copy.TXT`, then
`A copy 2.TXT`) and never overwrites the source; a folder duplicates
recursively. The duplicate prompt is its own confirm: the destination folder is
the context line, the item list is the sources, `SAVE DUPLICATES KEEPS THE
ORIGINAL.` is the warning, CANCEL is focused first, and SAVE DUPLICATES is the
yellow slab.

A same-folder MOVE stays refused with `ALREADY HERE` before a plan
exists. Any other paste with at least one existing destination asks the existing
OVERWRITE ALL, SKIP EXISTING, and CANCEL prompt once. That prompt counts only
the destinations that would be replaced; an already-here item is named in the
list as `STAYS`, counts as skipped, and offers no duplicate choice. In a mixed
MOVE an already-here item stays in place instead of failing the batch.

The question is decided by the destination path, so it fires in either local
pane, including a paste in the other pane at the folder the items came from. One
exported copy-name function is the only owner of the `A copy` rule, so the
prompt, the preflight, and the plan cannot disagree. A self-copy step is never
planned.

**Consequences:** A same-folder copy is a visible choice, and a cancel is truly
a no-op. A batch asks one question and its terminal counts the already-here
items as skipped. The preflight must see a same-folder item as a destination,
not skip it: the parent comparison uses the canonical path identity rather than
`strcmp`, so a case variant or the `app0:` alias is recognised. The current
build has no overwrite-onto-itself path.

## D99. `app0:` is a comparison-only alias for the install tree

**Date:** 2026-11-17
**Status:** accepted; the platform equality is a `[C]` claim until the console
confirms it.

**Context:** `app0:` is how the console names the running application's install
tree, and `ux0:app/VFTPSHELL` is the same tree through the memory card. Copying
between the two spellings would otherwise look like a copy between two folders,
and a same-folder check would miss it. The install tree must stay writable
through the memory-card spelling so a user can repair a file or replace the
app's assets, but `app0:` is a read-only mount by platform contract (D96).

**Decision:** `app0:` and `ux0:app/VFTPSHELL` compare as one location for the
same-folder, ancestry, and reservation checks. Canonical and display paths keep
the spelling the user typed, so navigation, error text, and the log never
rewrite a path. The identity is comparison-only: it is not a second name for
the mount and it creates no writable surface. A write through `app0:` is
refused as `READ-ONLY MOUNT`; the same path written through its `ux0:` spelling
is writable. A copy or move between the two spellings is treated as the same
folder, so a copy duplicates instead of replacing and a move is refused.

**Consequences:** The alias prevents a self-copy or self-move that spelling
alone would hide, and a reservation on one spelling blocks the other. The
equality is `[C]`: `app0:` is assumed to resolve to `ux0:app/VFTPSHELL` on 3.65
Enso. The target value is owned by the filesystem adapter (`psp2_fs.c`) and
supplied once by the composition root, so the unverified claim stays out of
policy (AGENTS.md); until it is supplied, the alias comparison fails closed.
Matrix M24 confirms the mount and its read-only refusal; if the console reports
a different target, the adapter value moves and the decision is superseded.

## D100. A folder transfer is one job, and the remote ledger grows to eight rows

**Date:** 2026-11-17
**Status:** accepted; supersedes D65's six-row maximum and its folder refusal.
The console rows are PENDING.

**Context:** The v1 plan's R22 and R23 were the last unbuilt requirements. The
remote ledger was six action rows plus the switch (D65 item 1), and a folder
source was refused with `FOLDER NOT SUPPORTED`. A tree cannot be one queue
item per file: the queue holds 64 descriptors, and a second transfer would
interleave between a walk's listings while the client is briefly `READY`. The
copy and move model from the local panes did not reach the network boundary.

**Decision:**

1. **One heap job owns the transfer.** A `FolderJob` holds a 4,096-entry plan
   with a 512 KiB path arena and an iterative directory worklist. Its scan,
   conflict question, move confirmation, copy, verification, and delete run on
   the network lane; `pump_queue` and `pump_remote_actions` return while it
   exists, and every exit reaches one terminal.
2. **The remote ledger has eight rows.** DOWNLOAD, MOVE, NEW FOLDER, RENAME,
   DELETE, REFRESH, DISCONNECT, SWITCH. PASTE takes DOWNLOAD's slot while a
   local clipboard is armed. The panel keeps its 44 px rows and scrolls in
   whole rows with an indicator.
3. **Folder sources are valid.** A folder DOWNLOAD or UPLOAD, and a marked set
   that mixes files and folders, become one plan. The conflict question names
   up to 16 destinations and counts the rest; an existing destination folder
   merges, and a folder planned over a file is skipped with
   `DESTINATION IS A FILE`.
4. **D65's six-row maximum and its folder refusal are superseded.** The rest of
   D65 (REFRESH, unsafe names, the upload preflight, download totals, the
   batch CANCEL) stands.

**Consequences:** The ledger scrolls; `docs/DESIGN.md` and the matrix row that
says "seven-row ACTIONS" move to eight. The job is one lane owner, so a second
folder transfer is refused or dimmed while it runs, and a file transfer queues.
A tree beyond the plan capacity is refused before the first byte.

## D101. A cross-pane move verifies, keeps the copy, and leaves a report

**Date:** 2026-11-17
**Status:** accepted; supersedes R42's cross-volume rollback clause for
cross-pane moves. The console rows are PENDING.

**Context:** R42 says a cross-volume move is all-or-nothing: if the source
delete fails, the destination is removed so the volumes never disagree. A
cross-pane move is not a rename. Its copy is a network transfer, and removing a
verified copy after a failed delete discards the only copy the user has while
the source may already be gone. The plan also needed a durable record of what a
partial transfer did not move.

**Decision:**

1. **The copy verifies before any delete.** Each destination folder is
   re-listed and every planned entry must match by exact name and by the bytes
   the transfer completed for it. An unknown size, a case-only name, a short
   file, or a failed listing leaves the source in place.
2. **The delete is bottom-up and all-or-nothing per phase.** `path_check_delete`
   runs on every source root before the first remove. The delete stops at the
   first failure or a cancel between commands; that entry's verified copy
   stays, the undeleted sources are named, and the job ends `MOVED` partial.
3. **A failed delete never removes a verified copy.** This supersedes R42's
   cross-volume rollback clause for cross-pane moves; R42's temporary-write and
   partial rules still govern the copy itself.
4. **`skipped.txt` records the transfer.** One report goes in the folder above
   the transferred root: a header naming the direction and both roots, every
   entry the transfer did not complete, and the reason. It is replaced on every
   transfer that reaches its copy phase; a cancel before the first byte writes
   none. A directory is never replaced, and a file the transfer itself wrote
   under that name takes the free name. A failed report write changes nothing
   about the transfer and is named in the dock.

**Consequences:** A partial move deliberately leaves duplicates; the report and
the dock name them. A move on a server that reports no sizes stays a copy. The
report is a record, not an import; retrying means selecting the entries by
hand.

## D102. Read-only is per folder, and free space is a preflight

**Date:** 2026-11-17
**Status:** accepted. The console rows M28-M32 are PENDING.

**Context:** A server can be writable in one folder and not another, and FTP
answers `550` for a missing path as readily as a denied one. A session-wide
read-only latch would dim every write after one refused file, and the app's own
server answers `550` for protected paths. Free space is only proven on `ux0:`
today; the platform reports unknown for the other volumes.

**Decision:**

1. **Write capability belongs to the current remote folder.** It is read from
   the folder's own `perm` facts, in a listing's cdir/pdir row or an MLST after
   connect and after each navigation. A folder that grants no write, create,
   delete, or mkdir is read-only; UPLOAD, PASTE, MOVE, NEW FOLDER, RENAME, and
   DELETE dim with `READ ONLY`. A refusal fails only its entry and never marks
   the folder, and a server that reports no `perm` stays enabled.
2. **A read-only destination subtree is skipped at the walk.** It is recorded
   with its reason, so the conflict question and the report stay truthful.
3. **Every download sums its known bytes before the first byte.** A known
   shortfall refuses with `NOT ENOUGH SPACE`; an unknown free space skips the
   check and renders `--`; an unknown size is a lower bound. The per-volume
   cache is invalidated when a transfer writes to that volume.

**Consequences:** Only `ux0:` reports free space today; the code-freeze pass
measures whether `uma0:` and `ur0:` can. An unknown folder stays enabled, so a
server that reports nothing is never dimmed by a guess.

## D103. The launcher mark is a stack of files

**Date:** 2026-11-17
**Status:** accepted. The console row M33 is PENDING.

**Context:** D84's two-arrow mark reads as a transfer glyph — the symbol any
FTP or sync app uses — and says nothing about files. The launcher is where a
person decides whether the app is a file tool, so the mark has to show files.
Six directions were drawn and reviewed: a two-lane sync loop, two plain
chamfered panes, a split exchange bar, a split folder, a ledger window, and a
folder carrying a file window. The user chose the file stack.

**Decision:** `sce_sys/icon0.png` is a 128×128 true-black tile carrying a stack
of three sheets. The back sheet is `C_DIM`, the middle `C_YELLOW`, the front
`C_CYAN`, each 60×60 with a 12 px top-right chamfer and a 3 px field keyline,
offset 10 px diagonally. The front sheet is the document: `VTPS` set vertically
down its left margin in the app's 5×7 face, knocked out in `C_FIELD`, with four
ruled lines on the right. The mark is 83×83, centred on (64, 64), inside the
bubble's corner cut. It is drawn at 3× and box-filtered, then written as an
indexed 8-bit PNG by `tools/art/build_launcher_art.py`. Geometry and the mask
check are in `docs/design/2026-11-17-launcher-art.md`.

**Consequences:** The icon reads as files at launcher size and survives the
32 px row, while `VTPS` stays a signature detail that only resolves from about
96 px up. D84's geometry note is superseded but kept. Red and green stay out of
the icon. The art is reproducible: the script reads the palette from
`src/gfx/theme.h` by hand and the glyphs from `src/gfx/font.c`, and
`tools/check_assets.sh` now guards `pic0.png` too.

## D104. The LiveArea shows the workspace, and pic0 is the boot frame

**Date:** 2026-11-17
**Status:** accepted. The console row M34 is PENDING.

**Context:** `bg.png` and `startup.png` were two dark rectangles with a yellow
rule, and `pic0.png` did not exist. A LiveArea is the only place a person sees
the app before it draws: the page behind the gate, the gate thumbnail, and the
loading frame all ship empty-handed today.

**Decision:**

1. **The LiveArea background is the workspace, composition A.** 840×500: the
   wordmark at 48, 30 at px 7 with the settled halo and chroma; the descriptor
   `FTP CLIENT / FILE MANAGER / ANONYMOUS SERVER` at px 2.5; two 360×212
   chamfered panes at 48 and 432; the local pane's third row a cyan cursor slab;
   `UX0:  UR0:  UMA0:` and `READ-WRITE` at y 370. The lowest element ends at
   y 382, because the shell covers the bottom of the page with its gate.
2. **The gate thumbnail is the mark, the wordmark, and one line.** 280×158, no
   data and no state.
3. **`pic0.png` is the boot frame.** 960×544: the mark at 200 px, the wordmark
   centred at px 6, the descriptor at px 2.5. It reports no progress and no
   version, because the platform reports neither during load.
4. **`template.xml` stays `style="a1"`.** No `psmobile` frames, no extra
   LiveArea pages, until a decision earns them.
5. All three are indexed 8-bit, from `tools/art/build_launcher_art.py`, and
   `pic0.png` joins the VPK and the asset guard.

**Consequences:** The page shows the product instead of a brand abstraction and
still reads at a glance. The bottom fifth is deliberately empty. The rejected
poster and ledger-field compositions are recorded in the design sheet and can
return as additional LiveArea pages if the gate ever gets a second page.

## D105. The file list gets a reading face, a 19-mask icon set, and a red risk mark

**Date:** 2026-11-18
**Status:** accepted; implemented on the host; the console rows are PENDING.
The type system is superseded by D113; the icon and asset decisions remain.

**Context:** The 5x7 stencil was drawn for labels. Used for filenames it folds
case (`lookup()` upper-cases every letter), so `README.md` and `readme.md` are
one row; it carries 51 glyphs and advances over the nineteen marks ordinary
filenames use; it has no lowercase, no descenders, and no accents. A CJK name
draws nothing. The name sits at `y+8` in a 30 px row, so the whole glyph box is
22 px at the settled 2.0 step; most 12- and 13-row bitmap faces do not fit.

The review measured Spleen 5x8 and 6x12, GohuFont 11, and Terminus 6x12 in the
actual row. Spleen 5x8 fits at 2.0 but every accented Latin letter is an empty
placeholder (99 empty slots in all); Spleen 6x12 is fully covered and fits at
1.5; Gohu is taller; Terminus is a slab. The chosen face is Spleen 6x12 at 1.5:
548 glyphs, 544 inked, BSD-2-Clause, a 12 px cap, a 9 px x-height, a 9 px
advance, and 37 cells beside `4.0 MB`.

For the row's left gutter the review rasterised Heroicons 16/solid, Octicons 16,
and Bootstrap Icons at 16x16 in the same row. The page-with-glyph sets lose the
type at 1x in monochrome; Heroicons' silhouettes read. Heroicons has no card,
drive, or USB vocabulary; Bootstrap's device set does. The review chose 14
Heroicons for content, Bootstrap `sd-card-fill` and `device-ssd-fill` for the
storage pair, and three drawn shapes (gamepad, disc, game-card cartridge). The
user chose three volume classes, white navigation icons, the chip for plugins,
the drawn gamepad and disc, no extra content categories, the square for the
batch mark, and a red risk diamond.

**Decision:**

1. **Spleen 6x12 at `PX_MICRO` 1.5 carries names and paths.** A name's top is
   `y+10`, its baseline 22 px; a path's top is `y+24.5`, its baseline 36.5. The
   stencil keeps labels, titles, values, buttons, the wordmark, and the legend.
   The numeric sizes stay white. `FONT_GLYPH_H` stays 7, so `LINE_H`,
   `READOUT_STRIDE`, and the panel rhythm do not move.
2. **The workspace panes are first.** Sites, the editor host, the server path,
   the dock, the confirm, and the actions are a later per-screen review; the
   confirm and the dock take the face at 1.5 when that review reaches them.
3. **Case, marks, and accents are correctness.** Case is preserved; every ASCII
   mark draws; Latin-1 accents draw; an unsupported codepoint is one tofu box,
   decoded as UTF-8, never one silent cell per byte. Truncation ends in `..` at
   the face's 9 px advance.
4. **The mark stays a 6x6 square; the star is a future favorite.** The square is
   `C_YELLOW` at `x+31`, `y+18`; the risk diamond is `C_RED`, 8x8 at `x+31`,
   `y+4`. The icon is 16x16 at `x+14`, `y+7`; the name moves to `x+42`; the
   value stays at `x+w-14`. The rail is the only row-geometry change.
5. **The icon set is 19 masks.** Fourteen Heroicons (up, folder, generic, text,
   image, audio, video, archive, code, binary, plugin, package, exe, unknown),
   Bootstrap `sd-card-fill` and `device-ssd-fill`, and the drawn gamepad, disc,
   and cartridge. The plugin is `cpu-chip` for `skprx`, `suprx`, and `prx`.
   Folder, volume, and up are `C_WHITE`; files are `C_DIM`; the selected row is
   `C_FIELD`.
6. **Three storage classes.** `ux0:` and `imc0:` are cards; `ur0:`, `uma0:`, and
   `app0:` are the drive; `gro0:` and `grw0:` are the game card. The class is
   shape only; the value still says `DRIVE` or `DRIVE RO`.
7. **The extension map** covers text, image, audio, video, archive, code,
   binary, plugin, package, game, disc, exe, and generic. It adds `at9`, `vag`,
   `oma`, `pmf`, `pbp`, `chd`, `gdi`, `cdi`, `wbfs`, `wad`, and `gcm`; `.bin`
   stays binary. PDFs, fonts, and VM disks stay in the existing categories.
8. **Provenance.** The Spleen table is generated from a vendored BDF by
   `tools/font/import_spleen.py` with a `--check` gate. The icons are vendored
   SVGs rasterised once to 16x16 1-bit masks; the drawn masks are project work.
   The notices are `LICENSES/SPLEEN-BSD-2.txt`, `LICENSES/HEROICONS-MIT.txt`,
   and `LICENSES/BOOTSTRAP-MIT.txt`; `docs/THIRD_PARTY.md` lists them.
9. **The reading face is positioned by baseline.** A baseline-positioned entry
   point derives the top from the face's cap height; call sites pass 22 or 36.5,
   not a guessed top.

**Amendment 2026-12-01.** Two figures in the context above were measured wrong,
and item 7's map conflates two outcomes. The stencil misses **eighteen** marks,
not nineteen. The row keeps **35 characters in 37 cells** beside `4.0 MB`; the
old row kept 26 in 28, so the face frees **nine more characters and nine more
cells**, not eleven. Item 7 splits **`generic`** (no extension: a dotfile with no
other dot, a trailing dot, or an absent extension) from **`unknown`** (an
unrecognised extension); the rest of the decision and its history stand.

**Consequences:** The file list gains case, marks, accents, and nine more
characters; `VitaShell-1.74-2026-11-17.vpk` fits without an ellipsis. Names lose
two pixels of cap height (14 to 12) and move to the micro step; the 1.5 scale is
the one console check, with Spleen 5x8 at 2.0 plus a composed accent block as the
documented fallback. The risk diamond moves from yellow to red, sharing the
failure and refusal colour; yellow keeps network activity, waiting local work,
and the batch square. The star is not shipped; a favorites feature needs its own
decision. The icon rail is x 14 / x 31 / x 42; the name still fits 37 cells. The
two icon families are divided by role (content versus storage), both MIT and
filled 16 px. The plan's units are implemented on the host; the console rows for
the 1.5 verdict and the icons are PENDING, so the project stays `building`.

## D106. One clipboard with an origin, and the remote pane can arm it

**Date:** 2026-11-18
**Status:** accepted; implemented on the host (b87). The console row is PENDING.

**Context:** The clipboard held local paths only (D60). Every remote action
decided its destination before the user acted: DOWNLOAD and MOVE both landed in
the left local view. A user who wanted a server folder in the right local view
had to park the left pane there first, walk back to the server, and download.
The remote pane offered no COPY, so the verb that already solved this for local
files did not exist across the network boundary. A second clipboard for the
server was the obvious alternative, and it would have meant two frozen sets, two
band states, and two CLEARs on one screen.

**Decision:** The clipboard stays one set. It carries an origin — local or
remote — plus, per entry, the row type, the size, and whether the size was
known. COPY on either pane arms it. The dock band and the target panel keep
their existing words; the armed order is D111's.

**Consequences:** There is one CLEAR and one PUSH of state, so a local set and a
remote set can never both be armed. The frozen facts cost three arrays beside
`clip_paths` (under 1 KiB at `UI_CLIP_MAX` 64). A remote folder can be armed
because its type is frozen with it; without that fact the paste would plan a
folder as a file. The clipboard is no longer described as "local" anywhere.

## D107. A remote COPY arms; a remote MOVE stays the one-shot verified move

**Date:** 2026-11-18
**Status:** accepted; implemented on the host (b87). The console row is PENDING.

**Context:** A local MOVE arms the clipboard because the destination is chosen
later. A remote MOVE cannot work that way: it already has a destination (the
left local view), and its contract is R12's — copy, re-list, match, delete
bottom-up, and write `skipped.txt` (D101). Arming it would turn a one-press
verified delete into a two-step one and would leave a destructive set on the
clipboard that a later paste could apply to a different folder.

**Decision:** COPY on the remote pane arms the clipboard. MOVE on the remote
pane keeps its current path exactly: it emits the move-flagged download to the
left local view and never touches the clipboard.

**Consequences:** A remote clip is always a COPY set, so no remote entry can
delete its source. Repeat-paste is therefore safe. The remote MOVE row keeps
`TO LOCAL PANE` as its label and the left local path as its destination.

## D108. A remote set pastes as a download, and the remote pane refuses it

**Date:** 2026-11-18
**Status:** accepted; implemented on the host (b87). The console row is PENDING.

**Context:** A paste is one command per entry into the active folder. For a
local origin that command is COPY or MOVE. For a remote origin the source is
on the server and the destination is a Vita folder, which is a download. The
alternative — a server-side copy or an FXP relay — needs a second session or a
temporary local copy, and neither exists in v1.

**Decision:** A remote-origin paste emits the existing download command shape,
one per entry, with the frozen type and size, the issuing pane as the pane, and
the active folder as the destination. The worker derives the direction from the
command rather than the pane, so a download issued from a local pane stays a
download. PASTE on the remote pane with a remote origin is dim with `SAME
SERVER`, applied after every other refusal so it always wins.

**Consequences:** The folder job, the conflict question, the free-space
preflight, the protection table, the read-only refusal, and the one-folder-job
rule apply unchanged. Remote-to-remote copy and move do not exist, and the
refusal is visible. `ALREADY HERE` stays local-only because it compares Vita
parent paths.

## D109. A COPY set survives its paste; a MOVE set clears

**Date:** 2026-11-18
**Status:** accepted; supersedes D60's implicit one-shot paste. The console row
is PENDING.

**Context:** D60 cleared the clipboard after every paste. For a move that is
right: a second paste would target sources the first one deleted. For a copy it
costs the user the set, so copying one folder into three destinations meant
re-arming three times. A remote set is always a copy (D107), so the case the
change exists for is exactly the one D60 handled worst.

**Decision:** A paste of a COPY set leaves the clipboard armed with the same
entries. A paste of a MOVE set clears mode and count after the emit.

**Consequences:** One clip can feed several folders. A kept clip can outlive its
source; the paste then fails per item with `SOURCE NOT FOUND`, which is the
existing D60 behaviour, and no prune watches another writer's changes. Two
existing test assertions that expect a copy paste to empty the clipboard are
updated.

## D110. A remote clip dies with its session

**Date:** 2026-11-18
**Status:** accepted; implemented on the host (b87). The console row is PENDING.

**Context:** A frozen remote path names bytes on a server. After a disconnect or
a session loss the path still looks valid but means something else, or nothing:
a reconnect can land in a different folder, and a server can reuse a name. The
alternative was to keep the set across a reconnect, which would let a paste copy
the wrong bytes or, with a move, delete them.

**Decision:** A disconnect, a session loss, or a reconnect attempt clears a
remote-origin clipboard. A user disconnect reads `DISCONNECTED - CLIPBOARD
CLEARED` when a set was armed and `DISCONNECTED` when none was. A session loss
adds no status of its own; the pane's error and the band's return to idle are
the record. A local-origin clip is untouched by either funnel.

**Consequences:** The two existing session funnels — `clear_remote_session` and
the `UI_EVT_SESSION_LOST` handler — clear the clip beside the marks, so no
consumer can see a stale remote path. A reconnect always starts empty. When
ACTIONS is open on a local pane holding a remote set, the session-loss handler
leaves the ledger, because its enabled flags describe a dead session.

## D111. The armed ledger order is PASTE, COPY, MOVE, CLEAR

**Date:** 2026-11-18
**Status:** accepted; supersedes D60's "PASTE first and CLEAR second instead of
COPY/MOVE" sentence and D100 item 2's eight-row figure and PASTE-slot clause.
The console row is PENDING.

**Context:** D60 hid COPY and MOVE while a set was armed, so re-arming a set took
a CLEAR and a second trip through ACTIONS. With a remote origin that cost is
paid on the pane where COPY is the new verb. The alternative was to hide COPY
and MOVE while armed, which keeps the ledger short but makes re-arming two
presses and one screen.

**Decision:** While a set is armed the order is PASTE, COPY, MOVE, CLEAR, then
the pane's remaining rows, on both panes. COPY and MOVE stay live and replace the
armed set (D112). The counts: the remote pane has nine rows at rest and ten
armed — PASTE holds DOWNLOAD's slot, so DOWNLOAD is absent while armed. The left
local pane has eight armed rows and the right local view nine, because the
switch row exists only on the right. All three armed ledgers scroll in whole
rows at the 44 px pitch with the indicator; this retires the "a local ledger
never scrolls" note.

**Consequences:** Below the seven-row viewport sit DELETE on the armed left
pane; DELETE and SWITCH on the armed right local view; REFRESH, DISCONNECT, and
SWITCH on the armed remote pane. Cross still downloads a remote row while the
clipboard is armed, so the action is reachable even though its row is not
shown. `docs/DESIGN.md` owns the row lists, the per-state lists, and the
target-panel strings.

## D112. Arming replaces the armed set silently

**Date:** 2026-11-18
**Status:** accepted; implemented on the host (b87). The console row is PENDING.

**Context:** With COPY live while a set is armed, a second COPY has to do
something with the first set. Confirming the replacement would add a prompt to
the one action that changes nothing on disk, and refusing until CLEAR would
re-create the two-step D111 removes.

**Decision:** COPY or MOVE on either pane replaces the armed set without a
confirmation, whatever its origin or mode. The dock band and the target panel
announce the new set.

**Consequences:** Arming is a single press from any pane. A replaced set is
gone; the user re-arms the old one if they wanted both. No undo exists, and none
is needed because nothing has been written yet.

## D113. The UI moves to the system PGF face; the pixel wordmark stays

**Date:** 2026-12-02
**Status:** accepted; implemented on the host (b97). Supersedes D105's type
system; the icon, asset, and launcher decisions remain. The console rows are
PENDING.

**Context:** The b91 Spleen 6x12 reading face is too small and visibly stepped on
the Vita at 1x: its 9 px x-height and 1.5x stems are harder to scan than the
stencil labels beside it. The host preview hid the cost because it rendered the
same rectangles at 2x. VitaShell's text is the reference; it draws the console's
PGF system font, which is anti-aliased, vector, and carries Japanese.

The board also had to decide what the system font cannot do. libvita2d exposes
one system face and sets no weight, so labels and titles lose the semibold
hierarchy the host probe showed. PGF also cannot be reproduced by the host
preview; the preview will use a stand-in, and its type and truncation will be
approximate while the device measures with PGF itself. The alternatives were a
bundled two-weight face, which keeps the preview exact but gives up the system
texture and Japanese coverage, and a bundled Latin face with a PGF fallback,
which adds a second rasterizer. The user chose the system face.

**Decision:**

1. **Every UI string draws in PGF, except the wordmark and the failure
   fallback.** Filenames, paths, hosts, labels, titles, values, readouts, the
   dock, the legend, the editor, the server, actions, confirm, and text entry
   use the system face. The 5x7 stencil is not used for ordinary UI text.
2. **The reading step is the C2 scale, inside a complete class map.** 18 px
   for names, paths, hosts, and transfer subjects; 15 px for titles and dock
   words; 13 px for labels and values. The 20 px step is rejected because the
   16 px icon rail and the 30 px row stop balancing. The old ladder's hero
   (35 px line box), emphasis (21 px), title (14 px), label (10.5 px), and
   small (10.5 px) classes keep their targets; the measured PGF scale
   is recorded per class, and any class below its target is an explicit
   accepted shrink in M36/M38. The old 1.5/2.0/3.0/4.0/5.0 ladder is retired
   for normal text and retained for the PGF-failure fallback.
3. **One weight, and no fake bold.** Hierarchy comes from size, uppercase
   tracking, and color. A second weight would require a bundled face and is
   deferred.
4. **The wordmark stays the 5x7 pixel mark.** The launcher and LiveArea art and
   the `src/gfx/font.c` table they parse do not change.
5. **Spleen retires from the app; the host preview keeps it.** The 6x12 BDF,
   its generator, its drift check, its third-party notice, and the
   `FONT_SPLEEN` device face leave the app. The same table stays host-only as
   the preview's documented stand-in; `tools/test/check_font_tables.py` keeps
   the stencil-to-launcher-art guard. The stencil table stays for the wordmark,
   the art generator, and a PGF load-failure fallback.
6. **A PGF failure degrades visibly.** If the face cannot load, the app draws
   the stencil fallback at the old ladder and shows a font-failure notice; it
   does not crash.
7. **The host preview uses the host-only Spleen table as its documented
   stand-in.** Preview type and truncation are approximate; the device's PGF
   measurement is authoritative. No test may claim a pixel-exact preview for
   type.
8. **The system font's native raster and glyph cache are measured, not
   assumed.** libvita2d rasterizes each glyph once at the native size and
   samples the atlas with point minification, so the 18 px reading step is
   conditional on the measured native raster; if the target is below it, the
   step moves to native or the bundled face returns. The 512x512 atlas has no
   eviction and skips a codepoint it cannot insert; every character must be
   drawn or boxed, and a font-heavy Japanese folder is a hardware row. If
   either gate fails, the bundled face is the documented fallback.

**Consequences:** The build links `ScePgf_stub` and `freetype`; the `vita2d.h`
weak-import comment is stale for this SDK. `docs/DESIGN.md`'s type section,
`docs/ARCHITECTURE.md`'s renderer notes, and `docs/THIRD_PARTY.md` change.
Matrix rows M36 and M38 are redefined for PGF; M37 (the icon rail) stays. The
project cannot claim `verified` until the D95 pass records the new rows. The
plan is `docs/plans/archive/2026-12-02-0910-feat-pgf-ui-type-plan.md`.

## D114. The PGF coverage gates record boxes and the measured name budget

**Date:** 2026-12-02
**Status:** accepted; resolves the two deferred PGF measurement questions. It
does not supersede D113.

**Context:** The PGF plan left two pass thresholds open. R9 says every codepoint
must be drawn or boxed, but it did not say whether a zero box count is required.
R7 names b91's 35 kept characters, but it did not say what happens when the
measured PGF advance keeps fewer. Requiring zero boxes would force a bundled
face for one out-of-face codepoint. Requiring 35 at any cost would shrink the
reading step back toward the b91 problem. The face and the reading size are the
product choice; the counts are evidence.

**Decision:**

1. **The CJK row passes on drawn-or-boxed, not zero boxes.** M36 passes when
   every codepoint in the Japanese sample and the 300-codepoint folder is drawn
   by the face or one hollow box, and the row records the box count, the
   codepoints that boxed, and the loaded language or font group. A boxed
   ordinary kana or kanji codepoint first tries an explicit Japanese/CJK font
   group. A residual box count for codepoints outside that group is accepted
   and named. A face that predominantly boxes ordinary Japanese fails R9 and
   moves to the bundled face.
2. **The 35-character name count is a recorded reference, not a hard floor.**
   M36 measures how many mixed-case name characters remain beside a
   six-character value at the reading step. A count of 35 or more passes. A
   measured count below 35 is accepted when the name ends in `..` before the
   value column, the value column and both paths hold, and the reading step is
   not reduced to chase the count. The row records the count. If the native
   raster forces the reading step to move, the count is re-measured at the new
   step.

**Consequences:** M36 and the measurement sheet carry both counts. The CJK gate
can pass with a named residual box count, but not with a face that boxes
ordinary Japanese. The name gate can pass below 35, but not with a crossed
value column or a shrunken reading step. No code changes: the app already draws
a box for a refused codepoint and fits to the column; the D95 pass records the
measurements. If the explicit font group or the bundled face becomes necessary,
that is a new implementation change, not a silent pass.

## D115. The UI type moves to one native PVF size at 18 px

**Date:** 2026-12-02
**Status:** accepted; supersedes D113's face choice and six-size ladder. D113's
wordmark, font-failure gate, and preview rule carry forward. D114's CJK and
kept-name gates carry forward with PVF metrics. Superseded by D121 on
2026-12-03; retained as history.

**Context:** b97 put six sizes on one PGF bitmap face. libvita2d rasterizes that
face once and rescales the atlas, so every size other than 1.0 is a resample;
the console showed thin, ragged small text and soft, cramped large text. A
device specimen compared PGF at its native raster, PVF at 20 px, and PVF at
18 px, all at 1.0. The user chose PVF 18 and the full chrome. The PVF face is
the Vita's vector OTF UI face; libvita2d sets it to 10.125 pt at 128 dpi, which
is an 18 px raster, but its `vita2d_pvf_text_height` reports 10.125 at 1.0.
The 18 px raster must be pinned explicitly, or the renderer scales every glyph
to 1.78x.

**Decision:**

1. **One size: PVF at 18 px, scale 1.0.** Every UI string uses it. No other
   face or size reaches the UI text path. The 18 px raster is an explicit
   constant, not a value derived from the wrapper's reported height.
2. **The six roles remain semantic, not sized.** Every role resolves to 18 px;
   hierarchy comes from colour, case, tracking, and placement. The helper
   `px` ladder is removed; the 5x7 stencil scale stays only for the wordmark
   and the failure fallback.
3. **The load ladder is Japanese + Latin, then Latin or default, then
   stencil.** `vita2d_load_system_pvf` returns NULL if any configured group
   fails, and the default loader does not request Japanese. A Latin-only
   success is not a load failure: CJK draws or boxes, and M36 records the
   count. The loaded group is recorded.
4. **The HERO roles keep their emphasis without size.** The server `ON`/`OFF`
   and the ACTIONS count use a filled inversion band inside their settled
   rects, not a larger word.
5. **The full chrome stays.** The host identity, three-line dock, and six
   hints fit at 18 px; only internal leading, keycap size, and legend height
   move.
6. **The preview stays a density check.** Spleen remains host-only at 18 px;
   no test claims device type quality.
7. **The console gate judges the render, not only coverage.** M36 and M38 add
   native 1:1, one face and one size, the measured ascent, the loaded group,
   the CJK box count, the kept-name count, and the seven-surface screenshot
   set. Coverage alone no longer passes.

**Consequences:** The app links `ScePvf_stub` and no PGF text path; the renderer
swaps five back-end calls and keeps its per-codepoint probe. The host preview
implements the PVF entry-point names with the Spleen stand-in. The link gate,
the semantic pin, DESIGN, ARCHITECTURE, THIRD_PARTY, FIXES, VERIFICATION, and
the status blocks change with it. The implementation plan is
`docs/plans/archive/2026-12-02-1442-feat-pvf-one-size-type-plan.md`. M36 and M38 remain
PENDING until the console pass; the PGF pass in PR #3 is superseded and must not
merge as the type fix.

## D116. The preview card is workspace state with its own input model

**Date:** 2026-12-02
**Status:** accepted; supersedes the v1 Cross clauses named below. The v1
R9 mark semantics stay in force.

**Context:** The workspace shows a name, a size, and a type icon, so a file
can only be identified by transferring it. The plan's card is one overlay over
both panes, opened from the cursor, that shows metadata and a rendering
without sending the file. Cross previously opened a directory or transferred a
file or marked set; that made Cross the transfer key and left no inspection
surface. The product choice is one card, one cursor-following inspector, and
transfers only in the ACTIONS ledger.

**Decision:**

1. **One card over both panes.** `LAYOUT_PREVIEW` is `{18, 76, 924, 352}`:
   the two panes and the gutter, from the header's foot to the dock's top. The
   dock and control legend stay visible; the card draws between them and the
   panes. Inside an archive the breadcrumb is the body's first line.
2. **Cross is OPEN.** A directory opens; a file opens its card; a package row
   (`.vpk`/`.pkg`) reports `INSTALLING APPLICATIONS IS NOT SUPPORTED` in the
   CONFIRM panel with one `CLOSE`; an unsafe remote file opens a metadata-only
   card with the reason and never builds a fetch path. Cross never transfers.
3. **Transfers live in ACTIONS.** DOWNLOAD and UPLOAD keep their rows, and a
   PREVIEW row opens the same card. PREVIEW follows the cursor, never the
   marks, and is disabled on a directory, `..`, the ALL DRIVES root, and a
   `READING` pane. The v1 R6 and R9 Cross clauses and the WORKSPACE row of the
   v1 screen-binding table are superseded; R9's marking, persistence, and
   clearing rules stand.
4. **The card owns its keys.** D-pad Up/Down move the pane selection and rebind
   (an archive listing moves its own entry cursor); the stick scrolls the body
   and is inert when it fits; Cross acts only where the legend names it; Circle
   closes, or ascends one archive level; L/R cancel a fetch, switch slots, and
   rebind; Square still marks; Triangle/Start/Select close first; Down on the
   last row enters an active dock.
5. **Two UI-local confirms.** The preview-size confirm puts CANCEL first and
   `PREVIEW` second; the install refusal has the single `CLOSE`. The reducer
   resolves both; the size answer also releases or cancels the worker's
   pending preview.
6. **The card is live.** A cursor move rebinds it, a reload that keeps the name
   rebinds silently, and one that loses the row closes it. The subject (name,
   path, type, size, pane) is captured once; the renderer never re-reads the
   listing arena.

**Consequences:** DESIGN gains the card's geometry, input, legends, and row
counts; UiState gains `UiPreview` and the payload view; `src/ui/preview.c`
draws every R21 state; the input tests move the transfer coverage from Cross to
the ACTIONS rows. The card's console rows are PENDING until the D95 pass. The
plan is `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md`.

## D117. The decode layer owns the codecs; the renderer owns the image slot

**Date:** 2026-12-02
**Status:** accepted; the layer table and the third-party record change with it.

**Context:** The card renders JPEG, PNG, BMP, WebP, UTF-8 text, hex, and
libarchive-backed archives. The policy layer may use only the C standard
library, and the renderer must not learn a codec header. The toolchain ships
libpng, libjpeg-turbo, libwebp, libarchive, zlib, bzip2, and zstd; the prebuilt
libarchive has no LZMA backend.

**Decision:**

1. **One owning layer.** `src/decode/` is the only directory that includes
   `png.h`, `jpeglib.h`, `turbojpeg.h`, `webp/*`, or `archive.h`. It exposes a
   plain-C contract (`decode.h`, `archive.h`) with no platform, renderer, or UI
   type. `src/core/previewfmt.c` classifies by name and probe and stays
   codec-free.
2. **The caps refuse before allocating.** `PREVIEW_PIXEL_MAX` is 24 MP and the
   texture ceiling is 4096 px; an image header above either is refused. Text is
   capped at 64 KiB and truncated on a line boundary. An archive entry is
   capped at 4 MiB and refused rather than spooled.
3. **The renderer owns one opaque image slot.** `draw_image_upload`,
   `draw_image`, and `draw_image_release` take bytes and a size; the
   `vita2d_texture` handle stays in `src/gfx/draw.c`. The host shim composites
   the same slot into the preview buffer.
4. **The codecs are linked, not vendored.** The Vita build links `png16`,
   `jpeg`, `turbojpeg`, `webp`, `archive`, `bz2`, `zstd`, and `z`; the VPK
   grows from 315 KB to about 1.45 MB. The host suites use the Homebrew
   libraries, with libarchive from its keg because macOS ships no `archive.h`.
5. **The decode failure is a short reason.** The worker logs one cause and one
   stage; a library message never reaches the card or the log.

**Consequences:** ARCHITECTURE gains the decode layer and the codec include
rule; THIRD_PARTY names each library and licence; `test_decode` proves the
fit, alpha, EXIF rotation, the caps, the text wrap, and the archive cases. The
archive path still needs the two hardware `read_at` probes.

## D118. One tagged payload lane carries what the card draws

**Date:** 2026-12-02
**Status:** accepted.

**Context:** The worker owns every read and decode; the main thread owns the
card and the texture. Listing rows already travel through a three-generation
handoff lane, but decoded pixels, text, hex, and entry rows need their own
transport without either side reading the other's state.

**Decision:**

1. **One tagged lane.** `HandoffPreview` carries `PIXELS`, `TEXT`, `HEX`,
   `ENTRIES`, or `STATE`, a generation, the bound path, the pane, the geometry,
   and the entry count. Two slots let the worker publish while the reader holds
   one record.
2. **Claim before release.** The reader keeps its held slot until a newer
   claim succeeds; the old slot is released only then. The held slot is never a
   publish target.
3. **Invalidate on teardown.** Closing the card, rebinding it, or cancelling a
   fetch drops both slots and makes every earlier generation stale.
4. **The payload view is a frame-boundary copy.** `UiPreviewPayload` in
   `UiState` points at the held bytes and entries; the app fills it when it
   adopts the lane and uploads pixels through the image slot. The worker's
   buffers stay alive for the frame and are never freed by the UI.
5. **The budget is its own line.** The mirror and the card-sized frame buffers
   sit outside the 6 MiB listing arena.

**Consequences:** `test_handoff` proves the held-slot protection, the adopt
switch, and the stale generation; U7 reads the view; U8 fills it. The worker's
PVF width call shares a mutex with the UI thread's text draws.

## D119. The filesystem port gains one absolute-offset read

**Date:** 2026-12-02
**Status:** accepted; the two hardware probes remain open.

**Context:** A ZIP's central directory sits at the end of the file, and the 7z
and RAR readers seek. `FsPort` had only forward reads, so the archive reader
could not cover a format safely. A forward-only pass is not equivalent.

**Decision:**

1. **One member.** `FsPort.read_at(ctx, file, offset, buf, cap, got)` reads at
   an absolute offset and never uses the handle's position. A read at or past
   EOF returns `FS_END` with `*got == 0`; a failed seek or read returns
   `FS_IO` with no partial success.
2. **The Vita adapter seeks.** `psp2_fs.c` uses `sceIoLseek(fd, (SceOff)offset,
   SCE_SEEK_SET)` then `sceIoRead`. The `[C]` records the 64-bit choice and
   that past-EOF behaviour and the handle's position after the call are
   unconfirmed on hardware.
3. **The fake mirrors the contract.** The host fake reads the stored content at
   the requested offset and proves the handle's own offset never moves.
4. **The archive reader is callback-based.** `src/decode/archive.c` gives
   libarchive a read/skip/seek/close bridge over `read_at`, so the same reader
   serves a user file and the app's spool. It never extracts or writes.

**Consequences:** `test_ports` proves the offset reads and the EOF contract;
`test_decode` proves the listing, the entry cap, and the unsupported/corrupt
cases. The console pass must confirm the two `[C]` probes before the archive
path is called verified.

## D120. A preview is a lane occupant, not a transfer

**Date:** 2026-12-02
**Status:** accepted.

**Context:** A remote preview downloads the same bytes a transfer does. It must
not become a second read path, a batch item, or a hidden download, and a
mistaken preview must not become an unbounded pull. The spool must not outlive
the card.

**Decision:**

1. **One lane, one word.** A preview occupies the single network lane and the
   dock under `PREVIEW` (active) and `PREVIEWED` (done), keeps `n OF 1`, stays
   out of the batch counters, and is excluded from the transfer-completion
   metric. At most one preview queues.
2. **The 5 MB gate.** A remote file above 5 MB, or with an unknown size, asks
   through the CONFIRM panel before any byte moves; CANCEL starts nothing.
   An unknown size stops at a 5 MB ceiling, keeps the prefix, and says
   `TRUNCATED AT 5 MB`. The download's own SIZE reply stays the authority; a
   reply above the confirmed size cancels and keeps no partial.
3. **The spool has one reserved slot.** `STORE_SPOOL_DIR` / `STORE_SPOOL_FILE`
   under the app data folder; the name never comes from the remote path. Free
   space is checked against the confirmed size before the sidecar opens. The
   spool is removed on close, rebind, cancel, failure, session loss, and at
   every launch.
4. **Text and hex stream; images wait for the commit.** A 128 KiB mirror
   publishes text/hex as bytes arrive; a hex-classified remote file stops at
   4096 bytes; an image publishes after the commit rename and a decode. A
   remote archive opens from the committed spool so its entries can be
   browsed, and the spool is removed when the card closes.
5. **A folder peek never aborts.** It starts only when the client is ready,
   otherwise refuses with `NETWORK BUSY`; a started peek finishes into its own
   small sink, is discarded if the cursor moved, and never touches the pane's
   listing generation.
6. **Every failure is one cause and one stage.** The worker writes the line;
   the dock names the selected row, never the spool path.

**Consequences:** `xfer.h` gains `XFER_DIR_PREVIEW`, the client event carries a
bounded chunk valid only inside the callback, and `worker.c` owns the pump,
the spool, the mirror, and the gate. `preview_pump` joins the stack budget.
The remote preview rows are PENDING until the D95 console pass.

## D121. The UI type splits into two zones

**Date:** 2026-12-03
**Status:** accepted; supersedes D115's one-size rule and D113's ladder
retirement. D113's wordmark, failure gate, and preview rule carry forward;
D114's CJK box and kept-name gates carry forward.

**Context:** D115 put every string on PVF at 18 px. The workspace became
readable, but the fixed chrome lost the hierarchy it had before D113: the
server `ON` no longer dominated its readouts, the dock state word no longer
separated from its subject, and the confirm title and item list looked alike.
The old screens used the 5x7 stencil at five steps, and `docs/DESIGN.md` still
records those steps per screen. The regression came from replacing the face
everywhere instead of only where reading mattered. A name or path also needs
case and non-Latin glyphs, which the stencil cannot draw.

**Decision:**

1. **Two zones by role.** The fixed chrome draws the 5x7 stencil at the
   pre-D113 ladder: HERO 5.0, EMPHASIS 3.0, TITLE 2.0, LABEL 1.5, SMALL 1.5.
   The wordmark draws the stencil at 4.0. The two workspace panes, the preview
   card's body, and the user-typed names draw PVF at 18 px and 1.0. No size
   sits between the five fixed-copy steps. The role table owns each role's
   face, draw size, and fallback size; no call site passes a face.
2. **The user-typed name exception.** CONFIRM item names and user-typed
   context, SITES selected-site and row names, hosts, the LOGIN username, the
   SITE EDITOR name, host, and USERNAME value, the SERVER client path, the
   ACTIONS path, destination, target name, and the PREVIEW row's filename
   description, the dock filename subject and path, the preview card's
   selected-row name and folder line, and the header site host stay on PVF 18.
   The local dock badge draws `LOCAL n/m` on the stencil at 1.5 and its
   filename on PVF 18 as a second right-aligned run. This keeps case and
   non-Latin glyphs identifiable, especially in the destructive confirm.
3. **The card is the one mixed surface.** Its band labels and legend are fixed
   chrome at their ladder steps; its selected name, folder, body text, archive
   entries, breadcrumb, hex, and body status lines are PVF 18.
4. **The HERO inversion band retires.** The server state and ACTIONS count draw
   their 5.0 word in the state or white colour with no band. The server IP and
   readout values stay at 3.0, the `FTP://` prefix and `:port` suffix at 1.5,
   and the readout labels at 2.0.
5. **Runtime text falls back per string.** Runtime server replies, the SERVER
   error line, the SITES footer, the dock line-three message, and the SERVER
   client address draw the stencil at their recorded step when every codepoint
   has an exact 5x7 glyph, and PVF 18 at the same baseline otherwise. The
   helper is the only place a runtime string's face is chosen; a codepoint
   outside the BMP or an invalid byte still draws one box.
6. **PVF failure is unchanged and visible.** The panes, the card body, and every
   user-typed name fall back to the stencil at 1.5, the notice shows, every
   write and destructive action is refused, browsing stays available, and the
   fixed chrome is unaffected.
7. **The guard proves the split.** `tools/test/check_text_size.py` validates the
   role table, bans direct face draws in `src/ui`, and fails closed on an
   unclassified UI text call or a role mismatch in
   `tools/test/text_zone_manifest.txt`. The render traces prove each string's
   face. The host preview draws fixed chrome with the real stencil and PVF with
   the Spleen stand-in; it makes no pixel-exact PVF claim.

**Consequences:** `TypeSpec` carries `face`, `px`, and `fallback_px`; `FontFace`
moves to `type.h`; `font_wordmark`, `font_height_role`, and the runtime helper
group join the role API; the header wordmark leaves the direct stencil call.
The server and ACTIONS bands are removed. DESIGN, ARCHITECTURE, THIRD_PARTY,
FIXES, VERIFICATION M36/M38, AGENTS, README, PROJECT, the status blocks, the
semantic pin, and the plans index change with it. The completed one-size plan
moves to `docs/plans/archive/` and its PVF design sheet and index row are marked
historical. The implementation plan is
`docs/plans/archive/2026-12-02-2132-feat-two-zone-type-plan.md`. M36 and M38 remain
PENDING until the D95 console pass; the b106 one-size rows never ran and are not
type evidence.

## D122. Local archive extraction and ZIP creation share one card and one lane

**Date:** 2026-12-03
**Status:** accepted; supersedes D15's extraction clause, the v1 plan's
archive-extraction non-goal, the preview plan's read-only K7 clause, D116 point
4 (Square marks while the card is open), D117 point 2's extraction-cap scope,
and D116's card geometry.

**Context:** The preview card made an archive readable but deliberately never
wrote: a user who pulled a homebrew ZIP from an FTP site still needed a PC to
unpack it, and a user who wanted to hand files to another machine needed a PC to
make the ZIP. Encrypted ZIPs listed their names but could not be opened. The
card also had no title bar and drew as a panel, while the confirm prompts drew
as a different species.

**Decision:**

1. **One floating shell.** The preview, the password card, and every CONFIRM
   prompt draw in one raised, shadowed card with a stencil title bar, a
   hairline, and an inset. PREVIEW and PASSWORD use TITLE 2.0; a confirm title
   keeps EMPHASIS 3.0. Only the title and body differ; confirm copy and choices
   do not.
2. **Local only, one lane.** Whole-archive extraction and ZIP creation run on
   the local lane, never the network lane and never a remote pane; a card entry
   extraction closes the card and runs the same local job by flat row index.
   The lane arbiter owns the busy gate, cancel, tick wait, reload, dock, and
   metric exclusion; source folders take read-tree claims and the target takes
   a write claim, so an unrelated path in the same folder stays free.
3. **Stream, do not table.** The decode layer grows a forward streaming reader
   and a ZIP writer; the jobs use heap-owned `ArchiveJob`/`CreateJob` state
   machines, not the fixed `FsOpPlan`. ZIP, TAR and compressed TAR, ISO 9660,
   and LHA read; ZIP creation is deflated and UTF-8 named. No new library is
   linked.
4. **Wrapper and one answer.** Extraction writes under a wrapper named from
   the archive stem, collapses a single root, merges an existing directory,
   refuses a file wrapper with `NAME IN USE`, asks one CANCEL/SKIP ALL/OVERWRITE
   ALL question for replacements, writes each file through a sidecar temp and
   the aside commit, keeps completed entries on cancel, and writes a bounded
   `skipped.txt` (1,000 rows plus a tail) without replacing an existing report.
5. **Creation is all-or-nothing.** The target name is derived without a
   prompt; a selected source collision uses the copy-name rule; an existing
   target asks CANCEL/REPLACE/KEEP BOTH; REPLACE swaps only after a successful
   close; a failure or cancel removes the temp and leaves the old target.
6. **Recognition widens by name plus signature.** `.jar`, `.cbz`, `.epub`, and
   `.zipx` join the ZIP family; `.iso` keeps its disc icon and gains the
   `CD001` sector-16 probe; `.lha` checks its `-lh` signature; `.pkg` stays out.
7. **The console evidence is honest.** The archive rows are added under D95 but
   stay PENDING after that pass; the feature is not called `verified` until a
   later pass the user schedules.

**Consequences:** `src/core/archive_plan.*`, `src/decode/archive_write.*`,
`src/ui/card.*`, and `src/ui/password.*` join the tree; `XFER_DIR_LOCAL_EXTRACT`
and `XFER_DIR_LOCAL_COMPRESS` join the local direction range; `reserve.h` gains
read-tree and target claims; the worker owns one extraction job and one creation
job; the card, confirm, ACTIONS, dock, and password surfaces change. The
console matrix gains the card-shell visual row and the archive probes (AES
read/write refusal, IME mask, 1,000-entry extraction, 200 MB creation, ZIP64,
case collision, collision prompt, mid-job cancel, ISO and LHA extraction). The
project stays `building`; `verified` is not claimed.

## D123. AES password creation and AES decryption are unavailable on the current VitaSDK libarchive

**Date:** 2026-12-03
**Status:** accepted; narrows D122's password surface and supersedes the archive
plan's R22-R24 creation-card step. D122's extraction, unprotected creation,
wrapper, and lane rules carry forward.

**Context:** VitaSDK 2026.08 links libarchive 3.8.9. Its `archive_cryptor.c.obj`
is a stub: `pbkdf2_sha1`, `aes_ctr_init`, and `aes_ctr_update` return -1, and
`libarchive.pc` does not link mbedcrypto. The host libarchive uses CommonCrypto
and its AES round-trip tests pass, but the host is not the console. The
traditional PKWARE (ZipCrypto) decryptor is a separate code path and is
host-tested; the console read probe is still PENDING. The user chose to apply
the plan's stop condition rather than rebuild the SDK library in this run.

**Decision:**

1. **No creation password card.** ZIP creation offers NO PASSWORD / SET
   PASSWORD; SET refuses with `ENCRYPTION UNAVAILABLE`. The two-field creation
   card is not built. Unprotected creation and all extraction continue.
2. **The read prompt is ZipCrypto.** The one-field masked prompt serves an
   encrypted ZIP that this build can decrypt. A password remembered for the
   session is reused by canonical local path (or site plus remote path for a
   preview). A wrong password clears it and reopens `WRONG PASSWORD`.
3. **AES is visibly unavailable.** An AES ZIP that cannot decrypt ends with
   `ENCRYPTION UNAVAILABLE` or `ENCRYPTED - UNSUPPORTED`; it never loops the
   prompt. The host AES writer/reader path remains covered for a future SDK
   rebuild, but no UI path can create AES on the current console.
4. **No new library in this release.** Rebuilding libarchive with a real
   cryptor (mbedtls or OpenSSL) is a separate toolchain decision; it must be
   followed by the AES read and write console probes.

**Consequences:** The one-field read card is the only password UI; U9's SET
refusal is the creation path; the archive console rows record the AES refusal,
not a working-AES claim; the README and release notes say the console matrix is
PENDING. If the SDK is rebuilt with a real cryptor, D123 is superseded and the
AES probes can promote the rows.

## D124. VPK installation is a staged background job behind one confirmation

**Date:** 2026-12-09
**Status:** accepted; supersedes D15's utility boundary for VPK installation and
the D116/DESIGN install refusal. The rest of D15, including `.pkg` and folder
installation, stays out.

**Context:** The workspace could list a VPK as a ZIP, preview its contents, and
extract it, but a package row answered `INSTALLING APPLICATIONS IS NOT
SUPPORTED`. That boundary protected the console-first bet, but it stopped the
transfer job at its own outcome: a downloaded homebrew VPK still needed
VitaShell or a PC. The package utility is the only supported way to register an
app and create its LiveArea bubble; VitaShell's staged-extraction flow is the
working evidence, not a project console run.

**Decision:**

1. **One install job on the local lane.** Preflight the VPK, extract through the
   existing archive reader into `ux0:data/vitaFTPShell/install`, synthesize
   `sce_sys/package/head.bin` from the vendored 1,072-byte template, then start
   `scePromoterUtilityPromotePkgWithRif(dir, 0)` asynchronously and poll it.
   The promoter step is not cancellable; extraction is.
2. **One confirmation, FULL as a badge.** A `.vpk` row keeps PREVIEW and EXTRACT;
   Cross opens the install card instead of the preview. The card shows the
   package facts, offers CANCEL first and INSTALL/UPDATE second, and marks FULL
   with the red diamond. UPDATE shows the installed and package versions and is
   allowed; the utility decides.
3. **A batch is one sequential job.** INSTALL ALL appears only with more than
   one marked VPK, ignores non-VPK marks and the cursor, caps at 32 packages,
   opens one confirmation, continues after a package failure, and runs a
   self-update last. A second install is refused with `INSTALL IN PROGRESS`.
4. **Remote install is download-then-prompt.** INSTALL on a remote VPK downloads
   to the active local destination and preflights the completed file. A plain
   download, a marked or folder batch, and a failed or cancelled download never
   open the card. The card waits for the workspace when another screen is up.
5. **The source is kept.** Success, failure, and cancel leave the VPK unchanged;
   no success path offers DELETE.
6. **The staging tree is server-private.** The anonymous server cannot read,
   write, rename, or list the staging leaf, and cannot touch the target
   `ux0:app/<TITLE_ID>` for the job's lifetime. The three server mounts do not
   change.
7. **A self-update is allowed with a restart notice.** The package proceeds like
   an update and the dock says `RESTART THE APP` after the job or batch.

**Consequences:** The install rows M57 onward are PENDING until the D95 console
pass proves the promoter, savedata preservation, self-update survival, and the
screen-off hold. The asynchronous promoter and the header template are `[C]`
claims in `psp2_promoter.c` and `THIRD_PARTY.md`. AES creation/decryption stays
unavailable (D123); the install never opens the archive password prompt. The
source VPK, the staging cleanup, and the observed target state are recorded for
every install terminal.

## D125. The local drive list is model-gated, read-only-classed, and aliased

**Date:** 2026-12-09
**Status:** accepted; supersedes D96's seven-volume local list and M24's
"`vs0:` and `os0:` never appear" criterion. Save data remains excluded.

**Context:** D96 filtered seven user volumes by mount, so a console without a
game card showed four rows and the system mounts VitaShell exposes were absent.
The console model decides which mounts exist: a PCH-1000 has no internal card,
a PCH-2000 does, and the dev/alias mounts are absent on retail. The SDK model
call only separates Vita from VitaTV, so a table plus the runtime mount stat is
the only honest gate.

**Decision:**

1. **Seventeen rows in one order.** `ux0:`, `ur0:`, `uma0:`, `imc0:`, `gro0:`,
   `grw0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`,
   `sd0:`, `xmc0:`, `host0:`. The seven existing rows keep their order; the new
   rows follow. A mount the model does not expose is absent, never an empty or
   failed row.
2. **The mount stat is the runtime gate.** A PCH-1000 hides `imc0:` because the
   mount is absent; a PCH-2000 shows it when mounted. `xmc0:` appears only as a
   distinct mounted spelling; `sd0:` and `host0:` appear only on a dev console.
   `savedata0:` is never in the table.
3. **System and dev mounts are read-only.** `os0:`, `vs0:`, `sa0:`, `pd0:`,
   `vd0:`, `tm0:`, `ud0:`, `sd0:`, `host0:`, `gro0:`, and `app0:` refuse writes
   with `READ-ONLY MOUNT`; copy, read, INSTALL, and INSTALL ALL stay live because
   the source is only read and staging is on `ux0:`. The classes are `[C]`:
   VitaSDK has no writability query, so this table is the only mount-level write
   gate.
4. **The card spellings are one alias group.** `imc0:`, `xmc0:`, and `ux0:`
   resolve to one location for same-folder, ancestry, reservation, protection,
   and read-only checks. A transfer between two spellings is the same volume; a
   model-specific row is N/A, not a failure.
5. **The server stays at three.** `ux0:`, `ur0:`, and `uma0:` remain its whole
   exposure; the wider local list does not change its root or path mapping.

**Consequences:** M24 is rewritten to the read-only visibility rule and records
each mount's root-stat result. The PCH-2000 `imc0:` row is future hardware; the
PCH-1000 records it as N/A by model. `os0:`/`vs0:` visibility under the UNSAFE
eboot is a console fact: a refused root stat leaves the row absent.

## D126. One power hold serves every active operation

**Date:** 2026-12-09
**Status:** accepted; extends D38's two-thread model.

**Context:** The server and a long transfer could die at the sleep timer. A
long promote must not auto-suspend either. VitaShell keeps the console awake by
locking the PS button and renewing a one-shot auto-suspend tick every ten
seconds; the OLED is allowed to blank.

**Decision:**

1. **The worker computes one busy predicate.** The FTP machine's state (not the
   UI label), the transfer queue, the folder job, the local lane, the preview,
   and the archive, creation, and install jobs all count. The server in any
   state but off is a holder.
2. **The hold takes the PS-button lock and renews the tick.** The adapter calls
   `sceShellUtilLock(PS_BTN)` and `sceKernelPowerTick(DISABLE_AUTO_SUSPEND)`;
   OLED-off and dimming stay enabled. A single power press blanks the screen and
   the operation continues; the long press is not handled.
3. **The main loop renews the tick every ten seconds while held.** No third
   thread. The worker releases its claim at every terminal, and the combined
   hold releases only when the last holder ends or the app quits.
4. **Idle screens do not hold.** Listings, previews without a fetch, and short
   reads do not acquire the hold.

**Later:** D129 records the console result. The hold covers idle auto-suspend
and the PS-button path; a manual power press is the console's normal standby
and is not intercepted.

**Consequences:** The console screen-off rows prove the auto-suspend behavior,
the server continuation, the transfer/archive holds, the shared server-plus-install
hold, and the cadence. D129 supersedes the single-power-press expectation: the
hardware power button remains the console's standby. The host suite proves the
state machine and the fake port calls, not the platform behavior. The release
gate is unchanged: zero `app`-class install failures and 95 % completion over
attempts that were neither cancelled nor network-interrupted (D33).

## D127. The power adapter initializes SceShellUtil events before the first lock

**Date:** 2026-12-09
**Status:** accepted; supplies the setup step D126 assumed.

**Context:** b123 shipped the shared power hold with `sceShellUtilLock(PS_BTN)`
but never called `sceShellUtilInitEvents(0)`. Every working reference does the
setup first: VitaShell calls it in `init.c` before `powerLock()`, and pkgi,
h-encore, and Vita_plex do the same. Without it the lock is inert, and the
adapter discarded the return code, so the failure was silent. On the console a
short power press entered standby and suspended the whole process, stopping the
FTP server, transfers, archives, copies, and installs — the behavior the hold
exists to prevent. The ten-second `DISABLE_AUTO_SUSPEND` tick only cancels the
idle timer; it cannot answer the button.

**Decision:**

1. **One-time setup is a port member.** `PowerPort.init(ctx)` calls
   `sceShellUtilInitEvents(0)` once and returns 1 when the hold can be applied.
   The adapter also calls it lazily and never takes the PS-button lock before
   it succeeds.
2. **The app runs it before the worker thread starts.** `app_create` calls
   `init` after `worker_start` has created the data folder and before
   `app_start` creates the thread. A failure writes one session-log line.
3. **The tick survives a failed lock.** The adapter tracks the requested hold
   and the applied lock separately, so a failed shell lock still renews the
   auto-suspend tick.
4. **The sequence is guarded on the host.** `tools/test/check_power_init.py`
   fails when `psp2_power.c` locks before `sceShellUtilInitEvents(0)`, because
   the adapter cannot run in the host suites. `test_ports` and the integration
   start test own the port contract.

**Consequences:** M68/M70 remain the console proof of the button behavior, so
the b124 fix stays `PENDING` until that run. The OLED-off and dimming timers
stay enabled, the long press stays unhandled, and no third thread is added.

## D128. The auto-suspend tick runs on a dedicated adapter thread

**Date:** 2026-12-09
**Status:** accepted; supersedes D126's "no third thread" and main-loop-only
renewal.

**Context:** b124 added the missing SceShellUtil event setup (D127) and the
PS-button lock, but the console still entered standby on a single power press.
VitaShell's only other power mechanism is a dedicated `power_tick_thread`
created at startup (`utils.c:128-144`) that calls
`sceKernelPowerTick(DISABLE_AUTO_SUSPEND)` every ten seconds while the lock
count is positive. b124 kept the tick on the main loop. libvita2d's
`vita2d_end_drawing` waits for vblank by default, and when the display turns off
the main loop can stall in that wait; the worker and server keep running, but
the tick stops and the console follows the sleep timer. The rendered frame is
not the holder; the operation is.

**Decision:**

1. **The adapter owns the tick thread.** `psp2_power.c` creates a 10-second
   `sceKernelCreateThread` tick thread once, with the VitaShell priority and
   stack, and it reads the atomic hold state. It is part of the app process,
   not a daemon and not a kernel component.
2. **The PS-button lock and the event setup stay.** D127 is unchanged; the
   thread and the lock are independent mechanisms.
3. **The main-loop tick remains a fallback.** If the thread cannot start, the
   existing main-loop renewal still runs. The thread is the guarantee.
4. **The worker logs each hold transition.** `power hold on`/`off` in the
   session log is the hardware evidence that the hold was active at the press.

**Consequences:** The worker model stays two threads; the adapter adds one small
tick thread, which is why D126's "no third thread" is superseded. The console
rows M67/M68/M70 settle the auto-suspend path. The b125 console run confirmed
that a manual power press is not stopped by this userland hold; D129 accepts the
console's standby and rewrites those rows.

## D129. The hardware power button stays the console's standby

**Date:** 2026-12-09
**Status:** accepted; supersedes the power-press clauses in D126 and D128 and the
old M67/M68/M70 expectations.

**Context:** b125 ran on the console (`app_start ... build=125`) with
`power hold on` and the dedicated tick thread active. A single power press still
entered standby. The PS-button lock and the auto-suspend tick are userland
controls for the system's home-button and idle paths; they do not intercept the
hardware power button. VitaShell has no other power mechanism, and the only
remaining route is a kernel-level standby hold, which this product forbids. The
user chose to leave the console's power button alone.

**Decision:**

1. **No power-button interception.** The app does not add
   `SCE_SHELL_UTIL_LOCK_TYPE_POWEROFF_MENU`, `sceKernelPowerLock`, or a plugin to
   block the hardware power button. A press is the console's normal standby; an
   operation may stop.
2. **The shared hold remains for idle auto-suspend and the PS-button path.** The
   OLED may blank on its own timer and the operation continues; the hold is
   process-scoped and releases when the last operation ends.
3. **The matrix and user-facing copy are rewritten.** M67/M68/M70 test the
   auto-suspend path with no manual press, and the page copy says the power
   button is the console's standby (D129).
4. **This is not a defect.** It is not reopened without a platform-level
   requirement and a decision that allows a kernel component.

**Consequences:** The power button no longer appears as an acceptance condition,
a bug, or a failed fix. The b125 build remains the last artifact; the next build
will carry the corrected comments. The auto-suspend rows stay PENDING until the
console pass, and the release gate is unchanged.

## D130. The editor document lives in the worker and the UI holds a bounded window

**Date:** 2026-12-09
**Status:** accepted.

**Context:** A text editor needs a document that can outlive a frame and a save
that can outlive the screen. `UiState` and the reducer allocate nothing, and a
16 MB line list cannot cross a ring or a frame. The existing preview lane already
carries a bounded record from the worker to the app.

**Decision:**

1. **One worker-owned `TextEditorJob` owns the line list, checkpoint, cursor
   facts, find state, and save state.** The reducer keeps only the cursor, rail
   focus, pan, find term/toggle, and messages.
2. **The worker publishes a fixed window through a two-slot lane.** The record
   carries the visible line slices, line numbers, match spans, the current line
   up to 6 KiB, dirty, line count, overlong, the queued-save flag, and the save
   state.
3. **The app copies the window at the frame boundary.** It never points at the
   lane from `UiState`.

**Consequences:** The preview lane's ownership rules apply unchanged; a large
document never crosses a ring, and the worker remains the only writer.

## D131. The editor is a long-lived job with its own reserve lane

**Date:** 2026-12-09
**Status:** accepted.

**Context:** The editor stays open while other work runs, so it cannot hold the
local or network lane for its lifetime. A file it edits must not be moved,
deleted, renamed, or overwritten underneath it.

**Decision:**

1. **`TextEditorJob` is a heap job in `Worker`, not a `LOCAL_JOB_*` occupant.**
   Only its open and save transfers borrow a lane.
2. **A fourth reserve lane, `RESERVE_LANE_EDITOR`, claims the target, its
   `.vtps.bkp` sibling, the transfer sidecars, and the private editor tree.**
   The claim lives until the editor's terminal state.
3. **A remote open adds a site-and-path claim.** The remote pane and the FTP
   operation path answer `PATH BUSY` for a claimed path; the server answers 450.
4. **The job, buffer, and claim live until the save terminal.** A close with a
   queued save hides the screen but does not drop the claim.

**Consequences:** The editor does not block unrelated copies or archives, and
`PATH BUSY` is the one collision answer.

## D132. The IME carries 2,048 UTF-16 units in 6 KiB command and result carriers

**Date:** 2026-12-09
**Status:** accepted.

**Context:** The site editor and password card use 256-byte carriers. A line
editor needs the system IME's full 2,048-unit limit, multiline input, and an
honest truncation result.

**Decision:**

1. **`IME_TEXT_MAX` grows to 6,145 bytes**, the UTF-8 form of 2,048 UTF-16 units
   plus a terminator. `UiCommand.text` grows to the same bound.
2. **`ImeRequest` gains `multiline`; `ImeResponse` gains the exact `len` and a
   `truncated` flag.** The adapter requests multiline only for the editor.
3. **The site editor and password card keep their 256-byte values.** The app
   passes the editor result through a transient `const char *ime_text` valid
   only during `feed`.
4. **A truncated result is refused, never written into a line.** A multiline
   result may add lines; the buffer splits LF, CRLF, and CR.

**Consequences:** Each editor command carries one string; REPLACE sends its term
through FIND first. The worker stack and heap budgets are measured in U4/U7 and
M80/M87.

## D133. `.vtps.bkp` is a reserved sidecar and the editor leaf is server-private

**Date:** 2026-12-09
**Status:** accepted.

**Context:** A console user who edits a `ur0:` config or a remote file has no
Trash and no undo. The backup must survive a failed save and must not be
readable by the anonymous server.

**Decision:**

1. **`.vtps.bkp` joins `PathSidecarKind`.** The editor creates it through the
   temp-sync-rename path before the first save of a `ur0:` file or a `tai` leaf;
   a missing original skips it; a later session replaces it with that session's
   opening bytes.
2. **The local create is denied to every other caller.** A local rename from the
   backup restores it; a rename to it is refused. The archive component check
   refuses the suffix.
3. **The server cannot read, write, delete, rename, or list the backup.** The
   private `ux0:data/vitaFTPShell/editor` leaf holds remote originals and the
   spool, is hidden from every server listing, and is denied to the server in
   every state.
4. **The server cannot rename or delete `PATH_APP_DATA_DIR` in any state**, so
   moving the parent cannot expose the leaf.

**Consequences:** `RECOVERY COPY` is the local edit refusal; the backup is
restorable by a local rename; the install staging tree keeps its own denial.

## D134. Editor saves use their own directions and stay out of the transfer metric

**Date:** 2026-12-09
**Status:** accepted.

**Context:** A save is a write, but it is not a batch transfer. Counting it in
the 95% completion metric would let an editor save move the release gate.

**Decision:**

1. **`XFER_DIR_LOCAL_SAVE` and `XFER_DIR_EDITOR` join `XferDirection`.** The dock
   draws `SAVING` and `SAVED`; the terminal writes `LOGEV_LOG`.
2. **Neither direction enters the batch counters or the 95% metric.** A local
   save runs on the editor's own claim; a remote save borrows the network lane
   only for its transfer.
3. **The dock shows `WAITING FOR NETWORK LANE` while a save waits, `SAVING`
   while it runs, and the failure reason at the terminal.** The rail stays the
   six commands.

**Consequences:** The release metric keeps its transfer-only meaning, and the
editor's status never hides the dock.

## D135. The editor is a ninth full-screen surface and either stick pans

**Date:** 2026-12-09
**Status:** accepted.

**Context:** The preview card is read-only. A line editor cannot fit in a card
body, and the controller has no free caret.

**Decision:**

1. **`UI_SCREEN_TEXT_EDITOR` and `UI_FOCUS_TEXT_EDITOR` are new.** The header
   shows the path, line position, and dirty mark; the body is a 700 px line list
   with a 212 px six-row rail; the shared dock and legend stay.
2. **The line list never wraps.** The left or right stick pans both axes, the
   left wins ties, D-pad Left/Right pans horizontally, and a 22 px pitch keeps
   sixteen visible lines.
3. **`EDIT` is one ACTIONS row immediately after PREVIEW and one
   `[□] EDIT` key on a text preview.** The row is absent on directories, the ALL
   DRIVES root, packages, and archives; it dims with `BOOT CONFIG DENIED`,
   `PROTECTED PATH`, `READ-ONLY MOUNT`, `RECOVERY COPY`, or `READ ONLY`.
4. **A tab expands to four display columns; the horizontal offset counts display
   columns.** An overlong line is visible on one line number and pans; only its
   IME edit refuses `LINE TOO LONG`.

**Consequences:** The preview remains an inspector; the editor is the only new
surface; the ACTIONS counts move by one for every file row.

## D136. Save, close, checkpoint, unconfirmed, and queued-cancel rules

**Date:** 2026-12-09
**Status:** accepted.

**Context:** A save can fail at the backup, the temp, the rename, or the final
reply. A close can race a queued save. The buffer, the file, and the backup must
stay consistent through every outcome.

**Decision:**

1. **The checkpoint is the last saved bytes.** A save streams the buffer to a
   temp, commits the target, and only then re-streams the committed bytes into
   the checkpoint. A failed save leaves the target and checkpoint byte-identical;
   REVERT restores the checkpoint.
2. **A local save re-reads the target and asks `FILE CHANGED` on a difference or
   a missing file.** OVERWRITE writes the buffer and recreates a missing file;
   CANCEL keeps the editor dirty. A remote save asks `REMOTE CHANGED` or
   `REMOTE STATUS UNKNOWN` the same way.
3. **A remote save uploads to `<name>.vtps.part` and renames.** A refused rename
   deletes the temp and reports `SERVER CANNOT REPLACE`; a lost final reply is
   `SAVE UNCONFIRMED`, keeping the editor dirty and the pre-edit backup.
4. **Dirty close offers SAVE, DISCARD, CANCEL with CANCEL first.** A close with a
   save in flight is refused `SAVE IN PROGRESS`; DISCARD never cancels a save.
   A close with a queued save keeps the job and claim until the terminal.
5. **A queued open or save cancels before its transfer starts.** `CANCEL_OPEN`
   returns to the origin; `CANCEL_SAVE` keeps the editor dirty with `SAVE
   CANCELLED`; once the transfer starts, Circle is refused `SAVE IN PROGRESS`.

**Consequences:** The editor never silently overwrites a changed file, never
claims a save that did not land, and never leaves a half-written temp as the
only copy.

## D137. A queued open or save cancels before its transfer starts

**Date:** 2026-12-09
**Status:** accepted.

**Context:** A slow or stuck network lane could trap a remote editor behind a
transfer it cannot stop. Cancelling a transfer already in flight has no safe
rollback: a half-uploaded temp or a half-renamed target is worse than waiting.

**Decision:**

1. **`CANCEL_OPEN` stops a remote open while it waits for the lane, before the
   download starts.** The origin returns and no spool, backup, or remote claim
   remains.
2. **`CANCEL_SAVE` stops a save while it waits for the lane, before `save.bin`
   is written.** The editor stays dirty with `SAVE CANCELLED`.
3. **Once the transfer starts, Circle is refused `SAVE IN PROGRESS`.** The
   in-flight save is never interrupted; the reducer checks the queued-save flag
   and the worker checks its stage on both sides of the boundary.
4. **DISCARD never cancels a save.** A close with a queued save keeps the job,
   the buffer, and the claim until the terminal.

**Consequences:** The only cancellable window is the wait, the worker is the
single judge of the boundary, and no partial remote temp is left by a cancel.

## D138. A local save refuses text mutations while its stream runs

**Date:** 2026-12-09
**Status:** accepted.

**Context:** KTD3 streams the buffer to the save temp in 64 KiB steps, and
`worker_step` drains commands before the editor pump. An edit, insert, delete,
or revert applied between two slices therefore shifts the line list under the
writer's `(line, offset)` cursor: the committed file can be torn, and the
finish path then rebuilds the checkpoint from the mutated buffer and clears
dirty. REVERT is worse, because it swaps in a fresh, often smaller line array
while the writer still holds the old index. R30 allows edits during a save and
requires them to stay dirty and out of it; a live stream cannot honor that
without a snapshot, and a torn write is the one outcome the editor exists to
prevent.

**Decision:**

1. **A save captures the edit generation when its stream starts.**
   `textbuf_generation` is read at the TE_SAVING transition (local) and at the
   `save.bin` snapshot (remote); the terminal marks that generation saved with
   `textbuf_mark_saved_at`, so an edit that lands later stays dirty.
2. **The worker refuses `EDIT`, `INSERT`, `DELETE`, `REVERT`, `REPLACE`, and
   `REPLACE ALL` with `SAVE IN PROGRESS` while the local stage is `TE_SAVING`.**
   The reducer refuses the same paths while the view is `SAVING`, so the IME
   never opens into a refused edit. Edits before the stream (the check and
   backup phases) are still accepted and captured by the generation.
3. **A remote save keeps edits allowed.** It already serializes its snapshot to
   `save.bin` at save start, so later edits are not part of that upload; the
   generation capture is what keeps them dirty.
4. **`textbuf_serialize_next` stops at the end of the line list** when a writer
   outlives a shrinking edit, instead of indexing past the array.

**Consequences:** R30's "edits stay dirty and are not part of that save" holds
for the remote path and for the local pre-stream phases; the local stream
window refuses edits instead of writing them. A future snapshot-based local
save can lift the refusal. M74-M87 stay PENDING; no console claim is made.

## D139. Release builds use a CI-only build-number namespace

**Date:** 2026-12-09
**Status:** accepted.

**Context:** `build.sh` stamps an artifact from the committed `BUILD_NUMBER` and
reuses the number when the source hash is unchanged. A clean checkout of a tag
therefore makes the release build increment the same counter the author uses
locally, so a published VPK can carry a number that also names a local build,
and two CI runs of one commit cannot be told apart. The release artifact needs
an identity that no local build can collide with and that an unchanged
`build.sh` can still produce.

**Decision:**

1. **The build job seeds the existing counter in CI only.** It writes
   `999999 + GITHUB_RUN_NUMBER` into `BUILD_NUMBER` and removes
   `.source-stamp`, then runs the unchanged `./build.sh`, which increments to
   `1000000 + GITHUB_RUN_NUMBER`. Every release build is therefore in the
   seven-digit range, and every local build stays below it.
2. **The job reads the number back and asserts the artifact.** Exactly one VPK
   must exist and its name, `vitaftpshell-v<version>-b<build>.vpk`, must carry
   the value now in `BUILD_NUMBER`.
3. **The CI number is never written back.** The committed `BUILD_NUMBER` stays
   the local identity, and `.source-stamp` stays a local file; a release run
   leaves no counter change for the next commit to inherit.
4. **An asset name collision stops publication.** If the derived name already
   exists on any release, the publish job fails closed. A recreated workflow
   restarts `GITHUB_RUN_NUMBER`, and this check is what prevents two releases
   from sharing an asset name.
5. **No override path is added to `build.sh`.** The seed is a write to the file
   the script already reads, so there is still one number path and one script.

**Consequences:** `build.sh` remains unchanged and the workflow owns the
namespace; the release page carries the exact asset, while summary documents
keep the placeholder pattern. A `build.sh` override was rejected as a second
number path that bypasses the committed counter; a committed source stamp was
rejected because it ships the author's local number and makes two CI runs of one
commit indistinguishable; commit count was rejected because it is not monotonic
across merges and restarts on a history rewrite. `docs/RELEASING.md` carries the
procedure, and `send.sh` still refuses a release asset for upload, so a hardware
session copies it by hand.

## D140. The shared vertical rhythm is one token set and a two-height band

**Date:** 2026-12-10
**Status:** accepted.

**Context:** Each screen was settled on its own, so the same band carried 43,
44, or 48 px, the list pitch was 30 px on the panes, SITES, and SITE EDITOR, and
the ACTIONS ledger still drew a 44 px two-line row. The design authority kept
the result as per-screen tables, so a new screen inherited a precedent instead
of a system. The audit behind the UI-polish plan measured every screen and the
settled emission work needs one luminance budget, not nine.

**Decision:**

1. **`src/gfx/layout.h` owns the rhythm.** `LAYOUT_BAND_STRIP_H` is 22,
   `LAYOUT_BAND_H` is 52, `LAYOUT_BAND_COMPACT_H` is 29, `LAYOUT_ROW_H` is 32,
   `LAYOUT_ACTIONS_ROW_H` is 30, `LAYOUT_INSET` is 14,
   `LAYOUT_FLOOR_CLEARANCE` is 8, and `LAYOUT_RIGHT` is 928 in a full-width
   panel.
2. **The band has two heights.** The full band is the 22 px strip, a subject or
   path line on the 36.5 baseline, and a 1 px rule; the compact band is the
   strip and the rule. The title draws at `+4`, the metric right-aligns at `+4`,
   and a null metric or subject simply omits that run.
3. **`C_RULE` (`0x30333F`) is the one rule colour.** It is visibly distinct from
   the panel fill and replaces `C_HAIR` for every rule; scrollbars, bars, and
   keycap plates keep `C_HAIR`.
4. **Every list clears its panel floor by at least 8 px.** Panes show nine
   32 px rows, SITES and SITE EDITOR six, ACTIONS ten at 30 px, and the
   TEXT EDITOR fifteen at 22 px.
5. **A value outside the 4 px scale is a named exception in `docs/DESIGN.md`.**
   The editor's 22 px pitch, the preview's 26 px pitch, the confirm's 28 px
   item pitch, and the 34 px card bar are the settled exceptions.

**Consequences:** No screen carries a literal band height, right edge, or rule
colour. The host preview and the exact-position suites read the same tokens, so
a future screen cannot quietly reintroduce a per-screen 43/48/52. The
emission pass in U11-U12 tunes against one luminance budget.

## D141. One heading role replaces the per-screen heading mapping

**Date:** 2026-12-10
**Status:** accepted; supersedes D121's per-screen heading mapping.

**Context:** D121 split the UI into two zones but left the same semantic
heading in three treatments: pane titles on PVF 18, panel titles on the stencil
at 2.0, and card headings on the stencil at 1.5. The user identified the
inconsistent headings as the main reason the surfaces read as unfinished.

**Decision:**

1. **Every pane, panel, and card-bar heading draws `TEXT_TITLE`.** That is the
   5x7 stencil at 2.0 with its settled tracking; the pane title moves off the
   reading face. The confirm title keeps `TEXT_EMPHASIS` 3.0 because it is the
   interrupt's own title, not a panel heading.
2. **The reading face keeps names, paths, values, body text, and user-typed
   names.** D121's user-typed name exception and D114's CJK box and kept-name
   gates are unchanged.
3. **A metric stays on the strip and is not repeated in the body.** The card
   bar's keycap and title keep their shell roles.

**Consequences:** A reader can name one heading language across all nine
screens. The hierarchy inside a heading now comes from colour, case, tracking,
and placement rather than a second face, and D121 remains the authority for the
two zones and the reading-face exception.

## D142. The header is a fixed two-line grid ending at the shared right edge

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The header drew three elements on three baselines: the host at
22, its port at 25.5, the connection state at 25.5, and the server block at 45.5,
all right-aligned at 942. A long host, the port, and the state could crowd one
another, and the right edge did not match any panel.

**Decision:**

1. **Line one is one address.** The host draws on PVF 18 and its `:port` on the
   stencil at 1.5 sharing the 25.5 baseline; the address ends at
   `LAYOUT_RIGHT` (928).
2. **Line two is the state and the server block.** `CONNECTED` or
   `NOT CONNECTED` draws beside `SERVER`, the server word, and the client count
   on the 46 baseline, all stencil 1.5 and all laid out inward from 928.
3. **Both lines are measured inward and never overlap.** A fitted host ends in
   `..` before the port. With no site selected, line one is empty and line two
   carries the state alone.
4. **The TEXT EDITOR uses the same grid without the site address.** Its path
   takes line one and `LINE n OF m` takes line two; `UNSAVED` and
   `SESSION LOST` end on 928.

**Consequences:** The header reads as two lines at every host length and shares
the panels' right edge. The screen name and wordmark stay fixed chrome.

## D143. The floating card bar is a filled strip with a leading accent edge

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The floating shell drew a 32 px plain `C_HAIR` title bar. The card
title was legible but the bar did not read as a heading block, and the shell's
body started one pixel below a hairline that did not share the shared rule
colour.

**Decision:**

1. **The title bar grows to `LAYOUT_CARD_TITLE_H` 34 px.** The bar fills inside
   the outline with `C_HAIR`, stops at the 14 px chamfer, and carries a 4 px
   `C_YELLOW` leading accent edge.
2. **The title keeps its baseline at frame `y+24`.** `PREVIEW` and `PASSWORD`
   draw `TEXT_TITLE` 2.0; a confirm draws `TEXT_EMPHASIS` 3.0; all are yellow.
3. **The hairline becomes `C_RULE` at frame `y+34`.** The body starts at frame
   `y+35`, one pixel below it, and the right keycap stays at `y+7`.
4. **The shell keeps its hard 6 px shadow.** The bar change does not soften or
   move it.

**Consequences:** The card bar reads as one heading block and the card's body
height moves with the same constant (`LAYOUT_CARD_BODY_TOP`). The preview and
password cards shrink by two body pixels; the confirm's growth is D144.

## D144. The CONFIRM card grows to 320 px and keeps its option row inside the body

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The confirm's 300 px card put the 40 px option row and its 4 px
focus ring 6 px outside the body after the title bar and insets were applied;
the 3.0 warning also crowded the options. The render audit caught it as a
visible defect, not a theoretical one.

**Decision:**

1. **The safe area is `{180, 112, 600, 320}`.** The frame is
   `{188, 120, 584, 304}` and the body is `{202, 155, 556, 255}`.
2. **The item viewport keeps five rows at a 28 px pitch.** The first row is at
   body `+24`; the count is at `+166` and the warning at `+178`.
3. **The option row sits at body `+209`, 40 px high.** Its 4 px focus ring stays
   inside the body, and the warning's last glyph row clears the option row by at
   least 12 px.
4. **The context occupies at most two lines** and the item list still scrolls
   without moving the count, warning, or options.

**Consequences:** Every confirm, including the text editor's find, replace, and
close cards, keeps its options and focus ring inside the card. The host
body-containment assertion fails on the pre-change row and passes here.

## D145. The ACTIONS ledger is sorted by operation class and drawn as one-line rows

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The ledger was a 44 px two-line row with seven visible, and its
order had grown by appending rows. A folder selection and a text-file selection
no longer read as the same operation language.

**Decision:**

1. **Rows follow R22:** transfer out (COPY, MOVE, UPLOAD or DOWNLOAD), create
   (NEW FOLDER, RENAME, COMPRESS TO ZIP), package (INSTALL, INSTALL ALL),
   inspect (PREVIEW, EDIT, EXTRACT), destructive (DELETE), session (REFRESH,
   DISCONNECT), and view (SWITCH TO LOCAL or SWITCH TO REMOTE). EDIT stays
   immediately after PREVIEW.
2. **An armed clipboard keeps its head:** PASTE, COPY, MOVE, CLEAR, then the
   pane's remaining tail. Arming still replaces the set silently (D112).
3. **One line per row at `LAYOUT_ACTIONS_ROW_H` 30 px.** The label is left at
   50 on the `y+22` baseline and the description or disabled reason is
   right-aligned at 556 on the same baseline, fitted with `..`.
4. **Ten rows are visible.** The left-local text-file ledger is eleven rows at
   rest (COPY, MOVE, UPLOAD, NEW FOLDER, RENAME, COMPRESS TO ZIP, INSTALL,
   PREVIEW, EDIT, EXTRACT, DELETE), the right-local twelve, and the remote
   twelve; armed, they are thirteen, fourteen, and thirteen. A folder selection
   drops EDIT; a multi-VPK selection adds INSTALL ALL after INSTALL.
5. **`UI_ACTIONS_VISIBLE` stays the one drawn-and-scrolled value.** The window
   scrolls in place by whole rows and shows a 2 px indicator when the set
   overflows.

**Consequences:** Ten rows fit, a folder selection ends with DELETE visible, and
a text-file selection puts EDIT after PREVIEW and DELETE one step below the
fold. The target panel's consequence wraps at a space and its note follows on
the same 18 px stride.

## D146. The two hero cards join the panel band

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The selected-site card and the site-editor preview carried their
own headings and spacing, including a `SELECTED SITE` label above the site name.
They read as a separate card language beside the panel bands.

**Decision:**

1. **Both hero cards draw the compact band and keep the 28 px chamfer as the
   only hero marker.** The strip, the closing `C_RULE`, and the 14 px body inset
   match every panel.
2. **The redundant `SELECTED SITE` label is removed.** The site name is the
   card's subject, and the `SITE PREVIEW` title stays on the editor card.
3. **The content block is inset 8 px from the band body and balances against the
   card's bottom inset.** The name and host read on PVF 18; the login and
   password values keep their stencil roles.
4. **The table and field panels below take the same compact band and the shared
   32 px row pitch.** Six rows clear the floor by 9 px.

**Consequences:** The two hero cards read as the first panels of their screens
rather than as a second card system. The 28 px chamfer is the one deliberate
distinction.

## D147. The dock's local badge drops its filename when both lanes run

**Date:** 2026-12-10
**Status:** accepted.

**Context:** R21 said the third line should never carry more than three runs,
assuming the byte count and percentage merge into one run. The shipped two-lane
badge actually drew five runs: bytes, percentage, rate, `LOCAL n/m`, and the
local filename. The network lane already owns the subject and its filename, so
the local filename was the redundant run.

**Decision:**

1. **With both lanes active, the local badge reads `LOCAL n/m` only.** It is
   right-aligned on line three in the 1.5 stencil.
2. **Line three carries four runs:** bytes, percentage, rate, and `LOCAL n/m`.
   The local filename is not drawn.
3. **A solo local lane still takes the full dock.** Its own word, bar, bytes,
   name, and terminal are unchanged; the badge is a two-lane rule only.

**Consequences:** The five-run line is gone and the badge no longer competes
with the network subject. R21's "three runs" is corrected to the settled four,
because the byte count and percentage do not merge on the shipped dock.

## D148. The TEXT EDITOR joins the pass as the ninth screen

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The text editor merged to `main` before the UI-polish pass. It
already owned a 700 px line list, a 212 px command rail, a 22 px line pitch, and
its own header, so leaving it out would have shipped eight screens on the shared
rhythm and one screen on a private one.

**Decision:**

1. **The line list draws no band.** The screen header above it is its heading;
   rows start at the region top (76), keep the 22 px pitch, and drop from sixteen
   visible lines to fifteen so the last row clears the 428 floor by 22 px.
2. **The command rail takes the compact band.** `COMMANDS` draws at 744, 80,
   the `C_RULE` closes at 104, and the six 30 px rows start at 105 on the 744
   left edge.
3. **The header uses the shared two-line grid.** The path and `UNSAVED` draw on
   line one; `LINE n OF m` and `SESSION LOST` draw on line two; the right facts
   end at 928.
4. **Every editor legend key draws a keycap plate,** including `L/R` and
   `STICK`; the labels stay `MATCH`/`PAGE` and `PAN`. The FIND, REPLACE, and
   dirty-close cards inherit D143-D144 unchanged.
5. **The 22 px line pitch, the 212 px rail, and the editing interaction stay
   pinned.** `UI_TEXTEDITOR_LINES` and the two-slot window move together to
   fifteen.

**Consequences:** The editor is the ninth screen of the pass, not an exception.
Its interaction, document ownership, reserve lane, and save rules are unchanged;
only the visible window and the chrome move.

## D149. Emission is one mask layer with a 0.18 coverage bound

**Date:** 2026-12-10
**Status:** accepted.

**Context:** The wordmark and the active pane had each approximated light with
offset copies of the shape they lit, so the falloff depended on how many copies
a site could afford and left visible steps. R36-R38 ask for one tinted mask
drawn as a scaled quad, a falloff that reaches zero at its edge, and one
luminance bound for every site.

**Decision:**

1. **Two generated masks own every falloff (KTD9).** A 64x64 radial mask whose
   alpha is `(1 - r)^2` and an 8x64 vertical ramp whose alpha is `1 - t`, both
   white with alpha, both linearly filtered, both created once in `draw_init`
   and freed in `draw_shutdown`.
2. **Two primitives cover the sites (KTD10).** `draw_glow(x, y, w, h, color,
   alpha)` and `draw_fade(x, y, w, h, color, alpha_top, alpha_bottom)` each draw
   one tinted scaled quad under additive blending; a site that needs a different
   shape is a design change, not a new primitive.
3. **The peak additive coverage stays at or below 0.18 (R37).** The wordmark
   glow and the pane bloom draw at 0.12, with headroom for one evidence-based
   move; a mask's alpha reaches zero at the quad's edge, so no glow shows a
   rectangle boundary.
4. **A missing mask degrades (R38).** `draw_glow` draws nothing and `draw_fade`
   falls back to the mean flat wash; neither crashes, and no frame allocates a
   texture.
5. **The host preview samples the same masks (R39).** The shim draws textures
   bilinearly and honours the tint, so the falloff judged at 2x on the Mac is
   the falloff the console draws.

**Consequences:** Every emission value lives in one layer with one budget. A
future glow cannot reintroduce a stack of offset copies without contradicting
R36, and both masks are released at shutdown. A missing mask costs the site its
light, not the frame.

## D150. Three sites draw with masks and the hard-offset copies are deleted

**Date:** 2026-12-10
**Status:** accepted.

**Context:** U11 replaced the three existing approximations. The wordmark drew
four additive offset copies; the active pane drew two `pane_outline` passes at
-2 and -1 in addition to its stroke; the band strip drew a flat 4 % white wash.
The TEXT EDITOR's focused panel had no focus light. KTD12 says three sites and
one reuse, and the definition of done says the copies are deleted, not disabled.

**Decision:**

1. **The wordmark draws one glow.** A single radial `C_YELLOW` glow at 0.12
   pads the 284 x 28 stencil by 20 px on every side, ahead of the two chromatic
   runs at ±2 and the solid `C_YELLOW` run. The four additive copies are gone.
2. **The active pane draws one 12 px bloom.** The two offset outline passes are
   deleted; a `draw_fade` spans the pane width, sits directly above the pane's
   top edge, and runs from 0 at its top to 0.12 at its base. The pane keeps its
   single 45 % cyan stroke and its focused `C_YELLOW` stroke.
3. **The band strip draws one vertical fade.** It replaces the flat wash at
   0.06 at the strip top to 0.02 at its bottom, keeping the retired 4 % mean,
   and stays inset from the panel's chamfer.
4. **The editor reuses the pane fade above its focused panel only.** The 700 px
   line list or the 212 px command rail draws one `C_CYAN` fade at 0.12; the
   unfocused panel draws none.
5. **Every mask draws beneath the text it lights, and nothing else changes.**
   No row, panel, dock, card, preview, or confirm surface joins the pass, and
   the card shadow keeps its hard offset (R40, R41).

**Consequences:** The three sites now share one falloff and one draw order, and
the deleted copies cannot be re-enabled by a flag. The active pane's bloom is
the gap between the header and the pane tops, so light cannot cross the header.
The strip keeps its old mean tint while reading as light rather than a wash.

## D151. MSAA and a vector drawing library are declined

**Date:** 2026-12-10
**Status:** accepted.

**Context:** Two routes could also have softened the emission sites: multisample
anti-aliasing, or a vector drawing library that tessellates each shape with a
gradient. Each was considered before the mask layer and declined, and the
reason is recorded so the question is not reopened from memory.

**Decision:**

1. **MSAA is not adopted.** The shipped diagonals are the panel and pane
   chamfers, one cursor triangle, and one diamond. Every other edge is
   axis-aligned, which MSAA does not change, so the cost is paid for almost no
   visible result. If diagonals become a problem, they get their own evidence
   and decision.
2. **A vector drawing library is not added.** It would add a dependency and a
   build and notice surface for the sake of a falloff the two generated masks
   already provide, and per-shape tessellation is the geometry route R36
   rejects.
3. **The mask route stays the only emission mechanism.** Reopening either
   route requires a new decision with evidence the mask layer lacks.

**Consequences:** The dependency set and the third-party notices do not move,
and no frame pays for multisampling. A reviewer sees the arithmetic instead of
reconstructing it.

## D152. The TEXT EDITOR enters the emission pass and keeps its four local values

**Date:** 2026-12-10
**Status:** accepted.

**Context:** D135 makes the editor a ninth full-screen surface and D148 gives it
the shared pass. U11 extends the active-pane fade to the focused editor panel,
so the screen is named in the emission record rather than left as an implicit
exception.

**Decision:**

1. **The editor is included in the emission pass.** Focus draws one `C_CYAN`
   fade at 0.12 above the focused panel only: the 700 px line list when the
   document is focused, the 212 px command rail when the rail is focused.
2. **The rail keeps its compact band.** `COMMANDS` sits at 744, 80, the
   `C_RULE` closes at 104, and the six 30 px rows start at 105.
3. **The header keeps the shared two-line grid.** The path and `UNSAVED` draw on
   line one, `LINE n OF m` and `SESSION LOST` on line two, and the right facts
   end at 928.
4. **The line list keeps fifteen 22 px lines and draws no band.** The screen
   header is its heading; rows start at the region top at 76 and clear the 428
   floor by 22 px.
5. **The editor's interaction is untouched.** The 22 px pitch, the 212 px rail,
   the document ownership, the reserve lane, and the save rules stay as
   D130-D138 settled them.

**Consequences:** The ninth screen reads as lit by the same layer as the
workspace without gaining a fourth primitive. The four local values are the
emission pass's editor footprint; the rest of the screen is unchanged.

## D153. The EDIT row stays in the inspect class, immediately after PREVIEW

**Date:** 2026-12-10
**Status:** accepted.

**Context:** R22 sorts the ledger by operation class and R25 counts ten visible
rows. Adding EDIT to a text-file selection changes whether DELETE stays visible,
so its position is not incidental.

**Decision:**

1. **EDIT is an inspect row.** It draws immediately after PREVIEW and before
   EXTRACT and DELETE, in the class R22 defines.
2. **EDIT appears only for a text file.** It is absent, not dimmed, on a folder,
   `..`, a volume row, the ALL DRIVES root, a package, or an archive. A text
   file that cannot be opened stays drawn and carries its reason: `READING`,
   `UNSAFE NAME`, `PATH TOO LONG`, or the path refusal.
3. **With ten rows visible, EDIT is row nine.** PREVIEW is row eight, EXTRACT is
   row ten, and DELETE is row eleven, one step below the fold, so a text-file
   selection reaches EDIT without scrolling.
4. **The armed clipboard still takes the head.** PASTE, COPY, MOVE, and CLEAR
   precede the tail, so the same order holds behind them (D145).

**Consequences:** The inspect class reads PREVIEW, EDIT, EXTRACT on every text
file, and the ten-row window keeps EDIT reachable while DELETE scrolls into
view by one step.

## D154. M24's `imc0:` leg is N/A on the PCH-1000 for the v1 exit

**Date:** 2026-12-10
**Status:** accepted; supersedes D95's every-row rule for M24's `imc0:` leg.

**Context:** D95 requires every matrix row PASS before `verified`. M24 covers
every mounted volume and includes `imc0:`, the internal memory card, which the
PCH-1000 does not have. The D125 model-gated table already says `imc0:` is
PCH-2000-only. The b135 console pass ran on a PCH-1000: every mount that model
exposes passed, and `imc0:` was correctly absent. Requiring a PCH-2000 run would
hold the v1 exit on hardware the project does not have, while the model-gated
rule is exactly what the row exists to prove.

**Decision:**

1. **M24 is PASS on the PCH-1000 when every mount the model exposes passes and
   `imc0:` is absent as a model-gated row.** The `imc0:` leg is N/A, not a
   failure or a skipped row.
2. **The PCH-2000 `imc0:` observation stays future hardware.** It is recorded
   as a model-specific follow-up, not a v1 gate.
3. **Every other D95 row still needs PASS.** This decision narrows the
   every-row rule for one model-gated leg only; it does not relax any other row.

**Consequences:** the b135 PCH-1000 pass satisfies D95 for v1; the matrix is 87
PASS with M24's `imc0:` leg N/A. A PCH-2000 run can add the `imc0:` observation
later without changing the v1 status. The status blocks and `docs/RELEASING.md`
carry the scoped claim.

## D155. The console's additive blend ignores mask alpha; the fix uses alpha-blended masks

**Date:** 2026-12-10
**Status:** accepted; implemented and verified in b136. M88 passed on a
PCH-1000 on 2026-12-10.

**Context:** The UI polish emission (D149-D153) draws the wordmark glow, pane
bloom, and band strips with `draw_glow`/`draw_fade` over alpha masks. On the
console the strips are solid white bars, the wordmark a yellow rectangle, and
the blooms solid bars, while the host previews show the intended falloff. The
upstream `libvita2d` `blend_info_add` sets every source and destination factor
to `ONE`, so the tint's full RGB is added and both the tint alpha and the
texture alpha are discarded. The host shim multiplies additive by source alpha,
so the preview and the host tests agreed with each other and not with the
hardware. The evidence class is vendor source plus the seven b135 console
photos in `logs/ui-bugs/`, not console instrumentation.

**Decision:**

1. **The emission uses normal alpha blending with the mask's alpha, not the
   additive path.** The wordmark glow, pane bloom, band strips, and editor focus
   draw through the alpha-blended mask quads; the additive mechanism is retired.
2. **The host shim models the console's blend exactly.** Its additive path is
   `ONE/ONE` for textures and rectangles, and the trace records the blend so a
   host test cannot pass a mechanism the console cannot draw.
3. **A tint-alpha fallback is allowed if the fix-build probe shows the console
   discards the texture alpha.** The fallback needs a second build and flash and
   is recorded with the first.
4. **The b135 M9 PASS covers the old pixels.** The fix-build console photos and
   the blend trace are the evidence for the corrected emission; the functional
   matrix stays verified.

**Consequences:** U1 through U7 and the host half of U8 restore the design the
host renders show. The fix build is `vitaftpshell-v01.00-b136.vpk` (1,675,920
bytes, SHA-256
`9222ce1d73ec08f43793bcc0fb2f9f5603ee689c123321a90d60090fc75f75aa`); its
console row M88 passed on a PCH-1000 on 2026-12-10, so the corrected emission is
the console evidence. The release session's v0.1.0 tag is unaffected. D149
points 2 and 5 are superseded as the mechanism and host-parity claim; the rest
of D140-D153 stands.

## D156. Marks clear at the batch terminal and a paste consumes its clipboard set

**Date:** 2026-12-10
**Status:** accepted; supersedes D18's persist-after-batch rule and D109's
COPY-survives-paste rule. Implemented and host-tested; the console rows are
PENDING for the handoff build.

**Context:** D18 kept marks after a completed batch so that repeating the job
was one Cross away. In use the leftovers read as a fresh selection: a copy,
delete, install, extraction, or compression finishes and the still-armed marks
make the next Cross repeat a job the user thought was done. The clipboard had
the same shape: D109 kept a COPY set armed after its paste, so a second paste
duplicated the same files, and the user had to reason about which clip was
still live. The eleven-item UX pass settled both: one job leaves no state
behind.

**Decision:**

1. **Marks clear at every terminal of a batch that used them, in both panes.**
   The four terminals are done, partial, cancelled, and failed. A single-row
   operation is not a batch and changes nothing.
2. **The reducer records an operation id.** `UiState` stores the mark-consuming
   operation's batch id only when the emitted command's sources came from the
   marked set. A cursor-row operation, a plain download, and a plain upload
   never set one.
3. **The terminals are the two lane shapes.** The local batch lane ends at
   `UI_EVT_BATCH_DONE`. The network, install, and compress lanes end at the
   last per-item `UI_EVT_TRANSFER_DONE`, `UI_EVT_TRANSFER_CANCELLED`, or
   `UI_EVT_TRANSFER_FAILED` whose `item_index == item_total`. Extraction reads
   the cursor archive even while marks are armed, so it records no operation
   id and its terminal leaves the marks alone (R3).
4. **A terminal clears marks only when its operation id matches the recorded
   batch id.** Another lane's terminal leaves the marks alone, so a local job
   finishing beside a download does not clear a set armed for the next local
   job.
5. **The clipboard carries a generation.** Every COPY, MOVE, and CLEAR
   increments it; a paste captures the generation at the emit. The paste
   terminal clears the clipboard only when the captured generation still
   matches, so a COPY armed while the paste runs stays armed.
6. **A paste consumes the set it started with, regardless of outcome.** A COPY
   set no longer survives its paste (supersedes D109), and a remote set pasted
   as a download is consumed at the download terminal. One job, one clip.
7. **The R3 single-row exception is explicit.** An operation that never used
   marks leaves marks and the clipboard untouched, and Cross after a clear acts
   on the cursor row.

**Consequences:** D18's persist clause and D109's COPY-survives-paste clause are
superseded; the rest of both entries stands. D106-D108, D110, D111, and D112
keep their origin tagging, freeze, session-owned clip, armed order, and silent
replace rules. Repeating a job now means re-marking, which is the visible
action the leftovers used to hide. The reducer owns the only writer for both
clears, so a second clear path is a design bug. The host cases cover the local
batch, each per-item lane, the cancelled paste, the newer COPY during a paste,
and the single-row exception; the console rows are PENDING.

## D157. L1/R1 are absolute, the d-pad enters and leaves folders, and each pane remembers eight folder cursors

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** L/R toggled the active pane between the two slots, so the same key
changed meaning with the state: L could select the remote pane when the user
meant the left one, and the preview card handled the pair differently from the
workspace. The cursor was one remembered name per pane, so leaving a folder and
coming back lost the row, and the parent pane did not return to the folder the
user had just left.

**Decision:**

1. **L1 selects the left local pane; R1 selects the right slot's current view.**
   The rule is absolute in every handler, including the preview card. A repeat
   of the already-active key is a no-op and emits no command, so a held key
   cannot rebind or cancel a preview fetch.
2. **The d-pad changes folders.** Left goes to the parent (the Circle path);
   Right opens the selected folder. Right on a file does nothing. Up/Down and
   the stick keep their selection role, and Down from the last row still enters
   an active dock.
3. **Each pane carries eight `{path, name}` cursor entries in LRU order.** The
   table replaces `cursor_valid`/`cursor_name`. On a listing end and on folder
   exit the current row's name is stored for the old path; on entry the name is
   restored when that row exists, otherwise the cursor starts at the top.
4. **A same-folder reload routes through the table,** so a refresh keeps the
   row the user was on.
5. **The memory is session-scoped.** It holds at most eight folders per pane,
   evicting the least recently used, and it is never persisted. It clears on
   session loss, on a volume-root change, and on a view switch, so a reconnect
   or a local/remote switch starts at the top rather than restoring a row from
   another context.

**Consequences:** A folder round trip restores the row whether the user entered
by Cross or by d-pad, and leaving puts the parent cursor on the folder row. The
ninth folder evicts the first. Both panes use the same table, so the right local
view behaves like the left. The render tests cover the absolute keys, the
preview-card no-op, the file-row Right no-op, the eight-entry eviction, and the
session-loss clear; the console rows are PENDING.

## D158. The list stick moves one row per tilt, accelerates, and clamps

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** The workspace and site-book stick stepped one to five rows by
deflection and wrapped with the list. A full tilt jumped five rows, the wrap
passed the user's place, and holding the stick did not speed up, so a long
folder was either too slow or uncontrollable. The preview card's body scroll
and the editor's pan genuinely want magnitude, so one rule could not serve all
three.

**Decision:**

1. **The workspace and site-book list paths move one row per tilt or repeat.**
   Deflection magnitude no longer scales the step there.
2. **A held tilt accelerates.** The repeat interval starts at 140 ms and drops
   to 50 ms after 600 ms held, and it restarts at 140 ms on release or a
   direction change.
3. **The list stick clamps at both ends and never wraps.** The reducer calls
   the selection move with `wrap = 0` for stick events. The d-pad keeps
   `wrap = 1`, and Down on the last row still enters an active dock before any
   wrap would matter.
4. **The preview card and the editor keep their magnitude.** The card's stick
   is a pure body scroll and moves no selection; the editor's pan keeps its
   multi-unit deflection step (D135).

**Consequences:** A long folder is one row per nudge and a held stick is a
controlled fast scroll that stops at the ends, while the d-pad remains the
wrapping control. The input and reducer tests cover the one-row step, the
acceleration after 600 ms, the clamp, the d-pad wrap, the site book, the editor
pan, and the card scroll; the console rows are PENDING.

## D159. The preview band is one line with the path, size, and a red CLOSE

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** The preview card drew the pane and the folder on two lines with a
`ROW n OF m` counter and a separate subject row. The pane word sat apart from
the thing it described, the counter took space without answering a question
the user asked, and the two-line band cost the body a text line. The Circle
keycap and `CLOSE` read like every other card action even though closing is the
card's only exit.

**Decision:**

1. **The band is one line: `LOCAL: <full path>` or `REMOTE: <full path>`.**
   The right local view reads `LOCAL`, not a right-hand variant. The label is
   white stencil; the path is dim PVF.
2. **A long path keeps its tail and gains a leading `..`,** so the label, the
   parent segment, and the leaf stay visible. The fit is a leading fit, the
   mirror of the existing trailing fit.
3. **The row's size and type sit at the right edge,** `--` when unknown. They
   are the same values the pane row shows.
4. **Inside an archive the band names the archive path and the entry's size and
   type,** and the breadcrumb on the body's first line carries the entry name.
5. **The subject row and `ROW n OF m` are removed.** `PREVIEW_BAND_H` and the
   worker's text window follow the shorter band, so the body keeps its nine
   26 px text lines (eight with the truncated footer).
6. **Only `CLOSE` draws red.** The Circle keycap stays in the title bar and no
   other label takes the red role.

**Consequences:** The pane prefix, path, and size read as one statement, the
card gains no new surface, and the body keeps the line the counter cost. The
archive binding is distinguishable from a plain file by the crumb and the
entry size, not by a second band row. The render tests cover the long-path fit,
the label and dim colours, the right-edge size, the archive binding, the red
CLOSE, the absent counter, and the right local view; the console rows are
PENDING.

## D160. The editor's own commit is exempt from its target hold, and the server commits through an aside

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** Saving a file through the app's own FTP server failed at the
commit rename: the editor holds its target path in the reservation table for the
whole job, and the server's tree-write check saw that same hold and answered
`450 Path busy`. The path rule was not the gate. Even with the gate fixed, the
server's `RNTO` called the platform rename directly, and the adapter reports
replace-on-exists as unknown (D48), so the local commit's aside fallback was
needed on the server side too. Separately, a symlink row carried the listing
size, which is the link target's text length, so the preview preflight refused a
real file as `FILE LARGER THAN CONFIRMED`.

**Decision:**

1. **The editor's own commit is exempt from its target hold.** The commit may
   replace the target the job itself reserved; every other writer's hold still
   refuses the rename.
2. **The `.vftp.part` source denial stays.** A rename whose source is a
   transfer temp is still refused, so the exemption opens the commit and
   nothing else.
3. **The server uses the `.vtps.old` aside fallback when replace-on-exists is
   unknown.** `RNTO` renames the target to the aside, renames the temp to the
   target, then removes the aside; a target that cannot be replaced reports
   `SERVER CANNOT REPLACE` with no direct-overwrite fallback.
4. **A symlink listing row carries unknown size.** An unclassified
   `LISTING_OTHER` row sets `size_known = 0`, so the preview preflight's `SIZE`
   resolves the link target and the oversize check compares the real size.

**Consequences:** A remote edit saves on the app's own server with `SAVED`, and
a symlink preview opens or confirms its real size instead of failing. The
original stays intact until the swap, so a failed commit leaves the old bytes.
No direct overwrite is introduced. The integration, server, listing, and path
tests cover the editor save, the aside swap, the part-source denial, and the
symlink size; the console rows are PENDING.

## D161. NEW TEXT FILE opens an untitled editor and creates the file only on a successful save

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** The editor could open an existing file but not start a new one, so
a user who wanted to write notes on the console had to create the file another
way or leave the app. Creating the file when the editor opened would be worse:
backing out of an untouched buffer would leave an empty file the user never
asked for, and a failed save would leave a zero-byte target.

**Decision:**

1. **`NEW TEXT FILE` is one ACTIONS row, immediately after `NEW FOLDER`, in
   both pane orders.** It follows the same state gating as `NEW FOLDER`: dim
   `READING` while loading, absent at the ALL DRIVES root, dim
   `READ-ONLY MOUNT`, `NOT CONNECTED`, or `READ ONLY` by state.
2. **The row opens the editor on an empty untitled buffer.** The header reads
   `UNTITLED`, and nothing is written and no path is claimed.
3. **The name is asked on save.** Save, or Back with edits followed by `SAVE`,
   opens the name prompt. The worker normalizes the name, appends `.txt` unless
   the name already ends in `.txt`, checks the write rule, and confirms an
   existing name before replacing it.
4. **The atomic save creates the file.** The temp-plus-rename path runs with the
   staleness check skipped for the new file, so the target appears only when the
   save completes.
5. **Failures keep the work.** A failed first save returns to the untitled
   buffer with the name kept and the reason shown; Back on an untouched buffer
   creates nothing and closes.
6. **A success keeps the editor open on the new path,** except a save that
   came from Back with edits, which closes after writing.

**Consequences:** No file exists until a save succeeds, so an abandoned or
failed first save leaves no empty artifact. The name rule is visible and
repeatable (`notes` and `notes.txt` both land on `notes.txt`; `notes.md` lands
on `notes.md.txt`). The reducer and integration tests cover the row order and
gating, the untitled open, the name normalization, the existing-name confirm,
the failed save, and both close paths; the console rows are PENDING.

## D162. Read-only is per folder, learned lazily, and gates each row by its own bit

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** A read-only remote folder was discovered only when a write failed,
and the ledger dimmed six rows with one blanket `READ ONLY`. The band had no
read-only value, users learned the folder's policy by losing a transfer
attempt, and a folder that allowed a new folder but refused file writes could
not say so before the attempt. MLSD `perm` facts are rarely advertised, and a
connect-time probe would write on connect, which is worse than a lazy one.

**Decision:**

1. **Read-only is a per-folder verdict.** Write, create, delete, and mkdir are
   four separate observed bits; there is no server-level or session-level
   read-only flag.
2. **The probe is lazy and two-part.** When ACTIONS opens on a remote folder
   with unknown permissions, the reducer emits `UI_CMD_PROBE_WRITE`; the worker
   tries `MKD`/`RMD` and `STOR`/`DELE` on `.vtps.probe` and sets only the bits
   it observed. A transport error or a probe it cannot remove leaves the
   permissions unknown and reports the leftover; a failed removal is reported
   and retried.
3. **A first refused write stamps only a permission-class refusal.** On a
   folder whose facts are already known, a 550-class refusal clears the
   relevant bit; an unknown folder stays unknown until the next probe. A 552
   or 553 leaves the folder unknown, because those are storage or name
   refusals, not policy.
4. **Only observed bits gate rows.** Upload, paste, EDIT, and NEW TEXT FILE need
   write/create; new folder needs mkdir; rename needs write; delete needs
   delete. An unknown bit leaves its rows enabled.
5. **The badge draws only when all four bits are absent.** `READ ONLY` in red
   occupies the remote band's value slot; it never replaces, hides, or shortens
   the folder name, and its width is reserved from the path.
6. **The verdict refreshes.** The open ACTIONS ledger re-prepares when
   `UI_EVT_REMOTE_PERM` arrives, the editor save refuses early, a successful
   write clears a probed verdict, and a refresh or reconnect re-probes.

**Consequences:** A user sees `READ ONLY` before a write, a folder that allows
mkdir keeps just new folder live, and an unknown folder shows no badge and no
false refusal. The probe leaves either its own removal or a reported leftover;
it never leaves a silent file. The app's own server does not advertise `perm`
facts, so its own mounts stay unbadged; their writability is the probe's
answer. The reducer, render, and integration tests cover the observed bits, the
unknown and leftover cases, the re-prepare, the stamped refusal, and the early
editor refusal; the console rows are PENDING.

## D163. A server bind failure is a red error line with the port row focused

**Date:** 2026-12-10
**Status:** accepted; implemented and host-tested. The console rows are
PENDING for the handoff build.

**Context:** `DESIGN.md` already drew the bind-failure state, but the
implementation reported the failure as a transient dock status with START still
focused. The thing to fix is the port, so the cursor has to land on the port row
and the error has to stay on the screen's own line.

**Decision:**

1. **The server state event carries the failure and the focus choice.** The
   worker sends the error in the event detail and a port-focus flag beside it;
   the app copies the detail into the reducer's text.
2. **A bind failure writes the red error line and focuses the port row.** The
   state stays OFF, the start slab remains available, and the header reads
   `SERVER OFF`.
3. **A no-network failure writes the same line and keeps START focused,** since
   the port is not the thing to change.
4. **A successful start or a port change clears the error.** A failed retry
   replaces it.

**Consequences:** The user is taken to the control that fixes the failure, and
the error survives until it is resolved instead of scrolling away with the
dock. The reducer and integration tests cover the bind failure, the no-network
case, the successful retry, and the port change; the console rows are PENDING.

## D164. ZIP creation never asks for a password

**Date:** 2026-12-10
**Status:** accepted; supersedes D123 point 1 and the archive plan's creation
password step. D123 points 2-4 (the ZipCrypto read prompt and the AES refusal)
stand. Implemented and host-tested; the console rows are PENDING for the
handoff build.

**Context:** D123 point 1 kept a creation card with NO PASSWORD and SET
PASSWORD, where SET could only answer `ENCRYPTION UNAVAILABLE` on the current
VitaSDK libarchive. The card asked a question with one usable answer, added a
confirmation step before every creation, and left a dead branch in the worker's
stage machine.

**Decision:**

1. **The creation password question is removed.** `COMPRESS` goes from the
   target or overwrite answer straight to the writer's preflight; no password
   stage, prompt helper, `SET PASSWORD` choice, or creation password card
   remains.
2. **Creation is unprotected by design on this build.** The console never sets
   a passphrase, and `SET PASSWORD` no longer exists to refuse.
3. **The host-only `CreateJob.passphrase` hook stays for tests.** It is
   unreachable from the console and keeps the AES writer path covered for a
   future SDK rebuild.
4. **The read and extract prompt is untouched.** An encrypted archive still
   asks through the one-field ZipCrypto prompt (D123), and an AES entry this
   build cannot decrypt still ends with `ENCRYPTION UNAVAILABLE` or
   `ENCRYPTED - UNSUPPORTED`.

**Consequences:** Creation is one prompt shorter and the stage machine has no
dead terminal. D122's all-or-nothing creation rule, the existing-target
CANCEL/REPLACE/KEEP BOTH question, and the aside commit carry forward. The
integration and reducer tests cover a direct creation, the existing-target
question, and the absent SET choice; the console rows are PENDING.

## D165. The editor commit is an exact recorded pair, and the probe pre-checks its name

**Date:** 2026-12-10
**Status:** accepted; supersedes D160 points 1 and 3, refines D162 point 2, and
replaces D163's boolean port-focus field. Implemented and host-tested; the
console rows are PENDING for the handoff build.

**Context:** The code review found that D160's commit exemption was inferred
from the two filenames, so any second client could borrow it with a crafted
`.vtps.part` source, and the aside fallback applied to every `RNTO`, so an
ordinary rename onto a directory could displace that directory and answer
`250`. The probe joined `.vtps.probe` and wrote immediately, so a leftover name
was adopted, overwritten, and deleted. The client's `reply_code` carried the
last 55x into a later transport failure, the new-file save treated an
unanswerable existence check as "free", and a permission refresh rebuilt the
open ledger and reset the cursor. The bind state also reused `ok` for port
focus, so a no-network retry could not move focus back to START.

**Decision:**

1. **The commit exemption is the worker's exact canonical pair.** The worker
   calls `ftp_server_set_editor_commit(from, to)` immediately before its
   `RNTO`; the server consumes the record one-shot and exempts only that pair.
   A missing or different record keeps the 450 hold. The `.vftp.part` source
   denial stays.
2. **The `.vtps.old` aside is editor-commit-only.** A plain `RNTO` keeps the
   plain answer. The aside refuses a directory target, restores the original
   when the second rename fails, and never reports `250` for a displaced
   directory.
3. **The probe checks its name before it writes.** `MLST` (with the `SIZE`
   fallback) runs first; an existing probe path reports `PROBE FILE EXISTS`
   and leaves the folder unknown. An unsupported existence answer proceeds to
   the write half. Every failed cleanup reports `PROBE NOT REMOVED`, retries a
   failed `RMD` or `DELE` once, and a session reset names an abandoned probe
   and removes its local spool.
4. **A reply code belongs to the command that received it.** The client
   reports `reply_code` only for a server-cause failure, so a transport failure
   cannot inherit the previous 55x and stamp a false `READ ONLY`.
5. **An unanswerable new-file existence check asks.** The first save of an
   untitled remote buffer prompts `REMOTE STATUS UNKNOWN` instead of taking the
   atomic replace path; an existing name keeps `REMOTE FILE EXISTS`.
6. **A permission refresh preserves the ledger cursor.** The reducer captures
   the selected row before the re-prepare and restores it when the row is still
   enabled; a disabled row falls back to the first visible row.
7. **Server-state focus is three-state.** `UI_SERVER_FOCUS_KEEP` leaves the
   focus alone (a status tick, a stop, a saved edit), `START` returns it to the
   START row (a no-network refusal), and `PORT` moves it to the port row (a
   bind or range refusal).

**Consequences:** A second client can no longer bypass the in-flight hold or
turn a rename onto a directory into a silent displacement. A leftover probe
name is reported instead of destroyed, a transport failure no longer reads as
a permission refusal, and a new remote file cannot replace an unconfirmed name
without a question. The marks pasted from a set now clear with it. The server,
client, reducer, and integration suites cover the exact pair, the plain rename,
the directory target, the rollback, the probe pre-check and leftover, the
reply-code reset, the unknown-STAT prompt, the cursor keep, and the three focus
states; the console rows are PENDING. The 550-class real-write stamp still
treats any 55x other than 552/553 as permission-class per D162; narrowing it
needs a product answer on server reply texts and remains open.

## D166. Marks clear when the view moves to another folder

**Date:** 2026-12-10
**Status:** accepted; supersedes D18's persist-across-directory clause and the
cross-folder sentence in D61. Implemented and host-tested; the console rows are
PENDING for the handoff build.

**Context:** D18 and D61 kept marks across directory changes because the
original copy/move flow (D27) marked the sources, navigated to the destination,
and ran MOVE/COPY from the ledger. D60 and D106 replaced that flow with the
origin-tagged clipboard: COPY and MOVE freeze the set, the user navigates, and
PASTE runs it. Cross-folder marks no longer carry a job, but they still stayed
armed after the pane moved. The band reported `n MARKED` for rows the user could
not see, and a later mark-consuming action acted on an invisible set. The user
asked for the desktop rule: a selection belongs to the folder it was made in,
and changing folders drops it.

**Decision:**

1. **A path-changing listing clears that pane's marks at the listing begin.**
   `UI_EVT_LISTING_BEGIN` compares the reported path with the pane's path; a
   different path clears the pane's mark set before the new rows land.
2. **A same-folder reload keeps the marks.** A refresh reports the same path, so
   the set survives, and `prune_marks` still drops a mark whose row vanished
   from its own folder.
3. **L/R and the right-pane switch keep the marks.** The three views own
   separate panes, and neither action changes a pane's path.
4. **The clipboard still crosses folders.** COPY and MOVE freeze the set before
   the user navigates, and PASTE consumes it at its terminal (D156).
5. **The `SAME FOLDER ONLY` guards remain as defense.** The reducer can no
   longer produce a cross-folder mark through navigation, but the actions and
   the compress emit still refuse one if state is injected directly.

**Consequences:** D18's "persistent across directory changes" clause and D61's
"marks in other folders survive" sentence are superseded; the rest of both
entries stands. D27's navigation step is obsolete: the clipboard is the
cross-folder carrier. A mark can no longer be out of sight, so the band's count
always names rows in the current folder. The host cases cover a local and a
remote navigation clear, a same-folder reload keep, a volume change, the L/R
keep, and the view-switch keep; the console rows are PENDING.
