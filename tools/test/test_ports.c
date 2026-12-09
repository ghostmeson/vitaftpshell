/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fake_clock.h"
#include "fake_fs.h"
#include "fake_ime.h"
#include "fake_log.h"
#include "fake_net.h"
#include "fake_power.h"
#include "fake_promoter.h"
#include "core/imeconv.h"
#include "core/path.h"
#include "platform/clock.h"
#include "platform/fs.h"
#include "platform/ime.h"
#include "platform/log.h"
#include "platform/net.h"
#include "platform/power.h"
#include "platform/promoter.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static void test_fs_listing(void)
{
    fake_fs_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_dir("ux0:data/b");
    fake_fs_add_dir("ux0:data/a");
    fake_fs_add_file("ux0:data/z", 12);

    FsPort *fs = fake_fs_port();
    FsDir *dir = NULL;
    CHECK(fs->list_open(fs->ctx, "ux0:data", &dir) == FS_OK);

    FsEntry entry;
    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_OK);
    CHECK(strcmp(entry.name, "b") == 0);
    CHECK(entry.type == FS_ENTRY_DIR);

    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_OK);
    CHECK(strcmp(entry.name, "a") == 0);

    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_OK);
    CHECK(strcmp(entry.name, "z") == 0);
    CHECK(entry.size == 12);
    CHECK(entry.size_known == 1);

    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_END);
    fs->list_close(fs->ctx, dir);

    CHECK(fs->stat(fs->ctx, "ux0:nope", &entry) == FS_NOT_FOUND);

    fake_fs_set_free("ux0:", 4321, 1);
    FsFreeSpace space;
    CHECK(fs->free_space(fs->ctx, "ux0:data", &space) == FS_OK);
    CHECK(space.known == 1);
    CHECK(space.bytes == 4321);

    fake_fs_set_free("ur0:", 0, 0);
    CHECK(fs->free_space(fs->ctx, "ur0:data", &space) == FS_OK);
    CHECK(space.known == 0);
}

static void test_fs_read_at(void)
{
    static const char body[] = "0123456789";
    FsPort *fs;
    FsFile *file = NULL;
    char buf[16];
    size_t got;

    fake_fs_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_seed_file("ux0:data/ten", body, sizeof(body) - 1);

    fs = fake_fs_port();
    /* Every FsPort initializer must name read_at; a missing one is a null
     * call at the first preview, not a compile error. */
    CHECK(fs->read_at != NULL);
    if (fs->read_at == NULL)
        return;

    CHECK(fs->open(fs->ctx, "ux0:data/ten", FS_OPEN_READ, &file) == FS_OK);

    /* An offset read returns exactly the bytes at that offset. */
    memset(buf, 0, sizeof(buf));
    got = 99;
    CHECK(fs->read_at(fs->ctx, file, 3, buf, 4, &got) == FS_OK);
    CHECK(got == 4);
    CHECK(memcmp(buf, "3456", 4) == 0);

    /* A short read at the tail reports only the bytes that exist. */
    memset(buf, 0, sizeof(buf));
    got = 99;
    CHECK(fs->read_at(fs->ctx, file, 6, buf, 8, &got) == FS_OK);
    CHECK(got == 4);
    CHECK(memcmp(buf, "6789", 4) == 0);

    /* Reading at EOF is FS_END, not an error and not a wrapped read. */
    got = 99;
    CHECK(fs->read_at(fs->ctx, file, 10, buf, 4, &got) == FS_END);
    CHECK(got == 0);

    /* Past EOF is the same end. */
    got = 99;
    CHECK(fs->read_at(fs->ctx, file, 1000, buf, 4, &got) == FS_END);
    CHECK(got == 0);

    /* The platform may move the handle's position after read_at, so the two
     * calls are never mixed on one handle; reopen for the sequential read. */
    got = 0;
    CHECK(fs->read_at(fs->ctx, file, 8, buf, 2, &got) == FS_OK);
    CHECK(got == 2 && memcmp(buf, "89", 2) == 0);
    CHECK(fs->close(fs->ctx, file) == FS_OK);
    CHECK(fs->open(fs->ctx, "ux0:data/ten", FS_OPEN_READ, &file) == FS_OK);
    got = 0;
    CHECK(fs->read(fs->ctx, file, buf, 2, &got) == FS_OK);
    CHECK(got == 2 && memcmp(buf, "01", 2) == 0);

    /* A zero-length request asks for nothing and succeeds inside the file. */
    got = 99;
    CHECK(fs->read_at(fs->ctx, file, 0, NULL, 0, &got) == FS_OK);
    CHECK(got == 0);

    CHECK(fs->read_at(fs->ctx, NULL, 0, buf, 1, &got) == FS_INVALID);
    CHECK(fs->read_at(fs->ctx, file, 0, NULL, 1, &got) == FS_INVALID);

    fs->close(fs->ctx, file);
}

