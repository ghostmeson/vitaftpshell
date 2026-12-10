/* SPDX-License-Identifier: GPL-3.0-only */

#include <stdio.h>
#include <string.h>

#include "core/input.h"
#include "core/uistate.h"

static int s_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            s_failures++;                                                    \
        }                                                                    \
    } while (0)

static InputState state6(uint32_t pressed, uint32_t held, int left_x,
                         int left_y, int right_x, int right_y)
{
    InputState s;
    memset(&s, 0, sizeof(s));
    s.pressed = pressed;
    s.held = held;
    s.stick_x = left_x;
    s.stick_y = left_y;
    s.right_stick_x = right_x;
    s.right_stick_y = right_y;
    return s;
}

static InputState state(uint32_t pressed, uint32_t held, int stick_y)
{
    return state6(pressed, held, 0, stick_y, 0, 0);
}

static void test_mapping(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];

    InputState s = state(INPUT_BIT(INPUT_CROSS), INPUT_BIT(INPUT_CROSS), 0);
    CHECK(input_repeat_poll(&repeat, &s, 0, events, 4) == 1);
    CHECK(events[0].kind == UI_INPUT_KEY);
    CHECK(events[0].key == UI_KEY_CROSS);
    CHECK(events[0].repeat == 0);

    s = state(INPUT_BIT(INPUT_L1) | INPUT_BIT(INPUT_R1),
              INPUT_BIT(INPUT_L1) | INPUT_BIT(INPUT_R1), 0);
    CHECK(input_repeat_poll(&repeat, &s, 10, events, 4) == 2);
    CHECK(events[0].key == UI_KEY_L1);
    CHECK(events[1].key == UI_KEY_R1);
}

static void test_repeat(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];

    InputState s = state(INPUT_BIT(INPUT_UP), INPUT_BIT(INPUT_UP), 0);
    CHECK(input_repeat_poll(&repeat, &s, 100, events, 4) == 1);
    CHECK(events[0].key == UI_KEY_UP);
    CHECK(events[0].repeat == 0);

    s = state(0, INPUT_BIT(INPUT_UP), 0);
    CHECK(input_repeat_poll(&repeat, &s, 300, events, 4) == 0);
    CHECK(input_repeat_poll(&repeat, &s, 500, events, 4) == 1);
    CHECK(events[0].repeat == 1);
    CHECK(input_repeat_poll(&repeat, &s, 600, events, 4) == 1);
    CHECK(events[0].repeat == 1);
    CHECK(input_repeat_poll(&repeat, &s, 650, events, 4) == 0);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 700, events, 4) == 0);
}

static void test_stick(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];

    /* Inside the deadzone nothing moves; 32 is the edge and the first step.
     * The magnitude maps linearly to 1..5 with integer division (KTD5). */
    InputState s = state(0, 0, 31);
    CHECK(input_repeat_poll(&repeat, &s, 0, events, 4) == 0);
    CHECK(input_repeat_poll(&repeat, &s, 50, events, 4) == 0);

    s = state(0, 0, 32);
    CHECK(input_repeat_poll(&repeat, &s, 100, events, 4) == 1);
    CHECK(events[0].kind == UI_INPUT_STICK);
    CHECK(events[0].stick_y == 1);
    CHECK(input_repeat_poll(&repeat, &s, 150, events, 4) == 0);
    CHECK(input_repeat_poll(&repeat, &s, 240, events, 4) == 1);
    CHECK(events[0].stick_y == 1);

    /* Returning to centre resets the cadence, so the next deflection fires
     * immediately even though the previous step was 140 ms ago. */
    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 260, events, 4) == 0);
    s = state(0, 0, 33);
    CHECK(input_repeat_poll(&repeat, &s, 270, events, 4) == 1);
    CHECK(events[0].stick_y == 1);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 290, events, 4) == 0);
    s = state(0, 0, 63);
    CHECK(input_repeat_poll(&repeat, &s, 300, events, 4) == 1);
    CHECK(events[0].stick_y == 2);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 320, events, 4) == 0);
    s = state(0, 0, 95);
    CHECK(input_repeat_poll(&repeat, &s, 330, events, 4) == 1);
    CHECK(events[0].stick_y == 3);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 350, events, 4) == 0);
    s = state(0, 0, 127);
    CHECK(input_repeat_poll(&repeat, &s, 360, events, 4) == 1);
    CHECK(events[0].stick_y == 5);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 380, events, 4) == 0);
    s = state(0, 0, -33);
    CHECK(input_repeat_poll(&repeat, &s, 390, events, 4) == 1);
    CHECK(events[0].stick_y == -1);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 410, events, 4) == 0);
    s = state(0, 0, -63);
    CHECK(input_repeat_poll(&repeat, &s, 420, events, 4) == 1);
    CHECK(events[0].stick_y == -2);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 440, events, 4) == 0);
    s = state(0, 0, -95);
    CHECK(input_repeat_poll(&repeat, &s, 450, events, 4) == 1);
    CHECK(events[0].stick_y == -3);

    s = state(0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 470, events, 4) == 0);
    s = state(0, 0, -127);
    CHECK(input_repeat_poll(&repeat, &s, 480, events, 4) == 1);
    CHECK(events[0].stick_y == -5);
}

