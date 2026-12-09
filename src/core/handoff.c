/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/handoff.h"

#include <stdio.h>

#include "core/fmt.h"
#include <string.h>

#ifdef HANDOFF_PLAIN
/* Test-only build used by tools/test/tsan.sh to prove that removing the
 * release/acquire ordering is caught as a data race. */
#define LOAD_ACQ(ptr) (*(ptr))
#define STORE_REL(ptr, value) (*(ptr) = (value))
#else
#define LOAD_ACQ(ptr) __atomic_load_n((ptr), __ATOMIC_ACQUIRE)
#define STORE_REL(ptr, value) __atomic_store_n((ptr), (value), __ATOMIC_RELEASE)
#endif

void handoff_init(Handoff *handoff)
{
    if (handoff == NULL)
        return;
    memset(handoff, 0, sizeof(*handoff));
    for (int pane = 0; pane < UI_PANE_COUNT; ++pane)
        handoff->listings[pane].reader_slot = -1;
    handoff->preview.reader_slot = -1;
    handoff->texteditor.reader_slot = -1;
    pthread_mutex_init(&handoff->preview.lock, NULL);
    pthread_mutex_init(&handoff->texteditor.lock, NULL);
    pthread_mutex_init(&handoff->install.lock, NULL);
}

int handoff_command_push(Handoff *handoff, const UiCommand *command)
{
    if (handoff == NULL || command == NULL)
        return 0;

    if (command->type == UI_CMD_STOP_SERVER) {
        handoff->critical_stop.command = *command;
        handoff->critical_stop.seq = ++handoff->cmd_seq;
        STORE_REL(&handoff->critical_stop_valid, 1);
        return 1;
    }
    if (command->type == UI_CMD_CANCEL_TRANSFER) {
        handoff->critical_cancel_any.command = *command;
        handoff->critical_cancel_any.seq = ++handoff->cmd_seq;
        STORE_REL(&handoff->critical_cancel_any_valid, 1);
        return 1;
    }
    if (command->type == UI_CMD_CANCEL_NETWORK ||
        command->type == UI_CMD_CANCEL_LOCAL) {
        int lane = command->type == UI_CMD_CANCEL_NETWORK
                       ? HANDOFF_CANCEL_NETWORK
                       : HANDOFF_CANCEL_LOCAL;
        handoff->critical_cancel_lane[lane].command = *command;
        handoff->critical_cancel_lane[lane].seq = ++handoff->cmd_seq;
        STORE_REL(&handoff->critical_cancel_lane_valid[lane], 1);
        return 1;
    }

    uint32_t head = LOAD_ACQ(&handoff->cmd_head);
    uint32_t tail = LOAD_ACQ(&handoff->cmd_tail);
    if (head - tail >= HANDOFF_CMD_CAP) {
        handoff->cmd_lost++;
        return 0;
    }

    HandoffCommand *record = &handoff->commands[head % HANDOFF_CMD_CAP];
    record->command = *command;
    record->seq = ++handoff->cmd_seq;
    STORE_REL(&handoff->cmd_head, head + 1);
    return 1;
}

int handoff_cancel_type(const Handoff *handoff, HandoffCancelLane lane)
{
    if (handoff == NULL || lane > HANDOFF_CANCEL_LOCAL)
        return UI_CMD_NONE;
    if (LOAD_ACQ(&handoff->critical_cancel_lane_valid[lane]))
        return (int)handoff->critical_cancel_lane[lane].command.type;
    if (LOAD_ACQ(&handoff->critical_cancel_any_valid)) {
        /* The single-lane answer is ambiguous while the other lane has its
         * own pending cancel; that lane's explicit command owns the press. */
        HandoffCancelLane other = lane == HANDOFF_CANCEL_NETWORK
                                      ? HANDOFF_CANCEL_LOCAL
                                      : HANDOFF_CANCEL_NETWORK;
        if (!LOAD_ACQ(&handoff->critical_cancel_lane_valid[other]))
            return (int)handoff->critical_cancel_any.command.type;
    }
    return UI_CMD_NONE;
}

