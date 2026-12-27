/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_SETTINGS_H
#define R5_VIDEO_SETTINGS_H
#include <stdint.h>
#include "video_menu.h"
/* Declarations, no hardware.
 * Part of --video-menu: what the user has chosen on R Mod's page in Canon's menu, one value for each setting.
 *
 * A value is a place in the list of the row, 0 for the first line (video_rows.c). The menu, on Canon's GUI task, writes what is chosen;
 * the worker reads the file and puts the values to work at its next tick. The tools show nothing while the menu is on the screen, so a
 * change is seen when it closes.
 * Who writes says so first and then looks at the other side: "moving" below, for the values of the file and for the buttons, and the page that is about
 * to open (video_page_busy()). If both say it at the same moment, the page wins. So two tasks never write a word at the same time, and no lock is needed.
 *
 * The file: a byte for each setting, its number + 1. 0 says "never chosen", and the start value counts. The place in the file is the number
 * below, so a number is never used for something else. New settings come at the end; an older file has 0 there. The first 20 bytes stand in one piece, the
 * others behind the words that came after those (VIDEO_WORD_ROWS). The number is the place in the list too, but for the types of the waveform: their list
 * can change, their numbers in the file never do (video_settings.c). A byte that this image does not know is kept, so that it is there again in an image
 * that does. */
enum video_setting {
    VIDEO_SET_SCOPE_REAR,      /* the diagram on the rear screen: on, off */
    VIDEO_SET_SCOPE_FINDER,    /* and in the viewfinder */
    VIDEO_SET_SCOPE_KIND,      /* waveform, vectorscope */
    VIDEO_SET_SCOPE_OPACITY,   /* how much of the picture the whole diagram hides (scopes_look.c) */
    VIDEO_SET_WAVEFORM_SIZE,   /* normal, twice as large, as large as the picture allows */
    VIDEO_SET_WAVEFORM_SIDE,   /* right, left */
    VIDEO_SET_WAVEFORM_TYPE,   /* one trace; the same with a spot; the trace of one line of the picture; red, green, blue side by side; Y, Pb, Pr side by side */
    VIDEO_SET_WAVEFORM_GAIN,   /* all levels, half of them, a quarter of them fill the height */
    VIDEO_SET_WAVEFORM_LEVEL,  /* from which level on, only with a gain */
    VIDEO_SET_WAVEFORM_SCALE,  /* the lines and numbers in it: on, off */
    VIDEO_SET_VECTOR_SIDE,     /* right, left */
    VIDEO_SET_VECTOR_GAIN,     /* the whole diagram, its middle twice, four times as large */
    VIDEO_SET_VECTOR_SCALE,    /* the circle, boxes and letters in it: on, off */
    VIDEO_SET_COLOUR_KEY,      /* the key to the colours of false color: on, off */
    VIDEO_SET_MARKERS,         /* the framing lines on both displays: on, off */
    VIDEO_SET_CANON_HISTOGRAM, /* Canon's own histogram: away while a diagram is there, always there (canon_histogram.h) */
    VIDEO_SET_TRACE_ATTACK,    /* how bright few points of the picture are in the diagram: as counted, brighter, brightest (scopes_trace.h) */
    VIDEO_SET_TRACE_PERSISTENCE, /* what was there before goes at once, soon, slowly */
    VIDEO_SET_VECTOR_TYPE,     /* the whole picture; the same with a spot */
    VIDEO_SET_VECTOR_SIZE,     /* as VIDEO_SET_WAVEFORM_SIZE; the two larger ones not with VIDEO_GAIN_FOUR */
    VIDEO_SETTINGS
};
#define VIDEO_ON 0u /* in each list with "On" and "Off" */
#define VIDEO_OFF 1u
#define VIDEO_KIND_VECTOR 1u
#define VIDEO_HISTOGRAM_HIDE 0u
enum { VIDEO_TYPE_LINE, VIDEO_TYPE_SPOT, VIDEO_TYPE_ONE_LINE, VIDEO_TYPE_RGB, VIDEO_TYPE_YPBPR };
#define VIDEO_VECTOR_SPOT 1u
#define VIDEO_GAIN_NONE 0u
#define VIDEO_GAIN_FOUR 2u
#define VIDEO_NORMAL 0u     /* of VIDEO_SET_WAVEFORM_SIZE and VIDEO_SET_VECTOR_SIZE */
#define VIDEO_FULLSCREEN 2u /* such a diagram has one place */
#define VIDEO_LEVELS_TWICE 5u  /* 0 to 50 %: with a higher first level and half of the levels Canon's function stops the camera */
#define VIDEO_SETTINGS_ROOM 64u  /* bytes, a multiple of 4 */
#define VIDEO_SETTINGS_FIRST 20u /* so many of them stand in the first piece of the file, for ever */

