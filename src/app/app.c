/* SPDX-License-Identifier: GPL-3.0-only */

#include "app/app.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/fmt.h"
#include "core/input.h"
#include "gfx/draw.h"
#include "ui/render.h"

#define APP_MARK_CAP 64
#define APP_EVENT_BUDGET 64
#define APP_COMMAND_MAX 64
/* U8: the card's entry cache. The worker's ENTRIES payload points at its own
 * snapshot; the app keeps the level it last adopted so an archive entry's body
 * can still draw its breadcrumb and cursor after the listing record is gone. */
#define APP_PREVIEW_ENTRIES WORKER_PREVIEW_ENTRIES
/* The card body's visible line count, matching the shell body (207 px after
 * the 82 px band): nine lines, eight when the truncated footer takes a row.
 * The renderer clamps the drawn window to the same body. */
#define APP_PREVIEW_VISIBLE_LINES 9
#define APP_PREVIEW_VISIBLE_LINES_FOOTER 8

/*
 * The b20 core shows the worker's default pthread stack at 0x4d2c (19,756
 * bytes) and fsop_run's frame at 0x4c54 (19,540 bytes). A local rename then
 * faulted on the worker stack. b40 repeated the failure at 128 KiB: a 71,680
 * byte handle_action frame plus a nested call reached 158,472 bytes. The
 * offending frame is gone (D77), and 192 KiB keeps headroom for the FTP engine
 * and the recursive folder scan without touching the policy layer.
 */
#define APP_WORKER_STACK_BYTES (192u * 1024u)

struct App {
    AppPorts ports;
    Handoff handoff;
    Worker *worker;
    UiState state;
    UiMark local_marks[APP_MARK_CAP];
    UiMark remote_marks[APP_MARK_CAP];
    UiMark local_right_marks[APP_MARK_CAP];
    InputRepeat repeat;

    int worker_thread;
    int thread_started;
    int power_tick_valid;
    uint64_t power_tick_last;
    pthread_t thread;
    int stop;

    int ime_active;
    int last_screen;

    int listing_held[UI_PANE_COUNT];
    uint32_t preview_generation;
    int preview_generation_valid;
    int listing_truncated[UI_PANE_COUNT];
    uint32_t listing_generation[UI_PANE_COUNT];

    HandoffConfirm confirm;
    UiConfirmItem confirm_items[HANDOFF_CONFIRM_ITEMS];
    /* U6: the app-owned copy the install-info event points at. */
    InstallInfo install_stage[INSTALL_BATCH_MAX];

    /* One heap-owned command buffer, so the UI thread's dispatch holds no
     * large frame. The two synthetic events are deferred instead of
     * re-entering the dispatch. */
    UiCommand commands[APP_COMMAND_MAX];
    UiStateEvent pending_event;
    int pending_event_valid;

    /* U8: the adopted preview lane record and the app-owned entry cache its
     * archive bodies point at. */
    int preview_held;
    int preview_was_open;
    int preview_entries_valid;
    int preview_entry_count;
    UiPreviewEntry preview_entries[APP_PREVIEW_ENTRIES];

    /* U7: the editor window's held slot and the copied view the reducer owns.
     * The IME result buffer is app-owned so the transient pointer the event
     * carries stays valid for exactly one feed. */
    int texteditor_held;
    int texteditor_was_open;
    int texteditor_generation_valid;
    uint32_t texteditor_generation;
    UiTextEditorView texteditor_view;
    char ime_text[IME_TEXT_MAX];
};

static void feed(App *app, const UiStateEvent *event);
static void preview_lane_invalidate(App *app);

/* A synthetic event raised from inside the dispatch is applied on the next
 * frame; feeding it here would put a second dispatch frame on the stack. */
static void defer_event(App *app, UiStateEventKind kind, const char *text)
{
    memset(&app->pending_event, 0, sizeof(app->pending_event));
    app->pending_event.kind = kind;
    app->pending_event.pane = -1;
    if (text != NULL)
        snprintf(app->pending_event.text, sizeof(app->pending_event.text),
                 "%s", text);
    app->pending_event_valid = 1;
}

static void apply_listing(App *app, UiPane pane)
{
    if (pane >= UI_PANE_COUNT)
        return;

    const void *rows = NULL;
    int count = 0;
    uint32_t generation = 0;
    if (!handoff_listing_adopt(&app->handoff, pane, &rows, &count,
                               &generation))
        return;

    app->listing_held[pane] = 1;
    if (generation != app->listing_generation[pane]) {
        app->listing_generation[pane] = generation;
        ui_state_set_rows(&app->state, pane, (const UiRow *)rows, count,
                          app->listing_truncated[pane]);
    }
}

static void push_log(App *app, HandoffLogKind kind, const char *screen,
                     const char *key, const char *command, const char *path,
                     const char *detail, int repeat, int masked, int value,
                     int value_set)
{
    HandoffLogRecord record;
    memset(&record, 0, sizeof(record));
    record.kind = kind;
    fmt_copy(record.screen, sizeof(record.screen), screen);
    fmt_copy(record.key, sizeof(record.key), key);
    fmt_copy(record.command, sizeof(record.command), command);
    fmt_copy(record.path, sizeof(record.path), path);
    fmt_copy(record.detail, sizeof(record.detail), detail);
    record.repeat = repeat;
    record.masked = masked;
    record.value = value;
    record.value_set = value_set;
    handoff_log_push(&app->handoff, &record);
}

/* U11/R25: a passphrase copy is wiped through a volatile pointer so a later
 * compiler cannot elide the write. */
static void secret_zero(void *data, size_t len)
{
    volatile unsigned char *p = data;

    while (len > 0) {
        *p++ = 0;
        len--;
    }
}

/* One session-log line for a renderer-side preview failure the worker cannot
 * see (a texture upload); the worker owns every other preview cause. */
