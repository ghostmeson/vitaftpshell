/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/reserve.h"

static int s_failures;
static Reserve *s_reserve;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void reset(void)
{
    reserve_reset(s_reserve);
}

static int conflicts(ReserveKind kind, const char *path)
{
    return reserve_conflict(s_reserve, kind, path, NULL, 0);
}

static void test_equal(void)
{
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_WRITE, "UX0:DATA/A.BIN"));
    CHECK(conflicts(RESERVE_TREE, "ux0:data/a.bin"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/b.bin"));

    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_READ,
                      "ux0:data/a.bin"));
    CHECK(!conflicts(RESERVE_READ, "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/a.bin"));
}

static void test_ancestor(void)
{
    reset();
    /* A local tree delete blocks a transfer inside it. */
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_TREE,
                      "ux0:data"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_READ, "ux0:data/a.bin"));

    /* A held child blocks a tree operation on its parent. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_TREE, "ux0:data"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/sub/b.bin"));

    /* Siblings never conflict. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_TREE,
                      "ux0:data/left"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/right/a"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/leftish/a"));
}

static void test_server_reads(void)
{
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    /* Listing the folder is allowed; the file itself is refused. */
    CHECK(!conflicts(RESERVE_READ, "ux0:data"));
    CHECK(conflicts(RESERVE_READ, "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_READ,
                    "ux0:data/a.bin.vftp.part"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/a.bin"));

    /* Reading inside a held tree is refused. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_TREE,
                      "ux0:data/tree"));
    CHECK(conflicts(RESERVE_READ, "ux0:data/tree/a.bin"));
    CHECK(!conflicts(RESERVE_READ, "ux0:data"));
}

static void test_sidecars(void)
{
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_WRITE,
                    "ux0:data/a.bin.vftp.part"));
    CHECK(conflicts(RESERVE_WRITE,
                    "ux0:data/a.bin.vftp.old"));

    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin.vftp.part"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/a.bin"));

    CHECK(path_is_sidecar("UX0:DATA/A.BIN.VFTP.PART"));
    CHECK(path_is_sidecar("a.vftp.old"));
    CHECK(!path_is_sidecar("a.bin"));
}

static void test_release(void)
{
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/b.bin"));
    reserve_release(s_reserve, RESERVE_LANE_LOCAL);
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/a.bin"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/b.bin"));
    reserve_release(s_reserve, RESERVE_LANE_NETWORK);
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/round-0-file-0000.bin"));
}

/* Release must reclaim the arena, or a long session eventually fails every
 * add with a spurious "too large". */
static void test_release_reclaims_arena(void)
{
    reset();
    char path[PATH_MAX_LEN];
    for (int round = 0; round < 9; ++round) {
        for (int i = 0; i < 1000; ++i) {
            snprintf(path, sizeof(path), "ux0:data/round-%d-file-%04d.bin",
                     round, i);
            CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_WRITE,
                              path));
        }
        reserve_release(s_reserve, RESERVE_LANE_LOCAL);
    }
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/round-0-file-0000.bin"));
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/final.bin"));
}

static void test_blocker(void)
{
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/a.bin"));
    char blocker[PATH_MAX_LEN];
    CHECK(reserve_conflict(s_reserve, RESERVE_WRITE, "ux0:data/a.bin",
                           blocker, sizeof(blocker)));
    CHECK(strcmp(blocker, "ux0:data/a.bin") == 0);
}

/*
 * U7/R29: an archive source folder takes a read-tree claim. It conflicts with a
 * write anywhere inside it, another read (including a server listing) stays
 * allowed, and the caller's own child claims are excluded.
 */
