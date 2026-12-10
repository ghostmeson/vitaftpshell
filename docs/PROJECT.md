# Project

## What it is

vitaFTPShell is one PS Vita app that combines an FTP client, a local file
manager, and an anonymous FTP server. Local storage and a saved site share two
live panes on a 960×544 Cyberpunk HUD, and the right pane can become a second
local browser; the transfer dock shows work without taking over the screen.

The console is a peer in the transfer, not a remote endpoint. A user can pull a
file from `ftp.gnu.org`, push a build to a personal server, or serve the memory
card to a PC, without making the PC the workspace.

## Status

<!-- status:begin -->
`verified`. vitaFTPShell is one PS Vita app with three roles: a passive FTP
client, a local file manager over the model-gated mounted volumes, and an
anonymous read-write FTP server on `ux0:`, `ur0:`, and `uma0:`. The nine
screens, the app/worker runtime, and the eight Vita adapters are implemented,
and the host suites pass. The local workspace, the cross-pane folder transfer,
the remote clipboard, the two-zone UI type pass (D121), the preview card
(D116-D120), local archive extraction and ZIP creation (D122/D123), VPK
installation (D124), the 17-row model-gated drive list (D125), the shared
power hold (D126), the text editor (D130-D137), the UI polish pass
(D140-D153), and the UI regression fix (D155) are shipped. The UX and bug pass
(D156-D166, including the code review's hardening and the folder-scoped
marks) is host-complete and built; its console rows are PENDING.
The power hold initializes the shell-event system before the first PS-button
lock (D127) and renews the auto-suspend tick from a dedicated adapter thread
(D128); a manual power press remains the console's normal standby and is not
intercepted (D129).
The D95 console pass ran on a PCH-1000 on 2026-12-10 against the UI-polish
review-fix source (commit `5a562f4`): all 87 matrix rows pass, including the
seven former PART rows (M5, M10, M13, M14, M25, M26, M27). The UI
regression fix passed its corrected-emission row (M88) on the fix build
(2026-12-10, PCH-1000): the emission falls off, the active pane has one
stroke, the legend and dock name OPEN/INSTALL by row, the port focus shows
EDIT PORT, a one-item confirm reads 1 ITEM, and the addresses match. The
build number and artifact hash are in the evidence record. M24's `imc0:` leg is
N/A on the PCH-1000 (D154); the PCH-2000 row is future hardware. The v0.1.0
release is a CI rebuild of the polished source; the v0.1.1 release is a CI
rebuild of the fix source; the v0.2.0 release is a CI rebuild of the UX and bug pass
source, with its console rows PENDING. The handoff build is the next console
pass; its rows are recorded before the next release. AES password creation
and AES decryption are refused on the current VitaSDK libarchive; ZipCrypto
reading is the password path.

The live state and the single next action are on [the board](../PROJECTS.md); the
hardware evidence is in [the evidence record](VERIFICATION.md).
<!-- status:end -->

## Users

- **Primary:** the anonymous-first collector. They pull homebrew, patches, and
  media from saved public FTP sites on the Vita, without a PC, and keep logins
  for the sites that require them.
- **Secondary:** the Vita-as-a-drive user. They keep VitaShell's FTP-server habit
  and want the same app to serve the console's files to another machine.

## v1 scope

| Capability | In v1 |
|---|---|
| FTP client | Saved sites, anonymous and login, passive FTP, browse, download, upload, create, rename, delete; the folder transfer, the verified move, and the origin-tagged clipboard are built on the host — COPY on the server pastes as a download into either local view (R22/R23, R74, D100, D106-D112) |
| Local manager | Browse every mounted user volume (`ux0:`, `ur0:`, `uma0:`, `imc0:`, `gro0:`, `grw0:`, `app0:`), with `app0:` and `gro0:` read-only and save data excluded; two local panes over one session; multi-select, create, rename, copy, move, delete, local recursive folder operations, free space; local archive extraction (ZIP, TAR and compressed TAR, ISO 9660, LHA) and deflated ZIP creation, with a ZipCrypto read prompt and no working AES on the current VitaSDK (D122/D123) |
| FTP server | Anonymous read-write, mounted `ux0:`/`ur0:`/`uma0:`, OFF at launch, up to four clients with one data transfer at a time, visible ON state |
| Transfers | One network transfer and one local job may run together, each with its own queued batch, progress, cancel, and overwrite/skip/cancel conflict prompt |
| Interface | Two live panes, site manager, server panel, actions, confirms, system text entry, inline errors |