static void test_fs_partial_listing(void)
{
    fake_fs_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_file("ux0:data/a", 1);
    fake_fs_add_file("ux0:data/b", 2);
    fake_fs_fail_list_after(1);

    FsPort *fs = fake_fs_port();
    FsDir *dir = NULL;
    CHECK(fs->list_open(fs->ctx, "ux0:data", &dir) == FS_OK);

    FsEntry entry;
    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_OK);
    CHECK(strcmp(entry.name, "a") == 0);
    CHECK(fs->list_next(fs->ctx, dir, &entry) == FS_IO);
    fs->list_close(fs->ctx, dir);
}

static void test_net_queue_and_wait(void)
{
    fake_net_reset();
    NetPort *net = fake_net_port();

    NetAddress peer = {0xC0A8012Au, 21};
    NetSocket *a = NULL;
    CHECK(net->connect(net->ctx, &peer, 100, &a) == NET_OK);

    uint8_t buf[16];
    size_t got = 0;
    CHECK(net->receive(net->ctx, a, buf, sizeof(buf), &got) == NET_WOULD_BLOCK);
    CHECK(got == 0);

    fake_net_queue_rx(a, "hello", 5);
    CHECK(net->receive(net->ctx, a, buf, sizeof(buf), &got) == NET_OK);
    CHECK(got == 5);
    CHECK(memcmp(buf, "hello", 5) == 0);

    NetSocket *b = NULL;
    CHECK(net->connect(net->ctx, &peer, 100, &b) == NET_OK);

    fake_net_set_ready(a, NET_WAIT_READ);
    fake_net_set_ready(b, 0);

    NetWaitSet set;
    set.count = 2;
    set.items[0].socket = a;
    set.items[0].flags = NET_WAIT_READ;
    set.items[1].socket = b;
    set.items[1].flags = NET_WAIT_READ;

    NetReadySet ready;
    CHECK(net->wait(net->ctx, &set, 10, &ready) == NET_OK);
    CHECK(ready.count == 1);
    CHECK(ready.items[0].socket == a);

    fake_net_set_ready(a, 0);
    CHECK(net->wait(net->ctx, &set, 10, &ready) == NET_OK);
    CHECK(ready.count == 0);

    NetLink link;
    fake_net_set_link(1, 0, 0, 0);
    CHECK(net->link(net->ctx, &link) == NET_OK);
    CHECK(link.up == 1);
    CHECK(link.address_known == 0);
}

