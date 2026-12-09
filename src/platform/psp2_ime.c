/* SPDX-License-Identifier: GPL-3.0-only */

#include "platform/psp2_ime.h"

#include <string.h>

#include <psp2/apputil.h>
#include <psp2/common_dialog.h>
#include <psp2/ime_dialog.h>
#include <psp2/libime.h>

#include "core/imeconv.h"

/*
 * The one adapter that opens the system text entry. The dialog is polled once
 * per frame so the UI keeps drawing; the result is UTF-8 or cancellation. A
 * password is never logged: the text lives in the static buffer below and in
 * the caller's ImeResponse, and nowhere else.
 */

#define PSP2_IME_TITLE_CAP (SCE_IME_DIALOG_MAX_TITLE_LENGTH + 1)
#define PSP2_IME_INITIAL_CAP (SCE_IME_DIALOG_MAX_TEXT_LENGTH + 1)
#define PSP2_IME_INPUT_CAP (SCE_IME_DIALOG_MAX_TEXT_LENGTH + 1)

static SceWChar16 s_title[PSP2_IME_TITLE_CAP];
static SceWChar16 s_initial[PSP2_IME_INITIAL_CAP];
static SceWChar16 s_input[PSP2_IME_INPUT_CAP];
static int s_active;
static int s_apputil_state; /* 0 = untried, 1 = ready, -1 = failed */
static int s_config_state;  /* 0 = untried, 1 = ready, -1 = failed */
static int s_last_error;
static int s_none_polls;
static TextInputPort s_port;

static int ime_ensure_apputil(void)
{
    if (s_apputil_state != 0)
        return s_apputil_state > 0;

    /* The SDK's IME sample initializes apputil before it sets the common-dialog
     * config. Without this, sceCommonDialogSetConfigParam can reject the call
     * and the IME never opens. This is the order the shipped sample proves. */
    SceAppUtilInitParam init;
    SceAppUtilBootParam boot;
    memset(&init, 0, sizeof(init));
    memset(&boot, 0, sizeof(boot));

    int rc = sceAppUtilInit(&init, &boot);
    if (rc < 0) {
        s_apputil_state = -1;
        s_last_error = rc;
        return 0;
    }

    s_apputil_state = 1;
    return 1;
}

static int ime_ensure_config(void)
{
    if (s_config_state != 0)
        return s_config_state > 0;
    if (!ime_ensure_apputil())
        return 0;

    /* sceCommonDialogConfigParamInit leaves language and enterButtonAssign at
     * MAX_VALUE; the dialog rejects a concrete request when those sentinels
     * reach it. Set the two values the console actually accepts. */
    SceCommonDialogConfigParam config;
    sceCommonDialogConfigParamInit(&config);
    config.language = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
    config.enterButtonAssign = SCE_SYSTEM_PARAM_ENTER_BUTTON_CROSS;

    int rc = sceCommonDialogSetConfigParam(&config);
    if (rc < 0) {
        s_config_state = -1;
        s_last_error = rc;
        return 0;
    }

    s_config_state = 1;
    return 1;
}

static ImeBeginResult ime_begin(void *ctx, const ImeRequest *request)
{
    (void)ctx;
    if (request == NULL)
        return IME_BEGIN_ERROR;
    if (s_active)
        return IME_BEGIN_ERROR;

    s_none_polls = 0;
    if (!ime_ensure_config())
        return IME_BEGIN_UNAVAILABLE;
    s_last_error = 0;

    imeconv_utf8_to_utf16(request->title != NULL ? request->title : "",
                          (uint16_t *)s_title, PSP2_IME_TITLE_CAP);
    memset(s_initial, 0, sizeof(s_initial));
    imeconv_utf8_to_utf16(request->initial != NULL ? request->initial : "",
                          (uint16_t *)s_initial, PSP2_IME_INITIAL_CAP);
    memset(s_input, 0, sizeof(s_input));

    /* Clamp to both the request and the dialog's hard limit. A zero request is
     * passed through; the platform decides whether that dialog is valid. */
    SceUInt32 max = SCE_IME_DIALOG_MAX_TEXT_LENGTH;
    if (request->max_length < (size_t)SCE_IME_DIALOG_MAX_TEXT_LENGTH)
        max = (SceUInt32)request->max_length;

    SceImeDialogParam param;
    sceImeDialogParamInit(&param);
    /* The shipped SDK sample sets one forced language. Leaving the mask at zero
     * makes sceImeDialogInit reject the request as an invalid language. */
    param.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH;
    param.languagesForced = SCE_TRUE;
    param.type = SCE_IME_TYPE_DEFAULT;
    param.dialogMode = SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL;
    param.textBoxMode = request->password
                            ? SCE_IME_DIALOG_TEXTBOX_MODE_PASSWORD
                            : SCE_IME_DIALOG_TEXTBOX_MODE_DEFAULT;
    /* KTD5/R7: the editor asks for multiline so one edit can add lines. */
    /* [C] SCE_IME_OPTION_MULTILINE and a 2,048-unit result are unverified on
     * hardware: the dialog may reject the option or return a shorter line.
     * M80 is the console check. */
    param.option = request->multiline ? SCE_IME_OPTION_MULTILINE : 0;
    param.title = s_title;
    param.initialText = s_initial;
    param.maxTextLength = max;
    param.inputTextBuffer = s_input;

    /* [C] Password masking through TEXTBOX_MODE_PASSWORD is unverified on
     * hardware. The typed text is never logged and never leaves this adapter
     * except through poll()'s ImeResponse. */
    int rc = sceImeDialogInit(&param);
    if (rc < 0) {
        s_last_error = rc;
        memset(s_input, 0, sizeof(s_input));
        return IME_BEGIN_UNAVAILABLE;
    }

    s_active = 1;
    return IME_BEGIN_RUNNING;
}