int handoff_cancel_consume(Handoff *handoff, HandoffCancelLane lane)
{
    if (handoff == NULL || lane > HANDOFF_CANCEL_LOCAL)
        return 0;
    if (LOAD_ACQ(&handoff->critical_cancel_lane_valid[lane])) {
        STORE_REL(&handoff->critical_cancel_lane_valid[lane], 0);
        return 1;
    }
    /* Never take a single-lane answer while the other lane has its own
     * pending cancel: that answer is for the other lane. */
    HandoffCancelLane other = lane == HANDOFF_CANCEL_NETWORK
                                  ? HANDOFF_CANCEL_LOCAL
                                  : HANDOFF_CANCEL_NETWORK;
    if (LOAD_ACQ(&handoff->critical_cancel_any_valid) &&
        !LOAD_ACQ(&handoff->critical_cancel_lane_valid[other])) {
        STORE_REL(&handoff->critical_cancel_any_valid, 0);
        return 1;
    }
    return 0;
}

/* The oldest pending cancel, so two lane answers keep their press order. */
static int take_oldest_cancel(Handoff *handoff, UiCommand *out)
{
    int chosen = -1;
    int chosen_any = 0;
    uint32_t oldest = UINT32_MAX;

    if (LOAD_ACQ(&handoff->critical_cancel_any_valid) &&
        handoff->critical_cancel_any.seq < oldest) {
        oldest = handoff->critical_cancel_any.seq;
        chosen_any = 1;
    }
    for (int lane = 0; lane < HANDOFF_CANCEL_LANE_COUNT; ++lane) {
        if (LOAD_ACQ(&handoff->critical_cancel_lane_valid[lane]) &&
            handoff->critical_cancel_lane[lane].seq < oldest) {
            oldest = handoff->critical_cancel_lane[lane].seq;
            chosen = lane;
            chosen_any = 0;
        }
    }
    if (!chosen_any && chosen < 0)
        return 0;

    if (chosen_any) {
        if (out != NULL)
            *out = handoff->critical_cancel_any.command;
        STORE_REL(&handoff->critical_cancel_any_valid, 0);
    } else {
        if (out != NULL)
            *out = handoff->critical_cancel_lane[chosen].command;
        STORE_REL(&handoff->critical_cancel_lane_valid[chosen], 0);
    }
    return 1;
}

int handoff_command_pop(Handoff *handoff, UiCommand *out)
{
    if (handoff == NULL)
        return 0;

    if (LOAD_ACQ(&handoff->critical_stop_valid)) {
        if (out != NULL)
            *out = handoff->critical_stop.command;
        STORE_REL(&handoff->critical_stop_valid, 0);
        return 1;
    }
    if (take_oldest_cancel(handoff, out))
        return 1;

    uint32_t head = LOAD_ACQ(&handoff->cmd_head);
    uint32_t tail = LOAD_ACQ(&handoff->cmd_tail);
    if (head == tail)
        return 0;

    HandoffCommand *record = &handoff->commands[tail % HANDOFF_CMD_CAP];
    if (out != NULL)
        *out = record->command;
    /* U11/R25: a consumed slot never keeps a passphrase. The producer cannot
     * reach this index until the ring wraps a full capacity later. */
    memset(record, 0, sizeof(*record));
    STORE_REL(&handoff->cmd_tail, tail + 1);
    return 1;
}

unsigned handoff_command_lost(const Handoff *handoff)
{
    return handoff != NULL ? handoff->cmd_lost : 0;
}

int handoff_event_push(Handoff *handoff, const HandoffEvent *event)
{
    if (handoff == NULL || event == NULL)
        return 0;

    if (event->kind == HANDOFF_EVT_PROGRESS) {
        uint32_t seq = LOAD_ACQ(&handoff->progress_seq);
        STORE_REL(&handoff->progress_seq, seq + 1);
        handoff->progress = *event;
        handoff->progress.seq = ++handoff->evt_seq;
        STORE_REL(&handoff->progress_seq, seq + 2);
        return 1;
    }

    uint32_t head = LOAD_ACQ(&handoff->evt_head);
    uint32_t tail = LOAD_ACQ(&handoff->evt_tail);
    if (head - tail >= HANDOFF_EVT_CAP) {
        handoff->evt_lost++;
        return 0;
    }

    HandoffEvent *record = &handoff->events[head % HANDOFF_EVT_CAP];
    *record = *event;
    record->seq = ++handoff->evt_seq;
    STORE_REL(&handoff->evt_head, head + 1);
    return 1;
}

