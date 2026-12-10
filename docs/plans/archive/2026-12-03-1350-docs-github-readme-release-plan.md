---
title: GitHub README and v0.1.0 Release - Plan
type: docs
date: 2026-12-03
deepened: 2026-12-09
topic: github-readme-release
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# GitHub README and v0.1.0 Release - Plan

> **Revised 2026-12-08:** Local archive extraction and ZIP creation merged to
> `main` (`cba5eb3`, D122/D123). This plan now describes them as file-explorer
> capabilities, carries two archive renders, and requires the release notes to
> name the archive feature set and its limits. The archive console rows M45-M56
> remain PENDING, and no surface may claim `verified`.
>
> **Revised 2026-12-09:** VPK installation, the 17-row model-gated drive list,
> and the shared power hold merged to `main` (`e67041d`, PR #7, D124-D126). This
> plan now presents all three in the README and the release notes, grows the
> render set from nine to thirteen, and carries the same claim ceiling: M24 and
> M36-M73 stay PENDING, the promoter, savedata, self-update, drive-visibility,
> and power-cadence facts are console-only, and no surface may claim `verified`.
> The `INSTALL ALL` cap is 32, a remote VPK uses download-then-prompt, `.pkg`
> and folder installation stay out, and the source VPK is kept.
>
> **Revised 2026-12-09 (second):** The text editor merged to `main`
> (`a6716ef`, PR #9, D130-D138). This plan now presents the ninth screen in
> the README and the release notes, grows the render set from thirteen to
> fourteen, and extends
> the claim ceiling: M74-M87 stay PENDING, and the multiline 2,048-unit IME,
> the right-stick range, the 16 MB heap reading, the remote temp-plus-rename
> behavior, and the dirty/IME power hold are console-only. The preview card
> stays read-only and the editor is a file-explorer surface.

## Goal Capsule

- Objective: A visitor to the public repository can tell what VTPS does, see its major surfaces, its VPK install flow, the full drive list, the archive workflow, the text editor, and its keep-awake behavior, and install the current build from the release page without opening another document.
- Means: rewrite the landing README around current renders, including VPK installation, the model-gated drive list, the shared power hold, archive extraction and ZIP creation, and the text editor; publish v0.1.0 from current main; and let a tag-triggered workflow build and attach the VPK (KTD1, KTD2, KTD6, KTD9-KTD13).
- Product authority: `README.md`, the release page, and the repository description are the surfaces. Application behavior is unchanged; current `main` is the source of truth.
- Execution profile: `execution: code`; documentation, build script, and GitHub Actions only.
- Who finishes: the implementer merges the branch to `main`, proves the pipeline with a build-only dispatch, tags `v0.1.0`, verifies the published asset, and records the release evidence.
- Open blockers: none.

## Product Contract

### Summary

A screenshot-led public README replaces the long technical reference as the landing page. It leads with the three roles that define VTPS — File Explorer, FTP Client, and FTP Server — including VPK installation, the full local drive list, the shared keep-awake behavior, the merged local archive extraction and ZIP creation, and the merged text editor, then download, controls, app install, build, and credits, and links the deep material in `docs/`.

The same job publishes v0.1.0 from current main and adds a tag-triggered workflow that builds the VPK in the VitaSDK 2026.08 image and attaches it to the GitHub release.

### Problem Frame

The repository currently reads as a specification in progress. A visitor meets hundreds of lines of protocol, safety, and test detail before seeing a single screenshot, and there is no download path at all: no tag, no release, no VPK. The work that makes the app distinct — two live panes, folder moves, the preview card, single and batch VPK installation, the model-gated drive list, the shared keep-awake behavior, on-console archive extraction and ZIP creation, a full-screen text editor with recoverable pre-edit backups, the server — is present but buried in feature bullets. The page cannot show that a downloaded VPK now becomes an app bubble, that a config file can be fixed on the console with a backup, or that the server and a long install survive a blank screen.

That costs the project the first thirty seconds of every visit. Someone who could install the build and report a hardware result leaves instead, and the console verification matrix stays empty for lack of testers.

### Key Decisions

- **Current main is the only source the page and the release describe.** VPK installation, the model-gated drive list, the shared power hold, archive extraction and ZIP creation, and the text editor are merged to `main` and are described as shipped; their console-only limits and the pending matrix rows are stated. Governs R1-R5, R9, R15-R20.
- **Three major roles carry the page; install, drives, the preview card, archives, and the text editor belong to the file explorer, and the power hold is cross-role behavior.** (session-settled: user-directed — chosen over adding a fourth role for installation: a VPK row is a file-explorer row, the drive list is the file explorer's root, and the hold spans the roles rather than naming a new one.) Fourteen renders cover the roles, the install card, the full drive list, the archive workflow, the install dock, and the text editor; secondary screens stay text-only. Governs R3, R4, R15-R20.
- **The install copy states the shipped boundaries, not the roadmap.** One confirmation; staged extraction on `ux0:`; the Vita package utility; the source VPK kept; `INSTALL ALL` for more than one marked VPK with a 32-package cap and a self-update last; a remote VPK downloads first and prompts; `.pkg` and folder installation are refused. Governs R9, R15, R16.
- **The editor copy names the recovery promise and the caps.** The page says the preview's `[□] EDIT` and the ACTIONS `EDIT` row open one editor; the first save writes a `.vtps.bkp` pre-edit copy for a local `ur0:` or `tai` file; a remote original is kept in a server-private backup leaf; every save is a temp plus rename; local and remote files cap at 16 MB and 5 MB; and the page names the overlong-line refusal, `PATH BUSY`, and the dirty/IME keep-awake. It does not promise hardware IME, right-stick, heap, or remote-rename behavior. Governs R20.
- **The drive copy is model-gated and read-only where the console is.** The page names the mounted volumes, says `savedata0:` stays out, marks the system/dev mounts read-only, keeps the server at three mounts, and never promises a row the model does not expose. Governs R17.
- **The power copy describes behavior, not a screen.** The page says the server, a transfer, a copy/move/delete, an archive job, an install, or a dirty text editor with the system text-entry dialog open keeps the console awake; the OLED may blank and a manual power press is the console's normal standby and is not intercepted (D129); the console sleeps after the last operation; the long press is not handled. Governs R18.
- **The claim ceiling covers the new console rows.** M24 and M36-M87 stay PENDING; the promoter, savedata preservation, self-update survival, drive visibility, the power-button cadence, the multiline 2,048-unit IME, the right-stick range, the 16 MB heap reading, and the remote temp-plus-rename behavior are console-only facts, so the page and the notes state them as untested rather than borrowing a hardware result. Governs R9, R19, R20.
- **Screenshots are host renders from the released commit, labelled as renders.** No hardware captures exist, and a design mockup from an older type pass would misrepresent the app. Governs R5.
- **v0.1.0 is a normal release with an honest verification note.** (session-settled: user-directed — chosen over a pre-release or delaying for the console pass: current main is installable now and the page should not hide it behind a later build.) Governs R9.
- **Releases publish from a tag-triggered workflow.** (session-settled: user-directed — chosen over a local one-command release or a manual upload: future tags should publish without the maintainer's machine.) Governs R10-R13.
- **Release builds use their own build-number namespace.** A clean checkout makes `build.sh` increment the committed number, so a tagged build would otherwise reuse a local number. Governs R12.
- **The technical reference moves behind links rather than disappearing.** (session-settled: user-directed — chosen over keeping the full spec on the page: the landing page must be scannable while the evidence stays in `docs/`.) Governs R4, R6.

### Requirements

**Public page**

- R1. The README opens with the VTPS name, VitaFTPShell as the app name, the line “A Vita File Explorer + FTP Client & Server”, and a hero render of the workspace with an active transfer.
- R2. A Download section points at the latest GitHub release, names the VPK, the PS Vita 3.65 Enso target, and Enable Unsafe Homebrew, and offers a build-from-source fallback when no release is available.
- R3. The page presents the three major roles — File Explorer, FTP Client, and FTP Server — with fourteen renders: the workspace and its active transfer dock, the workspace with both lanes running, the local file explorer with a second local view, the preview card inside the file explorer, the folder-transfer conflict, the remote clipboard, the server, the archive `COMPRESS TO ZIP` ledger, the archive card's `[□] EXTRACT` state, the single VPK install card, the marked-batch install card, the full model-gated drive list, the install dock in its `PROMOTING` state, and the text editor with an edited local file, its six-command rail, and the dirty marker.
- R4. Saved sites, controls, app install, build, an under-the-hood summary, limits, credits, and license stay compact; the anonymous read-write server exposure and the `ur0:tai/boot_config.txt` denial are stated; the file-explorer copy describes VPK installation, the model-gated drive list, archive behavior, and text editing; the archive limits are named (local extraction of the recognised archive families — ZIP family, TAR, single gzip/bzip2/zstd streams, RAR, ISO 9660, and LHA — with encrypted RAR/7z refused; a `.vpk` lists, extracts as a ZIP, and installs through the package utility; `.pkg` and folder installation stay out; one deflated unprotected ZIP for creation; ZipCrypto reads through the password prompt; AES creation/decryption unavailable on the current VitaSDK libarchive; 7z/XZ unsupported without LZMA); the power behavior is named (the server, a transfer, a copy/move/delete, an archive job, an install, or a dirty editor with the system text-entry dialog open keeps the console awake; the OLED may blank; a manual power press is the console's normal standby and is not intercepted (D129); the console sleeps after the last operation; the long press is not handled); the full safety model, architecture, verification, and decisions are linked.
- R5. Every one of the fourteen screenshots is a 1920×1088 render from `tools/preview/run.sh <dir> 2` at the released commit, carries descriptive alt text, and is labelled as a host render whose reading-zone type is a Spleen stand-in rather than the shipped PVF raster.
- R6. The README keeps the shared status block identical to `AGENTS.md` and `docs/PROJECT.md` after the documentation gate normalizes the board and evidence link targets, and makes no `verified` claim.
- R7. Every README link and image resolves, and the README passes the documentation gate.

**Repository front page**

- R8. The repository description becomes “A Vita File Explorer + FTP Client & Server”, and the topic set keeps its existing entries while gaining `file-explorer`.

**Release**

- R9. A `v0.1.0` tag and a normal GitHub release exist from current main, with exactly one VPK attached and notes naming the build number, the included feature set (VPK installation with the batch, self-update-last, and remote download-then-prompt rules; the model-gated drive list; the shared power hold; local archive extraction and ZIP creation with the ZipCrypto read prompt and the AES creation/decryption refusal; the text editor with its `.vtps.bkp` pre-edit copy, server-private remote backup, find/replace, and safe saves), the Unsafe Homebrew install requirement, and the pending console verification, including M24 and M36-M87 (archive M45-M56; install, drive, and power M57-M73; editor M74-M87).
- R10. A tag-triggered workflow builds in the VitaSDK 2026.08 image, runs the host suites, and attaches the VPK to the release for the pushed tag.
- R11. The same workflow can run manually without publishing, so the build path is proven before a tag exists.
- R12. Release builds use a dedicated build-number range that cannot collide with the committed local `BUILD_NUMBER`, and the VPK filename carries that number.
- R13. A failed build or a missing VPK publishes nothing and leaves any existing release untouched.
- R14. A release procedure document is added under `docs/`, indexed in `docs/README.md`, and a numbered decision records the CI build-number namespace.
- R15. The page presents VPK installation as a file-explorer capability: Cross or ACTIONS `INSTALL` on a local `.vpk` opens one confirmation with the app name, title ID, version, category, unpacked size, permission class (`FULL` marked with the red diamond and red value), install or update state, and source path; an update names both the installed and package versions; and the job stages the extraction on `ux0:`, hands it to the Vita package utility, keeps the source VPK, and reports `INSTALL`, `PROMOTING`, and `INSTALLED`/`UPDATED` in the dock. The page also presents `INSTALL ALL` for more than one marked `.vpk` (32-package cap, one confirmation, up to sixteen names, non-VPK marks and the cursor ignored, sequential, package failures counted, a self-update last with the restart notice), and a remote `.vpk` as download-then-prompt; a plain download never opens the install card.
- R16. The page states that `.pkg` rows and folders are not installable, that `.pkg` keeps its narrower refusal, that uninstall and app management are out, and that the source VPK is never deleted by the install.
- R17. The page presents the model-gated local drive list: the 17 table rows in order, only the mounts the console exposes, `os0:`/`vs0:`/`sa0:`/`pd0:`/`vd0:`/`tm0:`/`ud0:`/`sd0:`/`host0:`/`gro0:`/`app0:` read-only, `ux0:`/`ur0:`/`uma0:`/`imc0:`/`grw0:`/`xmc0:` writable, `savedata0:` absent, `imc0:` PCH-2000-only, and the server still at `ux0:`, `ur0:`, and `uma0:` only. `DRIVE RO` labels the read-only rows, `imc0:`/`xmc0:`/`ux0:` form one alias group for same-volume refusals, and free space on every volume but `ux0:` is unknown.
- R18. The page presents the shared power hold as behavior: the server when on, a download or upload, a copy/move/delete, an archive extract or ZIP creation, an install, and a dirty text editor or open system text-entry dialog keep the console awake; the OLED may blank and a manual power press is the console's normal standby and is not intercepted (D129); the console sleeps after the last operation; the hold is process-scoped with no daemon or plugin; the long press is not handled.
- R19. The page and the release notes never claim `verified`, never present the host install, drive, power, or editor tests as console evidence, and name the console-only facts: package-utility behavior, savedata preservation on update, self-update survival, model-gated drive visibility, the single-power-press cadence, the multiline 2,048-unit IME, the right-stick range, the 16 MB heap reading, and the remote temp-plus-rename behavior.
- R20. The page presents the text editor as a file-explorer capability: the preview card's `[□] EDIT` and the ACTIONS `EDIT` row open one full-screen editor for a local or remote UTF-8 text file; the page names the six-command rail (FIND, REPLACE, SAVE, REVERT, INSERT, DELETE), literal find and replace with a `MATCH CASE` toggle, whole-line insert and delete, and the line-list editing model; it states that the first save of a session writes a `<name>.vtps.bkp` pre-edit copy for a local `ur0:` or `tai` file, that a remote original is kept in a server-private backup leaf the anonymous server cannot read, write, list, or delete, and that every save is a temp plus rename that leaves the original intact on failure; it names the 16 MB local and 5 MB remote caps, the `LINE TOO LONG` refusal that keeps an overlong line visible and pannable, `PATH BUSY` while the file is open, and the dirty/IME keep-awake; and it states that the preview card stays read-only and that the editor is reached from it rather than inside it.

### Key Flows

- F1. Visitor to install
  - **Trigger:** Someone reaches the repository from a link or search.
  - **Steps:** Read the pitch, scan the renders, see that the app installs VPKs, lists the console's drives, edits a config file with a recoverable backup, and keeps working with the screen off, open Download, pick the VPK from the latest release, install with Unsafe Homebrew enabled.
  - **Outcome:** The visitor knows what the app does and has the current build without reading a plan.
  - **Covers:** R1-R5, R9, R15-R20.
- F2. Maintainer to publish a tag
  - **Trigger:** A release-worthy commit is on main.
  - **Steps:** Push a `v*` tag; the workflow builds and tests; the release appears with the VPK attached.
  - **Outcome:** The tag is the only manual action.
  - **Covers:** R9, R10, R12, R13.
- F3. Maintainer to prove the build path
  - **Trigger:** The workflow is new or the toolchain image changed.
  - **Steps:** Run the workflow manually on `main`; inspect the built VPK as a run artifact.
  - **Outcome:** No release is created, and the build path is known before a tag.
  - **Covers:** R11, R13.
- F4. Visitor reads the install, drive, power, and editor behavior
  - **Trigger:** The visitor wants to know whether the app can finish a downloaded homebrew package, survive a blank screen, or edit a config file safely.
  - **Steps:** Open the File Explorer group, read the install card and batch renders and the install copy; read the drive-list render and the read-only/save-data rules; read the keep-awake paragraph and the install dock render; read the text-editor render and the editing copy.
  - **Outcome:** The visitor knows the shipped boundaries and the console-only unknowns without reading a plan.
  - **Covers:** R4, R15-R20.
- F5. Visitor edits a config file
  - **Trigger:** The visitor wants to change an INI value or a `tai` config without a PC.
  - **Steps:** Open the text preview's `[□] EDIT` or the ACTIONS `EDIT` row, change a line through the system text-entry dialog, find or replace a term, and save; the first save writes the pre-edit backup, and the dock reports `SAVING` then `SAVED`.
  - **Outcome:** The file holds the new bytes, the backup holds the pre-edit bytes, and the visitor knows the editor's caps and refusals.
  - **Covers:** R4, R18, R20.

### Acceptance Examples

- AE1. Documentation gate
  - **Covers R6, R7.**
  - **Given** the rewritten README,
  - **When** the documentation gate runs,
  - **Then** it reports no broken links, no unresolved image, non-empty alt text on every render, and a status block identical to the other two owners after link normalization.
- AE2. Feature truthfulness
  - **Covers R3, R5, R15-R18, R20.**
  - **Given** the screenshot set rendered from the released commit,
  - **When** the page is reviewed against the tree,
  - **Then** every image matches that commit: the install renders show the shipped single and batch cards and the dock; the drive render shows only mounted, model-appropriate rows; the archive renders show only the shipped extraction and ZIP creation; the editor render shows the shipped ninth screen with its rail and dirty marker; and no image shows AES password creation, a password-creation card, `.pkg` installation, or any other feature not on `main`.
- AE3. Tagged release
  - **Covers R9, R10, R12.**
  - **Given** a pushed `v0.1.0` tag and a green build,
  - **When** the workflow finishes,
  - **Then** the release exists, is not marked pre-release, and carries exactly one VPK whose build number is outside the local range.
- AE4. Failed build
  - **Covers R13.**
  - **Given** a build or host-suite failure on a tag,
  - **When** the workflow ends,
  - **Then** no release is created and no partial asset is published.
- AE5. Manual run
  - **Covers R11.**
  - **Given** a manual workflow run with publication off,
  - **When** it finishes,
  - **Then** the VPK is available as a run artifact and no release exists.
- AE6. Status honesty
  - **Covers R6, R9, R19.**
  - **Given** the README and release notes,
  - **When** their claims are compared with `docs/VERIFICATION.md`,
  - **Then** neither makes a `verified` claim, both say the console matrix is pending including M24 and M36-M87, and both name the AES creation/decryption limit, the ZipCrypto read path, and the console-only promoter, savedata, self-update, drive-visibility, power-cadence, IME, right-stick, heap, and remote-rename facts.
- AE7. Install copy boundaries
  - **Covers R15, R16.**
  - **Given** the README and release notes,
  - **When** their install copy is checked against the parity plan,
  - **Then** they name one confirmation, the batch cap of 32, the self-update-last rule, the remote download-then-prompt path, the kept source VPK, the `.pkg` and folder refusals, and the absence of uninstall/app management, and they do not claim savedata preservation or self-update survival.
- AE8. Drive copy boundaries
  - **Covers R17.**
  - **Given** the drive render and the page copy,
  - **When** they are checked against D125,
  - **Then** the table order, the read-only and writable classes, the `savedata0:` exclusion, the `imc0:` model gate, the alias group, and the three-mount server rule match; no row is promised on a model that does not expose it, and non-`ux0:` free space is unknown.
- AE9. Power copy boundaries
  - **Covers R18, R19.**
  - **Given** the page's keep-awake paragraph and the install dock render,
  - **When** they are checked against D126,
  - **Then** they name the server, transfer, copy/move/delete, archive, install, and dirty-editor/IME holders; the OLED blank; the manual power press as the console's standby (D129); the sleep-after-last rule; the process scope; and the unhandled long press, and they do not present the host power test as console evidence.
- AE10. Editor copy boundaries
  - **Covers R19, R20.**
  - **Given** the README and release notes,
  - **When** their editor copy is checked against the text-editor plan and D130-D138,
  - **Then** they name the two entry points, local and remote UTF-8 editing, literal find/replace with `MATCH CASE`, the `.vtps.bkp` scope for `ur0:` and `tai`, the server-private remote backup, temp-plus-rename saves, the 16 MB/5 MB caps, the overlong-line refusal, `PATH BUSY`, and the dirty/IME hold, and they do not present the host IME, right-stick, heap, or remote-rename tests as console evidence.

### Scope Boundaries

**Deferred for later**

- Archive editing, the 7z/XZ unlock, and remote archive chaining stay out; they remain sub-features or later work, not a new major role.
- `.pkg`, PSM, PSP, and folder installation; installing from a remote batch; uninstall and app management; a save-data browser; a package icon in the install card; a deeper unsafe-import scan; delta or patch updates; automatic source deletion; installing from a network stream; and launching the app after install.
- Editor extras — per-action undo and redo, syntax highlighting, multiple files or tabs, new-file creation, binary/hex editing, folder-wide find and replace, and remote editing above 5 MB — stay out; they remain sub-features or later work.
- Hardware screenshots and updated console claims, after the verification pass.
- A changelog page beyond the release notes.
- A repository social-preview image, which needs a manual upload in the GitHub UI.

**Outside this job**

- Any change to application behavior, protocol support, or the nine screens.
- FTPS, SFTP, HTTP, WebDAV, or SMB.
- A website, wiki, Discord, donation page, issue templates, or code signing.
- Paid GitHub features.
- Rewriting the architecture, design, decisions, or verification documents.
- Claiming AES password creation, AES decryption, 7z/XZ extraction, `.pkg`/folder installation, uninstall/app management, or any behavior not on `main`.
- Claiming the promoter, savedata, self-update, drive visibility, power cadence, multiline 2,048-unit IME, right-stick range, 16 MB heap reading, or remote temp-plus-rename behavior is verified, or exposing `os0:`/`vs0:`/save data to the anonymous server.
- A background install daemon or a boot-time server; bypassing the Vita package utility.

<!-- ce-section: work-relationships -->

### How This Work Fits Together

This plan owns the public page, the release pipeline, and the v0.1.0 publication. VPK installation, the model-gated drive list, and the shared power hold are merged to `main` and join the file-explorer group and the cross-role behavior; archive extraction and ZIP creation and the text editor are merged too. None adds a fourth major role.

- VPK installation — merged to `main` (`e67041d`, D124); its page copy, two card renders, install-dock render, release-note feature set, and `.pkg`/folder/savedata limits are part of this plan. Console rows M57-M73 remain PENDING.
- The model-gated drive list — merged to `main` (`e67041d`, D125); its page copy, full-drive render, read-only classes, `savedata0:` exclusion, alias group, and the three-mount server rule are part of this plan. M24 and the drive rows remain PENDING; `imc0:` is N/A on the PCH-1000.
- The shared power hold — merged to `main` (`e67041d`, D126); its page copy and the install-dock render carry it, and the power rows M57-M73 remain PENDING.
- Archive extraction and ZIP creation — merged to `main` (`cba5eb3`, D122/D123); their page copy, two renders, release-note feature set, and AES/ZipCrypto limits are part of this plan. Console rows M45-M56 remain PENDING.
- The text editor — merged to `main` (`a6716ef`, D130-D138); its page copy, one render, release-note feature set, and the `.vtps.bkp`/private-leaf/IME/heap limits are part of this plan. Console rows M74-M87 remain PENDING.
- Archive editing and the 7z/XZ unlock — future work; not part of the v0.1.0 page or release.
- Console verification (D95 pass) — can proceed independently; the release notes stay host-only until it lands.
- Hardware screenshots — depend on the console pass and replace the host renders later.

### Dependencies / Assumptions

- GitHub Actions and Releases are free for public repositories, and the `gh` CLI is authenticated with `repo` and `workflow` scopes.
- The `vitasdk/vitasdk:2026.08-20261203` image, pinned by digest, supplies the compiler, `libvita2d`, and the codec libraries the VPK links.
- The tagged commit is on `main` and already carries the release workflow.
- The repository has no tags and no releases today.
- Archive extraction and ZIP creation are on `main` (`cba5eb3`, D122/D123); their console rows M45-M56 are PENDING, and the release notes must say so.
- VPK installation, the model-gated drive list, and the shared power hold are on `main` (`e67041d`, D124-D126); their console rows M57-M73 (and the rewritten M24) are PENDING.
- The text editor is on `main` (`a6716ef`, D130-D138); its console rows M74-M87 are PENDING, and the release notes must say so.
- The preview already carries the editor states (`text-editor`, `text-editor-rail`, `text-editor-dirty`, `text-editor-overlong`, `text-editor-find`, `text-editor-replace`, `text-editor-session`) at the released commit, so the README render needs no new preview code.
- The preview state set can be extended with the install card, batch card, full drive list, and install dock; `tools/test/test_render_screens.c` already covers those card and dock states, so the preview copies the same settled `UiState`.
- `.pkg` and folder installation stay out; the source VPK is kept; `INSTALL ALL` is local-only with a 32-package cap; a self-update runs last.
- The documentation gate requires an inventory row for a new plan and an ownership row for a new documentation file.

### Success Criteria

- A cold visitor can answer what the app is, what it looks like, and how to install it without leaving the README.
- The page names VPK installation (single, batch, remote download-then-prompt, kept source, `.pkg`/folder refusals), the model-gated drive list (17 rows, read-only classes, `savedata0:` absent, three-mount server), and the shared power hold (keep-awake, OLED blank, the manual power press as the console's standby (D129), sleep after the last operation), and the new renders match the shipped UI.
- The page names local archive extraction and ZIP creation, including the ZipCrypto read path and the AES creation/decryption limit, and the archive renders match the shipped UI.
- The page names the text editor (both entry points, local and remote editing, find/replace with `MATCH CASE`, the `.vtps.bkp` and server-private backups, temp-plus-rename saves, the 16 MB/5 MB caps, the overlong-line refusal, `PATH BUSY`, and the dirty/IME hold), and the editor render matches the shipped UI.
- The latest release page carries exactly one VPK, and its notes do not overclaim verification or what the install, drive, power, archive, or editor features can do.
- The manual workflow run is green before v0.1.0 is tagged.
- `tools/test/run.sh` passes with the rewritten README, the new releasing document, and the new decision.
- No published surface claims the project is `verified`; the shared status block's honest `not verified` denial stays.
- No published surface claims savedata preservation, self-update survival, package-utility behavior, drive visibility, the power cadence, multiline IME behavior, the right-stick range, the 16 MB heap reading, or the remote temp-plus-rename behavior without hardware evidence.

### Sources / Research

- `README.md` — the current landing page and its shared status block.
- `tools/check_docs.py` and `tools/docsguard/` — link, inventory, ownership, build-token, and status-block rules.
- `tools/preview/run.sh` — scale-2 renders at 1920×1088 from the real draw layer.
- `build.sh` — source hash, build-number reuse, and the single-artifact rule.
- `.github/workflows/ci.yml` — the existing host-suite job and action versions.
- `docs/THIRD_PARTY.md` — the vendored fonts, icons, graphics, and linked codecs, including libarchive, for credits.
- `docs/VERIFICATION.md` — the console matrix that limits what the release notes may claim, including M24 and M36-M87 (archive M45-M56; install, drive, and power M57-M73; editor M74-M87).
- `docs/DESIGN.md` — the settled screen states used by the renders, including the ACTIONS archive and install rows, the floating card, the install card body, the dock phases, the full drive list, and the password prompt.
- `docs/plans/archive/2026-12-03-0915-feat-archive-extract-zip-create-plan.md` and `docs/DECISIONS.md` D122/D123 — the shipped archive scope, ZipCrypto read path, and AES stop condition.
- `docs/plans/archive/2026-12-08-2225-feat-vpk-install-plan.md` and `docs/DECISIONS.md` D124-D126 — the shipped install, drive, and power scope, the 32-package batch, the remote download-then-prompt path, the model-gated table, and the shared hold.
- `docs/plans/2026-12-09-1036-feat-text-editor-plan.md` and `docs/DECISIONS.md` D130-D138 — the shipped editor scope, the worker-owned buffer, the `.vtps.bkp` sidecar and private leaf, the IME carriers, the ninth screen, the save and queued-cancel rules, and the mid-save refusal.
- `docs/VERIFICATION.md` M74-M87 — the pending editor rows.
- `src/core/textbuf.c`, `src/core/editplan.c`, `src/ui/texteditor.c`, `src/app/worker.c`, and `docs/design/2026-12-09-text-editor.html` — the shipped editor buffer, backup and save policy, screen, job, and design sheet the render and copy describe.
- `docs/VERIFICATION.md` M24/M57-M73 — the pending install, drive, and power rows and the rewritten M24.
- `src/core/install.c`, `src/core/sfo.c`, `src/core/pkg_header.c`, `src/core/path.c`, `src/app/worker.c`, `src/ui/confirm.c`, `src/ui/dock.c`, and `src/platform/psp2_power.c` — the shipped install validation, the 17-row table, the install card/dock, and the power adapter the renders and copy describe.
- VitaSDK Docker image documentation — `vitasdk/vitasdk:2026.08-20261203` as the CI toolchain.
- mGBA and Vita3K READMEs — structural references for a project landing page; no text is reused.

---

## Planning Contract

Product Contract preservation: changed — R2-R6, R9, F1, AE1, AE2, AE6: review clarifications add the build-from-source fallback, group the preview card inside the file explorer, keep the required safety statements, add alt text and render provenance, compare the status block after link normalization, and use claim-level verification wording; the 2026-12-08 revision adds the merged archive extraction and ZIP creation to the page, renders, release notes, and claim ceiling, and records the AES/ZipCrypto limits; the 2026-12-09 revision adds the merged VPK installation, model-gated drive list, and shared power hold to the page, renders, release notes, and claim ceiling (new R15-R19, F4, AE7-AE9), removes VPK installation from deferred work, and records the console-only promoter, savedata, self-update, drive-visibility, and power-cadence limits; the 2026-12-09 (second) revision adds the merged text editor to the page, renders, release notes, and claim ceiling (new R20, F5, AE10), grows the render set to fourteen, and records the console-only multiline-IME, right-stick, heap, and remote-rename limits; no application change.

### Key Technical Decisions

- KTD1. **Release publication is one `gh release create` transaction, with a stale-draft preflight and a fail-closed published-release check.** `gh` creates a draft, uploads the asset, and publishes it, and deletes the draft when the upload or publish fails; hand-rolling create-then-upload can leave a public release with no asset. A missing release is created, a stale draft is deleted and recreated, and an existing published release stops the job. Governs R9, R13.
- KTD2. **The pipeline is three jobs: reusable host tests, container build, host publish.** The `vitasdk/vitasdk:2026.08-20261203` image, pinned by digest, has the Vita toolchain but not the host development headers the suites compile against, so the suites stay on `ubuntu-latest`; the build runs in the SDK container; the publish job runs on the host with `contents: write` only. `ci.yml` and the release workflow call the same reusable test workflow. Governs R10, R11, R13.
- KTD3. **CI seeds the existing build counter instead of adding an override.** The build job writes `999999 + GITHUB_RUN_NUMBER` into `BUILD_NUMBER`, removes `.source-stamp`, and runs the unchanged `build.sh`, which increments to `1000000 + GITHUB_RUN_NUMBER`; the job reads the number back and asserts the VPK name. A release asset whose `-b<number>` already exists in any release stops publication. A `build.sh` override was rejected as a second number path that bypasses the committed counter; a committed source stamp was rejected because it ships the author's local number and makes two CI runs of one commit indistinguishable; commit count was rejected because it is not monotonic across merges and restarts on a history rewrite. Governs R12.
- KTD4. **Release notes are generated after the build from a fixed claim ceiling.** They name the tag, the exact asset, the included feature set (VPK installation with the batch, self-update-last, and remote download-then-prompt rules; the model-gated drive list; the shared power hold; local archive extraction and ZIP creation with the ZipCrypto read prompt and the AES creation/decryption refusal; the text editor with its `.vtps.bkp` pre-edit copy, server-private remote backup, find/replace, and safe saves), the host-suite result, and the Unsafe Homebrew install requirement, state that the console matrix is pending including M24 and M36-M87 (archive M45-M56; install, drive, and power M57-M73; editor M74-M87), and never borrow an earlier hardware build, claim `verified`, or imply a hardware test. Governs R9, R19, R20.
- KTD5. **The README names the VPK pattern, not an exact build filename.** The documentation gate reserves `vitaftpshell-vN.NN` and `bNNN` tokens for `PROJECTS.md`, `docs/VERIFICATION.md`, `docs/FIXES.md`, `docs/DECISIONS.md`, and dated plans; the release page carries the exact asset. Governs R2, R7.
- KTD6. **Screenshots are main-truth renders stored flat in `docs/design/` with one index row each and descriptive alt text.** The set is `workspace-active` (hero), `workspace-two-lanes`, `workspace-local-local`, `confirm-conflict`, `preview-text`, `actions-remote-armed`, `server-on-client`, `actions-local-compress`, `preview-archive-root`, `confirm-install`, `confirm-install-batch`, `workspace-drives-full`, `dock-promoting`, and `text-editor-dirty`; the preview card, the install flow, the archive workflow, and the text editor sit inside the file-explorer group, and the power hold is described in the text and visible through the install dock and dirty-editor renders. The images show only the shipped paths: the install images show `.vpk`, never `.pkg`; the drive image shows only mounted rows; the archive images never show AES password creation or a password-creation card. Captions name the Spleen reading-zone stand-in. Governs R3, R5.
- KTD7. **Manual dispatch is build-only by default; publication requires a tag ref and `publish=true`.** The workflow must be on `main` before the dry run; the tag follows the merge. A failed tag run recovers by dispatching on the tag with publication on. Governs R11, R13.
- KTD8. **Pin the dated image by digest and record its verified contents.** `2026.08` is rebuilt, and a date tag is still a mutable Docker tag; resolve `2026.08-20261203` to its digest, use `vitasdk/vitasdk@sha256:<digest>` in the workflow, and record the digest and package set in the release procedure after the first successful build. The build itself is the gate; a missing tool or library fails before publication. Governs R10.
- KTD9. **The parity features join the three roles rather than adding a fourth.** VPK installation, the drive list, and the text editor are file-explorer surfaces; the power hold is cross-role behavior. The README adds no new role section, the text editor's ninth screen sits inside the file-explorer group, and the release notes present the features under the existing roles. Governs R3, R4, R15-R18.
- KTD10. **The install copy names the shipped boundaries and the kept source.** The page says one confirmation, the 32-package batch, `INSTALL ALL` local-only, the self-update-last rule, the remote download-then-prompt path, the kept source, and the `.pkg`/folder refusals. It does not promise savedata preservation or self-update survival; those are console rows. Governs R15, R16, R19.
- KTD11. **The drive copy is model-gated and conservative.** The page names the 17 table rows in order, says a row appears only when the console mounts it, marks the system/dev mounts read-only, keeps `savedata0:` out, and keeps the server at three mounts. `imc0:` is PCH-2000-only; `os0:`/`vs0:` visibility stays `[C]`. Governs R17.
- KTD12. **The power copy describes the observable behavior, not the implementation.** The page says the console stays awake for the server, a transfer, a copy/move/delete, an archive job, an install, or a dirty editor with the system text-entry dialog open; the OLED may blank; a manual power press is the console's normal standby and is not intercepted (D129); the console sleeps after the last operation; the long press is not handled. It does not name the PS-button lock or the ten-second tick as a user-facing feature. Governs R18.
- KTD13. **The editor copy names the recovery promise and the caps.** The page says the preview's `[□] EDIT` and the ACTIONS `EDIT` row open one editor; the first save writes a `.vtps.bkp` pre-edit copy for a local `ur0:` or `tai` file; a remote original is kept in a server-private leaf; every save is a temp plus rename; local and remote files cap at 16 MB and 5 MB; and the overlong-line refusal, `PATH BUSY`, and the dirty/IME hold are named. It does not present the host IME, right-stick, heap, or remote-rename tests as console evidence. Governs R20.

### High-Level Technical Design

The release path is a single pipeline with three independent gates: the host suite, the VPK build, and the publication state. A failure at any gate leaves no public release.

```mermaid
flowchart TB
  A["Tag v0.1.0"] --> H["Host tests on ubuntu-latest"]
  B["Manual dispatch, publish=false"] --> H
  H --> C{"Host suites green?"}
  C -- no --> X["No release"]
  C -- yes --> D["Build in the pinned vitasdk image"]
  D --> E{"One VPK and unused build number?"}
  E -- no --> X
  E -- yes --> F["Publish job on ubuntu-latest"]
  F --> G{"Release state for the tag"}
  G -- missing --> P["gh release create with the VPK"]
  G -- stale draft --> Q["Delete draft, then create"]
  G -- published --> X
  P --> R["Verify exactly one .vpk asset"]
  Q --> R
  R --> S["Published release"]
```

The build job seeds the CI-only counter, runs the existing build script, and asserts that exactly one VPK exists and that its filename carries the number in `BUILD_NUMBER`. The publish job downloads that single artifact and hands it to `gh release create`, which owns the draft-upload-publish transaction.

The page's feature copy is bounded by the evidence, not by the roadmap:

| Page claim | Render | Evidence and ceiling |
|---|---|---|
| VPK installation, single and batch | `confirm-install`, `confirm-install-batch`, `dock-promoting` | D124; host card/dock tests; M57-M73 PENDING; savedata, self-update survival, and promoter behavior are console-only |
| Model-gated drive list | `workspace-drives-full` | D125; host path/UI tests; M24/M57-M73 PENDING; `imc0:` N/A on PCH-1000; `os0:`/`vs0:` visibility `[C]` |
| Shared power hold | text in the File Explorer group; `dock-promoting` | D126; host predicate/tick tests; M57-M73 PENDING; the button cadence is console-only |
| Archive extraction and ZIP creation | `actions-local-compress`, `preview-archive-root` | D122/D123; host archive tests; M45-M56 PENDING; AES creation/decryption unavailable |
| Text editor, local and remote | `text-editor-dirty` | D130-D138; host buffer/job/UI tests; M74-M87 PENDING; the multiline IME, right-stick range, 16 MB heap, and remote rename are console-only |

### Assumptions

- The `vitasdk/vitasdk:2026.08-20261203` image exists, can be resolved to a digest, and carries the full 2026.08 catalogue; the first build is the proof, and a missing package is a blocked run, not a reason to weaken the gate.
- The `v0.1.0` tag points at the merge commit on `main`, and the workflow file is already on that commit.
- The `gh` version on `ubuntu-latest` supports `gh release view --json isDraft`, `gh release create --verify-tag` with assets, and `gh release upload`.
- The docs gate has no growth allowance; every new finding is fixed in the change, never baselined.
- The released commit contains the merged archive feature (`cba5eb3`); its console rows M45-M56 are PENDING, and the AES creation/decryption refusal is stated rather than hidden.
- The released commit contains VPK installation, the model-gated drive list, and the shared power hold (`e67041d`, D124-D126); their console rows M57-M73 and the rewritten M24 are PENDING.
- The released commit contains the text editor (`a6716ef`, D130-D138); its console rows M74-M87 are PENDING.
- The editor render is a settled `UiState` already in `tools/preview/preview.c`; the README job copies it like the install states.
- The four new preview states can be added inside the existing `tools/preview/preview.c` by copying the settled `UiState` from `tools/test/test_render_screens.c`; no application code changes.

### Risks & Dependencies

- The moving `2026.08` tag can change under a release; pin the dated image by digest and record it.
- A container job defaults to `sh`; every run step in the build job sets `shell: bash`.
- `actions/download-artifact` is at major 8, not 7; a copied `@v7` fails at runtime.
- A recreated workflow restarts `GITHUB_RUN_NUMBER`; the asset-name collision check is the guard.
- The README cannot carry exact build tokens; the release notes are the only place that names the exact asset.
- The archive feature is host-tested only; M45-M56 are PENDING and the current VitaSDK libarchive cannot do AES creation or decryption. The page and notes state that limit and never present the host AES tests as a console claim.
- The parity features are host-tested only: the promoter, savedata, self-update survival, drive visibility, and power cadence are console rows. The page and notes state that rather than presenting the host tests as hardware evidence.
- The editor is host-tested only: the multiline 2,048-unit IME, the right-stick range, the 16 MB heap reading, the remote temp-plus-rename behavior, and the dirty/IME power hold are console rows. The page and notes state that rather than presenting the host tests as hardware evidence.
- The editor copy must not promise that the preview card edits in place, that every file gets a `.vtps.bkp`, or that the anonymous server can see the backup or the private leaf.
- The editor's remote save needs RNFR/RNTO over an existing target; a server that refuses is a refusal, not a silent overwrite, and the copy says so.
- The 16 MB local cap depends on the heap measurement; the page states the cap as the shipped limit with the console reading pending.
- M24 is rewritten to the model-gated read-only visibility rule; `imc0:` is N/A on the PCH-1000 and the PCH-2000 row is future hardware. The drive copy must not promise every row on every console.
- The install copy must not say a `.vpk` is never installed (the old archive-only line), and must not promise savedata or self-update survival.
- The drive copy must not expose `savedata0:` or imply the server's three-mount list widened.
- The power copy must not promise that a long press is handled or that the console never sleeps; it sleeps after the last operation.
- `INSTALL ALL` is capped at 32 packages and lists sixteen names on the card; the README carries the cap, not a promise of unlimited batches.
- The host preview draws the Spleen stand-in, not the shipped PVF raster; captions say “host render”, never “hardware screenshot”.
- The release VPK's build number differs from `BUILD_NUMBER`, so `send.sh` refuses it; the procedure copies the asset to `ux0:data` for a hardware session.
- The tag `v0.1.0` and `VITA_VERSION` `01.00` differ; the notes state the mapping.
- The `releases/latest` link is dead until the release is published; the Download section carries a build-from-source fallback, and the link is verified after publication.
- The publish transaction is first exercised on the `v0.1.0` tag; a failed publish is recovered by dispatching on the tag with publication on, not by a rehearsal release.

### System-Wide Impact

- `README.md` is the public entry point, and its status block is one of the three owners shared with `AGENTS.md` and `docs/PROJECT.md`; it gains the install, drive, power, archive, and editor surfaces and their limits without changing application behavior.
- The reusable host-test workflow becomes the single gate for pull requests and releases; `ci.yml` keeps its triggers and preview artifact.
- The release workflow adds the first tag-driven write path; `contents: write` stays confined to the publish job.
- The release workflow seeds `BUILD_NUMBER` in CI only; `build.sh` is unchanged and the committed counter remains the local identity.

### Sequencing

U2 → U3 → U4 → U5 → U6. U4 depends on U3 for the releasing-document link, extends the preview with the install, batch, full-drive, and dock states, and copies the existing editor state; U5 depends on U4 for the final README and on U3 for the decision; U6 depends on every prior unit.

### Research

- Repo conventions, the docs gate, and the preview state inventory: `/tmp/compound-engineering-501/ce-plan-research/3de5dc6f/repo-research.md` (machine-local, best effort).
- GitHub release mechanics, image contents, and action versions: `/tmp/compound-engineering-501/ce-plan-research/3de5dc6f/best-practices.md` (machine-local, best effort).
- Flow and edge-case analysis: `/tmp/compound-engineering-501/ce-plan-research/3de5dc6f/spec-flow.md` (machine-local, best effort).
- The archived parity plan and its record: `docs/plans/archive/2026-12-08-2225-feat-vpk-install-plan.md`; `docs/DECISIONS.md` D124-D126; `docs/VERIFICATION.md` M24/M57-M73.
- [VitaSDK Docker images](https://github.com/vitasdk/docker) and [Docker Hub tags](https://hub.docker.com/r/vitasdk/vitasdk/tags).
- [`gh release create`](https://cli.github.com/manual/gh_release_create) and [`gh release upload`](https://cli.github.com/manual/gh_release_upload).
- [GitHub Actions container jobs](https://docs.github.com/en/actions/how-tos/write-workflows/choose-where-workflows-run/run-jobs-in-a-container), [workflow syntax](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax), and [`GITHUB_TOKEN`](https://docs.github.com/en/actions/tutorials/authenticate-with-github_token).
- [Ubuntu 24.04 runner contents](https://github.com/actions/runner-images/blob/main/images/ubuntu/Ubuntu2404-Readme.md).

---

## Implementation Units

R-IDs cited in this section refer to this plan's Product Contract, not the v1 plan's R1-R74.

### U2. Reusable host tests and tag release workflow

- **Goal:** One host-test gate used by both CI and releases, plus a tag-triggered build that publishes exactly one VPK.
- **Requirements:** R10, R11, R13.
- **Flows:** F2, F3.
- **Acceptance Examples:** AE3, AE4, AE5.
- **Dependencies:** none.
- **Files:** `.github/workflows/host-tests.yml`, `.github/workflows/ci.yml`, `.github/workflows/release.yml`.
- **Approach:**
  1. Move the existing Install, host suites, sanitizer, preview, TSan, and preview-upload steps into a `workflow_call` workflow on `ubuntu-latest`.
  2. Reduce `ci.yml` to the push, pull-request, and manual triggers that call it.
  3. Add `release.yml` with a `workflow_dispatch` `publish` boolean defaulting to false and a `v*` tag trigger. The host-test job calls the reusable workflow. The build job runs in `vitasdk/vitasdk@sha256:<digest>`, the digest of `2026.08-20261203`, with `shell: bash`; it writes `999999 + GITHUB_RUN_NUMBER` into `BUILD_NUMBER`, removes `.source-stamp`, runs the unchanged `./build.sh`, and asserts one VPK whose name carries the resolved `BUILD_NUMBER`. The publish job runs on `ubuntu-latest`, downloads the artifact with `actions/download-artifact@v8`, derives the asset name, writes the notes file, and runs the `gh` release transaction from KTD1.
  4. Set workflow permissions to `contents: read`; give `contents: write` only to the publish job. Gate publication on `startsWith(github.ref, 'refs/tags/')` and `github.event_name == 'push' || inputs.publish`. Add `concurrency` for the release ref without cancelling an in-flight publish.
- **Patterns to follow:** the existing `ci.yml` step order, codec apt list, action majors, and SPDX header; the `gh` state machine researched in `/tmp/compound-engineering-501/ce-plan-research/3de5dc6f/best-practices.md`.
- **Test scenarios:**
  - A pull request runs `ci.yml` and the reusable host-test workflow, including the preview artifact.
  - Covers AE5. A manual dispatch on `main` with `publish=false` runs host tests and the build, uploads one VPK artifact, and creates no release.
  - Covers AE3. A `v0.1.0` tag push runs host tests, builds in the container, and publishes one VPK.
  - Covers AE4. A failing host suite skips the build and publish jobs.
  - Covers AE4. A failing build skips the publish job and leaves no release.
  - A released tag with a stale draft deletes the draft and recreates the release; a published release stops the job.
  - A VPK whose number already appears in a release asset stops before publication.
  - `download-artifact@v8` and `shell: bash` are present; the build job writes the seed and the unchanged build script produces the expected `1000000 + run_number` name.
  - The publish job's notes name the tag, the exact asset, the feature set including VPK installation, the model-gated drive list, the shared power hold, archive extraction and ZIP creation, the text editor, the Unsafe Homebrew requirement, and the pending console matrix including M24 and M36-M87.
- **Verification:** The manual run is green on `main` before the tag, and its artifact carries a `1000000 + run_number` build number.

### U3. Release procedure and the new decision

- **Goal:** Record the release policy and the CI build-number namespace where future maintainers will find them.
- **Requirements:** R14, R12.
- **Dependencies:** U2.
- **Files:** `docs/` (new `RELEASING.md`), `docs/DECISIONS.md`, `docs/README.md`, `AGENTS.md`.
- **Approach:** Write the procedure with the tag naming, the build-only dry run, the tag-then-publish order, the failed-run recovery, the exact-asset verification, the claim ceiling (M24 and M36-M87, with the parity and editor console-only facts), the tag-to-artifact mapping, the screenshot staleness trigger, the resolved image digest and package set, and the manual copy path for a hardware session. Add the next free numbered decision in the established Date / Status / Context / Decision / Consequences shape, recording the CI seed, the range, the no-write-back rule, and the collision guard. Add the ownership row in `docs/README.md` and extend the open-decisions paragraph in `AGENTS.md` to the new number.
- **Patterns to follow:** `docs/DECISIONS.md` D112 and D121, the ownership table at `docs/README.md`, and the build/release section of `AGENTS.md`.
- **Test scenarios:**
  - `python3 tools/check_docs.py --root .` passes with the new document, the new decision, and the AGENTS range.
  - A missing ownership row or a citation without the decision fails the gate.
  - The procedure names the dry run, the tag, the recovery path, the one-VPK check, the image digest, the no-`verified`-claim ceiling, and the pending M24/M36-M87 rows.
  - The procedure uses the placeholder VPK pattern, not an exact build token.
- **Verification:** The gate is green and the new document is reachable from `docs/README.md`.

### U4. Main-truth screenshots and README rewrite

- **Goal:** Replace the technical reference with a screenshot-led landing page built from current main, including the shipped install, drive, power, archive, and editor surfaces.
- **Requirements:** R1-R7, R15-R20.
- **Flows:** F1, F4, F5.
- **Acceptance Examples:** AE1, AE2, AE6, AE7, AE8, AE9, AE10.
- **Dependencies:** U3.
- **Files:** `README.md`, `docs/design/2026-12-03-readme-*.png`, `docs/design/README.md`, `tools/preview/preview.c`.
- **Approach:**
  1. Render the fourteen states at scale 2 from the clean main worktree: the existing nine (`workspace-active`, `workspace-two-lanes`, `workspace-local-local`, `confirm-conflict`, `preview-text`, `actions-remote-armed`, `server-on-client`, `actions-local-compress`, `preview-archive-root`) plus `confirm-install`, `confirm-install-batch`, `workspace-drives-full`, `dock-promoting`, and `text-editor-dirty`. Add the four install states to `tools/preview/preview.c` from the settled `UiState` in `tools/test/test_render_screens.c` if they are not already there; the editor states already exist.
  2. Copy them into `docs/design/` with dated `2026-12-03-readme-` names and add one index row each, naming the source commit and “host render”. Give every image descriptive alt text.
  3. Rewrite the README: VTPS hero and icon, the “A Vita File Explorer + FTP Client & Server” line, Download with the latest-release link and a build-from-source fallback, the File Explorer / FTP Client / FTP Server groups with fourteen renders, saved sites, controls, app install from the downloaded VPK, build, under the hood, limits, a compact safety note, credits, license, the unchanged status block, and a one-line invitation for hardware results.
  4. In the File Explorer group, present VPK installation and the archive workflow. State that Cross or ACTIONS `INSTALL` opens one confirmation; an update names both versions; the package stages on `ux0:` and goes through the Vita package utility; the source VPK is kept; `INSTALL ALL` installs more than one marked VPK, capped at 32, ignores non-VPK marks and the cursor, lists up to sixteen names, runs sequentially, and puts a self-update last; a remote VPK downloads first and prompts; and `.pkg` and folder installation are refused. Do not claim savedata preservation or self-update survival. Then state that archives extract in place (ZIP family, TAR, single gzip/bzip2/zstd streams, RAR, ISO 9660, and LHA) and that a marked set or cursor item compresses to one deflated, unprotected ZIP. State that a `.vpk` lists, extracts as a ZIP, and installs; `.pkg` does not. State that ZipCrypto-encrypted ZIPs read through the one-field password prompt while AES creation and decryption are unavailable on the current VitaSDK libarchive, that encrypted RAR/7z refuse as unsupported, and that 7z/XZ need LZMA and remain unsupported.
  5. In the File Explorer group, present the text editor. State that the preview card's `[□] EDIT` and the ACTIONS `EDIT` row open one full-screen editor for a local or remote UTF-8 text file; name the six-command rail (FIND, REPLACE, SAVE, REVERT, INSERT, DELETE), literal find and replace with a `MATCH CASE` toggle, whole-line insert and delete, and REVERT; state that the first save of a session writes a `<name>.vtps.bkp` pre-edit copy for a local `ur0:` or `tai` file, that a remote original is kept in a server-private backup leaf the anonymous server cannot read, write, list, or delete, and that every save is a temp plus rename that leaves the original intact on failure; name the 16 MB local and 5 MB remote caps, the `LINE TOO LONG` refusal that keeps an overlong line visible and pannable, `PATH BUSY` while the file is open, and the dirty/IME keep-awake; and state that the preview card stays read-only. Do not claim hardware IME, right-stick, heap, or remote-rename behavior.
  6. Present the model-gated drive list and the power hold. State the 17 table rows, that a row appears only when the console mounts it, that `os0:`/`vs0:`/`sa0:`/`pd0:`/`vd0:`/`tm0:`/`ud0:`/`sd0:`/`host0:`/`gro0:`/`app0:` are read-only and draw `DRIVE RO`, that `ux0:`/`ur0:`/`uma0:`/`imc0:`/`grw0:`/`xmc0:` are writable, that `savedata0:` stays out, that `app0:` is read-only, that `imc0:` is PCH-2000-only, that `imc0:`/`xmc0:`/`ux0:` are one alias group, and that the server stays at `ux0:`, `ur0:`, and `uma0:`. State that free space on any volume but `ux0:` is unknown. State that the server, a transfer, a copy/move/delete, an archive job, an install, or a dirty editor with the system text-entry dialog open keeps the console awake; the OLED may blank and a manual power press is the console's normal standby and is not intercepted (D129); the console sleeps after the last operation; the long press is not handled; and there is no daemon or plugin.
  7. Keep the anonymous read-write server exposure and the `ur0:tai/boot_config.txt` denial in the safety note, and keep the Unsafe Homebrew requirement.
  8. Expand the credits with VitaShell as the inspiration, libftpvita, VitaSDK and libvita2d, libarchive, the package-header template and SHA-1 code, COCKPIT, Spleen, Heroicons, Bootstrap Icons, the codec libraries, the RFCs, and FileZilla.
- **Patterns to follow:** the current README's safety, build, and credits facts; the preview state definitions in `tools/preview/preview.c`; the install card/dock states in `tools/test/test_render_screens.c`; the design index format in `docs/design/README.md`.
- **Test scenarios:**
  - The fourteen PNGs are 1920×1088 and the preview run reports its current state count.
  - The README groups the fourteen renders under File Explorer, FTP Client, and FTP Server, and treats the preview card, the install flow, the archive workflow, and the text editor as part of the file explorer.
  - The two install-card renders show the single card with the `FULL` mark and the batch card with the count, names, and `FULL` marks; the dock render shows `PROMOTING`; the drive render shows the mounted rows with `DRIVE RO` and no `savedata0:`.
  - The archive pair shows `COMPRESS TO ZIP` on a marked set with the derived ZIP destination, and the floating card's `[□] EXTRACT` over an archive listing.
  - The README names extraction for the ZIP family, TAR, single gzip/bzip2/zstd streams, RAR, ISO 9660, and LHA; states that a `.vpk` extracts as a ZIP and installs; names one deflated unprotected ZIP for creation; the ZipCrypto password prompt; the AES creation/decryption refusal; and the encrypted RAR/7z and LZMA 7z/XZ refusals.
  - The install copy names one confirmation, the 32-package batch, the local `INSTALL ALL`, the self-update-last rule, the remote download-then-prompt path, the kept source, and the `.pkg`/folder refusals; it does not claim savedata preservation or self-update survival.
  - The drive copy names the 17 rows in order, the read-only and writable classes, the `savedata0:` exclusion, the `app0:` read-only alias, the `imc0:` model gate, the alias group, the unknown non-`ux0:` free space, and the three-mount server.
  - The power copy names the server, transfer, copy/move/delete, archive, and install holders; the OLED blank; the manual power press as the console's standby (D129); the sleep-after-last rule; the process scope; and the unhandled long press.
  - The editor render shows the ninth screen with the line list, the six-command rail, and the dirty marker; the editing copy names both entry points, the `.vtps.bkp` and private-leaf backups, find/replace with `MATCH CASE`, the temp-plus-rename save, the 16 MB/5 MB caps, the overlong-line refusal, `PATH BUSY`, and the dirty/IME hold, and does not claim hardware IME, right-stick, heap, or remote-rename behavior.
  - Covers AE2. Every image and feature claim matches the released commit; no image shows AES password creation, a password-creation card, `.pkg` installation, or any unmerged feature.
  - Covers AE1. The status block is identical after the docs gate's board and evidence link normalization.
  - Every markdown image and link resolves; every image has non-empty alt text; the README uses `vitaftpshell-v<version>-b<build>.vpk`, not an exact build token.
  - The app-install steps start from the downloaded VPK and work from a machine with no checkout; the build-from-source fallback is present.
  - Saved sites, the anonymous server rule, the boot-config denial, and the Unsafe Homebrew note are present.
  - No retired phrase returns, and no unqualified “recursive folders” appears.
  - The credits name VitaShell as the inspiration and every vendored or linked project, including libarchive and the package-header template.
  - Covers AE6. Neither the README nor the release notes makes a `verified` claim or implies a hardware test; both name M24/M36-M87 as pending and the console-only parity and editor facts.
  - A note states that the reading-zone type in the renders is the Spleen stand-in, not the shipped PVF raster.
- **Verification:** `python3 tools/check_docs.py --root .` is green, and a cold read answers what the app is, what it looks like, how it installs packages, what drives it lists, how it edits a text file, and how it behaves with the screen off.

### U5. Repository front page, board, and plan index

- **Goal:** Make the public metadata and the project records match the new page and the coming release.
- **Requirements:** R8, R6, R14.
- **Flows:** F1.
- **Acceptance Examples:** AE6.
- **Dependencies:** U3, U4.
- **Files:** `PROJECTS.md`, `docs/plans/README.md`, `docs/README.md` (if the releasing row needs a second pass).
- **Approach:** Set the repository description to the exact line and add the `file-explorer` topic while keeping the existing topics. Update the board row and log to show the README/release job, with the next action pointing at the console pass for M24 and M36-M87. Move the plan row off “Awaiting planning”. Keep the status at `building`.
- **Patterns to follow:** the `PROJECTS.md` board and Log rows, and the plan index status wording.
- **Test scenarios:**
  - `gh repo view --json description,repositoryTopics` returns the new description and the retained topics plus `file-explorer`.
  - `PROJECTS.md` has one board row and one next action; the log row names this job; the next action is the D95 console pass for M24 and M36-M87, not the README job.
  - `docs/plans/README.md` no longer says “Awaiting planning” for the enriched plan.
  - Covers AE6. No `verified` claim appears.
- **Verification:** The repository page and the board agree on the current state and the next action.

### U6. Publish v0.1.0 and record the evidence

- **Goal:** Merge the work, prove the pipeline, publish the first release, and leave the evidence behind.
- **Requirements:** R9, R10, R11, R12, R13.
- **Flows:** F2, F3.
- **Acceptance Examples:** AE3, AE4, AE5, AE6.
- **Dependencies:** U2-U5.
- **Files:** `docs/VERIFICATION.md`, `PROJECTS.md`.
- **Approach:**
  1. Merge the branch to `main` after the host gate and the docs gate pass.
  2. Dispatch `release.yml` on `main` with publication off; confirm the VPK artifact and the release-only number.
  3. Tag the merge commit `v0.1.0` and push the tag; confirm the release is published, is not a draft, and carries exactly one VPK.
  4. Verify the release notes name the exact asset, the included feature set (VPK installation, the model-gated drive list, the shared power hold, local archive extraction, ZIP creation, the ZipCrypto read prompt, the AES creation/decryption refusal, and the text editor with its `.vtps.bkp` pre-edit copy, private remote backup, find/replace, and safe saves), the Unsafe Homebrew install requirement, the host-only result, and the pending console matrix including M24 and M36-M87.
  5. Add the release evidence to `docs/VERIFICATION.md` with the tag, the asset, its SHA-256, and the host-only status including the pending M24/M36-M87 rows; update the board and the next action; commit.
- **Test scenarios:**
  - Covers AE5. The manual dispatch is green before the tag.
  - Covers AE3. The tag run publishes a normal release with one `.vpk` asset and notes naming the feature set, including VPK installation, the drive list, the power hold, archive extraction and ZIP creation, the text editor, and the install requirement.
  - `gh release view v0.1.0 --json isDraft,assets,url` reports a published release, one VPK, and a URL.
  - The README's `releases/latest` link resolves, and the build-from-source fallback is still present.
  - Covers AE6. The evidence row names the tag, the asset, the SHA-256, and the pending console matrix including M24/M36-M87; the notes name the AES refusal, the console-only parity facts, and the editor's IME/heap/rename limits, and never claim verified install, drive, power, archive, or editor behavior.
  - No duplicate tag or release exists, and no surface claims `verified`.
- **Verification:** The download path works end to end, and the evidence record matches the published asset.

---

## Verification Contract

| Gate | Command | Applies | Proof |
|---|---|---|---|
| Layering, docs, host suites | `./tools/test/run.sh` | U2-U5 | The gate and every suite pass; the docs gate reports no new findings |
| Sanitizers | `./tools/test/asan.sh` | U2-U5 | Every suite is clean under AddressSanitizer |
| Thread ordering | `./tools/test/tsan.sh` | U2-U5 | The threaded app is clean under ThreadSanitizer |
| Preview render | `./tools/preview/run.sh build/preview 2` | U4 | Fourteen 1920×1088 renders are produced from the release state, including the install card, batch card, full drive list, install dock, archive COMPRESS/card-extract states, and the text editor |
| Vita build | `./build.sh` with VitaSDK, or the CI build job | U2 | One VPK with the expected build number |
| Build-only dispatch | `gh workflow run release.yml --ref main -f publish=false` | U2, U6 | Host tests and build are green; one VPK artifact; no release |
| Tag publication | Push `v0.1.0` | U6 | The workflow publishes one VPK; the notes carry the install/drive/power/archive feature set, install requirement, and claim ceiling |
| Release verification | `gh release view v0.1.0 --json isDraft,assets,url` | U6 | `isDraft` is false; exactly one `.vpk`; the URL resolves |
| Repository metadata | `gh repo view --json description,repositoryTopics` | U5 | The description and topics match R8 |
| Docs gate only | `python3 tools/check_docs.py --root .` | U3-U5 | Links, inventory, ownership, build tokens, status block, and D references pass |
| Feature-copy ceiling | Manual comparison with `docs/VERIFICATION.md`, D124-D126, D130-D138, and M24/M36-M87 | U4, U6 | No `verified` claim; savedata, self-update, promoter, drive visibility, power cadence, multiline IME, right-stick range, 16 MB heap, and remote rename stay console-only |

## Definition of Done

- The README is the screenshot-led landing page for current main: VTPS hero, the File Explorer / FTP Client / FTP Server groups with fourteen renders, VPK installation and its boundaries, the model-gated drive list, the shared keep-awake behavior, the archive workflow and its limits, the text editor and its backups and caps, Download with the latest-release link and the build-from-source fallback, saved sites, controls, app install from the downloaded VPK, build, under-the-hood summary, limits, a compact safety note, credits, license, the unchanged status block, and the hardware-results invitation.
- Fourteen 1920×1088 main-truth renders are indexed in `docs/design/README.md`, every image has descriptive alt text, and no image shows an unmerged feature, `.pkg` installation, AES password creation, or an unshipped editor behavior.
- `v0.1.0` is a normal GitHub release from a tag on `main`, with exactly one VPK and honest notes that name the feature set including VPK installation, the model-gated drive list, the shared power hold, archive extraction and ZIP creation, the text editor with its `.vtps.bkp` and private-leaf backups, the AES/ZipCrypto limits, the Unsafe Homebrew requirement, and the pending console matrix including M24 and M36-M87.
- The build-only dispatch is green before the tag, and the tag run is green.
- The release workflow seeds the CI-only number, `build.sh` is unchanged, and the new numbered decision records the seed, the range, and the collision guard.
- The repository description and topic set match R8.
- `PROJECTS.md`, `docs/VERIFICATION.md`, and `docs/plans/README.md` reflect the job, the release evidence, and the next action.
- `./tools/test/run.sh`, the sanitizers, the preview render, and the docs gate pass.
- No application behavior, protocol support, or screen behavior changes; the shipped install, drive, power, and archive scope matches `main`, and no `.pkg`/folder installation, uninstall/app management, AES creation, AES decryption, 7z/XZ unlock, or other unshipped behavior claim appears.
- No published surface claims the project is `verified`, borrows an earlier hardware result, or implies a hardware test; savedata preservation, self-update survival, package-utility behavior, drive visibility, the power cadence, multiline IME behavior, the right-stick range, the 16 MB heap reading, and the remote temp-plus-rename behavior stay console-only.
- The final diff contains no dead workflow steps, duplicate gate lists, stale plan status, or abandoned experiment code.