static void preview_log_line(App *app, const char *text)
{
    if (app->ports.log == NULL || app->ports.log->append == NULL ||
        text == NULL)
        return;
    char line[200];
    int n = snprintf(line, sizeof(line), "preview: %s", text);
    if (n <= 0)
        return;
    (void)app->ports.log->append(app->ports.log->ctx, line,
                                 (size_t)n < sizeof(line) ? (size_t)n
                                                          : strlen(line));
}

static void log_command(App *app, const UiCommand *command)
{
    push_log(app, HANDOFF_LOG_COMMAND, ui_screen_name(app->state.screen), NULL,
             ui_command_name(command->type), command->path,
             command->type == UI_CMD_TRANSFER ? command->path2
                                              : command->title,
             0,
             command->type == UI_CMD_OPEN_IME ? command->index : 0,
             command->value,
             command->type == UI_CMD_OPEN_IME || command->type == UI_CMD_EDIT_PORT);
}

static void *worker_main(void *arg)
{
    App *app = arg;
    while (!__atomic_load_n(&app->stop, __ATOMIC_ACQUIRE)) {
        worker_step(app->worker);
        app->ports.clock->sleep_ms(app->ports.clock->ctx, WORKER_TICK_MS);
    }
    return NULL;
}

static void open_ime(App *app, const UiCommand *command)
{
    if (app->ime_active) {
        app->ports.ime->end(app->ports.ime->ctx);
        app->ime_active = 0;
    }

    ImeRequest request;
    request.title = command->title;
    request.initial = command->text;
    request.password = command->index;
    request.max_length = command->value > 0 ? (size_t)command->value : 255;
    /* U7/KTD5: the editor's three field ids ask for the multiline dialog and
     * the 2,048-unit maximum; the site editor and password card keep the
     * single-line, 256-byte carriers. */
    int editor_field = command->field == UI_FIELD_TEXTEDIT_LINE ||
                       command->field == UI_FIELD_TEXTEDIT_TERM ||
                       command->field == UI_FIELD_TEXTEDIT_REPLACEMENT;
    if (editor_field) {
        request.multiline = 1;
        request.max_length = TEXTBUF_MAX_LINE_UNITS;
    } else {
        request.multiline = 0;
    }

    ImeBeginResult result =
        app->ports.ime->begin(app->ports.ime->ctx, &request);
    if (result == IME_BEGIN_RUNNING) {
        app->ime_active = 1;
        push_log(app, HANDOFF_LOG_IME, ui_screen_name(app->state.screen), NULL,
                 "begin", NULL, request.title, 0, request.password,
                 (int)request.max_length, 1);
        return;
    }

    int code = app->ports.ime->last_error != NULL
                   ? app->ports.ime->last_error(app->ports.ime->ctx)
                   : 0;
    push_log(app, HANDOFF_LOG_IME, ui_screen_name(app->state.screen), NULL,
             "begin", NULL, "unavailable", 0, request.password, code,
             code != 0);
    defer_event(app, UI_EVT_IME_UNAVAILABLE, NULL);
}

static void app_command(App *app, const UiCommand *command)
{
    if (command->type == UI_CMD_NONE)
        return;
    if (command->type == UI_CMD_OPEN_IME) {
        open_ime(app, command);
        return;
    }
    /* KTD2/R16: the old card's bytes stop being drawable in the same step the
     * reducer tears its binding down. The worker gets the same command after
     * this, so it never publishes into a lane the app still holds. */
    if (command->type == UI_CMD_PREVIEW_BEGIN ||
        command->type == UI_CMD_PREVIEW_CANCEL)
        preview_lane_invalidate(app);
    if (!handoff_command_push(&app->handoff, command))
        defer_event(app, UI_EVT_ERROR, "COMMAND QUEUE FULL");
}

static void feed(App *app, const UiStateEvent *event)
{
    int count = ui_state_handle(&app->state, event, app->commands,
                                APP_COMMAND_MAX);
    for (int i = 0; i < count; ++i) {
        log_command(app, &app->commands[i]);
        app_command(app, &app->commands[i]);
        /* U11/R25: the command slot may have carried a passphrase to the IME
         * or the worker. The worker owns its copy after the push; this slot
         * is zeroed before the next event can reuse it. */
        secret_zero(&app->commands[i], sizeof(app->commands[i]));
    }
}

static void drain_ime(App *app)
{
    if (!app->ime_active)
        return;

    ImeResponse response;
    memset(&response, 0, sizeof(response));
    ImePollResult result = app->ports.ime->poll(app->ports.ime->ctx, &response);
    if (result == IME_POLL_RUNNING)
        return;

    size_t len = 0;
    UiStateEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_IME_RESULT;
    event.ok = result == IME_POLL_DONE;
    if (event.ok) {
        /* U7/KTD5: the editor's 6 KiB result rides the app-owned buffer and
         * the transient pointer, not the 256-byte UiStateEvent.text. The
         * small carriers keep their copy for the site editor. */
        len = response.len;
        if (len >= sizeof(app->ime_text))
            len = sizeof(app->ime_text) - 1u;
        memcpy(app->ime_text, response.text, len);
        app->ime_text[len] = '\0';
        event.ime_text = app->ime_text;
        event.ime_len = len;
        event.truncated = response.truncated;
        snprintf(event.text, sizeof(event.text), "%s", response.text);
    }
    app->ports.ime->end(app->ports.ime->ctx);
    app->ime_active = 0;
    int code = (result == IME_POLL_ERROR && app->ports.ime->last_error != NULL)
                   ? app->ports.ime->last_error(app->ports.ime->ctx)
                   : 0;
    push_log(app, HANDOFF_LOG_IME, ui_screen_name(app->state.screen), NULL,
             "result", NULL,
             result == IME_POLL_DONE
                 ? (response.truncated ? "truncated"
                                       : "done")
                 : (result == IME_POLL_CANCELLED ? "cancelled" : "error"),
             0, app->state.text.masked, code, code != 0);
    feed(app, &event);
    /* U11/R25: the IME response is a password copy too. The reducer copied what
     * it needed before this line; the editor's transient pointer is dead. */
    event.ime_text = NULL;
    secret_zero(app->ime_text, sizeof(app->ime_text));
    secret_zero(response.text, sizeof(response.text));
    secret_zero(event.text, sizeof(event.text));
}