int handoff_event_pop(Handoff *handoff, HandoffEvent *out)
{
    if (handoff == NULL)
        return 0;

    uint32_t head = LOAD_ACQ(&handoff->evt_head);
    uint32_t tail = LOAD_ACQ(&handoff->evt_tail);
    if (head != tail) {
        HandoffEvent *record = &handoff->events[tail % HANDOFF_EVT_CAP];
        /* Drop a progress sample older than the terminal record now being
         * delivered; the dock must not return to ACTIVE after DONE/FAILED. */
        uint32_t pseq = LOAD_ACQ(&handoff->progress_seq);
        if (pseq != 0 && (pseq & 1u) == 0 &&
            handoff->progress.seq < record->seq) {
            uint32_t expected = pseq;
            __atomic_compare_exchange_n(&handoff->progress_seq, &expected, 0,
                                       0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
        }
        if (out != NULL)
            *out = *record;
        STORE_REL(&handoff->evt_tail, tail + 1);
        return 1;
    }

    for (;;) {
        uint32_t first = LOAD_ACQ(&handoff->progress_seq);
        if (first == 0 || (first & 1u))
            return 0;
        if (out != NULL)
            *out = handoff->progress;
        uint32_t second = LOAD_ACQ(&handoff->progress_seq);
        if (first != second)
            continue;
        uint32_t expected = second;
        if (__atomic_compare_exchange_n(&handoff->progress_seq, &expected, 0,
                                       0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE))
            return 1;
    }
}

unsigned handoff_event_lost(const Handoff *handoff)
{
    return handoff != NULL ? handoff->evt_lost : 0;
}

void handoff_latch_server(Handoff *handoff, UiServerRun run, int clients)
{
    if (handoff == NULL)
        return;
    handoff->server_run = run;
    handoff->server_clients = clients;
    STORE_REL(&handoff->server_valid, 1);
}

int handoff_server_state(Handoff *handoff, UiServerRun *run, int *clients)
{
    if (handoff == NULL || !LOAD_ACQ(&handoff->server_valid))
        return 0;
    if (run != NULL)
        *run = handoff->server_run;
    if (clients != NULL)
        *clients = handoff->server_clients;
    return 1;
}

int handoff_listing_begin(Handoff *handoff, UiPane pane)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT)
        return -1;

    HandoffListings *listings = &handoff->listings[pane];
    int chosen = -1;
    uint32_t oldest = UINT32_MAX;

    for (int i = 0; i < HANDOFF_LIST_GENS; ++i) {
        HandoffListing *slot = &listings->slots[i];
        if (LOAD_ACQ(&slot->held) || LOAD_ACQ(&slot->writing))
            continue;
        if (!LOAD_ACQ(&slot->published)) {
            chosen = i;
            break;
        }
        if (slot->generation < oldest) {
            oldest = slot->generation;
            chosen = i;
        }
    }

    if (chosen < 0) {
        listings->lost++;
        return -1;
    }

    STORE_REL(&listings->slots[chosen].writing, 1);
    return chosen;
}

int handoff_listing_publish(Handoff *handoff, UiPane pane, int slot,
                            const void *rows, int row_count)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT || slot < 0 ||
        slot >= HANDOFF_LIST_GENS)
        return 0;

    HandoffListings *listings = &handoff->listings[pane];
    HandoffListing *entry = &listings->slots[slot];
    entry->rows = rows;
    entry->row_count = row_count;
    entry->generation = ++listings->next_generation;
    STORE_REL(&entry->published, 1);
    STORE_REL(&entry->writing, 0);
    return 1;
}

