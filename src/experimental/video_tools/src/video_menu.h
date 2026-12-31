/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_MENU_H
#define R5_VIDEO_MENU_H
#include <stdint.h>
#include "video_file_canon.h"
#include "video_menu_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Part of --scopes: which diagram is shown, and in an image with framing lines whether they are, is chosen in the camera. Two
 * entries at the end of Canon's Setup menu get another name and another work. SET goes to the next choice, and the name follows:
 *
 *     Manual/software URL          Scope: Waveform -> Scope: RGB parade -> Scope: Vectorscope -> Scope: Off -> ...
 *     Certification Logo Display   Markers: On -> Markers: Off -> ...      only in an image with framing lines
 *
 * When the camera cannot show the diagram, the name says why behind the choice: "Waveform: movie mode only".
 *
 * Canon's own pages behind the two entries, a web address and the logos, cannot be opened while this image runs. The names are
 * English in every language of the menu. Canon shows the first entry in every mode, the second not in the fully automatic ones.
 *
 *   video_menu_hook.S   two hooks: Canon asks for a text of its menu, and Canon asks what an entry starts
 *   video_menu.c        the names, and what SET does; on Canon's task of the menu
 *   video_choice.c      the choice, and its file on the card with a copy; on the worker
 *   video_file.inc      reading and writing such a file
 *
 * An image with --video-menu has R Mod's own page in the menu instead (video_page.h), and these two entries are Canon's again.
 *
 * No table of Canon's menu is changed, and nothing of Canon's settings. */

/* ---- the choice (video_choice.c) ---- */
/* One word, so that the menu writes and the worker reads it whole: SCOPES_WAVEFORM ... SCOPES_VECTORSCOPE or 0 for off, and: */
#define VIDEO_SCOPE 3u
#define VIDEO_MARKERS 0x10u /* the framing lines are on */
#define VIDEO_CHOSEN 0x100u /* in each valid word, so 0 says: not known yet */
#define VIDEO_STORED (VIDEO_CHOSEN | VIDEO_MARKERS | VIDEO_SCOPE) /* what the file holds */
/* SET has changed this one since the start. Before the file was read, that says what is left to it: SET on one entry must not lose the
 * stored choice of the other. */
#define VIDEO_SCOPE_SET 0x200u
#define VIDEO_MARKERS_SET 0x400u
#define VIDEO_DEFAULT (VIDEO_CHOSEN | VIDEO_MARKERS | 1u) /* waveform, lines on */

#define VIDEO_FILE_PATH "B:/RMODTOOL.CFG"
#define VIDEO_COPY_PATH "B:/RMODCOPY.CFG" /* the same choice once more, for a power off while the first file is written (video_choice.c) */
#define VIDEO_FILE_DRIVE "B:/"
#define VIDEO_FILE_BYTES 512u
#define VIDEO_FILE_MAGIC UINT32_C(0x54564d52) /* "RMVT" */
#define VIDEO_FILE_VERSION 1u
/* Ticks of the worker, 20 ms each */
#define VIDEO_FIRST_LOOK 50u    /* 1 s: from then on the card is looked for */
#define VIDEO_LOOK_EVERY 8u
#define VIDEO_NO_LONGER 250u    /* 5 s: without a file until then the default counts, */
#define VIDEO_LATE_EVERY 50u    /* and a card that is still not ready is looked for once a second */
#define VIDEO_SECOND_LOOK 200u  /* 4 s after a first look that found no file */
#define VIDEO_LOOKS 30u         /* a file that is there and cannot be read is tried so often, once a second; then it counts as none. For two files: video_settings_file.c */
#define VIDEO_QUIET 100u        /* 2 s without another change, then the file is written, also while the menu is still open */
#define VIDEO_CLOSED 10u        /* 0.2 s after the menu has closed it is written: when REC has closed it, the clip runs by then and goes first */
#define VIDEO_AGAIN 3000u       /* a minute after a write that failed; then 2, 4, 8 and for ever 16 minutes */
#define VIDEO_AGAIN_DOUBLED 4u

enum video_loaded { VIDEO_LOOKING, VIDEO_FILE_READ, VIDEO_NO_FILE }; /* NO_FILE: before the first write it is looked for once more */
struct video_choice_state {
    volatile uint32_t choice;     /* 0 until the file was read or SET was pressed; SET and the first reading write it */
    volatile uint32_t ticks;      /* since the start, up to VIDEO_NO_LONGER */
    uint32_t looked, loaded;      /* worker only, as the next ones: looks without a good file, up to VIDEO_LOOKS; enum video_loaded */
    uint32_t saved, seen;         /* what the file holds, 0: not known; the choice at the last tick */
    uint32_t pause;               /* ticks until the next look, or until the choice may be written */
    uint32_t failed;              /* writes in a row that failed */
    uint32_t fresh;               /* 1: a change that no write was tried for yet */
    uint32_t named_scope, named_markers; /* menu only: the choice that the entry's name shows, + 1; 0: it has not been asked for */
};
extern struct video_choice_state video_choice_state;

/* What counts now. 0: not known yet, for a second after the start as a rule; then neither diagram nor lines are shown. */
uint32_t video_choice(void);

/* ---- the two entries (video_menu.c) ---- */
#define VIDEO_MENU_ROWS 7u /* a page of Canon's menu has no more */
#define VIDEO_NOT_STARTED 0x19u /* Canon's answer of an entry that opens no page */

/* From video_menu_hook.S. The name for one of the two texts, or 0: the text is Canon's. */
const char *video_menu_text(uint32_t text);
/* 1 and Canon's record of five words for one of the two entries, or 0: the entry is Canon's. */
uint32_t video_menu_record(uint32_t entry, uint32_t *record);
/* Canon calls them through that record when SET is pressed */
uint32_t video_menu_next_scope(void);
uint32_t video_menu_next_markers(void);
#endif