static UiPane pane_for_direction(XferDirection direction)
{
    switch (direction) {
    case XFER_DIR_UPLOAD:
    case XFER_DIR_SERVER_UPLOAD:
    case XFER_DIR_LOCAL_COPY:
    case XFER_DIR_LOCAL_MOVE:
    case XFER_DIR_LOCAL_DELETE:
    case XFER_DIR_LOCAL_RENAME:
    case XFER_DIR_LOCAL_MKDIR:
    case XFER_DIR_LOCAL_EXTRACT:
    case XFER_DIR_LOCAL_COMPRESS:
    case XFER_DIR_LOCAL_INSTALL:
    case XFER_DIR_LOCAL_SAVE:
        return UI_PANE_LOCAL;
    case XFER_DIR_EDITOR:
        return UI_PANE_REMOTE;
    default:
        return UI_PANE_REMOTE;
    }
}

static void drain_events(App *app)
{
    for (int i = 0; i < APP_EVENT_BUDGET; ++i) {
        HandoffEvent event;
        if (!handoff_event_pop(&app->handoff, &event))
            break;
        UiStateEvent ui;
        memset(&ui, 0, sizeof(ui));

        switch (event.kind) {
        case HANDOFF_EVT_PROGRESS:
            ui.kind = UI_EVT_TRANSFER_PROGRESS;
            ui.direction = (int)event.direction;
            ui.direction_known =
                event.direction == XFER_DIR_DOWNLOAD ||
                event.direction == XFER_DIR_UPLOAD ||
                (event.direction >= XFER_DIR_LOCAL_COPY &&
                 event.direction <= XFER_DIR_LOCAL_SAVE) ||
                event.direction == XFER_DIR_EDITOR ||
                event.direction == XFER_DIR_SERVER_DOWNLOAD ||
                event.direction == XFER_DIR_SERVER_UPLOAD ||
                event.direction == XFER_DIR_PREVIEW;
            ui.bytes = event.bytes;
            ui.total = event.total;
            ui.total_known = event.total_known;
            ui.rate = event.rate;
            ui.rate_known = event.rate_known;
            ui.elapsed_ms = event.elapsed_ms;
            ui.elapsed_known = event.elapsed_known;
            ui.item_index = event.item_index;
            ui.item_total = event.item_total;
            ui.phase = (int)event.phase;
            ui.phase_known = event.phase_known;
            ui.phase_count = event.phase_count;
            ui.phase_count_known = event.phase_count_known;
            ui.move = event.move;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_TRANSFER_STARTED:
            ui.kind = UI_EVT_TRANSFER_STARTED;
            ui.pane = pane_for_direction(event.direction);
            ui.direction = (int)event.direction;
            ui.direction_known = 1;
            ui.total = event.total;
            ui.total_known = event.total_known;
            ui.item_index = event.item_index;
            ui.item_total = event.item_total;
            ui.phase = (int)event.phase;
            ui.phase_known = event.phase_known;
            ui.phase_count = event.phase_count;
            ui.phase_count_known = event.phase_count_known;
            ui.move = event.move;
            snprintf(ui.text, sizeof(ui.text), "%s", event.detail);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_TRANSFER_DONE:
            ui.kind = event.ok ? UI_EVT_TRANSFER_DONE
                               : UI_EVT_TRANSFER_FAILED;
            ui.direction = (int)event.direction;
            ui.direction_known = 1;
            ui.bytes = event.bytes;
            ui.total = event.total;
            ui.total_known = event.total_known;
            ui.rate = event.rate;
            ui.rate_known = event.rate_known;
            ui.elapsed_ms = event.elapsed_ms;
            ui.elapsed_known = event.elapsed_known;
            ui.item_index = event.item_index;
            ui.item_total = event.item_total;
            ui.batch_id = event.batch_id;
            ui.file_kept = event.file_kept;
            ui.notice = event.notice;
            ui.phase = (int)event.phase;
            ui.phase_known = event.phase_known;
            ui.phase_count = event.phase_count;
            ui.phase_count_known = event.phase_count_known;
            ui.move = event.move;
            ui.value = event.value;
            fmt_copy(ui.text, sizeof(ui.text),
                     event.detail[0] != '\0' ? event.detail : event.path);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_TRANSFER_CANCELLED:
            ui.kind = UI_EVT_TRANSFER_CANCELLED;
            ui.direction = (int)event.direction;
            ui.direction_known = event.direction_known;
            /* R24: the cancel terminal keeps the phase, the move flag, the
             * counts, and the reason the job named. */
            ui.phase = (int)event.phase;
            ui.phase_known = event.phase_known;
            ui.phase_count = event.phase_count;
            ui.phase_count_known = event.phase_count_known;
            ui.move = event.move;
            ui.item_index = event.item_index;
            ui.item_total = event.item_total;
            ui.batch_id = event.batch_id;
            fmt_copy(ui.text, sizeof(ui.text), event.detail);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_INSTALL_INFO: {
            int batch = 0;
            int valid = 0;
            int count = 0;
            char detail[160];
            detail[0] = '\0';
            handoff_install_copy(&app->handoff, &batch, &valid,
                                 app->install_stage, &count, detail,
                                 sizeof(detail));
            ui.kind = UI_EVT_INSTALL_INFO;
            ui.install_ok = event.ok && valid;
            ui.install_batch = batch;
            ui.install_count = count;
            ui.install_items = app->install_stage;
            fmt_copy(ui.text, sizeof(ui.text),
                     detail[0] != '\0' ? detail : event.detail);
            feed(app, &ui);
            break;
        }
        case HANDOFF_EVT_BATCH_DONE:
            ui.kind = UI_EVT_BATCH_DONE;
            fmt_copy(ui.text, sizeof(ui.text), event.detail);
            ui.pane = pane_for_direction(event.direction);
            ui.direction = (int)event.direction;
            ui.direction_known = 1;
            ui.ok = event.ok;
            ui.bytes = event.bytes;
            ui.total = event.total;
            ui.total_known = event.total_known;
            ui.item_index = event.item_index;
            ui.item_total = event.item_total;
            ui.batch_id = event.batch_id;
            ui.batch_skipped = event.batch_skipped;
            ui.batch_failed = event.batch_failed;
            ui.batch_cancelled = event.batch_cancelled;
            ui.rate = event.rate;
            ui.rate_known = event.rate_known;
            ui.elapsed_ms = event.elapsed_ms;
            ui.elapsed_known = event.elapsed_known;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_SERVER_STATE:
            ui.kind = UI_EVT_SERVER_STATE;
            ui.value = event.value;
            ui.clients = event.clients;
            ui.port = event.port;
            ui.ok = event.ok;
            ui.focus = event.focus;
            fmt_copy(ui.text, sizeof(ui.text), event.detail);
            ui.address_known = event.address_known;
            snprintf(ui.address, sizeof(ui.address), "%s", event.address);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_SERVER_CLIENT:
            ui.kind = UI_EVT_SERVER_CLIENT;
            ui.ok = event.ok;
            ui.clients = event.clients;
            fmt_copy(ui.address, sizeof(ui.address), event.detail);
            fmt_copy(ui.op, sizeof(ui.op), event.op);
            fmt_copy(ui.path, sizeof(ui.path), event.path);
            ui.bytes = event.bytes;
            ui.total = event.total;
            ui.total_known = event.total_known;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_SESSION:
            if (event.connected) {
                ui.kind = UI_EVT_SESSION_OK;
                ui.pane = ui_pane_remote_view();
                fmt_copy(ui.site, sizeof(ui.site), event.detail);
                fmt_copy(ui.host, sizeof(ui.host), event.path);
                ui.port = event.port;
                feed(app, &ui);
            } else {
                ui.kind = UI_EVT_SESSION_LOST;
                ui.pane = ui_pane_remote_view();
                fmt_copy(ui.text, sizeof(ui.text), event.detail);
                feed(app, &ui);

                UiStateEvent sites;
                memset(&sites, 0, sizeof(sites));
                sites.kind = UI_EVT_SITES;
                sites.ok = 0;
                sites.save_unavailable = app->state.sites.save_unavailable;
                snprintf(sites.text, sizeof(sites.text), "%s", event.detail);
                feed(app, &sites);
            }
            break;
        case HANDOFF_EVT_LISTING_BEGIN:
            ui.kind = UI_EVT_LISTING_BEGIN;
            ui.pane = event.pane;
            fmt_copy(ui.path, sizeof(ui.path), event.path);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_LISTING_END:
            /*
             * Apply the published rows before the end event. The begin event
             * has already reset the pane, so this is the exact point where the
             * two channels meet in order. Applying later let the begin reset
             * arrive after the rows and erase a populated folder. The flag is
             * stored first so the rows and their truncation come from one
             * event (D65).
             */
            if (event.pane < UI_PANE_COUNT)
                app->listing_truncated[event.pane] = event.truncated;
            apply_listing(app, (UiPane)event.pane);
            ui.kind = UI_EVT_LISTING_END;
            ui.pane = event.pane;
            ui.ok = event.ok;
            ui.truncated = event.truncated;
            fmt_copy(ui.text, sizeof(ui.text),
                     event.ok ? ""
                              : (event.detail[0] != '\0' ? event.detail
                                                        : "LISTING FAILED"));
            feed(app, &ui);

            ui.kind = UI_EVT_PANE_INFO;
            ui.pane = event.pane;
            ui.bytes = event.free_bytes;
            ui.total_known = event.free_known;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_REMOTE_PERM:
            /* The remote folder's write capability is a fact of its own: a
             * connect or a navigation can learn it without a new listing. */
            ui.kind = UI_EVT_REMOTE_PERM;
            ui.pane = event.pane;
            ui.perm_known = event.perm_known;
            ui.perm_mask = event.perm_mask;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_SITE_BOOK: {
            if (event.detail[0] != '\0') {
                UiStateEvent saved;
                memset(&saved, 0, sizeof(saved));
                saved.kind = UI_EVT_SITE_SAVED;
                saved.ok = event.ok;
                snprintf(saved.text, sizeof(saved.text), "%s", event.detail);
                feed(app, &saved);
            }
            UiSiteSnapshot snapshot;
            size_t len = 0;
            uint32_t generation = 0;
            if (handoff_bulk_read(&app->handoff, &snapshot, sizeof(snapshot),
                                  &len, &generation) &&
                len == sizeof(snapshot)) {
                UiStateEvent sites;
                memset(&sites, 0, sizeof(sites));
                sites.kind = UI_EVT_SITES;
                sites.ok = 1;
                sites.site_rows = snapshot.rows;
                sites.site_count = snapshot.count;
                sites.save_unavailable = snapshot.save_unavailable;
                feed(app, &sites);
            }
            break;
        }
        case HANDOFF_EVT_EDIT_SITE:
            ui.kind = UI_EVT_EDIT_SITE;
            ui.edit_site = event.site;
            feed(app, &ui);
            break;
        case HANDOFF_EVT_PASSWORD_REQUIRED:
            /* U11/R25: the paused read asks for one masked value. The event
             * carries no passphrase, only the request's identity. */
            ui.kind = UI_EVT_PASSWORD_REQUIRED;
            ui.prompt_id = event.token;
            ui.ok = event.again ? 0 : 1;
            ui.value = event.password_origin;
            ui.pane = event.pane;
            ui.remote = event.remote;
            fmt_copy(ui.path, sizeof(ui.path), event.path);
            fmt_copy(ui.text, sizeof(ui.text), event.detail);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_TEXTEDIT:
            /* U6: the editor or its origin opens one prompt. The window lane
             * already carried the state and message; this event carries the
             * reason word and the prompt identity. */
            ui.kind = UI_EVT_TEXTEDIT;
            ui.pane = event.pane;
            ui.value = event.value;
            ui.ok = event.ok;
            fmt_copy(ui.text, sizeof(ui.text), event.detail);
            feed(app, &ui);
            break;
        case HANDOFF_EVT_ERROR:
            ui.kind = UI_EVT_ERROR;
            ui.pane = event.pane;
            snprintf(ui.text, sizeof(ui.text), "%s", event.detail);
            feed(app, &ui);
            break;
        default:
            break;
        }
    }

    /*
     * Leave a worker confirmation latched while a local dialog owns the
     * screen. Taking it here and feeding CONFIRM BUSY would drop it while the
     * worker keeps pending.valid set, which froze every later action.
     */
    HandoffConfirm confirm;
    if (app->state.screen != UI_SCREEN_CONFIRM &&
        app->state.screen != UI_SCREEN_PASSWORD && !app->ime_active &&
        handoff_confirm_take(&app->handoff, &confirm)) {
        app->confirm = confirm;
        for (int i = 0; i < confirm.item_count &&
                        i < HANDOFF_CONFIRM_ITEMS; ++i) {
            app->confirm_items[i].name = app->confirm.items[i].name;
            app->confirm_items[i].size = app->confirm.items[i].size;
            app->confirm_items[i].size_known =
                app->confirm.items[i].size_known;
            app->confirm_items[i].stays = app->confirm.items[i].stays;
        }
        UiStateEvent request;
        memset(&request, 0, sizeof(request));
        request.kind = UI_EVT_CONFIRM_REQUEST;
        request.confirm = confirm.kind;
        request.pane = confirm.pane;
        request.prompt_id = confirm.id;
        request.items = app->confirm_items;
        request.item_count = confirm.item_count;
        request.item_total = confirm.item_total;
        request.existing_count = confirm.existing_count;
        /* The duplicate, preview-size, and archive prompts carry a context
         * line: the destination folder a paste would fill (R16), the file and
         * its size the card cannot show behind the panel (R14), or the wrapper
         * or target the archive question names. The other kinds keep their own
         * text, unchanged. */
        if (confirm.kind == UI_CONFIRM_DUPLICATE ||
            confirm.kind == UI_CONFIRM_PREVIEW_SIZE ||
            confirm.kind == UI_CONFIRM_ARCHIVE_CONFLICT ||
            confirm.kind == UI_CONFIRM_ARCHIVE_TARGET)
            snprintf(request.text, sizeof(request.text), "%s",
                     confirm.context);
        feed(app, &request);
    }
}