int handoff_listing_acquire(Handoff *handoff, UiPane pane, const void **rows,
                            int *row_count, uint32_t *generation)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT)
        return 0;

    HandoffListings *listings = &handoff->listings[pane];

    if (listings->reader_slot >= 0) {
        HandoffListing *held = &listings->slots[listings->reader_slot];
        if (rows != NULL)
            *rows = held->rows;
        if (row_count != NULL)
            *row_count = held->row_count;
        if (generation != NULL)
            *generation = held->generation;
        return 1;
    }

    int chosen = -1;
    uint32_t newest = 0;
    for (int i = 0; i < HANDOFF_LIST_GENS; ++i) {
        HandoffListing *slot = &listings->slots[i];
        if (LOAD_ACQ(&slot->writing) || !LOAD_ACQ(&slot->published))
            continue;
        if (chosen < 0 || slot->generation > newest) {
            chosen = i;
            newest = slot->generation;
        }
    }

    if (chosen < 0)
        return 0;

    HandoffListing *slot = &listings->slots[chosen];
    STORE_REL(&slot->held, 1);
    listings->reader_slot = chosen;
    if (rows != NULL)
        *rows = slot->rows;
    if (row_count != NULL)
        *row_count = slot->row_count;
    if (generation != NULL)
        *generation = slot->generation;
    return 1;
}

int handoff_listing_adopt(Handoff *handoff, UiPane pane, const void **rows,
                          int *row_count, uint32_t *generation)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT)
        return 0;

    HandoffListings *listings = &handoff->listings[pane];
    int chosen = -1;
    uint32_t newest = 0;
    for (int i = 0; i < HANDOFF_LIST_GENS; ++i) {
        HandoffListing *slot = &listings->slots[i];
        if (LOAD_ACQ(&slot->writing) || !LOAD_ACQ(&slot->published))
            continue;
        if (chosen < 0 || slot->generation > newest) {
            chosen = i;
            newest = slot->generation;
        }
    }
    if (chosen < 0)
        return 0;

    if (listings->reader_slot >= 0) {
        HandoffListing *held = &listings->slots[listings->reader_slot];
        if (held->generation >= newest) {
            if (rows != NULL)
                *rows = held->rows;
            if (row_count != NULL)
                *row_count = held->row_count;
            if (generation != NULL)
                *generation = held->generation;
            return 1;
        }
    }

    /* Claim the new slot before releasing the old one: if the writer started
     * into it between the scan and the claim, keep the current listing. */
    HandoffListing *slot = &listings->slots[chosen];
    STORE_REL(&slot->held, 1);
    if (LOAD_ACQ(&slot->writing) || slot->generation != newest) {
        STORE_REL(&slot->held, 0);
        return 0;
    }
    if (listings->reader_slot >= 0)
        STORE_REL(&listings->slots[listings->reader_slot].held, 0);
    listings->reader_slot = chosen;
    if (rows != NULL)
        *rows = slot->rows;
    if (row_count != NULL)
        *row_count = slot->row_count;
    if (generation != NULL)
        *generation = slot->generation;
    return 1;
}

void handoff_listing_release(Handoff *handoff, UiPane pane)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT)
        return;
    HandoffListings *listings = &handoff->listings[pane];
    if (listings->reader_slot < 0)
        return;
    STORE_REL(&listings->slots[listings->reader_slot].held, 0);
    listings->reader_slot = -1;
}

unsigned handoff_listing_lost(const Handoff *handoff, UiPane pane)
{
    if (handoff == NULL || pane >= UI_PANE_COUNT)
        return 0;
    return handoff->listings[pane].lost;
}

int handoff_log_push(Handoff *handoff, const HandoffLogRecord *record)
{
    if (handoff == NULL || record == NULL)
        return 0;

    uint32_t head = LOAD_ACQ(&handoff->log.head);
    uint32_t tail = LOAD_ACQ(&handoff->log.tail);
    if (head - tail >= HANDOFF_LOG_CAP) {
        handoff->log.lost++;
        return 0;
    }

    HandoffLogRecord *slot = &handoff->log.records[head % HANDOFF_LOG_CAP];
    *slot = *record;
    STORE_REL(&handoff->log.head, head + 1);
    return 1;
}

