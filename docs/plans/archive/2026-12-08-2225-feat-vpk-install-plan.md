---
title: VitaShell Parity: Install, Drives, Power - Plan
type: feat
date: 2026-12-08
deepened: 2026-12-09
topic: vpk-install
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# VitaShell Parity: Install, Drives, Power - Plan

## Goal Capsule

- Objective: A Vita user can install VPKs singly or as a marked batch, browse every mounted system drive, and keep the FTP server, transfers, archive jobs, copies, and installs running while the screen is off, with the console sleeping only after they finish.
- Means: install through the package utility; widen the local volume table to the model-appropriate mounted devices with system and save-data protections; share one power-hold port across the server, the transfer queue, the local jobs, and the installer.
- Product authority: this plan owns the three VitaShell-parity areas: VPK installation, the local drive list, and the power hold for active operations. The rest of D15's utility boundary stays out. `docs/DECISIONS.md` gains new entries that supersede D15 for these three areas, D96's seven-volume local list, and the D116 and DESIGN install refusal; the existing archive, preview, path, store, worker, server, and UI policies remain authoritative where this plan does not change them.
- Execution profile: `execution: code`; C policy, adapters, UI, host tests, and a console matrix.
- Who finishes: the implementer runs the host suites, passes the layering and docs gates, builds one VPK, and records the console rows. D95 governs the pass; the new rows join the matrix.
- Open blockers: none at the product level. Console proof for the package utility, savedata preservation, self-update survival, the batch power hold, the model-gated drive list, the power hold across operations, and the single-power-press behavior is pending and carried by Success Criteria. The PCH-2000 `imc0:` row is future hardware; the PCH-1000 records it as N/A by model.

## Product Contract

### Summary

VPK rows become installable, singly or as a marked batch. The local panes list every system drive the console model exposes, hiding the mounts that model does not have, with the system mounts held read-only and save data still excluded. The FTP server, transfers, archive jobs, copies, and installs keep running while the screen is off, and the console sleeps when none of them is active. A shared power-hold port serves every active operation.

### Problem Frame

A VPK is the last file type the workspace cannot finish. The console can browse it, transfer it, preview its contents, and extract it as a ZIP, but a package row deliberately answers `INSTALLING APPLICATIONS IS NOT SUPPORTED`. The user who has just downloaded homebrew has to leave the app and open VitaShell or a PC to turn that file into a bubble. A fresh console setup is a stack of VPKs, and the same install ritual repeats for each one. The product's one-app, no-PC promise ends at the step that matters most.

The local pane is also narrower than the console. D96 lists seven user volumes and filters them by mount, so a console without a game card or an internal card shows four rows; the system and save-data mounts VitaShell exposes are absent. A user who wants to inspect `os0:`, `vs0:`, `sa0:`, or a second memory card has to leave the app.

The server has the opposite problem at the other end. It is anonymous and useful precisely when the console is sitting open, but the console's auto-suspend or a short power press ends it when the screen blanks. VitaShell keeps the console awake while its server or a transfer runs; this app does not, so a long transfer can die at the sleep timer. The same failure hits a download, a copy, an archive job, or an install.

The refusal was not an accident. D15 kept the product away from VitaShell parity, and the archive and preview work preserved that boundary while making VPKs readable. The boundary protected the console-first bet, but it now blocks the transfer job's own outcome. The rest of that boundary still holds, and this plan does not reopen it.

### Key Decisions

