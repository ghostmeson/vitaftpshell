/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/archive_plan.h"
#include "core/path.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

#define ENTRY(path, kind, size, known, enc) \
    { path, sizeof(path) - 1, kind, size, known, enc }

static void check_screen(const char *stored, size_t len,
                         ArchivePathResult want)
{
    ArchivePathResult got = archive_path_screen(stored, len);
    if (got != want) {
        fprintf(stderr, "archive_path_screen(%.*s, %zu) = %d, want %d\n",
                (int)(len > 40 ? 40 : len), stored != NULL ? stored : "", len,
                (int)got, (int)want);
        s_failures++;
    }
}

static void test_path_screen(void)
{
    check_screen("readme.txt", 10, ARCHIVE_PATH_OK);
    check_screen("game/readme.txt", 15, ARCHIVE_PATH_OK);
    check_screen("game/", 5, ARCHIVE_PATH_OK);

    check_screen("../x", 4, ARCHIVE_PATH_DOTDOT);
    check_screen("/abs", 4, ARCHIVE_PATH_ABSOLUTE);
    check_screen("ux0:evil", 8, ARCHIVE_PATH_DRIVE);
    check_screen("C:/evil", 7, ARCHIVE_PATH_DRIVE);
    check_screen("a\\b", 3, ARCHIVE_PATH_BACKSLASH);
    check_screen(".", 1, ARCHIVE_PATH_DOT);
    check_screen("..", 2, ARCHIVE_PATH_DOTDOT);
    check_screen("a//b", 4, ARCHIVE_PATH_EMPTY_SEGMENT);
    check_screen("a.vftp.part", strlen("a.vftp.part"), ARCHIVE_PATH_SIDECAR);
    check_screen("a.VFTP.OLD", strlen("a.VFTP.OLD"), ARCHIVE_PATH_SIDECAR);
    check_screen("", 0, ARCHIVE_PATH_EMPTY);
    check_screen(NULL, 0, ARCHIVE_PATH_EMPTY);

    const char nul[] = {'a', '\0', 'b'};
    check_screen(nul, 3, ARCHIVE_PATH_NUL);

    char component[257];
    memset(component, 'a', 256);
    component[256] = '\0';
    check_screen(component, 256, ARCHIVE_PATH_COMPONENT_TOO_LONG);
    check_screen(component, 255, ARCHIVE_PATH_OK);

    char long_path[1025];
    memset(long_path, 'a', 1024);
    long_path[1024] = '\0';
    check_screen(long_path, 1024, ARCHIVE_PATH_TOO_LONG);

    /* A 1,023-byte path is the largest the join contract accepts. */
    char near[1024];
    size_t used = 0;
    while (used + 2 <= 1023) {
        near[used++] = 'a';
        near[used++] = '/';
    }
    near[used] = '\0';
    check_screen(near, used, ARCHIVE_PATH_OK);

    CHECK(strcmp(archive_path_reason(ARCHIVE_PATH_ABSOLUTE),
                 "ABSOLUTE PATH") == 0);
    CHECK(strcmp(archive_path_reason(ARCHIVE_PATH_DOTDOT), "TRAVERSAL") == 0);
    CHECK(strcmp(archive_path_reason(ARCHIVE_PATH_SIDECAR),
                 "RESERVED NAME") == 0);

    /* Every refusal category carries its own report reason. */
    const ArchivePathResult hostile[] = {
        ARCHIVE_PATH_ABSOLUTE, ARCHIVE_PATH_DRIVE,
        ARCHIVE_PATH_BACKSLASH, ARCHIVE_PATH_NUL,
        ARCHIVE_PATH_DOT, ARCHIVE_PATH_DOTDOT,
        ARCHIVE_PATH_EMPTY_SEGMENT, ARCHIVE_PATH_COMPONENT_TOO_LONG,
        ARCHIVE_PATH_TOO_LONG, ARCHIVE_PATH_SIDECAR,
    };
    for (size_t i = 0; i < sizeof(hostile) / sizeof(hostile[0]); ++i) {
        CHECK(archive_path_reason(hostile[i])[0] != '\0');
        for (size_t j = i + 1; j < sizeof(hostile) / sizeof(hostile[0]); ++j)
            CHECK(strcmp(archive_path_reason(hostile[i]),
                         archive_path_reason(hostile[j])) != 0);
    }
}

