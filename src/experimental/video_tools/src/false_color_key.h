/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_FALSE_COLOR_KEY_H
#define R5_FALSE_COLOR_KEY_H
#include "false_color.h"
#include "live_dialog.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Opt-in --false-color-key: a small key to the colours of --false-color, at the upper left of the live picture. Six fields from dark to
 * bright, each in its colour and with a word: Black, Low, 18%, +1, High, Clip. It is there exactly while the colours are, on the same
 * display, and as they never in a movie.
 *
 * Canon's window system draws it (live_dialog.h). Its table of 512 colours has no purple and no pink, so R Mod puts its six colours into six
 * places that Canon does not use. Each of them holds the same magenta in every colour table of the ROM, and is only written when it does.
 *
 * Changed in Canon's memory: these six words, besides those of live_dialog.h. Canon writes the whole table again when one of its screens with
 * other colours closes; then the six go in again at the next tick. */
#define FALSE_COLOR_KEY_BYTES (LIVE_DIALOG_HEAD_BYTES + FALSE_RANGES * (LIVE_FIELD_BYTES + LIVE_WORD_BYTES))

struct false_color_key_state {
    struct live_dialog live;
    uint32_t resource[FALSE_COLOR_KEY_BYTES / 4u]; /* the dialog for Canon */
};
extern struct false_color_key_state false_color_key_state;
#endif