/* U4/KTD3: the held stick repeats at 140 ms, then at 50 ms after 600 ms. */
static void test_stick_acceleration(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];
    InputState s = state(0, 0, 127);

    CHECK(input_repeat_poll(&repeat, &s, 0, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 139, events, 4) == 0);
    CHECK(input_repeat_poll(&repeat, &s, 140, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 280, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 420, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 560, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 659, events, 4) == 0);
    CHECK(input_repeat_poll(&repeat, &s, 700, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 750, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 800, events, 4) == 1);
    CHECK(input_repeat_poll(&repeat, &s, 820, events, 4) == 0);
}

static void test_change_direction(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];

    InputState s = state(INPUT_BIT(INPUT_UP), INPUT_BIT(INPUT_UP), 0);
    CHECK(input_repeat_poll(&repeat, &s, 0, events, 4) == 1);
    CHECK(events[0].key == UI_KEY_UP);

    s = state(INPUT_BIT(INPUT_DOWN),
              INPUT_BIT(INPUT_UP) | INPUT_BIT(INPUT_DOWN), 0);
    CHECK(input_repeat_poll(&repeat, &s, 10, events, 4) == 1);
    CHECK(events[0].key == UI_KEY_DOWN);
    CHECK(events[0].repeat == 0);

    s = state(0, INPUT_BIT(INPUT_UP) | INPUT_BIT(INPUT_DOWN), 0);
    CHECK(input_repeat_poll(&repeat, &s, 410, events, 4) == 1);
    CHECK(events[0].key == UI_KEY_DOWN);
    CHECK(events[0].repeat == 1);
}

static void test_right_stick(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[4];

    InputState s = state6(0, 0, 0, 0, 32, 0);
    CHECK(input_repeat_poll(&repeat, &s, 0, events, 4) == 1);
    CHECK(events[0].kind == UI_INPUT_STICK);
    CHECK(events[0].stick_x == 1);
    CHECK(events[0].stick_y == 0);

    /* The larger deflection per axis wins; the left stick keeps ties. */
    s = state6(0, 0, 32, 32, 63, 0);
    CHECK(input_repeat_poll(&repeat, &s, 200, events, 4) == 1);
    CHECK(events[0].stick_x == 2);
    CHECK(events[0].stick_y == 1);

    s = state6(0, 0, -32, 0, 32, 0);
    CHECK(input_repeat_poll(&repeat, &s, 400, events, 4) == 1);
    CHECK(events[0].stick_x == -1);
    CHECK(events[0].stick_y == 0);

    s = state6(0, 0, 0, -63, 0, 32);
    CHECK(input_repeat_poll(&repeat, &s, 600, events, 4) == 1);
    CHECK(events[0].stick_x == 0);
    CHECK(events[0].stick_y == -2);

    s = state6(0, 0, 0, 0, 0, 0);
    CHECK(input_repeat_poll(&repeat, &s, 800, events, 4) == 0);
}

static void test_small_buffer(void)
{
    InputRepeat repeat;
    input_repeat_init(&repeat);
    UiInputEvent events[1];

    InputState s = state(INPUT_BIT(INPUT_CROSS) | INPUT_BIT(INPUT_SQUARE),
                         INPUT_BIT(INPUT_CROSS) | INPUT_BIT(INPUT_SQUARE), 0);
    CHECK(input_repeat_poll(&repeat, &s, 0, events, 1) == 1);
    CHECK(events[0].key == UI_KEY_CROSS);
}