The full behavior is in
[`plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](plans/2026-11-08-1103-feat-vitaftpshell-v1-plan.md),
requirements R1-R74.

## Non-goals

- SFTP, FTPS, HTTP, WebDAV, or SMB in v1.
- Resume, sync, scheduled transfers, or more than one transfer per lane.
- A background daemon, kernel plugin, `*KERNEL` entry, or boot-time component.
- A PC-first desktop workflow or a desktop-client port.
- VitaShell feature parity: USB mounting, media playback.
- An encrypted credential vault or a master password.
- Themes, plugins, or alternate HUD layouts.

## Feature traceability

The three primary features, the requirements that define them, and the matrix
rows that prove them on hardware.

| Feature | Requirements | Matrix |
|---|---|---|
| FTP client — saved sites, browse, download, upload, mutations, recursive folders, remote clipboard | R11, R13, R22, R23, R41, R74 | M1, M2, M3, M14, M17, M18, M20, M22, M26, M28, M29, M30, M31, M32, M35 |
| Local file manager — browse, marks, copy/move, rename, delete, new folder, recursive folders | R30, R31, R39 | M11, M12, M13, M19, M23, M24, M25, M27, M28, M29 |
| Anonymous FTP server — four sessions, per-session data ports, path guard | R50, R51 | M5, M6, M7, M21 |

## Roadmap

| Phase | Outcome |
|---|---|
| Strategy | Product direction and boundaries — done |
| Requirements | v1 contract with R-IDs, flows, and acceptance examples — done |
| Visual design | Screen-by-screen layout, states, and input; `docs/DESIGN.md` — done |
| Architecture and plan | Modules, ports, threading, authid, build shape; the plan is enriched in place — done |
| Phase 1: Build shape | Source tree, `build.sh`, one VPK, the layering guard — done |
| Phase 2: Contracts, graphics, and shared policy | Ports, fakes, gfx, parsers, path table, store, log — done |
| Phase 3: Protocol engines | Client and server machines against scripted peers — done |
| Phase 4: Operations and state | Queue, planner, executor, reducer, handoff — done |
| Phase 5: Screens and composition | Seven surfaces, adapters, runtime, host integration test — done |
| Phase 6: v1 completion and verification | The code is host-complete: the local workspace, the cross-pane folder transfer, its review remediation, the two-zone UI type pass, and the preview card. The 87-row console matrix passed on 2026-12-10 against commit `5a562f4`, and the UI regression fix row M88 passed on the fix build; M24's `imc0:` leg is N/A on the PCH-1000 (D154) |

## Failure policy

- A failed transfer reports its stage and leaves no destination that looks
  complete. Writes stage to a temporary name and rename into place, so a failed
  overwrite leaves the previous file unchanged.
- A remote-supplied filename containing a path separator, `:`, NUL, or a `..`
  segment is refused before any local path is built.
- A failed write leaves the original unchanged or recovers it; the app never
  claims success before the write completes.
- A dropped network marks the session disconnected, stops active transfers with
  an error, and offers reconnect. The local pane stays usable.
- A failed server start leaves the server OFF and names the reason.
- A value the platform cannot report renders `--`, never a guess.
- A protected path is refused by name; the app never retries with force.
- A crash is a defect, not a degraded mode. Keep the unstripped ELF and gather a
  console dump before changing behavior.
- A known test-harness flake is re-run, not debugged as a product failure: the
  threaded transfer STOR-capture timing race and its harness fix are recorded
  in `FIXES.md` § Host test flake.

## Success

The v1 matrix in [`VERIFICATION.md`](VERIFICATION.md) is the definition of
done: anonymous
download from `ftp.gnu.org`, upload to a login site, local batch work, anonymous
server access from a PC, cancellation, and protected-path refusal, all on
hardware. Every row must be PASS; M24's `imc0:` leg is the one exception that
needs a recorded decision or a PCH-2000 run before v1 can close. The strategy
metrics are transfer completion rate, crash-free sessions, connect-to-first-
listing, and server-matrix pass.

## Risks

| Risk | Mitigation |
|---|---|
| Anonymous read-write server exposes the three Vita volumes, including app data and `tai` | OFF by default, visible ON state, `ACCESS READ-WRITE`, client count; the warning panel is removed (D88); `boot_config.txt` and system roots stay protected |
| Passwords stored unencrypted | State it before the first save; never log them; no false encryption claim |
| WiFi path has a hardware report but no row-level evidence yet | Record connect, PASV, transfer, and timeout results in `VERIFICATION.md` |
| The v1 exit needs every matrix row PASS, but M24's `imc0:` leg is BLOCKED on a PCH-1000 | Run M24 on a PCH-2000, or record an exception that supersedes D95 for that leg |
| Public FTP may decline | Personal servers keep the product useful; no protocol widening in v1 |
| Controller-only density | Design phase reviews each screen before implementation |
| Cross-volume batch move is not all-or-nothing | Each file is atomic; a batch failure leaves completed moves and reports `n OF m MOVED`, never deletes a moved file (D45) |
| Planner and handoff caps are finite | A plan that overflows the arena or step table is refused, never truncated; a lost command is counted (D46) |
| One network transfer and one local job may run together; the reservation table owns mutual exclusion | The worker runs both lanes; a server command answers 450 only on a held path, never because another lane is merely active (D72, D85) |
| GPLv3 boundary | Keep the license and third-party notices intact; document provenance |
