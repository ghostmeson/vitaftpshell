# Plans

Requirements and implementation plans live here. One plan is one coherent work
unit; do not use this folder as a scratchpad.

## Naming

`YYYY-MM-DD-HHMM-<type>-<topic>-plan.md`

## Current

| Plan | Kind | Status |
|---|---|---|
| [`2026-11-08-1103-feat-vitaftpshell-v1-plan.md`](2026-11-08-1103-feat-vitaftpshell-v1-plan.md) | Implementation-ready unified plan | Behavior source of truth; the 2026-11-14 and 2026-11-16 correction passes applied; R22/R23 are built on the host and the console matrix is the open row |
| [`2026-12-02-0049-feat-file-preview-panel-plan.md`](2026-12-02-0049-feat-file-preview-panel-plan.md) | Implementation-ready unified plan | Implemented on the host 2026-12-02: 24 requirements, 14 KTDs, eight units, the verification contract and the definition of done. D116-D120; 33 host suites, the 68-state preview, and the gates pass. M39-M44 remain PENDING for the D95 console pass; the preview ships after it |
| [`2026-12-02-2132-feat-two-zone-type-plan.md`](2026-12-02-2132-feat-two-zone-type-plan.md) | Implementation-ready unified plan | Implemented on the host 2026-12-03: 7 KTDs, 5 units, the verification contract, and the definition of done. D121; the two zones, the user-typed name PVF 18 exception, the runtime per-string fallback, the literal-zone guard, and the host build. M36/M38 remain PENDING for the D95 console pass |
| [`2026-12-03-0915-feat-archive-extract-zip-create-plan.md`](2026-12-03-0915-feat-archive-extract-zip-create-plan.md) | Implementation-ready unified plan | Implemented on the host 2026-12-03 and review-fixed 2026-12-08: 34 requirements, 13 KTDs, 12 units, the verification contract, and the definition of done. D122/D123; the floating card shell, streaming reader and ZIP writer, lane arbiter, extraction/creation jobs, ACTIONS/card/dock wiring, and the ZipCrypto read prompt. Full eight-lens code review `20261203-200028-80bb2c90` (`Ready with fixes`): 14 confirmed findings applied, 4 rejected, 3 P3 unapplied (#18/#19/#20). AES password creation and decryption are refused on the current VitaSDK libarchive (D123). M45-M56 remain PENDING for the console pass |
| [`2026-12-03-1350-docs-github-readme-release-plan.md`](2026-12-03-1350-docs-github-readme-release-plan.md) | Implementation-ready unified plan | Future documentation and release job: the public README, the v0.1.0 release, and a tag-triggered VPK workflow from current main. Not executed on the archive branch; main-truth only |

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