static void test_read_tree(void)
{
    reset();
    CHECK(reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_READ_TREE,
                             "ux0:data/src", NULL, 0));

    /* A server write inside the claimed tree conflicts. */
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/src/a.bin"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/src/sub/a.bin"));
    CHECK(conflicts(RESERVE_TREE, "ux0:data/src/sub"));

    /* Another read is not a conflict: a PC may still list or read. */
    CHECK(!conflicts(RESERVE_READ, "ux0:data/src/a.bin"));
    CHECK(!conflicts(RESERVE_READ, "ux0:data/src"));
    CHECK(!conflicts(RESERVE_READ, "ux0:data"));
    CHECK(!conflicts(RESERVE_READ_TREE, "ux0:data/src"));
    CHECK(!conflicts(RESERVE_READ_TREE, "ux0:data/src/sub"));

    /* A tree write to an ancestor would move the claimed tree. */
    CHECK(conflicts(RESERVE_TREE, "ux0:data"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/src"));

    /* The caller's own lane is excluded so its target write can sit inside. */
    CHECK(!reserve_conflict_excluding(s_reserve, RESERVE_LANE_LOCAL,
                                      RESERVE_WRITE, "ux0:data/src/out.bin",
                                      NULL, 0));
}

/*
 * U7/R29: the archive target is a write claim on the file and both sidecars.
 * A server write to the source folder conflicts, while a sibling in the same
 * output folder stays free.
 */
static void test_archive_claims(void)
{
    reset();
    CHECK(reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_READ_TREE,
                             "ux0:data/src", NULL, 0));
    CHECK(reserve_claim_target(s_reserve, RESERVE_LANE_LOCAL,
                               "ux0:data/out/game.zip", NULL, 0));

    /* A server write inside the source conflicts. */
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/src/a.bin"));
    /* The target and either sidecar conflict. */
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game.zip"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game.zip.vftp.part"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game.zip.vftp.old"));
    /* A sibling in the output folder is unrelated. */
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/readme.txt"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/other.zip"));

    /* An extraction wrapper is a write tree: a server write inside it
     * conflicts, while a sibling under the wrapper's parent stays free. */
    reset();
    CHECK(reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_TREE,
                             "ux0:data/out/game", NULL, 0));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game/readme.txt"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game/sub/a.bin"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/other.zip"));
    CHECK(!reserve_conflict_excluding(s_reserve, RESERVE_LANE_LOCAL,
                                      RESERVE_WRITE,
                                      "ux0:data/out/game/readme.txt", NULL, 0));

    /* The caller's own child write is excluded, so a tree claim can be taken
     * after the lane already holds a path inside it (and vice versa). */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_WRITE,
                      "ux0:data/out/game.zip"));
    CHECK(reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_READ_TREE,
                             "ux0:data/out", NULL, 0));
    CHECK(reserve_claim_target(s_reserve, RESERVE_LANE_LOCAL,
                               "ux0:data/out/game.zip", NULL, 0));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game.zip"));

    /* A claim from another lane is still refused, naming the holder. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/src/a.bin"));
    char blocker[PATH_MAX_LEN];
    CHECK(!reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_READ_TREE,
                              "ux0:data/src", blocker, sizeof(blocker)));
    CHECK(strcmp(blocker, "ux0:data/src/a.bin") == 0);

    /* A held sidecar refuses the whole target claim, and the target is not
     * left half-claimed. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_NETWORK, RESERVE_WRITE,
                      "ux0:data/out/game.zip.vftp.part"));
    CHECK(!reserve_claim_target(s_reserve, RESERVE_LANE_LOCAL,
                                "ux0:data/out/game.zip", blocker,
                                sizeof(blocker)));
    CHECK(strcmp(blocker, "ux0:data/out/game.zip.vftp.part") == 0);
    /* Once the network sidecar is released, nothing of the refused local
     * target claim remains. */
    reserve_release(s_reserve, RESERVE_LANE_NETWORK);
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/game.zip"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/game.zip.vftp.part"));
}

/* U7: one terminal releases every claim the job took. */
static void test_claim_release(void)
{
    reset();
    CHECK(reserve_claim_tree(s_reserve, RESERVE_LANE_LOCAL, RESERVE_READ_TREE,
                             "ux0:data/src", NULL, 0));
    CHECK(reserve_claim_target(s_reserve, RESERVE_LANE_LOCAL,
                               "ux0:data/out/game.zip", NULL, 0));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/src/a.bin"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/out/game.zip"));

    reserve_release(s_reserve, RESERVE_LANE_LOCAL);
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/src/a.bin"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/game.zip"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/out/game.zip.vftp.part"));
}

static void test_editor_lane(void)
{
    char blocker[PATH_MAX_LEN];

    reset();
    CHECK(reserve_claim_texteditor_target(s_reserve, "ux0:data/note.txt",
                                          blocker, sizeof(blocker)) == 1);
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/note.txt"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/note.txt.vtps.bkp"));
    CHECK(conflicts(RESERVE_WRITE, "ux0:data/note.txt.vftp.part"));
    CHECK(conflicts(RESERVE_TREE, "ux0:data/note.txt.vftp.old"));
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/other.txt"));

    /* The editor lane's own second claim is idempotent, and its release
     * leaves no stale conflict behind. */
    CHECK(reserve_claim_texteditor_target(s_reserve, "ux0:data/note.txt",
                                          blocker, sizeof(blocker)) == 1);
    reserve_release(s_reserve, RESERVE_LANE_EDITOR);
    CHECK(!conflicts(RESERVE_WRITE, "ux0:data/note.txt"));

    /* Another lane's hold refuses the editor claim and names the blocker. */
    reset();
    CHECK(reserve_add(s_reserve, RESERVE_LANE_LOCAL, RESERVE_WRITE,
                      "ux0:data/note.txt.vtps.bkp"));
    CHECK(reserve_claim_texteditor_target(s_reserve, "ux0:data/note.txt",
                                          blocker, sizeof(blocker)) == 0);
    CHECK(strcmp(blocker, "ux0:data/note.txt.vtps.bkp") == 0);
}

int main(void)
{
    s_reserve = reserve_create();
    if (s_reserve == NULL) {
        fprintf(stderr, "test_reserve: no allocation\n");
        return 1;
    }
    test_equal();
    test_ancestor();
    test_server_reads();
    test_editor_lane();
    test_sidecars();
    test_release();
    test_release_reclaims_arena();
    test_blocker();
    test_read_tree();
    test_archive_claims();
    test_claim_release();

    reserve_destroy(s_reserve);
    if (s_failures != 0) {
        fprintf(stderr, "test_reserve: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_reserve: OK\n");
    return 0;
}
