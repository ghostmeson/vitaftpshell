# Plans

Requirements and implementation plans live here. One plan is one coherent work
unit; do not use this folder as a scratchpad.

## Naming

`YYYY-MM-DD-HHMM-<type>-<topic>-plan.md`

## Current

| Plan | Kind | Status |
|---|---|---|
| [`2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](2026-11-08-1103-feat-vitaftpshell-v1-plan.md) | Implementation-ready unified plan | Behavior source of truth; the 2026-11-14 and 2026-11-16 correction passes applied; R22/R23 are built on the host and the console matrix is the open row |
| [`2026-11-18-0727-feat-ui-type-assets-plan.md`](2026-11-18-0727-feat-ui-type-assets-plan.md) | Implementation-ready unified plan | Approved 2026-11-18 (D105); revised and reviewed 2026-12-01; units U1 through U9 implemented on `main`; U10 has no queued additions; the type portion is superseded by D113, the icon and asset portions remain; M36-M38 are redefined by the PGF plan |
| [`2026-11-18-0745-feat-remote-clipboard-plan.md`](2026-11-18-0745-feat-remote-clipboard-plan.md) | Implementation-ready unified plan | Implemented on the host (D106-D112); the console row M35 is PENDING |
| [`2026-12-02-0049-feat-file-preview-panel-plan.md`](2026-12-02-0049-feat-file-preview-panel-plan.md) | Implementation-ready unified plan | Enriched and reviewed 2026-12-02: 24 requirements, 14 KTDs, eight units, the verification contract and the definition of done. Awaiting implementation in the main session; no code or matrix row yet |
| [`2026-12-02-0910-feat-pgf-ui-type-plan.md`](2026-12-02-0910-feat-pgf-ui-type-plan.md) | Implementation-ready unified plan | Enriched and implemented on the host 2026-12-02 (D113); the eight units, the verification contract, and the measurement gate are in place; D114 fixes the CJK and kept-name gates; the console rows M36/M38 remain PENDING |
| [`2026-12-02-1442-feat-pvf-one-size-type-plan.md`](2026-12-02-1442-feat-pvf-one-size-type-plan.md) | Implementation-ready unified plan | Implemented on the host 2026-12-02: 9 KTDs, 8 units, the verification contract, and the definition of done; the doc review applied 20 fixes. One native PVF size at 18 px, full chrome, D115 supersedes D113's face and ladder; M36/M38 remain PENDING for the console pass |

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
