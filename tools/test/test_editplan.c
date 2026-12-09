/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/editplan.h"
#include "core/path.h"
#include "fake_fs.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void setup(void)
{
    fake_fs_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_dir("ux0:data/vitaFTPShell");
    fake_fs_add_dir("ur0:");
    fake_fs_add_dir("ur0:data");
    fake_fs_add_dir("ur0:tai");
    fake_fs_add_dir("ux0:tai");
    fake_fs_add_dir("os0:");
    fake_fs_add_dir("os0:data");
}

static void test_backup_scope(void)
{
    CHECK(editplan_backup_required("ur0:tai/config.txt") == 1);
    CHECK(editplan_backup_required("ur0:data/notes.txt") == 1);
    CHECK(editplan_backup_required("ux0:tai/plugins.txt") == 1);
    CHECK(editplan_backup_required("ux0:tai/sub/plugin.skprx") == 1);
    CHECK(editplan_backup_required("ux0:data/notes.txt") == 0);
    CHECK(editplan_backup_required("ux0:/notes.txt") == 0);
    CHECK(editplan_backup_required("os0:data/config.txt") == 0);
    CHECK(editplan_backup_required("ur0:tai/config.txt.vtps.bkp") == 0);
    CHECK(editplan_backup_required(PATH_EDITOR_DIR "/backups/x") == 0);
    CHECK(editplan_backup_required("ux0:data/vitaFTPShell/editor/spool/x") ==
          0);
}

static void test_backup_name(void)
{
    char out[PATH_MAX_LEN];
    char long_leaf[PATH_NAME_MAX];
    Path target;

    CHECK(editplan_backup_name(out, sizeof(out), "ur0:tai/config.txt") ==
          EDITPLAN_OK);
    CHECK(strcmp(out, "ur0:tai/config.txt.vtps.bkp") == 0);

    memset(long_leaf, 'a', sizeof(long_leaf));
    long_leaf[250] = '\0';
    CHECK(path_join("ur0:tai", long_leaf, &target) == PATH_OK);
    CHECK(editplan_backup_name(out, sizeof(out), target.text) ==
          EDITPLAN_ERR_NAME_TOO_LONG);
}

static void test_remote_names(void)
{
    char one[PATH_NAME_MAX];
    char two[PATH_NAME_MAX];
    char three[PATH_NAME_MAX];

    CHECK(editplan_remote_component(one, sizeof(one), "host/with/slash",
                                    "../x", 0) == EDITPLAN_OK);
    CHECK(strchr(one, '/') == NULL);
    CHECK(strchr(one, '\\') == NULL);
    CHECK(strchr(one, ':') == NULL);
    CHECK(strstr(one, "..") == NULL);
    CHECK(strlen(one) < PATH_NAME_MAX);

    CHECK(editplan_remote_component(two, sizeof(two), "a:b", "control\x01",
                                    0) == EDITPLAN_OK);
    CHECK(strchr(two, '/') == NULL);
    CHECK(strchr(two, ':') == NULL);
    CHECK(strstr(two, "..") == NULL);

    CHECK(editplan_remote_component(three, sizeof(three), "a:b", "control\x01",
                                    1) == EDITPLAN_OK);
    CHECK(strcmp(two, three) != 0);

    {
        char long_path[700];
        memset(long_path, 'z', sizeof(long_path));
        long_path[sizeof(long_path) - 1] = '\0';
        CHECK(editplan_remote_component(one, sizeof(one), "host", long_path,
                                        0) == EDITPLAN_OK);
        CHECK(strlen(one) < PATH_NAME_MAX);
    }

    CHECK(editplan_remote_temp_name(one, sizeof(one), "/dir/note.txt", 0) ==
          EDITPLAN_OK);
    CHECK(strcmp(one, "note.txt.vtps.part") == 0);
    CHECK(editplan_remote_temp_name(two, sizeof(two), "/dir/note.txt", 2) ==
          EDITPLAN_OK);
    CHECK(strcmp(two, "note.txt.vtps.part-2") == 0);

    {
        char long_leaf[PATH_NAME_MAX];
        memset(long_leaf, 'a', sizeof(long_leaf));
        long_leaf[250] = '\0';
        CHECK(editplan_remote_temp_name(one, sizeof(one), long_leaf, 0) ==
              EDITPLAN_ERR_NAME_TOO_LONG);
    }

    /* The remote listing hides the editor's own temp names (R27, M82). */
    CHECK(editplan_remote_temp_is("note.txt.vtps.part") == 1);
    CHECK(editplan_remote_temp_is("note.txt.vtps.part-2") == 1);
    CHECK(editplan_remote_temp_is("note.txt.vtps.part-12") == 1);
    CHECK(editplan_remote_temp_is("note.txt.vtps.part-x") == 0);
    CHECK(editplan_remote_temp_is("note.txt.vtps.part-") == 0);
    CHECK(editplan_remote_temp_is("note.txt") == 0);
    CHECK(editplan_remote_temp_is("note.txt.part") == 0);
    CHECK(editplan_remote_temp_is("") == 0);
    CHECK(editplan_remote_temp_is(NULL) == 0);
}