static void test_net_lifecycle(void)
{
    fake_net_reset();
    NetPort *net = fake_net_port();
    NetAddress peer = {0xC0A8012Au, 21};

    /* A closed socket returns its slot. */
    for (int i = 0; i < FAKE_NET_SOCKETS; ++i) {
        NetSocket *s = NULL;
        CHECK(net->connect(net->ctx, &peer, 100, &s) == NET_OK);
        net->close(net->ctx, s);
    }
    NetSocket *s = NULL;
    CHECK(net->connect(net->ctx, &peer, 100, &s) == NET_OK);

    /* Queued bytes make the socket readable, and EOF is distinguishable. */
    fake_net_queue_rx(s, "x", 1);
    NetWaitSet set;
    set.count = 1;
    set.items[0].socket = s;
    set.items[0].flags = NET_WAIT_READ;
    NetReadySet ready;
    CHECK(net->wait(net->ctx, &set, 1, &ready) == NET_OK);
    CHECK(ready.count == 1);

    uint8_t byte = 0;
    size_t got = 0;
    CHECK(net->receive(net->ctx, s, &byte, 1, &got) == NET_OK);
    fake_net_shutdown(s);
    CHECK(net->wait(net->ctx, &set, 1, &ready) == NET_OK);
    CHECK(ready.count == 1);
    CHECK(net->receive(net->ctx, s, &byte, 1, &got) == NET_CLOSED);

    /* A listener is readable only when a peer is queued. */
    NetAddress bind = {0, 1337};
    NetSocket *listener = NULL;
    CHECK(net->listen(net->ctx, &bind, &listener) == NET_OK);
    set.count = 1;
    set.items[0].socket = listener;
    set.items[0].flags = NET_WAIT_READ;
    CHECK(net->wait(net->ctx, &set, 1, &ready) == NET_OK);
    CHECK(ready.count == 0);

    fake_net_queue_accept(listener, 0xC0A8012Au, 40000);
    CHECK(net->wait(net->ctx, &set, 1, &ready) == NET_OK);
    CHECK(ready.count == 1);

    NetSocket *accepted = NULL;
    NetAddress from;
    CHECK(net->accept(net->ctx, listener, &accepted, &from) == NET_OK);
    CHECK(from.port == 40000);
    CHECK(net->wait(net->ctx, &set, 1, &ready) == NET_OK);
    CHECK(ready.count == 0);
}

static void test_rename_capability(void)
{
    fake_fs_reset();
    fake_fs_add_dir("ux0:");
    fake_fs_add_dir("ux0:data");
    fake_fs_add_file("ux0:data/a", 1);
    fake_fs_add_file("ux0:data/b", 2);

    FsPort *fs = fake_fs_port();
    fake_fs_set_rename_replaces(0);
    CHECK(fs->rename_replaces(fs->ctx) == 0);
    CHECK(fs->rename(fs->ctx, "ux0:data/a", "ux0:data/b") == FS_EXISTS);

    fake_fs_set_rename_replaces(1);
    CHECK(fs->rename_replaces(fs->ctx) == 1);
    CHECK(fs->rename(fs->ctx, "ux0:data/a", "ux0:data/b") == FS_OK);

    CHECK(fs->rename(fs->ctx, "ux0:data/b", "ux0:data/b") == FS_OK);
    CHECK(fake_fs_exists("ux0:data/b"));
}

static void test_clock(void)
{
    fake_clock_reset();
    ClockPort *clock = fake_clock_port();
    CHECK(clock->now_ms(clock->ctx) == 0);

    fake_clock_advance(50);
    clock->sleep_ms(clock->ctx, 25);
    CHECK(clock->now_ms(clock->ctx) == 75);

    fake_clock_set_now(10);
    CHECK(clock->now_ms(clock->ctx) == 75);
}

static void test_power(void)
{
    fake_power_reset();
    PowerPort *power = fake_power_port();

    /* D127: the shell-event setup runs once before the first lock. A lock
     * taken without it is inert on the console (b123). */
    CHECK(fake_power_inits() == 0);
    CHECK(power->init(power->ctx) == 1);
    CHECK(fake_power_inits() == 1);
    CHECK(power->init(power->ctx) == 1);
    CHECK(fake_power_inits() == 1);

    CHECK(!fake_power_held());
    power->tick(power->ctx);
    CHECK(fake_power_ticks() == 0);

    power->set_hold(power->ctx, 1);
    CHECK(fake_power_held());
    CHECK(fake_power_locks() == 1);
    power->tick(power->ctx);
    CHECK(fake_power_ticks() == 1);

    /* A second take while held does not nest a second lock. */
    power->set_hold(power->ctx, 1);
    CHECK(fake_power_locks() == 1);

    power->set_hold(power->ctx, 0);
    CHECK(!fake_power_held());
    CHECK(fake_power_unlocks() == 1);
    power->tick(power->ctx);
    CHECK(fake_power_ticks() == 1);

    /* A release with no hold is a no-op. */
    power->set_hold(power->ctx, 0);
    CHECK(fake_power_unlocks() == 1);
}

