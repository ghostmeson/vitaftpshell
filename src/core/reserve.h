/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_CORE_RESERVE_H
#define VFTP_CORE_RESERVE_H

#include <stddef.h>
#include <stdint.h>

#include "core/path.h"

/*
 * Canonical-path reservations between the local job, the network lane, and the
 * FTP server (U26, KTD21, D72). A reservation covers a path and its templed
 * write siblings. Equal paths conflict unless both sides read; a tree
 * operation (delete, rename, recursive move) conflicts with an ancestor or
 * descendant. A server read of an ancestor is allowed so a PC can list a folder
 * while a file inside it transfers; the exact held path and its sidecars are
 * refused. The containing directory is not locked (D72 amendment). A read-tree
 * claim (U7) owns a source subtree against writers while another read stays
 * allowed.
 */

typedef enum {
    RESERVE_LANE_LOCAL = 0,
    RESERVE_LANE_NETWORK,
    RESERVE_LANE_SERVER,
    /* U4: the long-lived editor job's target, backup, and private leaf. */
    RESERVE_LANE_EDITOR,
    RESERVE_LANE_COUNT
} ReserveLane;

typedef enum {
    RESERVE_READ = 0,
    RESERVE_WRITE,
    /* A destructive tree operation: rename, delete, or a recursive move. */
    RESERVE_TREE,
    /*
     * U7: a source folder an archive job reads recursively. It conflicts with a
     * write anywhere inside it, but another read (including a server listing)
     * stays allowed. The job's own writes are excluded by reserve_claim_tree.
     */
    RESERVE_READ_TREE
} ReserveKind;

/* Opaque: the table and arena are an implementation detail. One allocation at
 * start, one free at shutdown (about 288 KiB). */
typedef struct Reserve Reserve;

Reserve *reserve_create(void);
void reserve_destroy(Reserve *reserve);
void reserve_reset(Reserve *reserve);

/* Canonicalize and store. 1 on success; 0 when the table or arena is full. */
int reserve_add(Reserve *reserve, ReserveLane lane, ReserveKind kind,
                const char *path);

/* Release every reservation owned by one lane. */
void reserve_release(Reserve *reserve, ReserveLane lane);

/*
 * 1 when any lane holds a reservation that conflicts with `kind` on `path`,
 * including the caller's own lane; the caller must not check a path it already
 * holds. Writes the blocking path into `blocker` when it is non-NULL and large
 * enough.
 */
int reserve_conflict(const Reserve *reserve, ReserveKind kind, const char *path,
                     char *blocker, size_t cap);

/*
 * U7: the same test with one lane's own claims ignored. An archive job reads
 * the tree it is about to write into, so its own read-tree claim must not block
 * its target write. Every other lane is still tested.
 */
int reserve_conflict_excluding(const Reserve *reserve, ReserveLane lane,
                               ReserveKind kind, const char *path,
                               char *blocker, size_t cap);

/*
 * U7: claim one path for `lane`, ignoring that lane's existing claims. 1 when
 * the claim was added, 0 when another lane conflicts or the table is full,
 * with `blocker` naming the held path when it conflicted. An extraction uses
 * RESERVE_READ_TREE for each source folder and RESERVE_TREE for the wrapper it
 * writes; a creation uses RESERVE_READ_TREE for its sources and
 * reserve_claim_target for the output file.
 */
int reserve_claim_tree(Reserve *reserve, ReserveLane lane, ReserveKind kind,
                       const char *path, char *blocker, size_t cap);

/*
 * U7: claim an archive output file. The write covers the target and both
 * sidecars the aside rule may write (`.vftp.part`, `.vftp.old`), so a server
 * write to either spelling conflicts. The caller's own lane is excluded.
 */
int reserve_claim_target(Reserve *reserve, ReserveLane lane, const char *path,
                         char *blocker, size_t cap);

/*
 * U4: claim an editor target, its `.vtps.bkp` sibling, and the transfer
 * sidecars. The editor lane is excluded from its own conflict test, so a
 * second claim on the same target is idempotent and never blocks the job's
 * own save.
 */
int reserve_claim_texteditor_target(Reserve *reserve, const char *path,
                                    char *blocker, size_t cap);


#endif