int handoff_log_pop(Handoff *handoff, HandoffLogRecord *out)
{
    if (handoff == NULL)
        return 0;

    uint32_t head = LOAD_ACQ(&handoff->log.head);
    uint32_t tail = LOAD_ACQ(&handoff->log.tail);
    if (head == tail)
        return 0;

    if (out != NULL)
        *out = handoff->log.records[tail % HANDOFF_LOG_CAP];
    STORE_REL(&handoff->log.tail, tail + 1);
    return 1;
}

unsigned handoff_log_lost(const Handoff *handoff)
{
    return handoff != NULL ? handoff->log.lost : 0;
}

void handoff_confirm_request(Handoff *handoff, const HandoffConfirm *confirm)
{
    if (handoff == NULL || confirm == NULL)
        return;
    handoff->confirm = *confirm;
    /* A caller that names every item leaves item_total zero; the count is its
     * own true total. Only a capped list carries a larger value. */
    if (handoff->confirm.item_total < handoff->confirm.item_count)
        handoff->confirm.item_total = handoff->confirm.item_count;
    handoff->confirm.valid = 1;
    STORE_REL(&handoff->confirm_valid, 1);
}

int handoff_confirm_take(Handoff *handoff, HandoffConfirm *out)
{
    if (handoff == NULL || !LOAD_ACQ(&handoff->confirm_valid))
        return 0;
    if (out != NULL)
        *out = handoff->confirm;
    STORE_REL(&handoff->confirm_valid, 0);
    return 1;
}

int handoff_bulk_write(Handoff *handoff, const void *data, size_t len,
                       uint32_t generation)
{
    if (handoff == NULL || data == NULL || len > HANDOFF_BULK_BYTES)
        return 0;
    if (LOAD_ACQ(&handoff->bulk.valid))
        return 0;

    memcpy(handoff->bulk.data, data, len);
    handoff->bulk.len = len;
    handoff->bulk.generation = generation;
    STORE_REL(&handoff->bulk.valid, 1);
    return 1;
}

int handoff_bulk_read(Handoff *handoff, void *out, size_t cap, size_t *len,
                      uint32_t *generation)
{
    if (handoff == NULL || !LOAD_ACQ(&handoff->bulk.valid))
        return 0;
    if (cap < handoff->bulk.len)
        return 0;

    memcpy(out, handoff->bulk.data, handoff->bulk.len);
    if (len != NULL)
        *len = handoff->bulk.len;
    if (generation != NULL)
        *generation = handoff->bulk.generation;
    STORE_REL(&handoff->bulk.valid, 0);
    return 1;
}

/*
 * The preview payload lane. Two slots are enough: the worker alternates while
 * the reader holds one record, and the held slot is never a publish target.
 */

int handoff_preview_begin(Handoff *handoff)
{
    int chosen = -1;
    uint32_t oldest = UINT32_MAX;

    if (handoff == NULL)
        return -1;
    pthread_mutex_lock(&handoff->preview.lock);
    for (int i = 0; i < HANDOFF_PREVIEW_SLOTS; ++i) {
        HandoffPreviewSlot *slot = &handoff->preview.slots[i];
        if (LOAD_ACQ(&slot->held) || LOAD_ACQ(&slot->writing))
            continue;
        if (!LOAD_ACQ(&slot->published)) {
            chosen = i;
            break;
        }
        if (slot->preview.generation < oldest) {
            oldest = slot->preview.generation;
            chosen = i;
        }
    }
    if (chosen < 0) {
        handoff->preview.lost++;
        pthread_mutex_unlock(&handoff->preview.lock);
        return -1;
    }
    STORE_REL(&handoff->preview.slots[chosen].writing, 1);
    pthread_mutex_unlock(&handoff->preview.lock);
    return chosen;
}