static void test_power_init_failure(void)
{
    fake_power_reset();
    fake_power_set_init_ok(0);
    PowerPort *power = fake_power_port();

    CHECK(power->init(power->ctx) == 0);
    CHECK(fake_power_inits() == 1);

    /* No lock, but the auto-suspend tick still renews: the two mechanisms
     * fail independently. */
    power->set_hold(power->ctx, 1);
    CHECK(!fake_power_held());
    CHECK(fake_power_locks() == 0);
    power->tick(power->ctx);
    CHECK(fake_power_ticks() == 1);

    power->set_hold(power->ctx, 0);
    CHECK(fake_power_unlocks() == 0);
}

static void test_promoter(void)
{
    fake_promoter_reset();
    PromoterPort *promoter = fake_promoter_port();

    CHECK(promoter->state(promoter->ctx) == PROMOTER_IDLE);
    CHECK(promoter->start(promoter->ctx,
                          "ux0:data/vitaFTPShell/install") == 1);
    CHECK(promoter->state(promoter->ctx) == PROMOTER_RUNNING);
    CHECK(fake_promoter_starts() == 1);
    char start_dir[PATH_MAX_LEN];
    fake_promoter_last_dir(start_dir, sizeof(start_dir));
    CHECK(strcmp(start_dir, "ux0:data/vitaFTPShell/install") == 0);

    fake_promoter_finish(0);
    CHECK(promoter->state(promoter->ctx) == PROMOTER_DONE);
    CHECK(promoter->result(promoter->ctx) == 0);

    /* A utility failure is reported as FAILED with its own result, never as
     * success. */
    fake_promoter_reset();
    CHECK(promoter->start(promoter->ctx, "ux0:data/vitaFTPShell/install") ==
          1);
    fake_promoter_finish(-2);
    CHECK(promoter->state(promoter->ctx) == PROMOTER_FAILED);
    CHECK(promoter->result(promoter->ctx) == -2);

    /* A start that never ran is immediately terminal. */
    fake_promoter_reset();
    fake_promoter_fail_start(-5);
    CHECK(promoter->start(promoter->ctx, "ux0:data/vitaFTPShell/install") ==
          0);
    CHECK(promoter->state(promoter->ctx) == PROMOTER_FAILED);
    CHECK(promoter->result(promoter->ctx) == -5);
}

static void test_log(void)
{
    fake_log_reset();
    fake_log_set_capacity(19);
    LogPort *log = fake_log_port();

    CHECK(log->append(log->ctx, "123456789", 9) == LOG_OK);
    CHECK(fake_log_count() == 1);
    CHECK(strcmp(fake_log_line(0), "123456789") == 0);

    char too_long[FAKE_LOG_LINE_MAX + 1];
    memset(too_long, 'x', sizeof(too_long));
    CHECK(log->append(log->ctx, too_long, sizeof(too_long)) == LOG_DROPPED);

    CHECK(log->append(log->ctx, "abcdefghi", 9) == LOG_ROTATE);
    CHECK(log->rotate(log->ctx) == LOG_OK);
    CHECK(fake_log_rotations() == 1);
    CHECK(fake_log_count() == 0);

    CHECK(log->append(log->ctx, "after", 5) == LOG_OK);

    fake_log_reset();
    fake_log_set_capacity(8);
    CHECK(log->append(log->ctx, "01234567890123456789", 20) == LOG_DROPPED);
}