static void poll_input(App *app)
{
    if (app->ime_active)
        return;

    InputState input;
    memset(&input, 0, sizeof(input));
    app->ports.input->poll(app->ports.input->ctx, &input);

    UiInputEvent events[4];
    int count = input_repeat_poll(&app->repeat, &input,
                                  app->ports.clock->now_ms(
                                      app->ports.clock->ctx),
                                  events, 4);
    for (int i = 0; i < count; ++i) {
        UiStateEvent event;
        memset(&event, 0, sizeof(event));
        if (events[i].kind == UI_INPUT_KEY) {
            event.kind = UI_EVT_KEY;
            event.key = events[i].key;
            event.repeat = events[i].repeat;
            if (!events[i].repeat)
                push_log(app, HANDOFF_LOG_KEY,
                         ui_screen_name(app->state.screen), ui_key_name(event.key),
                         NULL, NULL, NULL, 0, 0, 0, 0);
        } else {
            event.kind = UI_EVT_STICK;
            event.stick_x = events[i].stick_x;
            event.stick_y = events[i].stick_y;
        }
        feed(app, &event);
    }
}

/* --- preview lane adoption (U8) ---------------------------------------- */

static int preview_state_is_archive(UiPreviewState state)
{
    return state == UI_PREVIEW_ARCHIVE_SUB ||
           state == UI_PREVIEW_ARCHIVE_ROOT ||
           state == UI_PREVIEW_ARCHIVE_ENTRY;
}