static void ime_close_dialog(void)
{
    /* Both calls have no error channel in this contract. Abort is issued first
     * so Term never waits on a dialog that is still running; a call that fails
     * because nothing is open is harmless. */
    int aborted = sceImeDialogAbort();
    int terminated = sceImeDialogTerm();
    (void)aborted;
    (void)terminated;
}

static ImePollResult ime_poll(void *ctx, ImeResponse *out)
{
    (void)ctx;
    if (!s_active || out == NULL)
        return IME_POLL_ERROR;

    out->len = 0;
    out->truncated = 0;

    SceCommonDialogStatus status = sceImeDialogGetStatus();
    if (status == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        s_none_polls = 0;
        return IME_POLL_RUNNING;
    }

    if (status == SCE_COMMON_DIALOG_STATUS_NONE) {
        /* The dialog can report NONE for a frame or two after init; the common
         * dialog update in the draw path is what moves it to RUNNING. Treat a
         * short NONE window as still starting, not as a failure. The cap keeps
         * a dialog that never starts from holding the app forever. */
        if (++s_none_polls < 120)
            return IME_POLL_RUNNING;

        s_last_error = SCE_COMMON_DIALOG_ERROR_NOT_RUNNING;
        s_active = 0;
        ime_close_dialog();
        memset(s_input, 0, sizeof(s_input));
        return IME_POLL_ERROR;
    }

    s_none_polls = 0;
    if (status != SCE_COMMON_DIALOG_STATUS_FINISHED) {
        s_last_error = SCE_COMMON_DIALOG_ERROR_UNEXPECTED_FATAL;
        s_active = 0;
        ime_close_dialog();
        memset(s_input, 0, sizeof(s_input));
        return IME_POLL_ERROR;
    }

    SceImeDialogResult result;
    memset(&result, 0, sizeof(result));

    int got_result = sceImeDialogGetResult(&result);
    int terminated = sceImeDialogTerm();

    if (got_result < 0 || terminated < 0) {
        /* Keep the active flag only when Term failed: the dialog may still be
         * open, and end() can retry the abort/term pair. A closed dialog is
         * never reported as active. */
        s_last_error = got_result < 0 ? got_result : terminated;
        s_active = terminated < 0 ? 1 : 0;
        memset(s_input, 0, sizeof(s_input));
        return IME_POLL_ERROR;
    }

    s_active = 0;

    if (result.result == SCE_COMMON_DIALOG_RESULT_OK) {
        out->len = imeconv_utf16_to_utf8((const uint16_t *)s_input, out->text,
                                         sizeof(out->text), &out->truncated);
        memset(s_input, 0, sizeof(s_input));
        return IME_POLL_DONE;
    }

    memset(s_input, 0, sizeof(s_input));

    if (result.result == SCE_COMMON_DIALOG_RESULT_USER_CANCELED ||
        result.result == SCE_COMMON_DIALOG_RESULT_ABORTED)
        return IME_POLL_CANCELLED;

    return IME_POLL_ERROR;
}

static void ime_end(void *ctx)
{
    (void)ctx;

    if (s_active)
        ime_close_dialog();

    s_active = 0;
    s_none_polls = 0;
    /* The input and initial buffers may hold a password; leave no copy behind. */
    memset(s_input, 0, sizeof(s_input));
    memset(s_initial, 0, sizeof(s_initial));
}

static int ime_last_error(void *ctx)
{
    (void)ctx;
    return s_last_error;
}

TextInputPort *psp2_ime_port(void)
{
    s_port.ctx = NULL;
    s_port.begin = ime_begin;
    s_port.poll = ime_poll;
    s_port.end = ime_end;
    s_port.last_error = ime_last_error;
    return &s_port;
}
