# Plans

Requirements and implementation plans live here. One plan is one coherent work
unit; do not use this folder as a scratchpad.

## Naming

`YYYY-MM-DD-HHMM-<type>-<topic>-plan.md`

## Current

| Plan | Kind | Status |
|---|---|---|
| [`2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](2026-11-08-1103-feat-vitaftpshell-v1-plan.md) | Implementation-ready unified plan | Behavior source of truth; the 2026-11-14 and 2026-11-16 correction passes applied; R22/R23 are built on the host and the console matrix is the open row |
| [`2026-12-03-1350-docs-github-readme-release-plan.md`](2026-12-03-1350-docs-github-readme-release-plan.md) | Implementation-ready unified plan | Future documentation and release job: the public README, the v0.1.0 release, and a tag-triggered VPK workflow from current main. Revised 2026-12-09 to present the merged VPK installation, model-gated drive list, shared power hold, and archive extraction/ZIP creation, with the console matrix still PENDING; not executed |
| [`2026-12-09-1036-feat-text-editor-plan.md`](2026-12-09-1036-feat-text-editor-plan.md) | Executing unified plan | Full-screen text editor with a worker-owned line buffer and window lane, local and remote UTF-8 editing, find/replace, `.vtps.bkp` backups, a server-private remote store, and safe saves. U1, U2, U3, U4, and U5 are host-complete; U6 and U7 are in progress; U8 records the docs and M74 through M87 remain PENDING |

Completed plans move to [`archive/`](archive/README.md), one index row each.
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
