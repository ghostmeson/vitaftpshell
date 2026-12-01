# Plans

Requirements and implementation plans live here. One plan is one coherent work
unit; do not use this folder as a scratchpad.

## Naming

`YYYY-MM-DD-HHMM-<type>-<topic>-plan.md`

## Current

| Plan | Kind | Status |
|---|---|---|
| [`2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](2026-11-08-1103-feat-vitaftpshell-v1-plan.md) | Implementation-ready unified plan | Behavior source of truth; the 2026-11-14 and 2026-11-16 correction passes applied; R22/R23 are built on the host and the console matrix is the open row |
| [`2026-11-18-0727-feat-ui-type-assets-plan.md`](2026-11-18-0727-feat-ui-type-assets-plan.md) | Implementation-ready unified plan | Approved 2026-11-18 (D105); revised and reviewed 2026-12-01; units U1 through U9 implemented on `feat/ui-type-assets`; U10 has no queued additions; the freeze-pass rows M36-M38 are defined and PENDING |
| [`2026-11-18-0745-feat-remote-clipboard-plan.md`](2026-11-18-0745-feat-remote-clipboard-plan.md) | Implementation-ready unified plan | Implemented on the host (D106-D112); the console row M35 is PENDING |
| [`2026-12-02-0049-feat-file-preview-panel-plan.md`](2026-12-02-0049-feat-file-preview-panel-plan.md) | Requirements-only unified plan | Scoped 2026-12-02; the preview card, the spool rules, and the deferred format register are settled. Awaiting implementation planning; no code or matrix row yet |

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
