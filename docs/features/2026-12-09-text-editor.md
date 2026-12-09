# Text editor: local and remote text files on the console

**Date:** 2026-12-09
**Status:** implemented on the host; not verified on hardware. All eight
implementation units are host-complete on `feat/text-editor`: the buffer, the
carriers, the backup and private-leaf policy, the local and remote editor jobs,
the ninth screen, the app wiring, and the design/decisions/verification record.
The plan owns the numbered requirements and the implementation units. M74
through M87 are PENDING; no `verified` claim is made.

## Problem

The preview card made text readable, but it deliberately never writes. The file
manager can copy, move, rename, and delete, yet it cannot change a byte inside a
file. Fixing `tai/config.txt`, adjusting an INI value, or correcting a note still
needs a PC, an FTP client, and a remembered path.

The same gap is a safety gap. A console user who edits a system config has no
Trash, no undo, and no second copy unless one was made by hand.

## Users

- **Primary:** the Vita tinkerer who maintains `tai` configs, INI files, and
  small notes on the console and does not want a PC round trip for a one-line
  change.
- **Secondary:** the anonymous-first collector who pulls a text file from a
  saved site, wants to correct it, and expects the change to go back to the
  server without a separate upload step.

## Proposed behavior

- A full-screen TEXT EDITOR opens from `[□] EDIT` on a text preview or from an
  `EDIT` row in ACTIONS.
- The line list is the editing surface: D-pad moves between lines, the left or right
  stick pans horizontally and vertically, Cross opens the system IME for the current
  line, and a right rail holds FIND, REPLACE, SAVE, REVERT, INSERT, and DELETE.
- FIND and REPLACE are literal, with a `MATCH CASE` toggle that defaults off.
  REPLACE acts on the current match or every match.
- Local and remote UTF-8 text is editable. Remote opens obey the 5 MB preview
  gate; local files may reach 16 MB. Lines above the IME's 2,048-unit limit stay
  visible on one line number and pan horizontally; only the line's IME edit is
  refused, and the line can be changed through FIND/REPLACE or deleted and
  replaced.
- A remote open or save that is waiting for the network lane can be cancelled
  with Circle before its transfer starts; an in-flight transfer is never
  cancelled.
- Saves use the existing temp-sync-rename discipline. `ur0:` and `tai` files get
  a `<original_name>.vtps.bkp` sibling before the first save of a session.
  Remote originals get a local copy in a server-private leaf under the app data
  folder before the first upload.
- The open path is claimed for the editor's lifetime; conflicting transfers,
  renames, moves, deletes, and server commands get `PATH BUSY`.
- `ur0:tai/boot_config.txt`, read-only mounts, binary files, and over-limit files
  stay refused under the existing path rules.

## Requirements

The [implementation plan](../plans/2026-12-09-1036-feat-text-editor-plan.md)
owns the numbered requirements, the four key flows, the eighteen acceptance
examples, the eight implementation units, the verification contract, and the
open questions.

## Scope

Deferred: per-action undo, syntax highlighting, tabs, new-file creation, hex
editing, folder-wide replace, and remote editing above 5 MB. Outside: a
free-caret or terminal-style editor, auto-save, and editing files inside
archives in place.

## Decisions

The plan's Key Decisions record the choices made in the brainstorm: the
line-list model, the command rail, both entry points, local and remote editing,
the backup scope and name, the remote staleness check, the case toggle, the path
claim, and the split caps. `../DECISIONS.md` D130-D137 record the implementation
rules.

## Plan

- [vitaFTPShell Text Editor - Plan](../plans/2026-12-09-1036-feat-text-editor-plan.md)