static void test_remote_backup_path(void)
{
    FsPort *fs = fake_fs_port();
    Path out;
    char existing[PATH_MAX_LEN];
    char component[PATH_NAME_MAX];

    CHECK(editplan_ensure_dirs(fs) == FS_OK);
    CHECK(editplan_remote_backup_path(fs, "host", "/dir/note.txt", &out) ==
          EDITPLAN_OK);
    CHECK(strncmp(out.text, PATH_EDITOR_BACKUP_DIR "/", strlen(
              PATH_EDITOR_BACKUP_DIR) + 1) == 0);

    CHECK(editplan_remote_component(component, sizeof(component), "host",
                                    "/dir/note.txt", 0) == EDITPLAN_OK);
    snprintf(existing, sizeof(existing), "%s/%s", PATH_EDITOR_BACKUP_DIR,
             component);
    fake_fs_add_file(existing, 1);
    CHECK(editplan_remote_backup_path(fs, "host", "/dir/note.txt", &out) ==
          EDITPLAN_OK);
    CHECK(strcmp(out.text, existing) != 0);
}

typedef struct {
    const char *text;
    size_t offset;
} Feed;

static int feed(void *ctx, char *out, size_t cap, size_t *len)
{
    Feed *f = ctx;
    size_t total = strlen(f->text);
    size_t take;

    if (f->offset >= total) {
        *len = 0;
        return 0;
    }
    take = total - f->offset;
    if (take > cap)
        take = cap;
    memcpy(out, f->text + f->offset, take);
    f->offset += take;
    *len = take;
    return 1;
}

static void test_backup_write(void)
{
    FsPort *fs = fake_fs_port();
    char backup[PATH_MAX_LEN];
    char text[64];
    int skipped = 0;

    fake_fs_seed_file("ur0:tai/config.txt", "opened\n", 7);
    CHECK(editplan_backup_name(backup, sizeof(backup), "ur0:tai/config.txt") ==
          EDITPLAN_OK);

    CHECK(editplan_write_backup(fs, "ur0:tai/config.txt", "opened\n", 7,
                                &skipped) == FS_OK);
    CHECK(skipped == 0);
    CHECK(fake_fs_read_file(backup, text, sizeof(text)) == 7);
    CHECK(memcmp(text, "opened\n", 7) == 0);

    /* A failed write leaves the old backup byte-identical. */
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_IO);
    CHECK(editplan_write_backup(fs, "ur0:tai/config.txt", "changed\n", 8,
                                &skipped) == FS_IO);
    CHECK(fake_fs_read_file(backup, text, sizeof(text)) == 7);
    CHECK(memcmp(text, "opened\n", 7) == 0);

    /* A missing original skips the backup and writes nothing. */
    CHECK(editplan_write_backup(fs, "ur0:tai/missing.txt", "x", 1, &skipped) ==
          FS_OK);
    CHECK(skipped == 1);

    /* A path outside the scope skips too. */
    CHECK(editplan_write_backup(fs, "ux0:data/notes.txt", "x", 1, &skipped) ==
          FS_OK);
    CHECK(skipped == 1);
}