static void test_path_target(void)
{
    Path target;

    CHECK(archive_path_target("ux0:data/game", "sub/readme.txt",
                              strlen("sub/readme.txt"), &target) ==
          ARCHIVE_PATH_OK);
    CHECK(strcmp(target.text, "ux0:data/game/sub/readme.txt") == 0);
    CHECK(path_is_ancestor("ux0:data/game", target.text));

    CHECK(archive_path_target("ux0:data/game", "../escape",
                              strlen("../escape"), &target) ==
          ARCHIVE_PATH_DOTDOT);
    CHECK(archive_path_target("ux0:data/game", "a/../../x",
                              strlen("a/../../x"), &target) ==
          ARCHIVE_PATH_DOTDOT);
    CHECK(archive_path_target("ux0:data/game", "x.vftp.part",
                              strlen("x.vftp.part"), &target) ==
          ARCHIVE_PATH_SIDECAR);
    CHECK(archive_path_target("app0:game", "x.txt", strlen("x.txt"),
                              &target) == ARCHIVE_PATH_DENIED);

    /* The screen passes, but the joined path passes the 1,024-byte cap. */
    char deep[1013];
    size_t used = 0;
    for (int i = 0; i < 202; ++i) {
        memcpy(deep + used, "aaaa/", 5);
        used += 5;
    }
    memcpy(deep + used, "aa", 2);
    used += 2;
    CHECK(archive_path_screen(deep, used) == ARCHIVE_PATH_OK);
    CHECK(archive_path_target("ux0:data/game", deep, used, &target) ==
          ARCHIVE_PATH_TOO_LONG);
}

static void check_stem(const char *path, const char *want,
                       ArchiveContainerKind kind)
{
    ArchiveStem stem;
    ArchiveStemResult result = archive_stem(path, &stem);
    if (result != ARCHIVE_STEM_OK) {
        fprintf(stderr, "archive_stem(\"%s\") = %d, want OK\n", path,
                (int)result);
        s_failures++;
        return;
    }
    if (strcmp(stem.stem, want) != 0 || stem.kind != kind) {
        fprintf(stderr, "archive_stem(\"%s\") = \"%s\"/%d, want \"%s\"/%d\n",
                path, stem.stem, (int)stem.kind, want, (int)kind);
        s_failures++;
    }
}