static void test_ime_convert(void)
{
    static uint16_t units[4097];
    static char utf8[IME_TEXT_MAX];
    size_t len;
    int truncated = 0;

    /* 2,048 ASCII units are 2,048 bytes. */
    for (size_t i = 0; i < 2048; i++)
        units[i] = (uint16_t)'a';
    units[2048] = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 2048);
    CHECK(truncated == 0);

    /* 2,048 CJK units are 6,144 bytes, the largest BMP form. */
    for (size_t i = 0; i < 2048; i++)
        units[i] = (uint16_t)0x4E00;
    units[2048] = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 6144);
    CHECK(truncated == 0);

    /* Emoji are surrogate pairs: 512 emoji plus 1,024 ASCII is 2,048 units
     * and 3,072 UTF-8 bytes. */
    for (size_t i = 0; i < 512; i++) {
        units[i * 2] = (uint16_t)0xD83D;
        units[i * 2 + 1] = (uint16_t)0xDE00;
    }
    for (size_t i = 1024; i < 2048; i++)
        units[i] = (uint16_t)'a';
    units[2048] = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 3072);
    CHECK(truncated == 0);

    /* A result that cannot fit stops at a code-point boundary and reports
     * truncation instead of cutting silently. 2,048 emoji need 8,192 bytes;
     * the 6,145-byte carrier holds 1,536 of them plus the terminator. */
    for (size_t i = 0; i < 2048; i++) {
        units[i * 2] = (uint16_t)0xD83D;
        units[i * 2 + 1] = (uint16_t)0xDE00;
    }
    units[4096] = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 6144);
    CHECK(truncated == 1);

    /* A lone surrogate becomes U+FFFD, and a NUL result is empty. */
    units[0] = (uint16_t)0xD800;
    units[1] = 0;
    truncated = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 3);
    CHECK(truncated == 0);
    units[0] = 0;
    len = imeconv_utf16_to_utf8(units, utf8, sizeof(utf8), &truncated);
    CHECK(len == 0);
    CHECK(utf8[0] == '\0');
}

static void test_ime(void)
{
    fake_ime_reset();
    TextInputPort *ime = fake_ime_port();
    ImeRequest request = {"TITLE", "initial", 0, 2048, 1};
    ImeResponse response;

    fake_ime_queue_text("hello");
    fake_ime_queue_truncated(6144);
    fake_ime_queue_cancel();
    fake_ime_queue_unavailable();

    CHECK(ime->begin(ime->ctx, &request) == IME_BEGIN_RUNNING);
    CHECK(fake_ime_last_multiline() == 1);
    CHECK(ime->poll(ime->ctx, &response) == IME_POLL_DONE);
    CHECK(response.len == 5);
    CHECK(response.truncated == 0);
    CHECK(strcmp(response.text, "hello") == 0);
    ime->end(ime->ctx);

    CHECK(ime->begin(ime->ctx, &request) == IME_BEGIN_RUNNING);
    CHECK(ime->poll(ime->ctx, &response) == IME_POLL_DONE);
    CHECK(response.len == 6144);
    CHECK(response.truncated == 1);
    CHECK(response.text[6143] == 'a');
    CHECK(response.text[6144] == '\0');
    ime->end(ime->ctx);

    CHECK(ime->begin(ime->ctx, &request) == IME_BEGIN_RUNNING);
    CHECK(ime->poll(ime->ctx, &response) == IME_POLL_CANCELLED);
    CHECK(response.len == 0);
    ime->end(ime->ctx);

    CHECK(ime->begin(ime->ctx, &request) == IME_BEGIN_UNAVAILABLE);
    CHECK(ime->begin(ime->ctx, &request) == IME_BEGIN_ERROR);
}

int main(void)
{
    test_fs_listing();
    test_fs_read_at();
    test_fs_partial_listing();
    test_net_queue_and_wait();
    test_net_lifecycle();
    test_rename_capability();
    test_clock();
    test_power();
    test_power_init_failure();
    test_promoter();
    test_log();
    test_ime_convert();
    test_ime();

    if (s_failures != 0) {
        fprintf(stderr, "test_ports: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_ports: OK\n");
    return 0;
}