/* Two files with the same content, written one after the other: when the power goes while one is written, the other one is whole. An image without the
 * pages knows the first file only. So this one always has the values of now, and when it comes back without settings, such an image has written it since:
 * then its choice goes over the settings of the second file. Until both have them again, the second one is written last. */
#define VIDEO_FILES 2u
#define VIDEO_FILE_PATH_2 "B:/RMODTOO2.CFG"

struct video_settings_state {
    volatile uint8_t menu[VIDEO_SETTINGS_ROOM];   /* Canon's GUI task: chosen since the start, value + 1; 0: not touched */
    volatile uint32_t count;                      /* Canon's GUI task: how often something was chosen; written after the value */
    volatile uint8_t stored[VIDEO_SETTINGS_ROOM]; /* worker: from the file */
    volatile uint8_t used[VIDEO_SETTINGS_ROOM];   /* worker: at work now, value + 1; 0: not yet */
    uint32_t turn;                                /* worker: the number in the files, higher by 1 with each change that is written */
    volatile uint32_t moving;                     /* worker: 1 while it writes "stored". No page opens then (video_page.c) */
    uint32_t changes;                             /* worker: how often "used" has changed. Another number, and a diagram begins anew */
    volatile uint32_t line;                       /* Canon's GUI task: which line of the picture Select Line shows; VIDEO_LINE_CHOSEN */
    uint32_t line_stored, line_used;              /* worker: the word of the file; the line at work now, as a part of the height */
    volatile uint32_t read;                       /* worker: how often "stored" was written anew; written after the values */
};
extern struct video_settings_state video_settings_state;

/* The line for the type Select Line, as a part of the height (video_line.h). In the file it is a word of its own, 0 in an older one: the middle */
#define VIDEO_LINE_CHOSEN 0x10000u
uint32_t video_line(void);               /* what the menu shows */
void video_line_choose(uint32_t part);   /* Canon's GUI task */

uint32_t video_setting_most(uint32_t setting);   /* how many values it can have */
uint32_t video_setting_values(uint32_t setting); /* how many can be chosen now */
uint32_t video_setting_chosen(uint32_t setting); /* what the menu shows */
uint32_t video_setting_is(uint32_t setting, uint32_t value); /* 1: this value counts for the tools. 0 for each value until it is known */
uint32_t video_setting_used(uint32_t setting);   /* the value that counts for the tools, the start value until it is known */
void video_setting_choose(uint32_t setting, uint32_t value); /* Canon's GUI task */

/* Worker, called by video_settings_file.c */
void video_settings_use(void); /* the chosen values count from now on, and video_choice_state.choice is made from them */
#define VIDEO_WORD_PLACES (1u + VIDEO_SETTINGS_FIRST / 4u) /* how many settings, their first bytes; then a word that is 0 */
#define VIDEO_WORD_LINE (VIDEO_WORD_PLACES + 1u)
#define VIDEO_WORD_ROWS (VIDEO_WORD_LINE + 1u) /* the bytes of the settings from VIDEO_SETTINGS_FIRST on */
#define VIDEO_SETTINGS_WORDS (VIDEO_WORD_ROWS + (VIDEO_SETTINGS_ROOM - VIDEO_SETTINGS_FIRST) / 4u)
void video_settings_to_file(volatile uint32_t *words); /* VIDEO_SETTINGS_WORDS */
void video_settings_from_file(const uint32_t *words); /* the same words */
void video_settings_from_choice(uint32_t choice, uint32_t before); /* over them: the choice of an image without the menu, and the one it had found, or 0 */
#endif