static void test_save_local(void)
{
    FsPort *fs = fake_fs_port();
    Feed feed_ctx;
    FtpCommitStep step = FTP_COMMIT_OK;
    char text[64];
    FsEntry entry;

    fake_fs_seed_file("ux0:data/note.txt", "old", 3);

    feed_ctx.text = "new";
    feed_ctx.offset = 0;
    CHECK(editplan_save_local(fs, "ux0:data/note.txt", feed, &feed_ctx, &step) ==
          FS_OK);
    CHECK(step == FTP_COMMIT_OK);
    CHECK(fake_fs_read_file("ux0:data/note.txt", text, sizeof(text)) == 3);
    CHECK(memcmp(text, "new", 3) == 0);
    CHECK(!fake_fs_exists("ux0:data/note.txt.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/note.txt.vftp.old"));

    /* A failed write leaves the target byte-identical. */
    feed_ctx.text = "broken";
    feed_ctx.offset = 0;
    fake_fs_fail_op(FAKE_FS_OP_WRITE, FS_IO);
    CHECK(editplan_save_local(fs, "ux0:data/note.txt", feed, &feed_ctx, &step) ==
          FS_IO);
    CHECK(fake_fs_read_file("ux0:data/note.txt", text, sizeof(text)) == 3);
    CHECK(memcmp(text, "new", 3) == 0);
    CHECK(!fake_fs_exists("ux0:data/note.txt.vftp.part"));

    /* The aside path is used when the platform cannot replace on rename. */
    fake_fs_set_rename_replaces(0);
    feed_ctx.text = "aside";
    feed_ctx.offset = 0;
    CHECK(editplan_save_local(fs, "ux0:data/note.txt", feed, &feed_ctx, &step) ==
          FS_OK);
    CHECK(fake_fs_read_file("ux0:data/note.txt", text, sizeof(text)) == 5);
    CHECK(memcmp(text, "aside", 5) == 0);
    CHECK(!fake_fs_exists("ux0:data/note.txt.vftp.part"));
    CHECK(!fake_fs_exists("ux0:data/note.txt.vftp.old"));
    CHECK(fs->stat(fs->ctx, "ux0:data/note.txt", &entry) == FS_OK);
}

static void test_copy_file(void)
{
    FsPort *fs = fake_fs_port();
    char text[32];

    fake_fs_seed_file("ux0:data/spool.bin", "payload", 7);
    CHECK(editplan_copy_file(fs, "ux0:data/spool.bin",
                             "ux0:data/backup.bin") == FS_OK);
    CHECK(fake_fs_read_file("ux0:data/backup.bin", text, sizeof(text)) == 7);
    CHECK(memcmp(text, "payload", 7) == 0);
    CHECK(editplan_copy_file(fs, "ux0:data/missing.bin",
                             "ux0:data/backup.bin") == FS_NOT_FOUND);
}