int handoff_preview_publish(Handoff *handoff, int slot,
                            const HandoffPreview *preview)
{
    HandoffPreviewSlot *entry;

    if (handoff == NULL || preview == NULL || slot < 0 ||
        slot >= HANDOFF_PREVIEW_SLOTS)
        return 0;
    pthread_mutex_lock(&handoff->preview.lock);
    entry = &handoff->preview.slots[slot];
    /* The UI invalidated the lane after our begin: do not publish a record the
     * new card would never own. */
    if (!LOAD_ACQ(&entry->writing)) {
        pthread_mutex_unlock(&handoff->preview.lock);
        return 0;
    }
    entry->preview = *preview;
    entry->preview.generation = ++handoff->preview.next_generation;
    STORE_REL(&entry->published, 1);
    STORE_REL(&entry->writing, 0);
    pthread_mutex_unlock(&handoff->preview.lock);
    return 1;
}

int handoff_preview_acquire(Handoff *handoff, HandoffPreview *out)
{
    int chosen = -1;
    uint32_t newest = 0;

    if (handoff == NULL)
        return 0;
    pthread_mutex_lock(&handoff->preview.lock);
    if (handoff->preview.reader_slot >= 0) {
        if (out != NULL)
            *out = handoff->preview.slots[handoff->preview.reader_slot].preview;
        pthread_mutex_unlock(&handoff->preview.lock);
        return 1;
    }
    for (int i = 0; i < HANDOFF_PREVIEW_SLOTS; ++i) {
        HandoffPreviewSlot *slot = &handoff->preview.slots[i];
        if (LOAD_ACQ(&slot->writing) || !LOAD_ACQ(&slot->published))
            continue;
        if (chosen < 0 || slot->preview.generation > newest) {
            chosen = i;
            newest = slot->preview.generation;
        }
    }
    if (chosen < 0) {
        pthread_mutex_unlock(&handoff->preview.lock);
        return 0;
    }
    STORE_REL(&handoff->preview.slots[chosen].held, 1);
    handoff->preview.reader_slot = chosen;
    if (out != NULL)
        *out = handoff->preview.slots[chosen].preview;
    pthread_mutex_unlock(&handoff->preview.lock);
    return 1;
}

int handoff_preview_adopt(Handoff *handoff, HandoffPreview *out)
{
    int chosen = -1;
    uint32_t newest = 0;

    if (handoff == NULL)
        return 0;
    pthread_mutex_lock(&handoff->preview.lock);
    for (int i = 0; i < HANDOFF_PREVIEW_SLOTS; ++i) {
        HandoffPreviewSlot *slot = &handoff->preview.slots[i];
        if (LOAD_ACQ(&slot->writing) || !LOAD_ACQ(&slot->published))
            continue;
        if (chosen < 0 || slot->preview.generation > newest) {
            chosen = i;
            newest = slot->preview.generation;
        }
    }
    if (chosen < 0) {
        pthread_mutex_unlock(&handoff->preview.lock);
        return 0;
    }
    if (handoff->preview.reader_slot >= 0) {
        HandoffPreviewSlot *held =
            &handoff->preview.slots[handoff->preview.reader_slot];
        if (held->preview.generation >= newest) {
            if (out != NULL)
                *out = held->preview;
            pthread_mutex_unlock(&handoff->preview.lock);
            return 1;
        }
    }
    HandoffPreviewSlot *slot = &handoff->preview.slots[chosen];
    STORE_REL(&slot->held, 1);
    if (LOAD_ACQ(&slot->writing) || slot->preview.generation != newest) {
        STORE_REL(&slot->held, 0);
        pthread_mutex_unlock(&handoff->preview.lock);
        return 0;
    }
    if (handoff->preview.reader_slot >= 0)
        STORE_REL(&handoff->preview.slots[handoff->preview.reader_slot].held, 0);
    handoff->preview.reader_slot = chosen;
    if (out != NULL)
        *out = slot->preview;
    pthread_mutex_unlock(&handoff->preview.lock);
    return 1;
}

void handoff_preview_release(Handoff *handoff)
{
    if (handoff == NULL)
        return;
    pthread_mutex_lock(&handoff->preview.lock);
    if (handoff->preview.reader_slot >= 0) {
        STORE_REL(&handoff->preview.slots[handoff->preview.reader_slot].held,
                  0);
        handoff->preview.reader_slot = -1;
    }
    pthread_mutex_unlock(&handoff->preview.lock);
}

