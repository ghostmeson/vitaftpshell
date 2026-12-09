/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/install.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static int load_fixture(const char *name, unsigned char *buf, size_t cap,
                        size_t *len)
{
    static const char *const DIRS[] = {
        "tools/test/fixtures/install", "./fixtures/install",
        "../tools/test/fixtures/install", "../../tools/test/fixtures/install"};

    for (size_t i = 0; i < sizeof(DIRS) / sizeof(DIRS[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", DIRS[i], name);
        FILE *file = fopen(path, "rb");
        if (file == NULL)
            continue;
        size_t got = fread(buf, 1, cap, file);
        fclose(file);
        *len = got;
        return 1;
    }
    return 0;
}

static ArchiveScanEntry file_entry(const char *path, uint64_t size)
{
    ArchiveScanEntry entry;
    memset(&entry, 0, sizeof(entry));
    entry.path = path;
    entry.path_len = strlen(path);
    entry.kind = ARCHIVE_ENTRY_FILE;
    entry.size = size;
    entry.size_known = 1;
    return entry;
}

static InstallView base_view(const ArchiveScanEntry *entries, int count,
                             const unsigned char *sfo, size_t sfo_len,
                             const unsigned char *eboot, size_t eboot_len)
{
    InstallView view;
    memset(&view, 0, sizeof(view));
    view.source_path = "ux0:data/homebrew.vpk";
    view.entries = entries;
    view.entry_count = count;
    view.archive_readable = 1;
    view.sfo = sfo;
    view.sfo_len = sfo_len;
    view.eboot = eboot;
    view.eboot_len = eboot_len;
    view.source_size = 4096;
    view.source_size_known = 1;
    view.source_mtime = 1700000000;
    view.source_mtime_known = 1;
    return view;
}

static void test_valid(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[4];
    InstallInfo info;

    CHECK(load_fixture("full.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));

    entries[0] = file_entry("sce_sys", 0);
    entries[0].kind = ARCHIVE_ENTRY_DIR;
    entries[1] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[2] = file_entry("eboot.bin", eboot_len);
    entries[3] = file_entry("data/game.dat", 1000);

    InstallView view = base_view(entries, 4, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(strcmp(info.title, "Vita FTP Shell") == 0);
    CHECK(strcmp(info.title_id, "HOMEBREW1") == 0);
    CHECK(strcmp(info.version, "01.00") == 0);
    CHECK(strcmp(info.category, "gd") == 0);
    CHECK(info.permission == INSTALL_PERM_STANDARD);
    CHECK(info.state == INSTALL_STATE_NEW);
    CHECK(info.unpacked_known == 1);
    CHECK(info.unpacked_size == (uint64_t)(sfo_len + eboot_len + 1000));
    CHECK(strcmp(info.source, "ux0:data/homebrew.vpk") == 0);
    CHECK(info.source_size == 4096);
    CHECK(info.source_size_known == 1);
    CHECK(info.source_mtime == 1700000000);
    CHECK(info.source_mtime_known == 1);
    CHECK(info.restart_required == 0);
}

static void test_refusals(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    unsigned char bad_sfo[1024];
    size_t bad_sfo_len = 0;
    ArchiveScanEntry entries[3];
    InstallView view;
    InstallInfo info;

    CHECK(load_fixture("full.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));
    CHECK(load_fixture("truncated.sfo", bad_sfo, sizeof(bad_sfo),
                       &bad_sfo_len));

    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);
    entries[2] = file_entry("data/game.dat", 1000);

    view = base_view(entries, 3, sfo, sfo_len, eboot, eboot_len);
    view.source_path = "ux0:data/homebrew.pkg";
    CHECK(install_validate(&view, &info) == INSTALL_NOT_VPK);

    view = base_view(entries, 3, sfo, sfo_len, eboot, eboot_len);
    view.archive_readable = 0;
    CHECK(install_validate(&view, &info) == INSTALL_NOT_ARCHIVE);

    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    entries[0] = file_entry("eboot.bin", eboot_len);
    entries[1] = file_entry("data/game.dat", 1000);
    CHECK(install_validate(&view, &info) == INSTALL_NO_SFO);

    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("data/game.dat", 1000);
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_NO_EBOOT);

    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);
    entries[1].encrypted = 1;
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_ENCRYPTED);

    entries[1].encrypted = 0;
    view = base_view(entries, 2, bad_sfo, bad_sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_BAD_SFO);

    /* A missing or too-short eboot header is not a permission guess. */
    view = base_view(entries, 2, sfo, sfo_len, eboot, 4);
    CHECK(install_validate(&view, &info) == INSTALL_BAD_EBOOT);
    view = base_view(entries, 2, sfo, sfo_len, NULL, 0);
    CHECK(install_validate(&view, &info) == INSTALL_BAD_EBOOT);

    CHECK(strcmp(install_check_text(INSTALL_NO_SFO), "MISSING PARAM.SFO") ==
          0);
}

static void test_title_rules(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[2];
    InstallInfo info;

    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));
    entries[0] = file_entry("sce_sys/param.sfo", 1);
    entries[1] = file_entry("eboot.bin", eboot_len);

    CHECK(load_fixture("bad-title.sfo", sfo, sizeof(sfo), &sfo_len));
    InstallView view =
        base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_BAD_TITLE_ID);

    CHECK(load_fixture("missing-title.sfo", sfo, sizeof(sfo), &sfo_len));
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_BAD_SFO);

    CHECK(load_fixture("empty-title.sfo", sfo, sizeof(sfo), &sfo_len));
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_EMPTY_TITLE);
}