static void preview_payload_lines(const UiPreviewPayload *payload, int hex,
                                  int *lines)
{
    *lines = 0;
    if (payload->data == NULL || payload->len == 0 ||
        (payload->width > 0 && payload->height > 0))
        return;
    if (hex) {
        *lines = (int)((payload->len + 15u) / 16u);
        return;
    }
    *lines = 1;
    for (size_t i = 0; i < payload->len; ++i) {
        if (payload->data[i] == '\n')
            (*lines)++;
    }
    if (payload->data[payload->len - 1] == '\n')
        (*lines)--;
}

static void preview_set_scroll_max(App *app, int scrolling, int hex)
{
    UiPreview *preview = &app->state.preview;
    int lines = 0;

    if (!scrolling) {
        preview->scroll_max = 0;
        preview->scroll = 0;
        return;
    }
    preview_payload_lines(&preview->payload, hex, &lines);
    int visible = preview->payload.truncated ? APP_PREVIEW_VISIBLE_LINES_FOOTER
                                             : APP_PREVIEW_VISIBLE_LINES;
    preview->scroll_max = lines > visible ? lines - visible : 0;
    if (preview->scroll > preview->scroll_max)
        preview->scroll = preview->scroll_max;
}

static void preview_payload_clear(App *app)
{
    memset(&app->state.preview.payload, 0,
           sizeof(app->state.preview.payload));
}