void handoff_preview_invalidate(Handoff *handoff)
{
    if (handoff == NULL)
        return;
    pthread_mutex_lock(&handoff->preview.lock);
    for (int i = 0; i < HANDOFF_PREVIEW_SLOTS; ++i) {
        HandoffPreviewSlot *slot = &handoff->preview.slots[i];
        memset(&slot->preview, 0, sizeof(slot->preview));
        STORE_REL(&slot->held, 0);
        STORE_REL(&slot->writing, 0);
        STORE_REL(&slot->published, 0);
    }
    handoff->preview.reader_slot = -1;
    handoff->preview.next_generation++;
    pthread_mutex_unlock(&handoff->preview.lock);
}

int handoff_preview_snapshot_live(Handoff *handoff, const void *data)
{
    int live = 0;

    if (handoff == NULL || data == NULL)
        return 0;
    pthread_mutex_lock(&handoff->preview.lock);
    for (int i = 0; i < HANDOFF_PREVIEW_SLOTS; ++i) {
        if (handoff->preview.slots[i].preview.data == data) {
            live = 1;
            break;
        }
    }
    pthread_mutex_unlock(&handoff->preview.lock);
    return live;
}

unsigned handoff_preview_lost(const Handoff *handoff)
{
    return handoff != NULL ? handoff->preview.lost : 0;
}

/* --- U4: the editor window lane ------------------------------------------ */

int handoff_texteditor_begin(Handoff *handoff)
{
    int chosen = -1;
    uint32_t oldest = UINT32_MAX;

    if (handoff == NULL)
        return -1;
    pthread_mutex_lock(&handoff->texteditor.lock);
    for (int i = 0; i < HANDOFF_TEXTEDITOR_SLOTS; ++i) {
        HandoffTextEditorSlot *slot = &handoff->texteditor.slots[i];
        if (LOAD_ACQ(&slot->held) || LOAD_ACQ(&slot->writing))
            continue;
        if (!LOAD_ACQ(&slot->published)) {
            chosen = i;
            break;
        }
        if (slot->generation < oldest) {
            oldest = slot->generation;
            chosen = i;
        }
    }
    if (chosen < 0) {
        handoff->texteditor.lost++;
        pthread_mutex_unlock(&handoff->texteditor.lock);
        return -1;
    }
    STORE_REL(&handoff->texteditor.slots[chosen].writing, 1);
    pthread_mutex_unlock(&handoff->texteditor.lock);
    return chosen;
}

int handoff_texteditor_publish(Handoff *handoff, int slot,
                               const HandoffTextEditor *editor)
{
    HandoffTextEditorSlot *entry;

    if (handoff == NULL || editor == NULL || slot < 0 ||
        slot >= HANDOFF_TEXTEDITOR_SLOTS)
        return 0;
    pthread_mutex_lock(&handoff->texteditor.lock);
    entry = &handoff->texteditor.slots[slot];
    if (!LOAD_ACQ(&entry->writing)) {
        pthread_mutex_unlock(&handoff->texteditor.lock);
        return 0;
    }
    entry->editor = *editor;
    entry->generation = ++handoff->texteditor.next_generation;
    entry->editor.generation = entry->generation;
    STORE_REL(&entry->published, 1);
    STORE_REL(&entry->writing, 0);
    pthread_mutex_unlock(&handoff->texteditor.lock);
    return 1;
}

int handoff_texteditor_adopt(Handoff *handoff, HandoffTextEditor *out)
{
    int chosen = -1;
    uint32_t newest = 0;

    if (handoff == NULL)
        return 0;
    pthread_mutex_lock(&handoff->texteditor.lock);
    for (int i = 0; i < HANDOFF_TEXTEDITOR_SLOTS; ++i) {
        HandoffTextEditorSlot *slot = &handoff->texteditor.slots[i];
        if (LOAD_ACQ(&slot->writing) || !LOAD_ACQ(&slot->published))
            continue;
        if (chosen < 0 || slot->generation > newest) {
            chosen = i;
            newest = slot->generation;
        }
    }
    if (chosen < 0) {
        pthread_mutex_unlock(&handoff->texteditor.lock);
        return 0;
    }
    HandoffTextEditorSlot *slot = &handoff->texteditor.slots[chosen];
    STORE_REL(&slot->held, 1);
    if (handoff->texteditor.reader_slot >= 0)
        STORE_REL(&handoff->texteditor.slots[handoff->texteditor.reader_slot].held,
                  0);
    handoff->texteditor.reader_slot = chosen;
    if (out != NULL)
        *out = slot->editor;
    pthread_mutex_unlock(&handoff->texteditor.lock);
    return 1;
}

