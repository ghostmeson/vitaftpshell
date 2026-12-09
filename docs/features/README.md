# Feature documents

A feature document is for behavior added after v1. It is not an implementation
plan and it does not replace the v1 requirements.

## When to add one

Add a dated document here when a feature has a problem, users, and scope worth
preserving, or when a decision would otherwise live only in a conversation.

## Naming

`YYYY-MM-DD-<topic>.md`

## Suggested shape

- **Problem** — who is stuck, and what it costs.
- **Users** — the primary user for this feature, and any secondary pull.
- **Proposed behavior** — what changes, in plain words.
- **Requirements** — numbered, testable, with the same R-ID discipline as the v1
  plan.
- **Scope** — what is deferred and what is outside the product.
- **Decisions** — link to `../DECISIONS.md` entries when one is made.
- **Plan** — link to the implementation plan once one exists.

Use `ce-brainstorm` for new behavior. Use `ce-plan` for the implementation plan.
Link the result here; do not copy the whole plan.

## Index

| Date | Document | State |
|---|---|---|
| 2026-11-17 | [Local workspace](2026-11-17-local-workspace.md) | v1 behavior; host-complete, matrix M24-M27 pending (`imc0:` BLOCKED on the PCH-1000) |
| 2026-11-17 | [Cross-pane folder transfer](2026-11-17-cross-pane-folder-transfer.md) | v1 behavior; host-complete, matrix M28-M32 PENDING |
| 2026-12-09 | [Text editor](2026-12-09-text-editor.md) | Implementation-ready; not implemented |