static void preview_apply_state(App *app, const HandoffPreview *record)
{
    UiPreview *preview = &app->state.preview;
    UiPreviewState state = (UiPreviewState)record->count;

    if (state > UI_PREVIEW_FAILURE)
        return;
    if (state == UI_PREVIEW_CLOSED)
        return; /* only the reducer closes a card */

    switch (state) {
    case UI_PREVIEW_FAILURE:
    case UI_PREVIEW_REFUSED:
        preview_payload_clear(app);
        preview->reason[0] = '\0';
        if (record->data != NULL && record->len > 0) {
            size_t n = record->len < sizeof(preview->reason) - 1
                           ? record->len
                           : sizeof(preview->reason) - 1;
            memcpy(preview->reason, record->data, n);
            preview->reason[n] = '\0';
        }
        preview->scroll = 0;
        preview->scroll_max = 0;
        break;
    case UI_PREVIEW_FETCHING_IMAGE:
        preview_payload_clear(app);
        preview->payload.len = record->len;
        preview->scroll = 0;
        preview->scroll_max = 0;
        break;
    case UI_PREVIEW_FETCHING_TEXT:
    case UI_PREVIEW_TRUNCATED: {
        UiPreviewPayload payload;
        memset(&payload, 0, sizeof(payload));
        payload.data = record->data;
        payload.len = record->data != NULL ? record->len : 0;
        payload.width = record->data != NULL ? record->width : 0;
        payload.height = record->data != NULL ? record->height : 0;
        payload.scrolling = record->scrolling;
        payload.truncated = state == UI_PREVIEW_TRUNCATED ? 1
                                                          : record->truncated;
        ui_state_set_preview_payload(&app->state, &payload);
        preview_set_scroll_max(app, payload.scrolling, 0);
        break;
    }
    case UI_PREVIEW_DECODING:
    case UI_PREVIEW_READING:
    case UI_PREVIEW_QUEUED:
    case UI_PREVIEW_EMPTY:
        preview_payload_clear(app);
        preview->scroll = 0;
        preview->scroll_max = 0;
        break;
    case UI_PREVIEW_IMAGE:
    case UI_PREVIEW_TEXT:
    case UI_PREVIEW_HEX:
        /* Content arrives under its own tag; a bare state record keeps the
         * body the last content record set. */
        break;
    default:
        preview_payload_clear(app);
        preview->scroll = 0;
        preview->scroll_max = 0;
        break;
    }
    preview->state = state;
}

static void preview_cache_entries(App *app, const HandoffPreview *record)
{
    int count = record->count;
    if (count < 0)
        count = 0;
    if (record->len < (size_t)count * sizeof(UiPreviewEntry))
        count = (int)(record->len / sizeof(UiPreviewEntry));
    if (count > APP_PREVIEW_ENTRIES)
        count = APP_PREVIEW_ENTRIES;
    if (record->data != NULL && count > 0)
        memcpy(app->preview_entries, record->data,
               (size_t)count * sizeof(UiPreviewEntry));
    app->preview_entry_count = record->data != NULL ? count : 0;
    app->preview_entries_valid = 1;
}

static void preview_apply_entries(App *app, const HandoffPreview *record)
{
    UiPreview *preview = &app->state.preview;
    UiPreviewState state = preview->state;
    UiPreviewPayload payload;

    preview_cache_entries(app, record);
    int count = app->preview_entry_count;
    int archive = record->width != 0;
    int previous_depth = preview->archive_depth;
    if (archive && state != UI_PREVIEW_PACKAGE) {
        preview->archive_depth = record->height;
        if (record->height != previous_depth)
            preview->entry_selected = 0;
        if (record->height > 0)
            state = UI_PREVIEW_ARCHIVE_SUB;
        else
            state = count > 0 ? UI_PREVIEW_ARCHIVE_ROOT
                              : UI_PREVIEW_ARCHIVE_EMPTY;
    } else if (archive) {
        preview->archive_depth = record->height;
    } else if (state != UI_PREVIEW_UP) {
        state = count > 0 ? UI_PREVIEW_FOLDER : UI_PREVIEW_EMPTY_FOLDER;
    }
    preview->state = state;
    preview->entry_count = count;
    if (preview->entry_selected >= count)
        preview->entry_selected = count > 0 ? count - 1 : 0;
    preview->scroll = 0;
    preview->scroll_max = 0;
    memset(&payload, 0, sizeof(payload));
    payload.entries = app->preview_entries;
    payload.entry_count = count;
    payload.entry_total = count;
    ui_state_set_preview_payload(&app->state, &payload);
}

static void preview_apply_content(App *app, const HandoffPreview *record)
{
    UiPreview *preview = &app->state.preview;
    int archive = preview_state_is_archive(preview->state);
    int scrolling = record->scrolling;
    UiPreviewPayload payload;

    memset(&payload, 0, sizeof(payload));
    payload.data = record->data;
    payload.len = record->len;
    payload.width = record->width;
    payload.height = record->height;
    payload.is_text = record->tag == HANDOFF_PREVIEW_TEXT;
    if (archive && app->preview_entries_valid) {
        payload.entries = app->preview_entries;
        payload.entry_count = app->preview_entry_count;
        payload.entry_total = app->preview_entry_count;
    }

    if (record->tag == HANDOFF_PREVIEW_PIXELS) {
        if (record->data == NULL || record->width <= 0 ||
            record->height <= 0 ||
            !draw_image_upload(record->data, record->width, record->height)) {
            preview->state = UI_PREVIEW_FAILURE;
            snprintf(preview->reason, sizeof(preview->reason),
                     "IMAGE UPLOAD FAILED");
            preview_log_line(app, "IMAGE UPLOAD FAILED");
            preview_payload_clear(app);
            preview->scroll = 0;
            preview->scroll_max = 0;
            return;
        }
        preview->state = archive ? UI_PREVIEW_ARCHIVE_ENTRY
                                 : UI_PREVIEW_IMAGE;
        scrolling = 0;
    } else if (record->tag == HANDOFF_PREVIEW_TEXT) {
        preview->state = archive ? UI_PREVIEW_ARCHIVE_ENTRY
                                 : UI_PREVIEW_TEXT;
    } else {
        preview->state = archive ? UI_PREVIEW_ARCHIVE_ENTRY
                                 : UI_PREVIEW_HEX;
    }

    ui_state_set_preview_payload(&app->state, &payload);
    preview_set_scroll_max(app, scrolling,
                           record->tag == HANDOFF_PREVIEW_HEX);
}