static void test_square_card_extract(void)
{
    static UiState ui;
    static UiMark marks[UI_PANE_COUNT][4];
    static UiRow rows[] = {
        {.name = "..", .type = UI_ROW_UP},
        {.name = "GAME.ZIP", .type = UI_ROW_FILE, .size = 303202,
         .size_known = 1},
    };
    static UiPreviewEntry entries[2];
    UiMark *view_marks[UI_PANE_COUNT] = {marks[0], marks[1], marks[2]};
    int caps[UI_PANE_COUNT] = {4, 4, 4};
    UiCommand commands[4];
    UiStateEvent event;
    InputRepeat repeat;
    UiInputEvent events[4];
    InputState in;
    int count;

    memset(&ui, 0, sizeof(ui));
    memset(marks, 0, sizeof(marks));
    ui_state_init(&ui, view_marks, caps);
    snprintf(ui.panes[UI_PANE_LOCAL].path,
             sizeof(ui.panes[UI_PANE_LOCAL].path), "ux0:data");
    ui_state_set_rows(&ui, UI_PANE_LOCAL, rows, 2, 0);
    ui.panes[UI_PANE_LOCAL].selected = 1;

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_KEY;
    event.key = UI_KEY_CROSS;
    count = ui_state_handle(&ui, &event, commands, 4);
    if (count != 1 || commands[0].type != UI_CMD_PREVIEW_BEGIN) {
        fprintf(stderr, "test_input: card bind failed\n");
        s_failures++;
        return;
    }

    memset(entries, 0, sizeof(entries));
    snprintf(entries[0].name, sizeof(entries[0].name), "DOCS/");
    entries[0].is_dir = 1;
    entries[0].flat_index = 7;
    snprintf(entries[1].name, sizeof(entries[1].name), "README.TXT");
    entries[1].size = 512;
    entries[1].size_known = 1;
    entries[1].flat_index = 9;
    UiPreviewPayload payload;
    memset(&payload, 0, sizeof(payload));
    payload.entries = entries;
    payload.entry_count = 2;
    payload.entry_total = 2;
    ui_state_set_preview_payload(&ui, &payload);
    ui.preview.state = UI_PREVIEW_ARCHIVE_ROOT;
    ui.preview.entry_count = 2;
    ui.preview.entry_selected = 1;

    /* The real Square edge becomes the card's extraction key: the card closes,
     * nothing is marked, and the command carries the flat index. */
    input_repeat_init(&repeat);
    in = state(INPUT_BIT(INPUT_SQUARE), INPUT_BIT(INPUT_SQUARE), 0);
    if (input_repeat_poll(&repeat, &in, 0, events, 4) != 1 ||
        events[0].kind != UI_INPUT_KEY || events[0].key != UI_KEY_SQUARE) {
        fprintf(stderr, "test_input: Square edge missing\n");
        s_failures++;
        return;
    }

    memset(&event, 0, sizeof(event));
    event.kind = UI_EVT_KEY;
    event.key = events[0].key;
    count = ui_state_handle(&ui, &event, commands, 4);
    CHECK(ui.preview.state == UI_PREVIEW_CLOSED);
    CHECK(ui_state_mark_count(&ui, UI_PANE_LOCAL) == 0);
    CHECK(count == 2);
    CHECK(commands[0].type == UI_CMD_PREVIEW_CANCEL);
    CHECK(commands[1].type == UI_CMD_ARCHIVE_EXTRACT);
    CHECK(commands[1].index == 9);
    CHECK(commands[1].value == 0);
    CHECK(strcmp(commands[1].path, "ux0:data/GAME.ZIP") == 0);
}

int main(void)
{
    test_mapping();
    test_repeat();
    test_stick();
    test_stick_acceleration();
    test_right_stick();
    test_change_direction();
    test_small_buffer();
    test_square_card_extract();

    if (s_failures != 0) {
        fprintf(stderr, "test_input: %d failure(s)\n", s_failures);
        return 1;
    }
    printf("test_input: OK\n");
    return 0;
}
