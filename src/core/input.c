/* SPDX-License-Identifier: GPL-3.0-only */

#include "core/input.h"

#include <string.h>

typedef struct {
    InputButton button;
    UiKey key;
    int direction;
} KeyMap;

static const KeyMap KEYS[] = {
    {INPUT_UP, UI_KEY_UP, 1},       {INPUT_DOWN, UI_KEY_DOWN, 1},
    {INPUT_LEFT, UI_KEY_LEFT, 1},   {INPUT_RIGHT, UI_KEY_RIGHT, 1},
    {INPUT_CROSS, UI_KEY_CROSS, 0}, {INPUT_CIRCLE, UI_KEY_CIRCLE, 0},
    {INPUT_SQUARE, UI_KEY_SQUARE, 0}, {INPUT_TRIANGLE, UI_KEY_TRIANGLE, 0},
    {INPUT_L1, UI_KEY_L1, 0},       {INPUT_R1, UI_KEY_R1, 0},
    {INPUT_START, UI_KEY_START, 0}, {INPUT_SELECT, UI_KEY_SELECT, 0},
};

#define KEY_COUNT (int)(sizeof(KEYS) / sizeof(KEYS[0]))

static uint32_t button_bit(UiKey key)
{
    for (int i = 0; i < KEY_COUNT; ++i) {
        if (KEYS[i].key == key)
            return INPUT_BIT(KEYS[i].button);
    }
    return 0;
}

const char *ui_key_name(UiKey key)
{
    switch (key) {
    case UI_KEY_UP:
        return "UP";
    case UI_KEY_DOWN:
        return "DOWN";
    case UI_KEY_LEFT:
        return "LEFT";
    case UI_KEY_RIGHT:
        return "RIGHT";
    case UI_KEY_CROSS:
        return "CROSS";
    case UI_KEY_CIRCLE:
        return "CIRCLE";
    case UI_KEY_SQUARE:
        return "SQUARE";
    case UI_KEY_TRIANGLE:
        return "TRIANGLE";
    case UI_KEY_L1:
        return "L1";
    case UI_KEY_R1:
        return "R1";
    case UI_KEY_START:
        return "START";
    case UI_KEY_SELECT:
        return "SELECT";
    case UI_KEY_NONE:
    default:
        return "NONE";
    }
}

void input_repeat_init(InputRepeat *repeat)
{
    if (repeat == NULL)
        return;
    memset(repeat, 0, sizeof(*repeat));
    repeat->held = UI_KEY_NONE;
}

static int push(UiInputEvent *out, int max, int *count, UiInputKind kind,
                UiKey key, int repeat, int stick_x, int stick_y)
{
    if (*count >= max)
        return 0;
    UiInputEvent *event = &out[*count];
    event->kind = kind;
    event->key = key;
    event->repeat = repeat;
    event->stick_x = stick_x;
    event->stick_y = stick_y;
    (*count)++;
    return 1;
}

static int stick_abs(int value)
{
    return value < 0 ? -value : value;
}

/* KTD8: each axis takes the larger deflection of the two sticks; the left
 * stick wins a tie. */
static int stick_choose(int left, int right)
{
    return stick_abs(left) >= stick_abs(right) ? left : right;
}

/* Map the raw stick to a signed row step: one at the deadzone edge, five at
 * full deflection, linearly in between (R23, KTD5). */
static int stick_step(int raw)
{
    int magnitude = raw < 0 ? -raw : raw;
    if (magnitude < INPUT_STICK_DEADZONE)
        return 0;

    int step = INPUT_STICK_STEP_MIN +
               (magnitude - INPUT_STICK_DEADZONE) *
                   (INPUT_STICK_STEP_MAX - INPUT_STICK_STEP_MIN) /
                   (INPUT_STICK_FULL - INPUT_STICK_DEADZONE);
    if (step < INPUT_STICK_STEP_MIN)
        step = INPUT_STICK_STEP_MIN;
    if (step > INPUT_STICK_STEP_MAX)
        step = INPUT_STICK_STEP_MAX;
    return raw < 0 ? -step : step;
}

int input_repeat_poll(InputRepeat *repeat, const InputState *state,
                      uint64_t now_ms, UiInputEvent *out, int max)
{
    if (repeat == NULL || state == NULL || out == NULL || max <= 0)
        return 0;

    int count = 0;
    int pressed_direction = 0;

    for (int i = 0; i < KEY_COUNT; ++i) {
        uint32_t bit = INPUT_BIT(KEYS[i].button);
        if ((state->pressed & bit) == 0)
            continue;

        push(out, max, &count, UI_INPUT_KEY, KEYS[i].key, 0, 0, 0);
        if (KEYS[i].direction) {
            repeat->held = KEYS[i].key;
            repeat->next_repeat_ms = now_ms + INPUT_REPEAT_DELAY_MS;
            pressed_direction = 1;
        }
    }

    if (repeat->held != UI_KEY_NONE && !pressed_direction) {
        uint32_t bit = button_bit(repeat->held);
        if (bit != 0 && (state->held & bit) == 0) {
            repeat->held = UI_KEY_NONE;
        } else if (bit != 0 && now_ms >= repeat->next_repeat_ms) {
            push(out, max, &count, UI_INPUT_KEY, repeat->held, 1, 0, 0);
            repeat->next_repeat_ms = now_ms + INPUT_REPEAT_MS;
        }
    }

    int stick_x = stick_step(stick_choose(state->stick_x, state->right_stick_x));
    int stick_y = stick_step(stick_choose(state->stick_y, state->right_stick_y));

    if ((stick_x != 0 || stick_y != 0) && now_ms >= repeat->next_stick_ms) {
        if (!repeat->stick_held) {
            repeat->stick_held = 1;
            repeat->stick_start_ms = now_ms;
        }
        push(out, max, &count, UI_INPUT_STICK, UI_KEY_NONE, 0, stick_x,
             stick_y);
        uint64_t interval =
            now_ms - repeat->stick_start_ms >= INPUT_STICK_ACCEL_MS
                ? INPUT_STICK_FAST_MS
                : INPUT_STICK_REPEAT_MS;
        repeat->next_stick_ms = now_ms + interval;
    } else if (stick_x == 0 && stick_y == 0) {
        repeat->next_stick_ms = 0;
        repeat->stick_held = 0;
        repeat->stick_start_ms = 0;
    }

    return count;
}