static void preview_apply_record(App *app, const HandoffPreview *record)
{
    if (app->state.preview.state == UI_PREVIEW_CLOSED)
        return;
    if (record->pane != app->state.preview.pane ||
        strcmp(record->path, app->state.preview.path) != 0)
        return;
    switch (record->tag) {
    case HANDOFF_PREVIEW_STATE:
        preview_apply_state(app, record);
        break;
    case HANDOFF_PREVIEW_ENTRIES:
        preview_apply_entries(app, record);
        break;
    case HANDOFF_PREVIEW_PIXELS:
    case HANDOFF_PREVIEW_TEXT:
    case HANDOFF_PREVIEW_HEX:
        preview_apply_content(app, record);
        break;
    default:
        break;
    }
}

static void preview_lane_release(App *app)
{
    if (!app->preview_held)
        return;
    handoff_preview_release(&app->handoff);
    app->preview_held = 0;
}

static void preview_lane_invalidate(App *app)
{
    preview_lane_release(app);
    handoff_preview_invalidate(&app->handoff);
    app->preview_entries_valid = 0;
    app->preview_entry_count = 0;
    app->preview_generation_valid = 0;
}

static void preview_lane_adopt(App *app)
{
    if (app->state.preview.state == UI_PREVIEW_CLOSED)
        return;
    HandoffPreview record;
    memset(&record, 0, sizeof(record));
    if (!handoff_preview_adopt(&app->handoff, &record))
        return;
    app->preview_held = 1;
    if (app->preview_generation_valid &&
        record.generation == app->preview_generation)
        return;
    app->preview_generation = record.generation;
    app->preview_generation_valid = 1;
    preview_apply_record(app, &record);
}

/* --- text editor lane adoption (U7) ------------------------------------- */

static void texteditor_view_copy(const HandoffTextEditor *record,
                                 UiTextEditorView *view)
{
    memset(view, 0, sizeof(*view));
    view->generation = record->generation;
    view->state = record->state;
    view->save = record->save;
    view->prompt = record->prompt;
    fmt_copy(view->path, sizeof(view->path), record->path);
    view->line_count = record->line_count;
    view->cursor_line = record->cursor_line;
    view->cursor_column = record->cursor_column;
    view->first_line = record->first_line;
    view->horizontal = record->horizontal;
    view->dirty = record->dirty;
    view->overlong = record->overlong;
    view->queued_save = record->queued_save;
    fmt_copy(view->message, sizeof(view->message), record->message);
    memcpy(view->current_line, record->current_line,
           sizeof(view->current_line));
    view->current_len = record->current_len;
    view->visible_lines = record->line_count_visible;
    memcpy(view->lines, record->lines, sizeof(view->lines));
}

static void texteditor_lane_release(App *app)
{
    if (!app->texteditor_held)
        return;
    handoff_texteditor_release(&app->handoff);
    app->texteditor_held = 0;
}

static void texteditor_lane_invalidate(App *app)
{
    texteditor_lane_release(app);
    handoff_texteditor_invalidate(&app->handoff);
    app->texteditor_generation_valid = 0;
    memset(&app->texteditor_view, 0, sizeof(app->texteditor_view));
}

static void texteditor_lane_adopt(App *app)
{
    HandoffTextEditor record;

    memset(&record, 0, sizeof(record));
    if (!handoff_texteditor_adopt(&app->handoff, &record))
        return;
    app->texteditor_held = 1;
    if (app->texteditor_generation_valid &&
        record.generation == app->texteditor_generation)
        return;
    app->texteditor_generation = record.generation;
    app->texteditor_generation_valid = 1;
    texteditor_view_copy(&record, &app->texteditor_view);
    ui_state_set_texteditor_view(&app->state, &app->texteditor_view);
    /* U7/R12: a worker-driven dirty state takes the console hold without
     * waiting for the next key. */
    {
        UiCommand hold;
        if (ui_state_texteditor_hold(&app->state, &hold))
            app_command(app, &hold);
    }
}