- **All three VitaShell-parity areas are active in one plan.** (session-settled: user-directed — chosen over planning the install alone: the drive list and the server's screen-off behavior are part of the same daily-driver gap.) Governs the whole plan.
- **A VPK row keeps three surfaces.** Cross opens install, and ACTIONS keeps INSTALL, PREVIEW, and EXTRACT. (session-settled: user-directed — chosen over install-only and install-plus-extract: both archive surfaces stay.) Governs R1-R3.
- **INSTALL ALL is a marks action; INSTALL stays the cursor action.** (session-settled: user-directed — chosen over cursor-only and disabling the row: more than one marked VPK installs sequentially, non-VPK marks are ignored, and the cursor is not part of the set.) Governs R2, R37.
- **A batch opens one confirmation, then runs without per-package cards.** (session-settled: user-directed — chosen over immediate start and a FULL-only gate: one chance to review the set, then only dock feedback.) Governs R38.
- **One install job at a time; a batch is one sequential job.** (session-settled: user-directed — chosen over parallel promoter calls: the utility is asynchronous and one job keeps the dock and the power hold coherent.) Governs R16, R39-R41.
- **Remote install is download-then-prompt, tied to install intent.** (session-settled: user-directed — chosen over local-only and one-flow streaming: the app installs only a completed local file.) Governs R10-R13, R44.
- **The post-download prompt waits for the workspace.** (session-settled: user-directed — chosen over a cross-surface modal or a dock-only notice: no card overlays SERVER or SITES, and the install intent survives.) Governs R10.
- **One confirmation, with FULL as a badge only.** (session-settled: user-directed — chosen over an explicit INSTALL ANYWAY choice and a second warning dialog: the normal commit label stays, with the red badge as the warning.) Governs R4-R8.
- **UPDATE shows both versions and is allowed.** (session-settled: user-directed — chosen over downgrade blocking and no detection: the card tells the truth and the package utility decides.) Governs R7, R27, R28.
- **An install is a background worker job with dock progress.** (session-settled: user-directed — chosen over a blocking modal: the panes stay browsable, and the dock reports extraction and promotion.) Governs R14-R20, R37-R44.
- **The pipeline is staged extraction, a synthesized package header, and the Vita package utility.** (Agent decision; rationale: this is the only path with working evidence, from VitaShell, and direct promotion of a VPK is unproven.) Governs R21-R26.
- **The installer introduces the shared power port.** Rationale: a long promote must not auto-suspend, and every active operation uses the same hold. Governs R19, R41, R45-R51.
- **The FTP machine's state, not the UI label, decides the server hold.** Rationale: the UI maps `STOPPING` to `STARTING`, so the UI cannot tell a stop from a start. Governs R45-R48.
- **Every active operation holds; idle screens do not.** (session-settled: user-directed — chosen over a server-only hold: a download, copy, archive job, or install can fail halfway if the console sleeps.) Governs R45-R46, R52.
- **The hold is one busy predicate in the worker.** Rationale: the server, queue, local job, archive, create, and install states all live in the worker, so one writer can compute the combined hold. Governs R45-R48, R50.
- **The OLED may blank; the hold takes the PS-button lock, as VitaShell does.** (session-settled: user-directed — chosen over keeping the panel lit: the screen darkens to save power while the console stays awake.) Governs R47, R55.
- **A single power press follows VitaShell: the screen blanks and the operation continues.** (session-settled: user-directed — chosen over letting the press suspend: the work finishes before the console sleeps.) Governs R49.
- **The main loop renews the tick; no third thread.** Rationale: the worker polls an asynchronous promote while the main loop runs alongside it; this keeps D38's two threads. Governs R50-R51.
- **The local list follows the console model, not a fixed union, and still excludes save data.** (session-settled: user-directed — chosen over a D95 exception: the PCH-1000 hides `imc0:` and the dev/alias mounts it does not expose, while the PCH-2000 shows its internal storage.) Governs R57-R58, R69, R71.
- **System and dev mounts are read-only in v1.** (Agent decision; rationale: `path_volume_is_read_only` is the only mount-level write gate, and a misclassified system mount would allow writes at `os0:` and `vs0:`.) Governs R59-R60, R67.
- **`imc0:`, `xmc0:`, and `ux0:` are one alias group for overlap, protection, and read-only checks.** (Agent decision; rationale: they can be the same block device, the path layer cannot tell, and a transfer between spellings could corrupt or bypass a protected folder.) Governs R62.
- **The server's three-mount allowlist is untouched.** (session-settled: user-directed — chosen over exposing the wider local list: the request was local-only.) Governs R63.
- **The seven existing rows keep their order; the new rows follow.** Rationale: no existing row moves, and the design's table order stays stable. Governs R57, R65.
- **The staging folder is denied to the FTP server.** Rationale: the anonymous server exposes `ux0:` read-write, so a LAN client could corrupt an install mid-promote. Governs R31.
- **A self-update is allowed with a restart notice.** (session-settled: user-directed — chosen over refusing the running title or allowing it silently: keeps the no-PC loop closed while telling the user to restart.) Governs R28, R42.
- **The source VPK is kept after success.** (session-settled: user-directed — chosen over offering DELETE on success or deleting automatically: no destructive surface on the success path.) Governs R29.

<!-- ce-section: work-relationships -->
### How This Work Fits Together

This plan covers the three VitaShell-parity areas together: VPK installation, the local drive list, and the server's screen-off power behavior. The rest of the VitaShell utility list is not a committed roadmap; a later plan may revise, split, or discard it.

- **VPK installation** — the largest area. It accepts any readable volume, so the drive list improves it; it shares the power-hold port for its batch.
- **All system drives** — a policy and UI change. It can proceed independently of the install, but the install benefits from the wider source list; the server stays at three mounts.
- **Power hold when the screen is off** — the server is one holder on the same power-hold port as transfers, local jobs, and installs; the port holds while any of them is active and releases only when the last one ends.
- **`.pkg` and folder install** — still to decide; they are not active scope here.

### Actors

- A1. The console user, who chooses a package or a marked set and confirms the install.
- A2. The anonymous FTP server and its LAN clients, which can reach `ux0:` while an install runs.
- A3. The Vita package utility, which registers the app and creates the LiveArea bubble.
- A4. The Vita power and shell manager, which enforces sleep and the PS-button lock.

### Requirements

**Row surfaces and confirmation**

- R1. In a local pane, Cross on a `.vpk` file row opens the install confirmation instead of the preview card.
- R2. The local and remote ACTIONS ledgers carry an `INSTALL` row, enabled only when the cursor is a `.vpk` file and, in the remote pane, the active local destination is writable; the cursor row is the package for that action and marks never change its target, while the local row opens the confirmation and the remote row starts the download-then-prompt flow.
- R3. In a local pane, a `.vpk` row keeps `PREVIEW` and `EXTRACT`, and both keep their current behavior.
- R4. The confirmation shows the app name, title ID, version, category, unpacked size, permission class, install or update state, and local source path.
- R5. `FULL` permission draws the pane's red diamond immediately before a red `FULL` value in the permission row; `STANDARD` does not.
- R6. The confirmation offers `CANCEL` first and `INSTALL` or `UPDATE` second; `CANCEL` changes nothing.
- R7. A `FULL` package uses the same one confirmation; there is no second warning gate.
- R8. The confirmation is text-only; the package icon is not shown in v1.
- R9. `.pkg` rows never offer install; their contents card stays, and their Cross refusal names `.pkg` installation as unsupported rather than all applications.

**Remote install intent**

- R10. Cross or ACTIONS `INSTALL` on a remote `.vpk` downloads it to the active local destination, then opens the install confirmation for the completed file, or opens it when the workspace becomes active if another screen is showing; the dock keeps its `DOWNLOADED` report.
- R11. A plain `DOWNLOAD` of a remote `.vpk`, and any marked or folder download batch, never opens the install confirmation.
- R12. A failed or cancelled download opens no confirmation and leaves no installable file.
- R13. The confirmation after a remote download reads the completed local file, never the network stream.

**Running an install**

- R14. An install runs on the local job lane; the panes stay browsable and the dock reports the job.
- R15. The dock shows `INSTALL` while the package extracts, `PROMOTING` while the package utility runs, and `INSTALLED` or `UPDATED` on success; it shows `CANCELLED` or `FAILED` when the job ends without success.
- R16. Only one install job runs at a time; a single install and a batch share the lane, and a second request is refused with `INSTALL IN PROGRESS` and leaves the running job untouched.
- R17. Extraction reports progress and can be cancelled through the existing cancel confirmation; the promoting step reports an indeterminate state and cannot be cancelled.
- R18. Cancelling during extraction stops the job and leaves no installed app.
- R19. The install holds the console awake from job start to job end and releases its own claim on success, failure, or cancel; the combined hold follows R46.
- R20. The install reuses the existing archive reader and extraction plan; it does not add a second ZIP reader.

**Validation and promotion**

- R21. The app refuses a package before extraction when the file is not a readable VPK ZIP, `sce_sys/param.sfo` or `eboot.bin` is missing, `TITLE_ID` is not nine uppercase alphanumeric characters, or `TITLE` is empty; the refusal names the failed check, the confirmation records the source size, mtime, and SHA-1, and the job refuses `PACKAGE CHANGED` if the source differs before extraction.
- R22. The app refuses an encrypted VPK with a specific reason and never opens the archive password prompt during install.
- R23. The app compares the package's unpacked size plus staging and target headroom with `ux0:` free space before extraction and rechecks during extraction as the archive job does; a known shortfall refuses with the required and available sizes, and an unknown free-space value skips the check.
- R24. The install stages under `ux0:data/vitaFTPShell/install`; it clears stale staging content before each package and removes it after the batch, or after a single install's success, failure, or cancel.
- R25. The install synthesizes the package header from the bundled template and the package's title metadata, then hands the staged folder to the Vita package utility.
- R26. A failure in any package-utility step produces a user-visible failure reason; the app does not report success until the utility returns success.
- R27. The installed version is read from the installed package's own metadata, and that read is the single install/update signal; an unreadable version renders `--`, never a guess.
- R28. When `TITLE_ID` is `VFTPSHELL`, the confirmation adds `RESTART AFTER INSTALL`; the install proceeds like any update, and in a batch it runs last (R42).
- R29. The source VPK is unchanged and kept after success; the install never renames, moves, or deletes it.
- R30. The install records the source path, title ID, version, outcome, and cause class in the session log, and the batch summary; it records no package contents or secrets.

**Safety and compatibility**

- R31. The staging folder and its ancestors are denied to the FTP server in both path mapping and listing; the server cannot rename, move, or delete `ux0:data/vitaFTPShell` while an install runs; the target `ux0:app/<TITLE_ID>` is denied to the server for the job's lifetime; and the server's three-mount exposure is unchanged.
- R32. A local VPK on any readable volume can be installed, including read-only `app0:` and `gro0:` sources; the staging volume remains `ux0:`.
- R33. When `ux0:` is unavailable, the install refuses with `STAGING UNAVAILABLE` and changes nothing.
- R34. While an install runs, a network transfer follows D72's overlap rule; a path that overlaps the staging folder, the source VPK, or the target app folder is not run concurrently.
- R35. The UI follows D121: package text uses PVF 18 and long values truncate.
- R36. The install adds no reboot requirement; the only restart notice is the self-update case in R28.

**Batch install**

- R37. In a local view, `INSTALL ALL` appears in ACTIONS only when more than one `.vpk` is marked; it installs the marked `.vpk` files, ignores every non-VPK mark, and ignores the cursor row.
- R38. `INSTALL ALL` opens one batch confirmation listing the package count, up to sixteen package names with each full-permission package marked `FULL` in the value column, and the `FULL` count; `CANCEL` is first and `INSTALL ALL` second; the batch lane holds up to 32 packages, and a larger marked set is refused with `MAX 32 PER BATCH` and changes nothing.
- R39. The batch installs the marked packages one after another; a package that fails preflight or promotion is counted and the batch continues to the next package.
- R40. The dock reports batch progress as `n OF N` and ends with `N INSTALLED, M FAILED`, counting an update as installed.
- R41. The batch holds the console awake from the first package to the last and releases its own claim after the last package, including after a failure or cancel; the combined hold follows R46.
- R42. A batch that contains `VFTPSHELL` installs that package last and shows the restart notice after the batch.
- R43. Cancelling a batch stops it at the next safe point; packages already installed stay, and the dock reports the installed and failed counts plus `CANCELLED`.
- R44. `INSTALL ALL` is a local-view action; a remote marked set keeps the single download-then-prompt flow.

**Power hold**

- R45. While any active operation is running, the app holds the console awake: the FTP server in any state but off, a download or upload, a copy, move, or delete, an archive extract or ZIP creation, or an install.
- R46. The hold releases when the last active operation ends and the server is off, or when the app quits.
- R47. The hold disables auto-suspend and takes the PS-button lock, as VitaShell does; it leaves OLED-off and dimming enabled, so the screen may blank. The long press is not handled.
- R48. The worker derives the hold from the active operation states, never from the UI labels.
- R49. A single power-button press during an operation follows VitaShell's behavior: the screen blanks and the operation continues; the console sleeps after the last operation ends.
- R50. One power port serves every holder; the worker is the single writer of the combined hold.
- R51. The main loop renews the auto-suspend tick every ten seconds while the hold is active, including while the worker is polling an asynchronous promote.
- R52. Idle screens, listings, previews, and short reads do not hold the console awake.
- R53. The hold is process-scoped; quitting the app releases it, and there is no background daemon or kernel plugin.
- R54. The server remains off at launch; no hold is acquired until an operation starts.
- R55. The server continues to accept clients and transfer while the OLED is off.
- R56. The server's on state, anonymous read-write access, and client count stay visible; the hold adds no new warning.

**All system drives**

- R57. The local panes list `ux0:`, `ur0:`, `uma0:`, `imc0:`, `gro0:`, `grw0:`, `app0:`, `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, `xmc0:`, and `host0:` in table order when the console model exposes and mounts them; a mount the model cannot expose is an absent row.
- R58. `savedata0:` stays out of the table; the list never includes it.
- R59. `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, `host0:`, `gro0:`, and `app0:` are read-only; `ux0:`, `ur0:`, `uma0:`, `imc0:`, `grw0:`, and `xmc0:` are writable.
- R60. A read-only volume refuses new folder, paste, rename, move, delete, upload destination, and extract destination with `READ-ONLY MOUNT`; copy and read from it stay allowed, and `INSTALL` and `INSTALL ALL` stay enabled because the source is only read and staging is on `ux0:`.
- R61. Every listed volume root is protected from rename, move, and delete; the `ur0:tai/boot_config.txt` denial and the `X:data` protections stay, and the alias group resolves `imc0:`, `xmc0:`, and `ux0:` to one location for the protected `X:data` and `X:tai` checks.
- R62. `imc0:`, `xmc0:`, and `ux0:` form one alias group for same-folder, ancestor, D72 overlap, protected-path, and read-only checks; a transfer between two spellings in the group is refused as the same volume.
- R63. The server keeps its three mounts; the local list change does not expand the server's root listing or path mapping.
- R64. Free space on any volume but `ux0:` renders as unknown, never a guess; the install staging remains `ux0:`.
- R65. A volume row shows `DRIVE RO` for a read-only mount and `DRIVE` otherwise.
- R66. The list is built on entry, so a mount inserted or removed while the app runs appears or disappears on the next entry.
- R67. `os0:` and `vs0:` visibility is `[C]`: if the platform refuses the root `stat`, the row is absent, and the app never guesses.
- R68. The all-drives change supersedes D96's seven-volume list and M24's "`vs0:` and `os0:` never appear" criterion; save data remains excluded, and a model-specific row that the console cannot expose is N/A on that model rather than a failure.
- R69. The `app0:` alias stays read-only and resolves to the running app's tree; it is the one VitaShell-absent row the product keeps.
- R70. The new volume rows change no archive, preview, install, or server action except through the existing read-only and protection rules.
- R71. The list is model-capability filtered: a PCH-1000 hides `imc0:` and the dev/alias mounts it cannot expose; a PCH-2000 shows `imc0:` when mounted; `xmc0:` appears only as a distinct alias mount; `host0:` and `sd0:` appear only on a dev console; the SDK model call only distinguishes Vita from VitaTV, so the runtime rule is the mount stat plus this documented table.

### Key Flows

- F1. Local install.
  - **Trigger:** Cross or ACTIONS INSTALL on a local `.vpk`.
  - **Actors:** A1, A3.
  - **Steps:** validate the package; build the confirmation; the user confirms; enqueue the job; extract; promote; report in the dock.
  - **Covers:** R1-R9, R14-R30.
- F2. Remote install intent.
  - **Trigger:** Cross or ACTIONS INSTALL on a remote `.vpk`.
  - **Actors:** A1, A3.
  - **Steps:** download to the active local destination; on success build the confirmation; on failure or cancel show no install card.
  - **Covers:** R10-R13.
- F3. Update.
  - **Trigger:** the confirmation finds the title already installed.
  - **Actors:** A1, A3.
  - **Steps:** show `UPDATE`, the installed version, and the package version; promote; leave savedata alone.
  - **Covers:** R7, R27-R28.
- F4. Cancel and failure.
  - **Trigger:** Circle during extraction, a failed validation, or a failed promote.
  - **Actors:** A1, A3.
  - **Steps:** stop; clean staging; report the result or reason; keep the source.
  - **Covers:** R17-R18, R24, R26, R29.
- F5. Self-update.
  - **Trigger:** the package's title ID is `VFTPSHELL`.
  - **Actors:** A1, A3.
  - **Steps:** add the restart notice; install; the user restarts the app.
  - **Covers:** R28.
- F6. Preview and extract unchanged.
  - **Trigger:** ACTIONS PREVIEW or EXTRACT on a `.vpk`.
  - **Actors:** A1.
  - **Steps:** open the existing contents card or run the existing extraction.
  - **Covers:** R3.
- F7. Marked batch.
  - **Trigger:** ACTIONS `INSTALL ALL` with more than one marked `.vpk`.
  - **Actors:** A1, A3.
  - **Steps:** collect the marked VPKs; ignore non-VPK marks and the cursor row; open one batch confirmation; install each package in turn; hold the console awake; report the final counts.
  - **Covers:** R37-R44.
- F8. Power hold.
  - **Trigger:** any active operation starts: the server leaves off, a download or upload starts, a copy, move, or delete starts, an archive extract or ZIP creation starts, or an install starts.
  - **Actors:** A1, A2, A4.
  - **Steps:** the worker recomputes the busy predicate each step; the main loop renews the auto-suspend tick; a single power press follows VitaShell's behavior; the hold releases when no operation remains and the server is off, or on quit.
  - **Covers:** R45-R56.
- F9. All drives.
  - **Trigger:** a local pane enters ALL DRIVES.
  - **Actors:** A1.
  - **Steps:** stat each table row; build the mounted rows; mark the read-only mounts; show `DRIVE RO`; keep the server at its three mounts.
  - **Covers:** R57-R70.

### Acceptance Examples

- AE1. Local VPK Cross.
  - **Covers R1, R4, R35.** Given a local `homebrew.vpk`, when Cross runs, then the confirmation shows the package's name, title ID, version, category, unpacked size, permission class, install state, and source path, and no preview card opens.
- AE2. Full-permission badge.
  - **Covers R5, R7.** Given a new VPK whose eboot names full permissions, when the confirmation opens, then the permission row draws the red diamond and a red `FULL` value, and the only committing choice is `INSTALL`, with no second warning screen.
- AE3. Update.
  - **Covers R7, R27.** Given `MyApp` installed at `01.00` and a VPK at `02.00`, when the confirmation opens, then it reads `UPDATE`, `01.00` to `02.00`, the install proceeds, and the app's savedata remains intact.
- AE4. Cancel during extraction.
  - **Covers R17, R18, R24.** Given extraction is running, when the user cancels, then the job reports `CANCELLED`, the staging folder is removed, no app is installed, and the source VPK is unchanged.
- AE5. Promote failure.
  - **Covers R26, R24, R29.** Given extraction succeeded and the package utility fails, when the job ends, then the dock reports a failure reason, staging is cleaned, the observed `ux0:app/<TITLE_ID>` state is recorded, the source is kept, and no success is claimed.
- AE6. Remote install prompt.
  - **Covers R10, R13.** Given a remote VPK, when Cross or INSTALL runs, then the file downloads first and the confirmation appears only after the completed local file exists; if another screen is active, the card waits for the workspace.
- AE7. Plain download.
  - **Covers R11.** Given a remote VPK, when DOWNLOAD runs on a single file or a marked batch, then no install confirmation appears.
- AE8. `.pkg` row.
  - **Covers R9.** Given `game.pkg`, when the row is selected, then no `INSTALL` row is enabled and no install starts; the existing unlistable card stays, and the Cross refusal names `.pkg` installation as unsupported.
- AE9. Server denial.
  - **Covers R31.** Given the FTP server is ON, when a LAN client requests the staging folder, its parent, or renames either, then the server refuses it and the three exposed mounts are unchanged.
- AE10. Self-update.
  - **Covers R28.** Given a VPK with `VFTPSHELL`, when the confirmation opens, then it adds `RESTART AFTER INSTALL` and the install proceeds.
- AE11. Free-space shortfall.
  - **Covers R23.** Given a known shortfall on `ux0:`, when the confirmation is accepted, then the job refuses with the required and available sizes, starts no extraction, and rechecks during extraction as the archive job does.
- AE12. Preview and extract.
  - **Covers R3.** Given a VPK, when ACTIONS PREVIEW or EXTRACT runs, then the existing contents card and extraction still work.
- AE13. Invalid package.
  - **Covers R21.** Given a ZIP without `sce_sys/param.sfo` or with a malformed `TITLE_ID`, when install is requested, then the refusal names the failed check and no extraction starts.
- AE14. Second install.
  - **Covers R16.** Given an install is running, when another install is requested, then the second request reports `INSTALL IN PROGRESS` and the running job is untouched.
- AE15. Screen off.
  - **Covers R19.** Given an install is running with a package whose extraction and promote outlast the auto-suspend timeout, when the OLED blanks, then the console does not suspend, the job completes, and the hold is released afterwards.
- AE16. Marked batch.
  - **Covers R37-R40.** Given three marked `.vpk` files and two marked text files, when `INSTALL ALL` runs, then the batch card names the three packages, ignores the text files, installs two, fails one, and the dock ends `2 INSTALLED, 1 FAILED`.
- AE17. Batch power hold.
  - **Covers R41.** Given a batch is running with packages whose extraction and promote outlast the auto-suspend timeout, when the last package finishes, then the console did not suspend during the batch and the hold is released afterwards.
- AE18. Self-update last.
  - **Covers R28, R42.** Given a batch contains `VFTPSHELL` and two other VPKs, when it runs, then `VFTPSHELL` installs last and the restart notice appears after the batch.
- AE19. Batch cancel.
  - **Covers R43.** Given a batch is extracting package two of four, when the user cancels, then package one stays installed, the batch stops, and the dock reports `CANCELLED` with the installed and failed counts.
- AE20. Remote marks.
  - **Covers R44.** Given two remote VPKs are marked, when ACTIONS opens, then `INSTALL ALL` is not offered and the single remote download-then-prompt flow stays.
- AE21. Single marked VPK.
  - **Covers R37.** Given exactly one `.vpk` is marked and the cursor is elsewhere, when ACTIONS opens, then `INSTALL ALL` is absent; moving the cursor to the VPK offers the single `INSTALL`.
- AE22. Server holds while the screen is off.
  - **Covers R45-R48, R55.** Given the server is on and the OLED blanks, when a LAN client lists and transfers, then the console does not suspend and the server continues to serve.
- AE23. Server off releases.
  - **Covers R46, R54.** Given the server is off and no operation is running, when the console idles, then the hold is released and the console may sleep.
- AE24. Shared hold.
  - **Covers R45-R51.** Given the server is on and a batch install starts, when the batch ends, then the hold stays because the server is still on; when the server stops, the hold releases.
- AE25. Full drive list.
  - **Covers R57-R59, R69, R71.** Given the console exposes the system partitions, when a local pane enters ALL DRIVES, then `os0:`, `vs0:`, and `sa0:` appear read-only, `app0:` appears read-only, and `savedata0:` does not appear; a PCH-1000 shows no `imc0:` row, while a PCH-2000 shows it when mounted.
- AE26. Server stays three.
  - **Covers R63.** Given the wider local list, when a LAN client lists the server root, then it sees only UX0, UR0, and UMA0, and `CWD /OS0:` is refused.
- AE27. Alias refusal.
  - **Covers R62.** Given `ux0:` and `xmc0:` both appear, when a transfer targets the other spelling of the same file, then it is refused as the same volume.
- AE28. Absent mount.
  - **Covers R57, R66.** Given `imc0:` is not mounted, when the list is built, then no `imc0:` row appears; inserting the mount makes it appear on the next entry.
- AE29. Read-only destination.
  - **Covers R60.** Given `os0:` is open, when NEW FOLDER, PASTE, RENAME, MOVE, or DELETE runs, then it is refused with `READ-ONLY MOUNT`, while a copy from `os0:` still works.
- AE30. Unknown free space.
  - **Covers R64.** Given `ur0:` is selected, when the target or free-space field is drawn, then it shows unknown, not a guessed number.
- AE31. Download holds.
  - **Covers R45, R46, R49.** Given a download is running, when the OLED blanks or the power button is short-pressed, then the download completes and the console sleeps afterwards.
- AE32. Archive and copy hold.
  - **Covers R45, R52.** Given an archive extract or a copy is running, when the screen goes dark, then the job completes before the console sleeps, and an idle screen does not hold.
- AE33. Power button short press.
  - **Covers R47, R49.** Given an install is running, when the power button is short-pressed, then the screen goes dark, the install continues, and the console sleeps after the last package.

### Success Criteria

- Host policy proves the metadata parse, the header synthesis, the validation rules, the confirmation state, the update and version rendering, the remote prompt, the job plan and cleanup, the server denial, the power hold, and the UI state.
- Host policy and render prove the marked batch: the row appears only with more than one VPK mark, non-VPK marks and the cursor are ignored, one confirmation lists the set, packages run sequentially, a failure does not stop the batch, and the dock ends with the counts.
- Host policy proves the power hold: it keys on the worker's busy predicate for the server, the transfer queue, copy/move/delete, archive extract/create, and installs; it holds across screen changes and a short power press, and releases when the last operation ends and the server is off, or on quit.
- Host policy and render prove the drive list: membership and order, read-only flags, `DRIVE RO`, absent mounts, unknown free space, the alias refusal, and the server root staying at three mounts.
- The host render proves the confirmation at both local ledger counts and at the remote count, with the `FULL` badge and truncated long values.
- The console matrix proves install, update, `FULL`, cancel, corrupt package, remote prompt, plain download, self-update, screen-off, marked batch, server denial, free-space refusal, second install, server screen-off, server-off sleep, shared hold, download and archive holds, copy/move hold, an active transfer during a promote, power-button short press, idle sleep, the model-appropriate drive list, `os0:`/`vs0:` visibility, read-only write refusals, the absent `savedata0:`, and unchanged preview and extract. Rows are PASS only with their observed result and evidence (D95).
- M24's "`vs0:` and `os0:` never appear" criterion is rewritten to the read-only visibility rule (R68); `savedata0:` stays absent, and a model-specific mount the console cannot expose is N/A rather than a failure.
- The release gate requires zero `app`-class install failures and 95% completion over attempts that were neither cancelled nor network-interrupted (D33).
- A failure or cancel before PROMOTE leaves no partial app and no staging content; a promote failure cleans staging and records the observed target state; a success leaves no staging content.
- No crash dump is produced by any install row.
- The docs pass the workspace link and code-fence check. The new decision entries, `docs/DESIGN.md`, `docs/FIXES.md`, `docs/VERIFICATION.md`, and `docs/THIRD_PARTY.md` reflect the change.

### Scope Boundaries

**Deferred for later**

- `.pkg`, PSM, and PSP packages.
- Installing an already-extracted folder.
- Installing a marked batch from the remote pane.
- Writing to `os0:`, `vs0:`, `sa0:`, `pd0:`, `vd0:`, `tm0:`, `ud0:`, `sd0:`, or `host0:`.
- Mounting or unmounting a volume, and a devkit write mode for `sd0:` or `host0:`.
- Save data (`savedata0:`) and any save-data browser.
- Uninstall and app management.
- Launching the app after install.
- The package icon in the confirmation.
- A deeper unsafe-import scan of the package's SELF files.
- Delta or patch updates.
- Automatic deletion of the source VPK.
- Installing directly from a network stream.

**Outside this product's identity**

- A PC-side installer or a package store.
- A background daemon that installs while the app is closed.
- Bypassing the Vita package utility or writing app folders and LiveArea data by hand.
- Exposing the system partitions or save data to the anonymous server.
- A general keep-awake not tied to an active operation, and disabling OLED-off or dimming.
- Preventing a long-press forced power-off; the hold covers auto-suspend and the short power press.
- Removing PREVIEW or EXTRACT from VPKs to simplify the row.

### Dependencies and Assumptions

- The Vita package utility and Paf are available to an UNSAFE homebrew app on 3.65 Enso; VitaShell's working flow is the evidence, not a console run by this project.
- An update preserves savedata; the console row proves it.
- A self-update leaves the running app alive until the user restarts; the console row proves it.
- The package-header template and the SHA-1 code can be reused under GPLv3 with notices; the template is 1,072 bytes.
- `ux0:` free space is reportable; the existing adapter already proves that volume.
- The power hold prevents auto-suspend and PS-button suspend on 3.65 Enso; the console row proves it.
- The server can deny the staging folder without changing its three exposed mounts.
- The existing archive reader extracts a VPK without a password.
- The install job stays inside the worker stack budget enforced by `build.sh`.
- The server hold keys on the FTP machine's state, not `UiState.server.run`, because the UI maps `STOPPING` to `STARTING`.
- The power hold is the worker's busy predicate over the server, the transfer queue, the folder job, the archive and create jobs, and the install job.
- `SceProcessmgr_stub` is already linked; the power hold adds `SceShellSvc_stub` and uses the PS-button lock, as VitaShell does; the long press is not handled.
- The worker polls an asynchronous promote, so the main loop and the worker keep running and can renew the auto-suspend tick without a third thread.
- `sceKernelPowerTick` is one-shot and needs a ten-second renewal; `sceKernelPowerLock` has no working evidence in VitaShell.
- The OLED-off and dimming timers are deliberately left enabled; only auto-suspend and the PS-button lock are held.
- A single power press follows VitaShell's PS-button lock and auto-suspend tick; the long press is not handled.
- The server denies the staging leaf, its ancestors, and the job's target app folder; other `ux0:app` folders remain writable.
- The console install and batch rows use a package whose extraction plus promote outlasts the console's auto-suspend timeout, so the ten-second renewal is exercised.
- The drive table's read-only classes are `[C]` where VitaSDK has no writability query; the table is the only mount-level write gate.
- `os0:` and `vs0:` visibility under the UNSAFE eboot is unverified; a refused root `stat` leaves the row absent.
- `imc0:`, `xmc0:`, and `ux0:` can be the same block device; the alias group is conservative and may refuse a valid cross-mount transfer. The model table hides `imc0:` on a PCH-1000; the runtime root `stat` is the gate.
- `sd0:` and `host0:` are dev or debug surfaces and are read-only in v1; they are absent on a retail console.
- `savedata0:` stays out of the table; the D96 save-data exclusion is unchanged.
- The batch's packages install sequentially; the package utility is asynchronous and each package takes its own staging turn.
- A batch's power hold spans the whole set; the same port releases after the last package.
- The confirmation body can be extended inside the existing safe area; long values truncate under D121.

### Outstanding Questions

**Resolve Before Planning**

- None.

**Deferred to Implementation**

- The exact user-facing strings and error taxonomy.
- The batch lane's exact byte size; the cap is 32 packages, and the card lists sixteen names and the count.
- The console-only power-button behavior; the console row proves VitaShell's single-press behavior; the long press is not handled.
- The console-only `os0:`/`vs0:` visibility, `xmc0:` coexistence, and `sd0:`/`host0:` presence.
- Whether the package utility refuses a `TITLE_ID` that collides with a system title; the console pass settles it.
- Whether the promoter accepts the app staging root or requires VitaShell's `ux0:data/pkg`; the console row settles it.
- Whether the asynchronous promoter mode works from this app; the console row settles it.
- Whether StorageMgr remaps `uma0:` as `ux0:`; the alias group covers the card devices.
- Whether the promoter moves or copies the staged tree, and therefore the exact free-space headroom.
- Whether a long-press or battery loss during PROMOTE can leave a partial target; a startup check is deferred.
- The PCH-2000 `imc0:` row is future hardware; the PCH-1000 row is N/A by model.

### Sources and Research

- `src/core/uistate.c` — the current package refusal, `LOCAL_ORDER`, and the seven-row action window; the left local ledger has nine rows and the right local view ten. INSTALL adds one row in every state, and INSTALL ALL adds one more in a local view when more than one VPK is marked, so the DESIGN count table and the render tests must cover both states.
- `src/ui/confirm.c` and `src/ui/card.h` — the shared card takes no image, and the current confirm body fits five name/size rows; the install card needs a dedicated body for its labelled facts.
- `src/core/xfer.h` and `src/core/xfer_plan.c` — the existing transfer queue and item fields; the batch needs its own install queue because a transfer item carries no install-intent flag.
- `tools/test/fixtures/` — no `.vpk` or SFO fixture exists yet; the plan adds both.
- `src/decode/archive.h`, `src/core/archive_plan.c`, and `src/app/worker.c` — the VPK-as-ZIP reader, the extraction plan, the heap archive job, progress, cancel, and the EXTRACT dock labels.
- `src/platform/fs.h` and `src/platform/psp2_fs.c` — free space is proven only on `ux0:`; other volumes report unknown.
- `src/core/path.c` and `src/core/ftp/server.c` — the protected-path table and the server's three-mount exposure; nothing denies `ux0:data/vitaFTPShell`.
- `src/core/path.c` volume table flags, `src/app/worker.c` root listing, `src/core/fileicon.c` volume icons, and `src/ui/workspace.c` `DRIVE RO`; the D96 table and its seven-volume tests.
- `src/platform/psp2_fs.c` free space — only `ux0:` is proven; every other volume renders unknown.
- VitaShell `file.c` device list and `fileListGetDeviceEntries`, `init.c` `app0:`/`savedata0:` unmounts; VitaSDK `psp2/vshbridge.h` mount ids and `psp2kern/vfs.h` `host0:`; `agent-wiki/01-platform.md` system-partition visibility.
- `src/core/ftp/server.h` server states and `src/app/worker.c` start/stop/quit, `src/app/app.c` main loop and `src/main.c` composition; `src/ui/server.c` and `docs/DESIGN.md` server screen.
- VitaShell `utils.c` `power_tick_thread`/`powerLock`/`powerUnlock`, `browser.c` server start, `init.c` tick-thread start; `psp2/kernel/processmgr.h`, `psp2common/kernel/processmgr.h`, `psp2/shellutil.h`; the current `SceProcessmgr_stub` link and the missing `SceShellSvc_stub`.
- `src/core/store.h` — the app data root used by the staging folder.
- `CMakeLists.txt` — `VFTPSHELL`, the UNSAFE eboot, and the current stub list; VitaSDK 2026.08 ships `ScePromoterUtil_stub`, `ScePaf_stub`, and `SceShellSvc_stub`, none of which the project links today.
- `docs/DECISIONS.md` D15, D33, D72, D87, D95, D116, D121, D122; `docs/DESIGN.md` lines 297 and 416-417; `docs/plans/archive/2026-12-02-0049-feat-file-preview-panel-plan.md` R24 and `docs/VERIFICATION.md` M44 — the refusal this plan supersedes for VPKs and narrows for `.pkg`.
- VitaShell (`TheFloW/VitaShell`, sibling checkout): `file.c` (the extension table has `.VPK` and no `.PKG`), `package_installer.c` (staging under `ux0:data/pkg`, `head.bin`, then `scePromoterUtilityPromotePkgWithRif(dir, 1)`), `archive.c` (the unsafe SELF scan), `resources/head.bin` (1,072 bytes), `sha1.c`, and `utils.c` (the power tick).
- VitaSDK 2026.08: `psp2/promoterutil.h` (the promoter takes an extracted directory), `psp2/sysmodule.h` (the Paf and promoter internal modules), `psp2/shellutil.h` (the PS-button lock), and `psp2/kernel/processmgr.h` (disable auto-suspend).

---

## Planning Contract

**Product Contract preservation:** changed: R2, R5, R11, R16, R21, R23, R24, R27, R28, R30, R31, R34, R38, R45-R56, R57, R60-R62, R68; added R37-R44, R57-R70, and R71. The scope expanded from VPK installation to the three VitaShell-parity areas at user direction, and the marked batch, the broad power hold, and the model-gated drive list were added the same way. R1-R36 keep their original meaning except the listed edits; A1-A4, F1-F9, and AE1-AE33 are live.

### Key Technical Decisions

- KTD1. **The installer is a second heap job on the one worker, with a bounded batch queue.** It reuses the archive scan, chunked write, cancel, and progress, but has its own stage machine; the promote is asynchronous: the adapter starts it and the pump polls state and result, so it stays uncancellable while the server and network lane keep stepping; a batch is one job that loops the marked paths, and a second install is refused. (session-settled: user-directed — chosen over a blocking modal and parallel installs: the panes stay browsable and one promoter runs at a time.) Governs R14-R20, R37-R44.
- KTD2. **Package metadata and the package header are pure core policy.** A small SFO parser produces an `InstallInfo`; a generated 1,072-byte table plus a pure-C SHA-1 and the package-header HMAC synthesizes `head.bin`. The worker passes the package listing, the SFO bytes, the eboot header bytes, and the installed SFO bytes into core; no platform header enters core. Governs R4, R21-R25.
- KTD3. **Two ports carry the platform work: power and promoter.** `PowerPort` sets, releases, and ticks the hold; `PromoterPort` starts an asynchronous promotion and reports its state and result, while the installed `param.sfo` read is the single install/update signal. The adapters are the only files that include the new `psp2/` headers. Governs R19, R25-R27, R45-R51.
- KTD4. **The install card uses a fixed `InstallInfo` lane and a dedicated confirm body.** The current body fits five name/size rows and a 128-byte context; eight labelled facts and a batch list need a new body, while the shell, safe area, and choice slabs stay. (session-settled: user-directed — chosen over a new floating shell and per-package cards: one confirmation.) Governs R4-R8, R38.
- KTD5. **Staging is a fixed child of the app data root, denied to the server.** `ux0:data/vitaFTPShell/install` is cleared before each package and after the batch; the server's path mapping and listing hide it, and the mount table stays at three server mounts. Governs R24, R31, R63.
- KTD6. **One volume table serves the local list; system mounts are read-only; `imc0:`, `xmc0:`, and `ux0:` share an alias group for overlap, protection, and read-only checks.** The read-only flag is the only mount-level write gate, and the alias group prevents a transfer between two spellings of one block device and keeps `X:data`/`X:tai` protected under every spelling. The model table hides `imc0:` on a PCH-1000 and the runtime `stat` is the gate. (session-settled: user-directed — chosen over D96's seven volumes: the user asked for the console's model-appropriate drive list.) Governs R57-R71.
- KTD7. **The power hold is one busy predicate in the worker, renewed by the main loop.** The server state, transfer queue, folder job, archive/create jobs, and install job all live in the worker; the main loop ticks every ten seconds while the worker polls an asynchronous promote. The PS-button lock is taken on the hold, the auto-suspend tick is renewed, and OLED off/dimming stay enabled; a single power press follows VitaShell, and the long press is not handled. (session-settled: user-directed — chosen over a server-only hold and a third thread: every active operation can fail halfway.) Governs R45-R56.
- KTD8. **A remote install is a download with an intent flag, then the same preflight on the local file.** The card waits for the workspace; a plain download or a download batch never promotes. Governs R10-R13, R44.
- KTD9. **A self-update in a batch runs last.** The restart notice appears after the batch, so the running app is not replaced before the remaining packages. Governs R28, R42.
- KTD10. **The install direction is a local direction inside the existing local range.** A new enum after the range would route to the network dock; insert it before the range end and update the four enumerations. Governs R15, R40.
- KTD11. **The worker stack gate names the new install pump and terminal.** A job that overflows `handle_action` or the fixed chain fails the build. Governs R14, R30.
- KTD12. **The console matrix is the only proof for the promoter, savedata, self-update, drive visibility, and the power-button cadence.** Host fakes prove the state machines and the calls, not the platform behavior. Governs the Success Criteria.

### High-Level Technical Design

The install has three surfaces: the single card, the marked batch, and the remote download-then-prompt path. All three converge on one worker job.

```mermaid
flowchart LR
  U[UI: VPK row or marks] --> C[command + install lane]
  C --> P[worker preflight: SFO, authid, size]
  P --> I[InstallInfo + confirmation]
  I -->|CANCEL| X[no job]
  I -->|INSTALL or INSTALL ALL| J[install job]
  J --> E[extract to staging]
  E --> H[synthesize head.bin]
  H --> R[promoter port]
  R --> D[dock counts + tree reload]
```

A batch is a loop over the marked paths inside one job; a package failure is counted and the loop continues.

```mermaid
flowchart TB
  B[batch confirm] --> N{next marked VPK}
  N -->|yes| J[package job]
  J -->|success| S[count installed or updated]
  J -->|failure| F[count failed]
  S --> N
  F --> N
  N -->|no| E[dock summary + release install claim]
```

The job stage machine is the same for a single package and each batch item.

```mermaid
stateDiagram-v2
  [*] --> EXTRACT
  EXTRACT --> HEADER: package extracted
  EXTRACT --> CANCELLED: cancel
  HEADER --> PROMOTE: header ready
  PROMOTE --> CLEANUP: utility returns
  PROMOTE --> FAILED: utility error
  CLEANUP --> DONE
  DONE --> [*]
  FAILED --> CLEANUP
  CANCELLED --> CLEANUP
  CLEANUP --> [*]
```

The power hold is one predicate over five operation sources; the main loop renews the tick.

```mermaid
flowchart LR
  S[server state != off] --> O{any active?}
  Q[transfer queue] --> O
  L[folder job] --> O
  A[archive or create job] --> O
  I[install job] --> O
  O -->|yes| H[hold: PS lock + 10 s tick]
  T[main loop every 10 s] --> H
  O -->|no| R[release: sleep allowed]
```

The drive table has one membership rule and three row classes.

```mermaid
flowchart TB
  T[volume table] --> M{root stat?}
  M -->|no| X[absent row]
  M -->|yes| R{read-only?}
  R -->|yes| RO[DRIVE RO; writes refused]
  R -->|no| RW[DRIVE; writes allowed]
  T --> S{server flag?}
  S -->|yes| SRV[server mount]
  S -->|no| LOCAL[local only]
```

### Assumptions

- The Vita package utility and Paf work from this UNSAFE app on 3.65 Enso; VitaShell's flow is the evidence, not a project console run.
- The synthesized `head.bin` is accepted by the promoter; the 1,072-byte template and the SHA-1 code are GPLv3-compatible with notices.
- An update preserves savedata, and a self-update leaves the running app alive until restart; both are console rows.
- The drive table's read-only classes are `[C]` where VitaSDK has no writability query; the table is the only mount-level write gate.
- `os0:` and `vs0:` may refuse a root `stat` under the UNSAFE eboot; the row is absent if they do.
- `imc0:`, `xmc0:`, and `ux0:` can be the same block device; the alias group is conservative.
- The ten-second tick and the single power press follow VitaShell's pair; the host proves the calls.
- The server's three mounts, the `savedata0:` exclusion, and the `app0:` alias stay unchanged.

### Sequencing

- Phase A, foundations: U1 metadata, U2 header, U3 ports, U4 staging and server denial.
- Phase B, install: U5 job and batch, U6 commands and reducer, U7 UI, U8 remote intent.
- Phase C, power: U11 busy predicate and main-loop tick.
- Phase D, drives: U9 policy and alias, U10 UI and server root.
- Phase E, proof: U12 build, fixtures, docs, and console matrix.

---

## Implementation Units

| U-ID | Title | Key files | Depends on |
|---|---|---|---|
| U1 | Package metadata and validation | `src/core/sfo.*`, `src/core/install.*` | none |
| U2 | Package header and SHA-1 | `src/core/sha1.*`, `src/core/pkg_header.*`, `src/core/head_bin.c` | U1 |
| U3 | Power and promoter ports | `src/platform/power.h`, `src/platform/promoter.h`, `psp2_power.c`, `psp2_promoter.c` | none |
| U4 | Staging and server denial | `src/core/store.*`, `src/core/path.*`, `src/core/ftp/server.c` | none |
| U5 | Install job and batch queue | `src/app/worker.*`, `src/core/xfer.h`, `src/core/handoff.*` | U1-U4 |
| U6 | Commands and reducer | `src/core/uiact.*`, `src/core/uistate.*`, `src/core/handoff.*` | U5 |
| U7 | Install UI and dock | `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/dock.c` | U6 |
| U8 | Remote install intent | `src/app/worker.c`, `src/core/xfer_plan.*` | U6, U7 |
| U9 | Drive table and alias | `src/core/path.*`, `src/core/fileicon.c`, `src/core/ftp/server.c` | none |
| U10 | Drive UI and server root | `src/ui/workspace.c`, `src/app/worker.c`, render tests | U9 |
| U11 | Power integration | `src/app/worker.c`, `src/app/app.c`, `src/platform/psp2_power.c` | U3, U5 |
| U12 | Build, fixtures, docs, matrix | `CMakeLists.txt`, `tools/test/run.sh`, `docs/` | all |

### U1. Package metadata and validation

- **Goal:** Turn a `.vpk` into a validated `InstallInfo` snapshot; the caller supplies the package listing, the SFO bytes, the eboot header bytes, the scan's declared size, and the installed SFO bytes, so core performs no raw filesystem calls and no writes.
- **Requirements:** R4, R21-R23, R27-R28.
- **Dependencies:** none.
- **Files:** `src/core/sfo.h`, `src/core/sfo.c`, `src/core/install.h`, `src/core/install.c`, `tools/test/test_sfo.c`, `tools/test/test_install.c`, `tools/test/fixtures/install/`.
- **Approach:**
  1. Parse the SFO key/data tables into a fixed `SfoInfo`; copy `TITLE`, `TITLE_ID`, `APP_VER`, `CATEGORY`, `CONTENT_ID`.
  2. Validate the caller's package view: the archive reader has confirmed a readable VPK; `sce_sys/param.sfo` and `eboot.bin` are present; a nine-character uppercase `TITLE_ID` and a non-empty `TITLE`.
  3. Read the eboot header bytes for the authid: standard, full, or unknown.
  4. Sum the scan's declared entry sizes, read the installed SFO bytes for the installed version, and record the source size and mtime; the worker fills the source SHA-1 from the U2 hash. The installed SFO read is the single install/update signal; no promoter existence check is used.
- **Patterns to follow:** `src/core/previewfmt.c` for pure parsing; `src/core/path.c` for canonical paths; `src/core/fmt.c` for size formatting.
- **Test scenarios:**
  - A valid `param.sfo` yields the title, title ID, version, and category.
  - A missing key, truncated table, bad offset, or lowercase title ID is refused with the failed check.
  - An empty title is refused.
  - A standard authid reads `STANDARD`, a full authid reads `FULL`, and a missing eboot is refused; an unrecognized authid reads unknown.
  - The unpacked size equals the sum of the file entries.
  - A `.pkg` is not installable; an encrypted VPK is refused without a password prompt.
  - An installed title reads its version from the installed SFO bytes; an unreadable version returns unknown.
- **Verification:** `test_sfo` and `test_install` pass; the fixtures cover a full, a minimal, and a malformed package.

### U2. Package header and SHA-1

- **Goal:** Produce the `sce_sys/package/head.bin` the promoter expects for any validated package.
- **Requirements:** R25.
- **Dependencies:** U1.
- **Files:** `src/core/sha1.h`, `src/core/sha1.c`, `src/core/pkg_header.h`, `src/core/pkg_header.c`, `src/core/head_bin.c`, `tools/install/head.bin`, `tools/install/import_head_bin.py`, `tools/test/test_pkg_header.c`, `tools/test/fixtures/install/head_bin.expected`, `tools/test/run.sh`, `docs/THIRD_PARTY.md`.
- **Approach:**
  1. Vendor a small SHA-1 and the VitaShell package-header HMAC construction with provenance notices.
  2. Vendor the 1,072-byte template as `tools/install/head.bin` with its GPLv3 provenance, then generate `src/core/head_bin.c` from that file with a provenance header; the generator `--check` gate compares the committed table with the vendored input.
  3. Patch the content ID/title metadata at the template offsets, then patch the three HMAC fields.
  4. Return a complete header buffer; the worker writes it into the staging tree.
- **Patterns to follow:** `src/gfx/font_spleen.c` and `tools/font/import_spleen.py` for a generated table with a `--check` gate; `src/gfx/file_icons.c` for the provenance header.
- **Test scenarios:**
  - SHA-1 matches the standard vector for `abc` and the empty input.
  - The package HMAC matches a known vector.
  - The content ID is written at the template offset.
  - The three HMAC fields match the expected fixture for a known package.
  - A one-byte change to the template changes the HMAC.
  - The template is 1,072 bytes and the generator `--check` passes against the vendored `tools/install/head.bin`.
- **Verification:** `test_pkg_header` passes and `run.sh` rejects a stale generated table.

### U3. Power and promoter ports

- **Goal:** Add the two platform contracts and their adapters without leaking `psp2/` types into policy.
- **Requirements:** R19, R25-R26, R45-R51.
- **Dependencies:** none.
- **Files:** `src/platform/power.h`, `src/platform/promoter.h`, `src/platform/psp2_power.c`, `src/platform/psp2_promoter.c`, `src/app/app.h`, `src/app/app.c`, `src/app/worker.h`, `src/main.c`, `CMakeLists.txt`, `tools/fake/fake_power.c`, `tools/fake/fake_promoter.c`, `tools/test/test_ports.c`, `tools/test/run.sh`, `docs/ARCHITECTURE.md`.
- **Approach:**
  1. Add `PowerPort { set_hold(ctx, held), tick(ctx) }`; the adapter takes/releases `sceShellUtilLock(PS_BTN)` and calls `sceKernelPowerTick(DISABLE_AUTO_SUSPEND)` on tick. It does not touch OLED-off or dimming, and it does not take a power-off-menu lock.
  2. Add `PromoterPort { start(ctx, staging_dir), state(ctx), result(ctx) }`; the adapter starts the RIF promotion asynchronously and reports state/result, and the worker polls it from the install pump.
  3. Thread both ports through `AppPorts`, `WorkerPorts`, and `main.c`; add the fakes.
  4. Add `ScePromoterUtil_stub`, `ScePaf_stub`, and `SceShellSvc_stub` to the link list.
- **Patterns to follow:** `src/platform/clock.h`/`psp2_clock.c` for the port shape; `src/platform/psp2_net.c` for the sysmodule load check; `src/app/app.h` for `AppPorts` by-name construction.
- **Test scenarios:**
  - The fake promoter records start, state, and result transitions and returns success and failure.
  - The fake power records hold, release, and tick transitions; a second release does not unlock while held.
  - The adapter takes the PS-button lock and leaves the long press unhandled.
  - Both ports reach the worker through `AppPorts` and `WorkerPorts`.
  - The layering guard allows only the two new adapters to include `psp2/` headers.
  - The build links the three new stubs and the app still builds.
- **Verification:** `test_ports` passes; `./tools/test/run.sh` layering guard passes; `./build.sh` links.

### U4. Staging and server denial

- **Goal:** Give the installer a private staging tree that the anonymous server cannot reach, and reuse the existing free-space and cleanup rules.
- **Requirements:** R24, R31, R63.
- **Dependencies:** none.
- **Files:** `src/core/store.h`, `src/core/store.c`, `src/core/path.h`, `src/core/path.c`, `src/core/ftp/server.c`, `src/app/worker.c`, `tools/test/test_store.c`, `tools/test/test_path.c`, `tools/test/test_server.c`, `tools/fake/fake_fs.c`.
- **Approach:**
  1. Add `STORE_INSTALL_DIR` under `STORE_DIR` and a recursive remove helper that handles nested files and directories.
  2. Add a server-only staging predicate used by `path_check_read`/`path_check_write`, rename, delete, and the server's path mapping; it covers the staging leaf, its ancestors, and the job's target `ux0:app/<TITLE_ID>`, so a client cannot rename the app data folder or write the target during a promote. Local callers stay allowed.
  3. Add a server listing filter for the staging leaf; the three-mount table and root listing stay untouched.
  4. Reuse `volume_free_get` and the per-volume cache for the `ux0:` preflight, including the extraction-time recheck.
- **Patterns to follow:** `STORE_SPOOL_DIR` and its launch sweep; the `ur0:tai/boot_config.txt` denial; the `.vftp.part` listing filter in `server_next_listing_line`.
- **Test scenarios:**
  - The staging tree is created, cleared recursively, and removed after a job.
  - A server read, write, rename, delete, or listing of the staging leaf or the target `ux0:app/<TITLE_ID>` is refused during an install; a local worker write is allowed.
  - A server `RNFR`/`RNTO` or delete of `ux0:data/vitaFTPShell` or the app data root is refused while an install runs.
  - Other `ux0:data` paths remain served, and the root still shows UX0, UR0, and UMA0 only.
  - A known free-space shortfall refuses before extraction; an unknown value skips the check.
  - A nested staging tree with files and directories is removed without touching a sibling.
- **Verification:** `test_store`, `test_path`, and `test_server` pass; the server matrix is unchanged.

### U5. Install job and batch queue

- **Goal:** Run a single install or a marked batch as one worker job with progress, cancel, cleanup, and the shared power hold.
- **Requirements:** R14-R32, R37-R43.
- **Dependencies:** U1-U4.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/core/xfer.h`, `src/core/handoff.h`, `src/core/handoff.c`, `src/core/uistate.h`, `tools/test/test_app_thread_install.c`, `tools/test/test_integration.c`, `tools/check_worker_stack.py`, `tools/fake/fake_power.c`, `tools/fake/fake_promoter.c`.
- **Approach:**
  1. Add `InstallJob` with `OPEN`, `SCAN`, `EXTRACT`, `HEADER`, `PROMOTE`, `CLEANUP`, `DONE`; the batch is an array of up to 32 paths and a current index.
  2. Preflight each package: open the archive, pass the SFO, eboot header, declared size, and installed SFO bytes into U1, compare the source size, mtime, and SHA-1 with the confirmed snapshot, hash the extracted bytes, check free space with staging and target headroom, reserve the source path, clear staging, extract through the archive reader into the staging root, and synthesize the header. A mismatch refuses `PACKAGE CHANGED` before or during extraction.
  3. The `PROMOTE` stage starts the asynchronous adapter and returns; the pump polls state and result, so the server and network lane keep stepping; the stage has no cancel.
  4. Emit `HANDOFF_EVT_TRANSFER_STARTED`, progress, `PROMOTING`, and a terminal with `INSTALLED`, `UPDATED`, `FAILED`, or `CANCELLED`; the batch terminal carries the counts, and each package logs its source, title ID, version, outcome, and cause class.
  5. Take the local lane and the power hold; a failure continues the batch; a self-update runs last; a second install is refused.
  6. Insert `XFER_DIR_LOCAL_INSTALL` inside the local range and update the lane/dock enumerations.
  7. Add `install_job_pump` and `install_job_terminal` to the stack gate's named chain.
- **Patterns to follow:** `ArchiveJob` lifecycle, `archive_job_emit_progress`, `archive_job_terminal`, `worker_local_begin`, `volume_free_get`, `reserve_claim_target`.
- **Test scenarios:**
  - A single VPK installs: the fake promoter records start/state/result, the header exists, staging is clean, and the dock ends `INSTALLED`.
  - A three-package batch with one failure ends `2 INSTALLED, 1 FAILED` and keeps the source files.
  - A batch with `VFTPSHELL` installs it last and reports the restart notice after the batch.
  - Cancel during extraction removes staging, leaves no app, and reports `CANCELLED`.
  - A promoter failure cleans staging, records the observed `ux0:app/<TITLE_ID>` state, and reports a reason without claiming success.
  - The server and an in-flight transfer continue during a promote.
  - A second install request is refused with `INSTALL IN PROGRESS`.
  - The power hold is set at job start and released at the last package; an install with the server on leaves the hold set.
  - The session log records each package's source, title ID, version, outcome, and the batch summary, with no package contents.
  - A VPK replaced between the confirmation and the job start is refused with `PACKAGE CHANGED`.
  - A free-space shortfall refuses before extraction, the extraction rechecks as the archive job does, and an encrypted VPK never prompts.
  - A VPK on a read-only volume validates; the staging volume is still `ux0:`.
  - An unavailable `ux0:` refuses with `STAGING UNAVAILABLE`; a network transfer that overlaps the staging path, the source VPK, or the target app folder is refused rather than run concurrently.
- **Verification:** `test_app_thread_install` and the integration case pass; `./build.sh` stack gate passes.

### U6. Commands and reducer

- **Goal:** Make the single card, the marked batch, and the `.pkg` refusal reachable from the UI without inventing paths in the worker.
- **Requirements:** R1-R13, R16-R17, R37-R38, R44.
- **Dependencies:** U5.
- **Files:** `src/core/uiact.h`, `src/core/uiact.c`, `src/core/uistate.h`, `src/core/uistate.c`, `src/core/handoff.h`, `src/core/handoff.c`, `src/app/app.c`, `src/app/worker.c`, `tools/test/test_uistate.c`, `tools/test/test_handoff.c`, `tools/test/test_app_thread.c`.
- **Approach:**
  1. Add `UI_ACTION_INSTALL` and `UI_ACTION_INSTALL_ALL`; `INSTALL` follows the cursor, `INSTALL ALL` is visible only when more than one marked `.vpk` exists and ignores the cursor and non-VPK marks. Place `INSTALL` immediately before `PREVIEW` in both ledger orders, and `INSTALL ALL` immediately after `INSTALL` in a local view; update DESIGN's action-row list with the same order. When an install job is active, disable both rows with `INSTALL IN PROGRESS`; Cross on a VPK sets the same inline pane error and opens nothing. The remote `INSTALL` row follows the DOWNLOAD row's writable-destination gate.
  2. Replace the refusal `UI_CONFIRM_INSTALL` with a real card kind; keep a CLOSE-only refusal card for `.pkg` and for a failed local or remote preflight, so the install card opens only after a successful snapshot.
  3. Add an `InstallInfo` fixed lane and a batch path lane; the worker writes the snapshot before the confirm and the UI reads it.
  4. Keep `confirm_return` and add a workspace gate so a post-download card waits until the workspace is active.
  5. Add the install commands, prompt IDs, and the terminal events; the reducer clears the pending set on cancel. The extraction cancel uses the existing cancel CONFIRM with `KEEP INSTALLING` first and `CANCEL` second; a Circle during PROMOTE sets `CANNOT CANCEL` and opens nothing.
- **Patterns to follow:** `UI_CONFIRM_PREVIEW_SIZE`, the password token pattern, `open_confirm`/`confirm_return`, `UI_EVT_CONFIRM_REQUEST`.
- **Test scenarios:**
  - Cross on a local VPK emits the preflight command and opens the card with the snapshot.
  - A failed preflight opens the CLOSE-only refusal card with the failed check.
  - Confirming emits the install command; cancel emits nothing.
  - `.pkg` keeps the narrower refusal and no install action.
  - Two marked VPKs plus a text file show `INSTALL ALL`; exactly one marked VPK does not.
  - The cursor VPK is ignored when it is not marked; the marked set is the batch.
  - The action is hidden/disabled when the cursor is not a VPK for `INSTALL`.
  - A remote install sets the intent; a plain download does not.
  - A second install while a job is active disables both rows with `INSTALL IN PROGRESS`; Cross sets the inline error and opens nothing.
  - A remote INSTALL with a read-only local destination is disabled with `READ-ONLY MOUNT`.
  - A VPK on `app0:` keeps `INSTALL` enabled because the source is only read.
  - Circle during extraction opens `KEEP INSTALLING`/`CANCEL`; Circle during PROMOTE sets `CANNOT CANCEL` and opens nothing.
  - A post-download card waits while SERVER is active and opens on return.
- **Verification:** `test_uistate`, `test_handoff`, and the app-thread cases pass.

### U7. Install UI and dock

- **Goal:** Draw the eight package facts, the batch set, and the dock states in the existing card shell.
- **Requirements:** R4-R8, R15, R35, R37-R40, R42-R43.
- **Dependencies:** U6.
- **Files:** `src/ui/actions.c`, `src/ui/confirm.c`, `src/ui/confirm.h`, `src/ui/dock.c`, `src/ui/render.c`, `src/gfx/layout.h`, `src/gfx/layout.c`, `tools/test/test_render_screens.c`, `tools/test/test_render_workspace.c`, `docs/DESIGN.md`.
- **Approach:**
  1. Add the `INSTALL` row label, description, consequence, and the conditional `INSTALL ALL` row in the named order (`INSTALL` before `PREVIEW`, `INSTALL ALL` after `INSTALL`); keep the ledger window and scroll.
  2. Add a dedicated install body: eight label/value rows for a single package, and a count/name/FULL summary for a batch; mark each full-permission package in the batch list's value column with `FULL`, keep the `N FULL` count, and draw the red diamond before a red `FULL` value in the permission row. Long values truncate.
  3. Add `direction_word`, `direction_done_word`, and `phase_word` for `INSTALL`, `PROMOTING`, `INSTALLED`, `UPDATED`, `CANCELLED`, and `FAILED`; the batch count uses `item_index`/`item_total`. The batch terminal adds installed/failed counts and a notice line (`N INSTALLED, M FAILED`, the counts beside `CANCELLED`, and `RESTART THE APP` after a self-update); the `PROMOTING` branch hides the bar, byte count, percent, and rate.
  4. Update the DESIGN count table and the render tests for the rest and marked states.
- **Patterns to follow:** the current confirm body switch and `items_draw`; `actions.c` label/desc/consequence chains; `dock.c` direction/phase mapping.
- **Test scenarios:**
  - A single card shows the name, title ID, version, category, size, permissions, update state, and source path.
  - A failed preflight renders the CLOSE-only refusal card.
  - A batch card shows the count, up to sixteen names, and each FULL package marked in the value column with the FULL count.
  - A FULL package carries the red diamond and a red `FULL` value with the normal `INSTALL` choice.
  - An update card reads `UPDATE` and both versions.
  - The dock reads `INSTALL`, `PROMOTING`, `2 OF 5`, `INSTALLED`, `UPDATED`, `CANCELLED`, and `FAILED`.
  - The batch terminal reads `N INSTALLED, M FAILED`, keeps the counts beside `CANCELLED`, and shows `RESTART THE APP` after a self-update batch.
  - The `PROMOTING` dock hides the bar, byte count, percent, and rate.
  - The ledger counts are 10/11/11 at rest and 11/12/11 with two marked VPKs; the rows scroll.
  - A long title or path truncates without crossing the card.
- **Verification:** the render suites pass; `./tools/preview/run.sh` draws the card and dock states.

### U8. Remote install intent

- **Goal:** A remote VPK chosen with install intent downloads to the active local destination and then raises the same card; a plain download stays a download.
- **Requirements:** R10-R13, R16, R44.
- **Dependencies:** U6, U7.
- **Files:** `src/app/worker.c`, `src/core/xfer.h`, `src/core/xfer_plan.c`, `src/core/xfer_plan.h`, `src/core/handoff.h`, `src/core/uistate.h`, `src/core/uistate.c`, `tools/test/test_app_thread_install.c`, `tools/test/test_uistate.c`, `tools/test/test_xfer_plan.c`.
- **Approach:**
  1. Add an install-intent flag to the transfer item; the UI sets it only for `INSTALL` on a remote VPK.
  2. On a successful single-file download with the flag, preflight the local file and emit the install snapshot; on failure or cancel, clear the flag and emit nothing.
  3. The reducer stores the pending snapshot and opens the card only when the workspace is active; SERVER and SITES stay unobstructed.
  4. A marked or folder download never sets the flag.
  5. Only one pending install snapshot is kept; a second remote install intent that completes while a prompt is pending is refused with `INSTALL IN PROGRESS`.
- **Patterns to follow:** the existing download job, `XFER_DIR_DOWNLOAD`, `UI_EVT_XFER_DONE`, `confirm_return`.
- **Test scenarios:**
  - A remote VPK with install intent downloads, preflights, and opens the card.
  - A plain DOWNLOAD of the same file opens no card.
  - A marked batch download opens no card.
  - A failed or cancelled download opens no card and leaves no installable file.
  - A card that finishes while SERVER is active waits, then opens on return.
  - A second remote install that completes while a prompt is pending is refused with `INSTALL IN PROGRESS`.
  - A remote batch never offers `INSTALL ALL`.
- **Verification:** `test_app_thread_install`, `test_uistate`, and `test_xfer_plan` pass.

### U9. Drive table and alias

- **Goal:** List the full VitaShell mount set locally with safe read-only classes and one alias group, while the server stays at three mounts.
- **Requirements:** R57-R67, R69-R71.
- **Dependencies:** none.
- **Files:** `src/core/path.h`, `src/core/path.c`, `src/core/fileicon.c`, `src/app/worker.c`, `src/ui/workspace.c`, `tools/test/test_path.c`, `tools/test/test_integration.c`, `tools/test/test_server.c`, `tools/test/test_fileicon.c`, `tools/test/test_uistate.c`, `tools/test/test_render_workspace.c`, `docs/DESIGN.md`.
- **Approach:**
  1. Add the ten new rows after the seven existing rows: `os0`, `vs0`, `sa0`, `pd0`, `vd0`, `tm0`, `ud0`, `sd0`, `xmc0`, `host0`; keep `app0`.
  2. Set `os0`, `vs0`, `sa0`, `pd0`, `vd0`, `tm0`, `ud0`, `sd0`, `host0`, `gro0`, and `app0` read-only; keep `ux0`, `ur0`, `uma0`, `imc0`, `grw0`, and `xmc0` writable.
  3. Add the `imc0`/`xmc0`/`ux0` alias group to the same-folder, ancestor, reserve, protected, and read-only comparisons; the rows keep their own names, and `xmc0:data`/`xmc0:tai`/`imc0:tai` resolve to the same protected locations as their `ux0:` spellings.
  4. Leave `savedata0` out and keep the `SERVER` flag only on `ux0`, `ur0`, and `uma0`.
  5. Add the new volume cases to the icon switch and the `DRIVE RO` value; the free-space field stays unknown on every volume but `ux0`.
  6. Add the model table: `imc0:` is PCH-2000 only, `xmc0:` is a distinct-alias row, and `host0:`/`sd0:` are dev-only; the runtime `stat` hides what the model does not expose, because the SDK model call only distinguishes Vita from VitaTV.
- **Patterns to follow:** the current `VOLUMES` table and enum; `path_is_protected`; `server_resolve` and the root filter; `fileicon.c` volume cases.
- **Test scenarios:**
  - The table has 17 rows in the declared order; absent mounts are skipped.
  - The read-only set refuses writes; `ux0`, `ur0`, `uma0`, `imc0`, `grw0`, and `xmc0` stay writable.
  - The server root shows UX0, UR0, and UMA0 only; `/OS0:` is refused.
  - `ux0:` and `xmc0:` are one alias group; a copy between spellings is refused as the same volume.
  - `xmc0:data`, `xmc0:tai`, and `imc0:tai` are refused for rename, move, and delete with the same protection as `ux0:data` and `ux0:tai`.
  - `savedata0:` is absent; `app0:` stays read-only.
  - A free-space query on `ur0:` is unknown; `ux0:` keeps its value.
  - `os0:`/`vs0:` are absent when the fake refuses the root stat.
  - A PCH-1000 fake with no `imc0:` mount produces no row; a PCH-2000 fake with the mount produces the row.
  - A `xmc0:`/`host0:`/`sd0:` row appears only when the fake exposes a distinct mount.
- **Verification:** `test_path`, `test_integration`, `test_server`, `test_fileicon`, and the uistate tests pass.

### U10. Drive UI and server root

- **Goal:** Draw the full local list and the `DRIVE RO` value without changing the three-mount server surface.
- **Requirements:** R32, R57, R60, R63-R66, R69-R71.
- **Dependencies:** U9.
- **Files:** `src/ui/workspace.c`, `src/core/fileicon.c`, `src/app/worker.c`, `src/ui/actions.c`, `tools/test/test_render_workspace.c`, `tools/test/test_render_screens.c`, `tools/test/test_integration.c`, `docs/DESIGN.md`.
- **Approach:**
  1. Draw every mounted row in table order with the right icon and the `DRIVE RO` value.
  2. Disable write actions on a read-only row with `READ-ONLY MOUNT`; keep copy and reads, and keep `INSTALL` and `INSTALL ALL` enabled because the source is only read and staging is on `ux0:`.
  3. Keep the free-space field absent when unknown; the action target shows `--`.
  4. Keep the server root and its tests at three mounts.
- **Patterns to follow:** `workspace.c` volume rows and `DRIVE RO`; `uistate.c` read-only action gates; `render_workspace` seeds.
- **Test scenarios:**
  - The ALL DRIVES screen draws the full list with the expected icons and flags.
  - A PCH-1000 render has no `imc0:` row; a PCH-2000 render shows `imc0:` when the fake mounts it.
  - `os0:`/`vs0:` draw `DRIVE RO`; `ux0:` draws `DRIVE`.
  - A read-only row disables NEW FOLDER, PASTE, RENAME, MOVE, and DELETE; COPY and `INSTALL` stay enabled.
  - A VPK on `app0:` keeps `INSTALL` enabled because the source is only read.
  - `ur0:` shows no free-space number; `ux0:` shows one.
  - The server root still shows three mounts.
  - The M24 screen state is rewritten to the read-only visibility rule.
- **Verification:** the render and integration suites pass; `./tools/preview/run.sh` draws the drive list.

### U11. Power integration

- **Goal:** Hold the console awake for every active operation, let the OLED blank, follow VitaShell's single power press, and release only when the last operation ends.
- **Requirements:** R19, R41, R45-R56.
- **Dependencies:** U3, U5.
- **Files:** `src/app/worker.c`, `src/app/worker.h`, `src/app/app.c`, `src/app/app.h`, `src/main.c`, `src/platform/power.h`, `src/platform/psp2_power.c`, `CMakeLists.txt`, `tools/fake/fake_power.c`, `tools/test/test_integration.c`, `tools/test/test_app_thread_xfer.c`, `tools/test/test_ports.c`, `tools/check_worker_stack.py`, `docs/ARCHITECTURE.md`, `docs/DESIGN.md`.
- **Approach:**
  1. Add a worker `power_sync` that computes a busy predicate over the FTP machine state, the transfer queue, the folder job, the archive/create jobs, and the install job; call it once per step and call the port only on a change.
  2. The main loop calls the port's tick every 10 seconds while held; the OLED timers stay enabled.
  3. The adapter takes the PS-button lock, as VitaShell does, and releases it when the predicate clears; the OLED timers are untouched, and no power-off-menu lock is taken.
  4. Release on quit and on every terminal; a single power press follows VitaShell, and the long press is not handled.
  5. Document the new port in `ARCHITECTURE.md` and the thread note; no third thread.
- **Patterns to follow:** `worker_step` order, `worker_local_begin`, the server start/stop/quit paths, `app_tick` and `ClockPort`.
- **Test scenarios:**
  - Server ON sets the hold; STOP keeps it through `STOPPING`; OFF releases it.
  - A download, copy, move, delete, archive extract, ZIP creation, and install each set the hold; the last terminal releases it.
  - Server ON plus an install: the install end does not release while the server runs.
  - An idle screen or a preview does not hold.
  - The main loop calls the tick every 10 seconds while held and stops after release.
  - The fake power port never double-releases while a holder remains.
  - The console row covers VitaShell's single power press and the OLED blank; the long press is not handled.
- **Verification:** the integration and port suites pass; the console matrix proves the cadence and the power button.

### U12. Build, fixtures, docs, and matrix

- **Goal:** Make the three areas build, test, document, and verify as one change.
- **Requirements:** the Success Criteria and the docs duties.
- **Dependencies:** U1-U11.
- **Files:** `CMakeLists.txt`, `tools/test/run.sh`, `tools/check_worker_stack.py`, `tools/test/fixtures/install/`, `docs/DECISIONS.md`, `docs/DESIGN.md`, `docs/VERIFICATION.md`, `docs/FIXES.md`, `docs/THIRD_PARTY.md`, `docs/ARCHITECTURE.md`, `PROJECTS.md`, `AGENTS.md`.
- **Approach:**
  1. Add the three stubs, the generated header check, the install test fixtures, and the stack-gate names.
  2. Add the new decision entries: install, the full drive list/D96-M24 supersession with the model-conditional rows, and the broad power hold.
  3. Rewrite M24 and add the install, drive, and power rows from M57 onward; a model-specific mount the console cannot expose is N/A on that console, and the PCH-2000 `imc0:` row is future hardware. The drive row records the root-stat result for all 17 entries; if `os0:`/`vs0:` are refused, the row records that and the full-list expectation is superseded.
  4. Record the VitaShell `head.bin`/SHA-1 notice and the generated table provenance.
  5. Update `PROJECTS.md`, `AGENTS.md`, and the docs map for the new scope.
- **Patterns to follow:** D122/D123 docs style; D95's matrix rules; `docs/FIXES.md` statuses.
- **Test scenarios:**
  - `./build.sh` emits one VPK and the stack gate passes.
  - `./tools/test/run.sh` passes the layering, docs, and host suites.
  - `./tools/preview/run.sh` renders the card, dock, drive list, and server states.
  - The workspace link and code-fence check reports no issues.
  - The console matrix has a row for every AE; the drive row records each mount's root-stat result; `imc0:` is N/A on the PCH-1000 and is a future PCH-2000 row.
- **Verification:** the build, host gates, preview, docs check, and the console pass.

---

## Verification Contract

| Check | Command or evidence | Applies to |
|---|---|---|
| Host suites | `./tools/test/run.sh` (layering, docs, text-size, semantic, link/fence, unit and integration suites) | U1-U12 |
| Sanitizers | `./tools/test/asan.sh`, `./tools/test/tsan.sh` | U5, U8, U11 |
| Build and stack gate | `./build.sh` (one VPK, `tools/check_worker_stack.py`) | U3, U5, U11 |
| Preview | `./tools/preview/run.sh` (install card, batch card, dock, drive list, server) | U7, U10 |
| Console matrix | `./send.sh <vita-ip>` with VitaShell FTP on port 1337; D95 pass | U5-U11 |
| Docs | the workspace link and code-fence check; `docs/VERIFICATION.md` rows | U12 |

The console rows start at M57. They cover install, batch counts, update, FULL, cancel, corrupt package, remote prompt, plain download, self-update, screen-off, power-button short press, server screen-off, server-off sleep, shared hold, download/archive/copy holds, an active transfer during a promote, server denial, free-space refusal, second install, idle sleep, the model-appropriate drive list with each mount's root-stat result, `os0:`/`vs0:` visibility, read-only refusals, `savedata0:` absence, unchanged preview and extract, and the three-mount server. M24 is rewritten to the read-only visibility rule. `imc0:` is N/A on the PCH-1000; the PCH-2000 row is future hardware.

The release gate stays D33: zero `app`-class install failures and 95% completion over attempts that were neither cancelled nor network-interrupted. A failure or cancel before PROMOTE leaves no partial app and no staging content; a promote failure cleans staging and records the observed target state.

---

## Definition of Done

- U1-U12 are complete; every feature-bearing unit has its test file and scenarios.
- `./tools/test/run.sh`, `./tools/test/asan.sh`, and `./tools/test/tsan.sh` pass.
- `./build.sh` emits one uniquely named VPK and the worker stack gate passes.
- `./tools/preview/run.sh` renders the install card, batch card, dock states, drive list, and server states.
- The Product Contract is preserved as recorded in the preservation note; the new decision entries, DESIGN, ARCHITECTURE, VERIFICATION, FIXES, THIRD_PARTY, and PROJECTS reflect the change.
- The console matrix has a PASS row with evidence for every install, drive, and power scenario, except a model-specific mount the console cannot expose, which is N/A; the PCH-2000 `imc0:` row is future hardware. `verified` is not claimed without the model-appropriate rows.
- No `app`-class install failure; no partial app for a failure or cancel before PROMOTE; a promote failure records the observed target state; no staging content; no crash dump.
- Abandoned or experimental code from the implementation is removed, and the generated header passes its `--check` gate.