void handoff_texteditor_release(Handoff *handoff)
{
    if (handoff == NULL)
        return;
    pthread_mutex_lock(&handoff->texteditor.lock);
    if (handoff->texteditor.reader_slot >= 0) {
        STORE_REL(
            &handoff->texteditor.slots[handoff->texteditor.reader_slot].held,
            0);
        handoff->texteditor.reader_slot = -1;
    }
    pthread_mutex_unlock(&handoff->texteditor.lock);
}

void handoff_texteditor_invalidate(Handoff *handoff)
{
    if (handoff == NULL)
        return;
    pthread_mutex_lock(&handoff->texteditor.lock);
    for (int i = 0; i < HANDOFF_TEXTEDITOR_SLOTS; ++i) {
        HandoffTextEditorSlot *slot = &handoff->texteditor.slots[i];
        memset(&slot->editor, 0, sizeof(slot->editor));
        STORE_REL(&slot->held, 0);
        STORE_REL(&slot->writing, 0);
        STORE_REL(&slot->published, 0);
    }
    handoff->texteditor.reader_slot = -1;
    handoff->texteditor.next_generation++;
    pthread_mutex_unlock(&handoff->texteditor.lock);
}

unsigned handoff_texteditor_lost(const Handoff *handoff)
{
    return handoff != NULL ? handoff->texteditor.lost : 0;
}

/* --- U6: the install snapshot lane -------------------------------------- */

void handoff_install_publish(Handoff *handoff, int batch,
                             const InstallInfo *items, int count)
{
    if (handoff == NULL)
        return;
    if (items == NULL || count < 0)
        count = 0;
    if (count > INSTALL_BATCH_MAX)
        count = INSTALL_BATCH_MAX;

    pthread_mutex_lock(&handoff->install.lock);
    handoff->install.valid = count > 0 ? 1 : 0;
    handoff->install.batch = batch ? 1 : 0;
    handoff->install.count = count;
    handoff->install.detail[0] = '\0';
    memset(handoff->install.items, 0, sizeof(handoff->install.items));
    if (count > 0)
        memcpy(handoff->install.items, items,
               (size_t)count * sizeof(handoff->install.items[0]));
    pthread_mutex_unlock(&handoff->install.lock);
}

void handoff_install_publish_error(Handoff *handoff, const char *detail)
{
    if (handoff == NULL)
        return;
    pthread_mutex_lock(&handoff->install.lock);
    handoff->install.valid = 0;
    handoff->install.batch = 0;
    handoff->install.count = 0;
    handoff->install.detail[0] = '\0';
    if (detail != NULL)
        fmt_copy(handoff->install.detail, sizeof(handoff->install.detail),
                 detail);
    memset(handoff->install.items, 0, sizeof(handoff->install.items));
    pthread_mutex_unlock(&handoff->install.lock);
}

int handoff_install_copy(Handoff *handoff, int *batch, int *valid,
                         InstallInfo *items, int *count, char *detail,
                         size_t cap)
{
    if (handoff == NULL || items == NULL || count == NULL || valid == NULL)
        return 0;
    pthread_mutex_lock(&handoff->install.lock);
    *valid = handoff->install.valid;
    *batch = handoff->install.batch;
    *count = handoff->install.count;
    if (*count < 0)
        *count = 0;
    if (*count > INSTALL_BATCH_MAX)
        *count = INSTALL_BATCH_MAX;
    if (*count > 0)
        memcpy(items, handoff->install.items,
               (size_t)*count * sizeof(items[0]));
    if (detail != NULL && cap > 0)
        fmt_copy(detail, cap, handoff->install.detail);
    pthread_mutex_unlock(&handoff->install.lock);
    return 1;
}