App *app_create(const AppPorts *ports, int worker_thread)
{
    if (ports == NULL || ports->net == NULL || ports->fs == NULL ||
        ports->input == NULL || ports->ime == NULL || ports->clock == NULL ||
        ports->log == NULL || ports->power == NULL ||
        ports->promoter == NULL)
        return NULL;

    /* One writer, before the worker starts: the adapter supplies the only
     * unverified install-tree fact, and policy never names it (D99). */
    path_set_install_alias(ports->install_alias);

    App *app = calloc(1, sizeof(*app));
    if (app == NULL)
        return NULL;

    app->ports = *ports;
    app->worker_thread = worker_thread;
    app->last_screen = -1;
    handoff_init(&app->handoff);

    WorkerPorts worker_ports;
    worker_ports.net = ports->net;
    worker_ports.fs = ports->fs;
    worker_ports.clock = ports->clock;
    worker_ports.log = ports->log;
    worker_ports.power = ports->power;
    worker_ports.promoter = ports->promoter;
    worker_ports.store_dir = NULL;

    app->worker = worker_create(&worker_ports, &app->handoff);
    if (app->worker == NULL) {
        free(app);
        return NULL;
    }
    worker_start(app->worker);

    /* D127: SceShellUtil events must be initialized before the adapter's
     * first PS-button lock, or the lock is inert and the home-button path is
     * unprotected. The hardware power button is the console's standby and is
     * not intercepted (D129). The app owns the one-time sequence so a failure
     * is a session-log fact; the auto-suspend tick is independent and still
     * renews. */
    if (ports->power->init(ports->power->ctx) != 1) {
        static const char line[] =
            "power: shell events unavailable; PS-button hold disabled";
        if (ports->log != NULL && ports->log->append != NULL)
            (void)ports->log->append(ports->log->ctx, line,
                                     sizeof(line) - 1);
    }

    UiMark *marks[UI_PANE_COUNT] = {app->local_marks, app->remote_marks,
                                    app->local_right_marks};
    int caps[UI_PANE_COUNT] = {APP_MARK_CAP, APP_MARK_CAP, APP_MARK_CAP};
    ui_state_init(&app->state, marks, caps);
    app->state.font_ready = ports->font_ready != 0;
    input_repeat_init(&app->repeat);

    const Settings *settings = worker_settings(app->worker);
    if (settings != NULL)
        app->state.server.port = settings->server_port;

    /* The local pane always opens at the virtual root that lists the mounted
     * volumes. The last local path is still saved for a future option, but it
     * does not decide the startup view. */
    snprintf(app->state.panes[UI_PANE_LOCAL].path,
             sizeof(app->state.panes[UI_PANE_LOCAL].path), "*");
    return app;
}

int app_start(App *app)
{
    if (app == NULL)
        return 0;
    if (app->worker_thread && !app->thread_started) {
        pthread_attr_t attr;
        pthread_attr_t *attrp = NULL;
        int attr_ready = pthread_attr_init(&attr) == 0;

        if (attr_ready) {
            if (pthread_attr_setstacksize(&attr, APP_WORKER_STACK_BYTES) == 0)
                attrp = &attr;
            /* A failed stack-size request falls back to the pthread default;
             * app_start reports no error because the worker still starts. */
        }

        int created =
            pthread_create(&app->thread, attrp, worker_main, app) == 0;
        if (attr_ready)
            (void)pthread_attr_destroy(&attr);

        if (created)
            app->thread_started = 1;
        else
            app->worker_thread = 0;
    }
    return 1;
}

int app_tick(App *app)
{
    if (app == NULL)
        return 0;

    if (!app->worker_thread)
        worker_step(app->worker);

    /* U11/KTD7: renew the one-shot auto-suspend tick while any operation
     * holds the console. The worker owns the busy predicate; the app only
     * drives the cadence. */
    uint64_t now = app->ports.clock->now_ms(app->ports.clock->ctx);
    if (worker_power_held(app->worker)) {
        if (!app->power_tick_valid ||
            now - app->power_tick_last >= APP_POWER_TICK_MS) {
            app->ports.power->tick(app->ports.power->ctx);
            app->power_tick_last = now;
            app->power_tick_valid = 1;
        }
    } else {
        app->power_tick_valid = 0;
    }

    if (app->pending_event_valid) {
        app->pending_event_valid = 0;
        feed(app, &app->pending_event);
    }
    drain_events(app);
    drain_ime(app);
    poll_input(app);

    /* U8: a card closed by a key or a lost session drops its lane claim in
     * this frame; the worker's cancel command follows it. */
    int preview_open = app->state.preview.state != UI_PREVIEW_CLOSED;
    if (app->preview_was_open && !preview_open)
        preview_lane_invalidate(app);
    app->preview_was_open = preview_open;
    preview_lane_adopt(app);

    /* U7: the editor lane follows the preview lane. The reducer's CLOSED is
     * the one signal that the screen no longer needs the record, so the
     * worker can stop publishing into it. */
    int editor_open =
        app->state.texteditor.state != UI_TEXTEDITOR_CLOSED;
    if (app->texteditor_was_open && !editor_open)
        texteditor_lane_invalidate(app);
    app->texteditor_was_open = editor_open;
    if (editor_open)
        texteditor_lane_adopt(app);

    if ((int)app->state.screen != app->last_screen) {
        push_log(app, HANDOFF_LOG_SCREEN,
                 ui_screen_name(app->state.screen), NULL, NULL, NULL,
                 app->last_screen >= 0
                     ? ui_screen_name((UiScreen)app->last_screen)
                     : "NONE",
                 0, 0, 0, 0);
        app->last_screen = app->state.screen;
    }

    draw_begin_frame();
    ui_render(&app->state);
    draw_present();
    /* The body the frame just drew may point into the adopted record, so the
     * claim is released only after present. */
    preview_lane_release(app);

    if (worker_quit(app->worker) || app->state.quit)
        return 0;
    return 1;
}

void app_destroy(App *app)
{
    if (app == NULL)
        return;
    for (int pane = 0; pane < UI_PANE_COUNT; ++pane) {
        if (app->listing_held[pane]) {
            handoff_listing_release(&app->handoff, (UiPane)pane);
            app->listing_held[pane] = 0;
        }
    }
    if (app->thread_started) {
        __atomic_store_n(&app->stop, 1, __ATOMIC_RELEASE);
        pthread_join(app->thread, NULL);
        app->thread_started = 0;
    }
    /* The worker is stopped, so no writer can touch the lane while the app
     * drops its last claim and the records' snapshots. */
    preview_lane_invalidate(app);
    texteditor_lane_invalidate(app);
    ui_state_password_clear(&app->state);
    worker_destroy(app->worker);
    free(app);
}

UiState *app_state(App *app)
{
    return app != NULL ? &app->state : NULL;
}

Handoff *app_handoff(App *app)
{
    return app != NULL ? &app->handoff : NULL;
}

Worker *app_worker(App *app)
{
    return app != NULL ? app->worker : NULL;
}