static void test_permissions(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[2];
    InstallInfo info;

    CHECK(load_fixture("full.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("eboot-full.bin", eboot, sizeof(eboot), &eboot_len));
    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);
    InstallView view =
        base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(info.permission == INSTALL_PERM_FULL);

    CHECK(load_fixture("eboot-unknown.bin", eboot, sizeof(eboot),
                       &eboot_len));
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(info.permission == INSTALL_PERM_UNKNOWN);
}

static void test_installed_version(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char installed[1024];
    size_t installed_len = 0;
    unsigned char bad_installed[1024];
    size_t bad_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[2];
    InstallInfo info;

    CHECK(load_fixture("full.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("installed.sfo", installed, sizeof(installed),
                       &installed_len));
    CHECK(load_fixture("bad-offset.sfo", bad_installed, sizeof(bad_installed),
                       &bad_len));
    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));

    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);

    InstallView view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    view.installed_sfo = installed;
    view.installed_sfo_len = installed_len;
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(info.state == INSTALL_STATE_UPDATE);
    CHECK(info.installed_version_known == 1);
    CHECK(strcmp(info.installed_version, "01.00") == 0);

    /* The installed SFO exists but its version cannot be read: the state is
     * still UPDATE, and the version stays unknown rather than guessed. */
    view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    view.installed_sfo = bad_installed;
    view.installed_sfo_len = bad_len;
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(info.state == INSTALL_STATE_UPDATE);
    CHECK(info.installed_version_known == 0);
    CHECK(info.installed_version[0] == '\0');
}

static void test_restart_flag(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[2];
    InstallInfo info;

    CHECK(load_fixture("self.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));
    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);

    InstallView view = base_view(entries, 2, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(strcmp(info.title_id, "VFTPSHELL") == 0);
    CHECK(info.restart_required == 1);
}

static void test_unpacked_size(void)
{
    unsigned char sfo[1024];
    size_t sfo_len = 0;
    unsigned char eboot[256];
    size_t eboot_len = 0;
    ArchiveScanEntry entries[5];
    InstallInfo info;

    CHECK(load_fixture("minimal.sfo", sfo, sizeof(sfo), &sfo_len));
    CHECK(load_fixture("eboot-standard.bin", eboot, sizeof(eboot),
                       &eboot_len));
    entries[0] = file_entry("sce_sys/param.sfo", sfo_len);
    entries[1] = file_entry("eboot.bin", eboot_len);
    entries[2] = file_entry("data/one.bin", 100);
    entries[2].size_known = 0;
    entries[3] = file_entry("data/two.bin", 200);
    entries[4] = file_entry("data/three.bin", 300);

    InstallView view = base_view(entries, 5, sfo, sfo_len, eboot, eboot_len);
    CHECK(install_validate(&view, &info) == INSTALL_OK);
    CHECK(info.unpacked_known == 0);
    CHECK(info.unpacked_size == (uint64_t)(sfo_len + eboot_len + 500));
}

static void test_source_matches(void)
{
    InstallInfo info;
    unsigned char sha1[20];

    memset(&info, 0, sizeof(info));
    memset(sha1, 0xAB, sizeof(sha1));
    info.source_size = 4096;
    info.source_size_known = 1;
    info.source_mtime = 1700000000;
    info.source_mtime_known = 1;
    memcpy(info.sha1, sha1, sizeof(sha1));
    info.sha1_known = 1;

    CHECK(install_source_matches(&info, 4096, 1, 1700000000, 1, sha1, 1));
    CHECK(!install_source_matches(&info, 4097, 1, 1700000000, 1, sha1, 1));
    CHECK(!install_source_matches(&info, 4096, 1, 1700000001, 1, sha1, 1));
    sha1[0] ^= 0xFF;
    CHECK(!install_source_matches(&info, 4096, 1, 1700000000, 1, sha1, 1));

    /* An unknown field cannot prove a change, so it does not refuse. */
    sha1[0] ^= 0xFF;
    CHECK(install_source_matches(&info, 4096, 0, 1700000000, 0, NULL, 0));
    CHECK(install_source_matches(&info, 4096, 1, 1700000000, 1, NULL, 0));
}

static void test_batch_order(void)
{
    InstallInfo items[3];
    int order[3] = {-1, -1, -1};
    memset(items, 0, sizeof(items));
    items[0].restart_required = 1;
    items[2].restart_required = 1;

    install_batch_order(items, 3, order);
    CHECK(order[0] == 1);
    CHECK(order[1] == 0);
    CHECK(order[2] == 2);
}

static void test_space(void)
{
    InstallInfo info;
    uint64_t required = 0;

    memset(&info, 0, sizeof(info));
    info.unpacked_size = 1000u * 1024u * 1024u;
    info.unpacked_known = 1;

    CHECK(install_space_required(&info, &required) == 1);
    CHECK(required == 1000u * 1024u * 1024u + INSTALL_SPACE_HEADROOM);
    CHECK(install_space_fits(&info, required, 1, &required) == 1);
    CHECK(install_space_fits(&info, required - 1, 1, &required) == 0);
    /* An unknown free-space value skips the check rather than guessing. */
    CHECK(install_space_fits(&info, 0, 0, &required) == 1);

    info.unpacked_known = 0;
    CHECK(install_space_required(&info, &required) == 0);
}

int main(void)
{
    test_valid();
    test_refusals();
    test_title_rules();
    test_permissions();
    test_installed_version();
    test_restart_flag();
    test_unpacked_size();
    test_source_matches();
    test_space();
    test_batch_order();

    if (s_failures != 0) {
        fprintf(stderr, "test_install: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_install: OK\n");
    return 0;
}