static void test_stem(void)
{
    check_stem("ux0:data/game.zip", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.tar.gz", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.tgz", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.tar.bz2", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.tar.zst", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/notes.txt.gz", "notes", ARCHIVE_CONTAINER_STREAM);
    check_stem("ux0:data/game.gz", "game", ARCHIVE_CONTAINER_STREAM);
    check_stem("ux0:data/game.bz2", "game", ARCHIVE_CONTAINER_STREAM);
    check_stem("ux0:data/game.zst", "game", ARCHIVE_CONTAINER_STREAM);
    check_stem("ux0:data/game.vpk", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.iso", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/game.lha", "game", ARCHIVE_CONTAINER_WRAPPER);
    check_stem("ux0:data/GAME.TAR.GZ", "GAME", ARCHIVE_CONTAINER_WRAPPER);

    ArchiveStem stem;
    CHECK(archive_stem("ux0:data/..zip", &stem) == ARCHIVE_STEM_UNSAFE);
    CHECK(archive_stem("ux0:data/...zip", &stem) == ARCHIVE_STEM_UNSAFE);
    CHECK(archive_stem("ux0:data/.zip", &stem) == ARCHIVE_STEM_NO_NAME);
    CHECK(archive_stem("ux0:data/", &stem) == ARCHIVE_STEM_NO_NAME);

    Path out;
    ArchiveContainerKind kind = ARCHIVE_CONTAINER_WRAPPER;
    CHECK(archive_destination("ux0:data/game.zip", &out, &kind) ==
          ARCHIVE_STEM_OK);
    CHECK(strcmp(out.text, "ux0:data/game") == 0);
    CHECK(kind == ARCHIVE_CONTAINER_WRAPPER);

    CHECK(archive_destination("ux0:data/notes.txt.gz", &out, &kind) ==
          ARCHIVE_STEM_OK);
    CHECK(strcmp(out.text, "ux0:data/notes") == 0);
    CHECK(kind == ARCHIVE_CONTAINER_STREAM);

    CHECK(archive_destination("app0:game.zip", &out, &kind) ==
          ARCHIVE_STEM_DENIED);
    CHECK(strcmp(archive_stem_reason(ARCHIVE_STEM_DENIED), "DENIED PATH") ==
          0);
}

static void check_create(const char *pane,
                         const ArchiveSelectionItem *items, int count,
                         const char *want)
{
    char name[PATH_NAME_MAX];
    ArchiveCreateResult result =
        archive_creation_name(pane, items, count, name, sizeof(name));
    if (result != ARCHIVE_CREATE_OK) {
        fprintf(stderr, "archive_creation_name(\"%s\", %d) = %d, want OK\n",
                pane, count, (int)result);
        s_failures++;
        return;
    }
    if (strcmp(name, want) != 0) {
        fprintf(stderr, "archive_creation_name(\"%s\", %d) = \"%s\", want "
                        "\"%s\"\n",
                pane, count, name, want);
        s_failures++;
    }
}

static void test_creation(void)
{
    const ArchiveSelectionItem file[] = {{"ux0:data/readme.txt", 0}};
    const ArchiveSelectionItem folder[] = {{"ux0:data/game", 1}};
    const ArchiveSelectionItem dotted[] = {{"ux0:data/my.game", 1}};
    const ArchiveSelectionItem marks[] = {{"ux0:data/games/a.txt", 0},
                                          {"ux0:data/games/b.txt", 0},
                                          {"ux0:data/games/c", 1}};
    const ArchiveSelectionItem zip[] = {{"ux0:data/game.zip", 0}};
    const ArchiveSelectionItem upper[] = {{"ux0:data/Game.ZIP", 0}};
    const ArchiveSelectionItem hostile[] = {{"ux0:data/..zip", 0}};
    const ArchiveSelectionItem hostile2[] = {{"ux0:data/...zip", 0}};

    check_create("ux0:data", file, 1, "readme.zip");
    check_create("ux0:data", folder, 1, "game.zip");
    check_create("ux0:data", dotted, 1, "my.game.zip");
    check_create("ux0:data/games", marks, 3, "games.zip");
    check_create("ux0:", marks, 3, "ARCHIVE.zip");
    check_create("ux0:data", zip, 1, "game copy.zip");
    check_create("ux0:data", upper, 1, "Game copy.ZIP");

    char name[PATH_NAME_MAX];
    CHECK(archive_creation_name("ux0:data", hostile, 1, name, sizeof(name)) ==
          ARCHIVE_CREATE_UNSAFE);
    CHECK(archive_creation_name("ux0:data", hostile2, 1, name,
                                sizeof(name)) == ARCHIVE_CREATE_UNSAFE);
    CHECK(archive_creation_name("ux0:data", NULL, 0, name, sizeof(name)) ==
          ARCHIVE_CREATE_NOTHING);

    const ArchiveSelectionItem inside[] = {{"ux0:data/game", 1}};
    CHECK(archive_creation_name("ux0:data/game", inside, 1, name,
                                sizeof(name)) ==
          ARCHIVE_CREATE_TARGET_INSIDE_SELECTION);
    CHECK(archive_creation_name("ux0:data/game/sub", inside, 1, name,
                                sizeof(name)) ==
          ARCHIVE_CREATE_TARGET_INSIDE_SELECTION);
    CHECK(strcmp(archive_create_reason(
                     ARCHIVE_CREATE_TARGET_INSIDE_SELECTION),
                 "TARGET INSIDE SELECTION") == 0);

    Path target;
    CHECK(archive_creation_target("ux0:data", file, 1, &target) ==
          ARCHIVE_CREATE_OK);
    CHECK(strcmp(target.text, "ux0:data/readme.zip") == 0);
    CHECK(archive_creation_target("app0:", file, 1, &target) ==
          ARCHIVE_CREATE_DENIED);
}

static void test_slots(void)
{
    CHECK(archive_wrapper_slot(0, 0) == ARCHIVE_SLOT_FREE);
    CHECK(archive_wrapper_slot(1, 1) == ARCHIVE_SLOT_MERGE);
    CHECK(archive_wrapper_slot(1, 0) == ARCHIVE_SLOT_NAME_IN_USE);

    CHECK(archive_creation_slot(0, 0) == ARCHIVE_SLOT_FREE);
    CHECK(archive_creation_slot(1, 0) == ARCHIVE_SLOT_ASK_REPLACE);
    CHECK(archive_creation_slot(1, 1) == ARCHIVE_SLOT_NAME_IN_USE);
}

static void test_summary(void)
{
    ArchiveScanSummary summary;

    archive_scan_summary(NULL, 0, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_EMPTY);
    CHECK(summary.entry_count == 0);
    CHECK(summary.safe_count == 0);

    const ArchiveScanEntry single[] = {
        ENTRY("game/", ARCHIVE_ENTRY_DIR, 0, 1, 0),
        ENTRY("game/readme.txt", ARCHIVE_ENTRY_FILE, 10, 1, 0),
        ENTRY("game/sub/", ARCHIVE_ENTRY_DIR, 0, 1, 0),
    };
    archive_scan_summary(single, 3, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_SINGLE_ROOT);
    CHECK(summary.entry_count == 3);
    CHECK(summary.safe_count == 3);
    CHECK(summary.root_len == 4);
    CHECK(strcmp(summary.root, "game") == 0);
    CHECK(summary.declared_bytes == 10);
    CHECK(!summary.any_unknown);
    CHECK(!summary.any_encrypted);

    const ArchiveScanEntry flat[] = {
        ENTRY("readme.txt", ARCHIVE_ENTRY_FILE, 5, 1, 0),
        ENTRY("game/readme.txt", ARCHIVE_ENTRY_FILE, 1, 1, 0),
    };
    archive_scan_summary(flat, 2, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_FLAT);
    CHECK(summary.root_len == 0);

    const ArchiveScanEntry top_file[] = {
        ENTRY("game", ARCHIVE_ENTRY_FILE, 5, 1, 0),
        ENTRY("game/readme.txt", ARCHIVE_ENTRY_FILE, 1, 1, 0),
    };
    archive_scan_summary(top_file, 2, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_FLAT);

    const ArchiveScanEntry unsafe[] = {
        ENTRY("../x", ARCHIVE_ENTRY_FILE, 0, 0, 0),
    };
    archive_scan_summary(unsafe, 1, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_FLAT);
    CHECK(summary.entry_count == 1);
    CHECK(summary.safe_count == 0);

    const ArchiveScanEntry changing[] = {
        ENTRY("game/a.bin", ARCHIVE_ENTRY_FILE, 0, 0, 1),
        ENTRY("game/b.bin", ARCHIVE_ENTRY_FILE, 7, 1, 0),
    };
    archive_scan_summary(changing, 2, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_SINGLE_ROOT);
    CHECK(summary.declared_bytes == 7);
    CHECK(summary.any_unknown);
    CHECK(summary.any_encrypted);

    /* The console folds names, so the shared root does too. */
    const ArchiveScanEntry folded[] = {
        ENTRY("Game/", ARCHIVE_ENTRY_DIR, 0, 1, 0),
        ENTRY("game/readme.txt", ARCHIVE_ENTRY_FILE, 2, 1, 0),
    };
    archive_scan_summary(folded, 2, &summary);
    CHECK(summary.layout == ARCHIVE_LAYOUT_SINGLE_ROOT);
    CHECK(strcmp(summary.root, "Game") == 0);
    CHECK(summary.declared_bytes == 2);
}

static void test_collision(void)
{
    char key[PATH_MAX_LEN];

    CHECK(archive_collision_key("Game/Readme.TXT",
                                strlen("Game/Readme.TXT"), key, sizeof(key)));
    CHECK(strcmp(key, "game/readme.txt") == 0);
    CHECK(archive_collision_key("game/readme.txt/",
                                strlen("game/readme.txt/"), key, sizeof(key)));
    CHECK(strcmp(key, "game/readme.txt") == 0);

    CHECK(archive_collision_same("Game/Readme.TXT",
                                 strlen("Game/Readme.TXT"), "game/readme.txt/",
                                 strlen("game/readme.txt/")));
    CHECK(!archive_collision_same("game/a", strlen("game/a"), "game/b",
                                  strlen("game/b")));
    /* UTF-8 beyond ASCII is not folded; the console rule is ASCII only. */
    CHECK(!archive_collision_same("\xC3\x84.TXT", 6, "\xC3\xA4.txt", 6));

    char tiny[3];
    CHECK(!archive_collision_key("game", 4, tiny, sizeof(tiny)));
}

static void test_skips(void)
{
    ArchiveSkipList list;
    CHECK(archive_skip_list_init(&list, 2));
    archive_skip_list_add(&list, "a/one", "TRAVERSAL");
    archive_skip_list_add(&list, "a/two", "NUL BYTE");
    archive_skip_list_add(&list, "a/three", "RESERVED NAME");
    CHECK(list.count == 2);
    CHECK(list.total == 3);
    CHECK(strcmp(list.rows[0].path, "a/one") == 0);
    CHECK(strcmp(list.rows[0].reason, "TRAVERSAL") == 0);
    CHECK(strcmp(list.rows[1].path, "a/two") == 0);
    CHECK(archive_skip_list_more(&list) == 1);

    char tail[32];
    CHECK(archive_skip_tail(tail, sizeof(tail), 1));
    CHECK(strcmp(tail, "1 MORE SKIPPED") == 0);
    CHECK(!archive_skip_tail(tail, sizeof(tail), 0));

    archive_skip_list_free(&list);
    CHECK(list.rows == NULL);
    CHECK(list.count == 0);
    CHECK(list.total == 0);
    CHECK(list.cap == 0);
}

int main(void)
{
    test_path_screen();
    test_path_target();
    test_stem();
    test_creation();
    test_slots();
    test_summary();
    test_collision();
    test_skips();

    if (s_failures != 0) {
        fprintf(stderr, "test_archive_plan: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_archive_plan: OK\n");
    return 0;
}
