# Plans

Requirements and implementation plans live here. One plan is one coherent work
unit; do not use this folder as a scratchpad.

## Naming

`YYYY-MM-DD-HHMM-<type>-<topic>-plan.md`

## Current

| Plan | Kind | Status |
|---|---|---|
| [`2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](2026-11-08-1103-feat-vitaftpshell-v1-plan.md) | Implementation-ready unified plan | Behavior source of truth; the 2026-11-14 and 2026-11-16 correction passes applied; R22/R23 are built on the host and the console matrix is the open row |
| [`2026-12-09-1036-feat-text-editor-plan.md`](2026-12-09-1036-feat-text-editor-plan.md) | Executed unified plan | Full-screen text editor with a worker-owned line buffer and window lane, local and remote UTF-8 editing, find/replace, `.vtps.bkp` backups, a server-private remote store, and safe saves. All eight units are host-complete; M74-M87 passed in the 2026-12-10 console pass and shipped in v0.1.0 |
| [`2026-12-09-1556-feat-ui-polish-plan.md`](2026-12-09-1556-feat-ui-polish-plan.md) | Executed unified plan | One shared vertical rhythm, panel heading, two-line header, and right edge across all nine screens, plus the re-sorted ACTIONS ledger and the ninth screen. All twelve units are host-complete; the 2026-12-10 console pass covers the release, shipped in v0.1.0 |
| [`2026-12-10-1035-fix-ui-polish-regressions-plan.md`](2026-12-10-1035-fix-ui-polish-regressions-plan.md) | Implemented unified plan | Restore the console emission the host renders show (mask alpha, blend, shim parity) and fix the confirmed focus, legend, count, copy, address, and text-fit regressions; the eight fix units and U8 are complete, and the fix-build console pass (M88) passed on 2026-12-10 (PCH-1000) |
| [`2026-12-10-1435-fix-ux-bugs-plan.md`](2026-12-10-1435-fix-ux-bugs-plan.md) | Implemented unified plan | Clear marks and the clipboard at every terminal, add per-folder cursor memory and absolute pane keys, fix the remote temp rename and symlink preview, add new-text-file and read-only detection, implement the bind-failure state, and clear a view's marks when it moves to another folder (U13); all thirteen units are host-complete and built, and the console rows are PENDING |

The 2026-12-03 README/release plan is archived under [`archive/`](archive/) after the v0.1.0 publication. Completed plans move to [`archive/`](archive/README.md), one index row each.
A plan is archived only after its units are absorbed by `../DECISIONS.md`,
`../FIXES.md`, or `../VERIFICATION.md`, and its inbound citations are rewritten.
The v1 plan stays here after its code lands because it owns the R, KTD, and U
numbering every other document cites; its requirements and numbering live in
this file, not in a second plan.

## Rules

- A requirements plan is the source of truth for behavior until an
  implementation plan enriches the same file.
- Do not fork a plan into a second file for a small change. Update the plan and,
  when the change is a real decision, add an entry to `../DECISIONS.md`.
- A new feature gets a feature document under `../features/` first; its
  implementation plan lands here.
- Keep the frontmatter and the stable headings intact so downstream tools can
  find the plan.