static void test_sweeps(void)
{
    FsPort *fs = fake_fs_port();

    CHECK(editplan_ensure_dirs(fs) == FS_OK);
    fake_fs_seed_file(PATH_EDITOR_SPOOL_DIR "/open.bin", "a", 1);
    fake_fs_seed_file(PATH_EDITOR_SPOOL_DIR "/save.bin", "b", 1);
    CHECK(editplan_sweep_spool(fs, PATH_EDITOR_SPOOL_DIR "/open.bin") ==
          FS_OK);
    CHECK(fake_fs_exists(PATH_EDITOR_SPOOL_DIR "/open.bin"));
    CHECK(!fake_fs_exists(PATH_EDITOR_SPOOL_DIR "/save.bin"));
    CHECK(editplan_sweep_spool(fs, NULL) == FS_OK);
    CHECK(!fake_fs_exists(PATH_EDITOR_SPOOL_DIR "/open.bin"));

    fake_fs_add_file(PATH_EDITOR_BACKUP_DIR "/one", 0);
    fake_fs_set_size(PATH_EDITOR_BACKUP_DIR "/one", 10u * 1024u * 1024u);
    fake_fs_add_file(PATH_EDITOR_BACKUP_DIR "/two", 0);
    fake_fs_set_size(PATH_EDITOR_BACKUP_DIR "/two", 10u * 1024u * 1024u);
    fake_fs_add_file(PATH_EDITOR_BACKUP_DIR "/three", 0);
    fake_fs_set_size(PATH_EDITOR_BACKUP_DIR "/three", 10u * 1024u * 1024u);
    fake_fs_add_file(PATH_EDITOR_BACKUP_DIR "/four", 0);
    fake_fs_set_size(PATH_EDITOR_BACKUP_DIR "/four", 10u * 1024u * 1024u);
    fake_fs_set_mtime(PATH_EDITOR_BACKUP_DIR "/one", 10);
    fake_fs_set_mtime(PATH_EDITOR_BACKUP_DIR "/two", 20);
    fake_fs_set_mtime(PATH_EDITOR_BACKUP_DIR "/three", 30);
    fake_fs_set_mtime(PATH_EDITOR_BACKUP_DIR "/four", 40);

    CHECK(editplan_sweep_backups(fs, PATH_EDITOR_BACKUP_DIR "/four") == FS_OK);
    CHECK(!fake_fs_exists(PATH_EDITOR_BACKUP_DIR "/one"));
    CHECK(fake_fs_exists(PATH_EDITOR_BACKUP_DIR "/four"));

    /* The active path survives even when it is the oldest. */
    fake_fs_add_file(PATH_EDITOR_BACKUP_DIR "/five", 0);
    fake_fs_set_size(PATH_EDITOR_BACKUP_DIR "/five", 10u * 1024u * 1024u);
    fake_fs_set_mtime(PATH_EDITOR_BACKUP_DIR "/five", 5);
    CHECK(editplan_sweep_backups(fs, PATH_EDITOR_BACKUP_DIR "/five") == FS_OK);
    CHECK(fake_fs_exists(PATH_EDITOR_BACKUP_DIR "/five"));
    CHECK(!fake_fs_exists(PATH_EDITOR_BACKUP_DIR "/two"));
}

static void test_stale(void)
{
    EditPlanFacts captured = {100, 1000, 1, 1};
    EditPlanFacts current = {100, 1000, 1, 1};

    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_SAME);
    current.size = 101;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_CHANGED);
    current.size = 100;
    current.mtime = 1001;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_CHANGED);

    /* Size-only: the mtime is ignored when either side lacks it. */
    current.mtime_known = 0;
    current.mtime = 0;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_SAME);
    current.size = 101;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_CHANGED);

    /* Mtime-only. */
    captured.size_known = 0;
    current.size_known = 0;
    captured.mtime_known = 1;
    current.mtime_known = 1;
    current.mtime = 1000;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_SAME);
    current.mtime = 999;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_CHANGED);

    /* Neither fact known asks. */
    captured.mtime_known = 0;
    current.mtime_known = 0;
    CHECK(editplan_stale(&captured, &current) == EDITPLAN_STALE_UNKNOWN);
}

static void test_claims(void)
{
    EditPlanClaims claims;
    Site site;

    memset(&site, 0, sizeof(site));
    snprintf(site.host, sizeof(site.host), "example.test");
    site.port = 21;
    snprintf(site.username, sizeof(site.username), "vita");

    editplan_claims_init(&claims);
    CHECK(!editplan_remote_held(&claims, &site, "/a.txt"));
    CHECK(editplan_remote_claim(&claims, &site, "/a.txt") == 1);
    CHECK(editplan_remote_held(&claims, &site, "/a.txt"));
    CHECK(editplan_remote_claim(&claims, &site, "/a.txt") == 1);
    CHECK(!editplan_remote_held(&claims, &site, "/b.txt"));

    site.port = 2121;
    CHECK(!editplan_remote_held(&claims, &site, "/a.txt"));
    site.port = 21;
    snprintf(site.username, sizeof(site.username), "other");
    CHECK(!editplan_remote_held(&claims, &site, "/a.txt"));
    snprintf(site.username, sizeof(site.username), "vita");

    editplan_remote_release(&claims, &site, "/a.txt");
    CHECK(!editplan_remote_held(&claims, &site, "/a.txt"));
}

int main(void)
{
    setup();
    test_backup_scope();
    test_backup_name();
    test_remote_names();
    test_remote_backup_path();
    test_backup_write();
    test_save_local();
    test_copy_file();
    test_sweeps();
    test_stale();
    test_claims();

    if (s_failures != 0) {
        fprintf(stderr, "test_editplan: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_editplan: OK\n");
    return 0;
}
