/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SCOPES_H
#define R5_SCOPES_H
#include <stdint.h>
#include "scopes_canon.h"
#include "video_tools.h"
/* Declarations. The hardware is behind waveform_driver.h, the files here decide and calculate.
 * Opt-in --scopes: a diagram over the live picture on the rear screen, and with --video-menu also in the viewfinder. In movie mode, also
 * while recording. Never in a movie, not on HDMI. One of these, chosen in Canon's menu (video_menu.h):
 *   waveform     how bright each part of the picture is: left to right as in the picture, dark below, bright above
 *   parade       the same for red, green and blue, side by side
 *   vectorscope  which colours the picture has, and how strong they are: gray is in the middle
 *
 * The camera's hardware does the work. The EOS R5 has the waveform unit of Canon's cinema cameras, but no menu for it. The unit
 * looks at every point of the live picture, counts, and writes the diagram, the "map", into memory. A layer of the display shows
 * the map. R Mod reads no point of the picture; the processor only adds the lines and letters by which the diagram is read.
 *
 * The files. What works on the hardware ends in _driver, nothing else touches it:
 *   waveform_open_driver.c, memory_right_driver.c, waveform_driver.c, waveform_layer_driver.c   see waveform_driver.h
 *   scopes_plan.c   which words the unit and the layer get for this diagram. Numbers only.
 *   scopes_lines.c  the lines, numbers, boxes and letters in a finished map, below the trace.
 *   scopes_view.c   may the unit be open now, and is the plain live picture on a display that shows the diagram?
 *   scopes_look.c   only with --video-menu: size, place, opacity, signals, spot and range of levels as chosen there, for both displays
 *   scopes_marks.c  only with --video-menu: the frame in the live picture around the spot
 *   scopes.c        from the open unit to the diagram on the screen, and back after a fault. The worker calls it every 20 ms.
 * And for the choice: video_menu.c, video_choice.c; or with --video-menu a page in the menu, video_page.h.
 *
 * On the screen: the diagram is away in Canon's menu, in playback, in Quick Control, while the picture is magnified, and on the
 * INFO page without displays. So Canon's INFO button takes it away and brings it back, in Canon's order of the pages.
 *
 * Not in photo mode, and in 8K MP4 and in 4K at 100p and 120p only with --scopes-fast-modes (single_pass_diagram.h); waveform_driver.h says why.
 *
 * Changed in the camera: three places in Canon's program as the processor sees it (scopes-hooks.json), one word of Canon's
 * parameters of the live view, the unit, its layer. After power off all is as before; only the choice stays, in a file on the card. */
/* The numbers stand in the file with the choice, so they stay as they are. 0: off */
#define SCOPES_WAVEFORM 1u
#define SCOPES_PARADE 2u
#define SCOPES_VECTORSCOPE 3u

/* ---- the right to write (memory_right_driver.c) and the opening (waveform_open_driver.c) ---- */
/* The question of the hook in Canon's display task: may the unit be opened? r0, r4 and r5 of the replaced code. 1 or 0. */
uint32_t scopes_may_open(uint32_t parameters, uint32_t zero, uint32_t one);
/* 1: a diagram is chosen, or not known yet whether */
uint32_t scopes_chosen(void);
/* From memory_right_hook.S: the address of the list for memory window 2 that Canon loads now, for this configuration of its lists. "list" is the
 * one that Canon has chosen. */
uint32_t scopes_list_of_window_2(uint32_t configuration, uint32_t list);

struct scopes_opening {
    volatile uint32_t wanted;         /* the worker allows it */
    volatile uint32_t asked;          /* openings of the live view in all, with the unit or without: each one has this as its number */
    volatile uint32_t given;          /* the number of the last one with the unit, 0: none yet; written after "parameters" */
    volatile uint32_t refused, value; /* why the last one had no unit: number of the word + 1, and what it held; 0: it had */
    volatile uint32_t parameters;     /* Canon's parameters of the last opening with the unit */
    volatile uint32_t answered;       /* as "asked", but written last: while the two differ, the hook is at work */
};
extern struct scopes_opening scopes_opening;

/* ---- the words for the hardware (scopes_plan.c) ---- */
struct scopes_plan {
    uint32_t area[8];    /* the unit: size of the picture, kind of diagram, cells of a line of the map */
    uint32_t colour[25]; /* the layer: display, then six colours */
    uint32_t layer[14];  /* the layer: display, address of the map in [2] and [3], what is shown where and how large */
#ifdef R5_VIDEO_MENU
    uint32_t levels[2];  /* the unit: 0 all levels, 1 half, 2 a quarter of them fill the height; from how many percent on */
    uint32_t opacity;    /* the layer: how much of the picture it hides, 255 is all */
    uint32_t spot;       /* the unit: SCOPES_SPOT_ON, a part of the picture is counted a second time, in a colour of its own; 0: no part */
    uint32_t edges[4];   /* that part, in points of the picture that the unit gets: first and last column, first and last line */
    uint32_t line;       /* the unit: the only line that is counted when area[6] is SCOPES_ONE_LINE, else 0 */
#endif
};
#ifdef R5_VIDEO_MENU
/* Canon's numbers of two kinds of diagrams, in area[6] */
#define SCOPES_ONE_LINE 1u
#define SCOPES_YPBPR 2u
/* The spot: a square in the middle of the live picture. In the 2048 x 1080 points that most movies have there; with 4096 x 2160 all is twice as much */
#define SCOPES_SPOT_ON 0x100u
#define SCOPES_SPOT_COLUMNS 2048u
#define SCOPES_SPOT_LINES 1080u
#define SCOPES_SPOT_LEFT 916u
#define SCOPES_SPOT_RIGHT 1132u
#define SCOPES_SPOT_TOP 432u
#define SCOPES_SPOT_BOTTOM 648u
#endif
/* What a cell of the map holds. The unit counts up to 254; 255 is no count but a second colour of the layer. The lines and letters have it, or the
 * trace of the spot. Then the lines are a count, so they have the colour of the trace, and are weaker than most of it. */
#define SCOPES_CELL_SECOND 255u
#define SCOPES_CELL_WEAK 0x60u
#ifdef R5_VIDEO_MENU
#define SCOPES_CELL_LINE(plan) ((plan)->spot ? SCOPES_CELL_WEAK : SCOPES_CELL_SECOND)
#else
#define SCOPES_CELL_LINE(plan) SCOPES_CELL_SECOND
#endif
#define SCOPES_LAYER_LOW 2u
#define SCOPES_LAYER_HIGH 3u
#define SCOPES_OPACITY 204u             /* of 255: the picture behind the diagram stays visible */
extern const uint32_t scopes_matrix[13]; /* from the colours of the picture to red, green and blue */
/* For SCOPES_WAVEFORM ... SCOPES_VECTORSCOPE. 1; 0: the unit cannot take a picture of this size, and the plan is as it was */
uint32_t scopes_plan_make(uint32_t scope, uint32_t width, uint32_t height, struct scopes_plan *plan);
#ifdef R5_VIDEO_MENU
/* After scopes_plan_make(): what was chosen in the menu for this diagram. "finder" 1: for the viewfinder (scopes_look.c) */
void scopes_look(struct scopes_plan *plan, uint32_t scope, uint32_t finder);
void scopes_look_size(const struct scopes_plan *plan, uint32_t size[2]);  /* width and height on the display, in its points */
void scopes_look_place(struct scopes_plan *plan, uint32_t scope);         /* only its place, layer[8] and [9] */
uint32_t scopes_look_signal(uint32_t signal); /* for the lines: SCOPES_SIGNAL_PQ_NITS when the picture is HDR PQ and its scale was chosen so */
#ifdef R5_QUICK_ROW
uint32_t scopes_look_free(const struct scopes_plan *plan, int32_t x, int32_t y); /* the place (video_settings.h) for a middle at x, y that stays in the picture */
#endif
#endif

/* ---- the lines (scopes_lines.c) ---- */
enum scopes_signal { /* which numbers stand for black, white and the colours in the live picture */
    SCOPES_SIGNAL_NORMAL, /* BT.709, 0 to 1023 */
    SCOPES_SIGNAL_LOG,    /* Canon Log, Canon Log 3: BT.2020, 64 to 940 */
    SCOPES_SIGNAL_PQ,     /* HDR PQ: BT.2020, 0 to 1023 */
    SCOPES_SIGNAL_PQ_NITS /* the same, and the lines of a waveform stand at brightnesses instead of percents: scopes_look_signal() */
};
/* Draws them into a map that the unit has finished and that is not on the screen yet */
void scopes_lines_draw(const struct scopes_plan *plan, uint32_t scope, uint32_t signal, volatile uint32_t *map);
#ifdef R5_VIDEO_MENU
/* For a waveform or parade: a line with the name Z1 or Z2 at each of these percents of the picture signal, 0: no line. "scale" 1: the lines above too, each
 * clear of the names and numbers of the other */
void scopes_lines_zebra(const struct scopes_plan *plan, uint32_t signal, const uint32_t percent[2], uint32_t scale, volatile uint32_t *map);
#endif

/* ---- what the camera shows (scopes_view.c) ---- */
uint32_t scopes_signal(void); /* enum scopes_signal of the picture on the display in use */
#define SCOPES_MAY_OPEN 1u /* a movie mode, no error, no display on a cable, not hot, room in the recording buffer */
#define SCOPES_VISIBLE 2u  /* and the plain live picture is on a display that shows the diagram */
#ifdef R5_VIDEO_MENU
void scopes_zebra(uint32_t percent[2]); /* the levels of Canon's Zebra 1 and 2, 0: not chosen in Canon's menu, or not known */
#define SCOPES_ON_FINDER 4u /* with SCOPES_VISIBLE: it is in the viewfinder instead, and the diagram was chosen for there */
#endif
uint32_t scopes_view(void);
#ifdef R5_QUICK_ROW
uint32_t scopes_clean_page(void); /* 1: INFO shows the page without displays on the rear screen, where nothing of ours belongs */
#endif
/* Why no diagram can be shown, for the name of the entry in Canon's menu (video_menu.c) */
enum scopes_hindrance {
    SCOPES_NOTHING,
    SCOPES_PHOTOS, /* no movie mode */
    SCOPES_CABLE,  /* a display on HDMI */
    SCOPES_HOT,    /* the camera warns of heat */
    SCOPES_WIDE,   /* 8K MP4, 4K at 100p or 120p */
    SCOPES_FAULTY, /* a fault, or an opening that was refused; the row in Canon's log says which */
#ifdef R5_SINGLE_PASS
    SCOPES_HELD, /* 8K MP4, 4K at 100p or 120p: a memory reader of the camera has not answered for three seconds, so no count can begin */
#endif
    SCOPES_HINDRANCES
};
/* 1: this pointer of Canon's can be followed for so many bytes. It is 0 until Canon has made the object. */
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes);

/* ---- the way to the diagram (scopes.c) ---- */
enum scopes_step_state {
    SCOPES_CLOSED,   /* Canon has not opened the unit */
    SCOPES_SETTLING, /* open; Canon's own first setting has to pass */
    SCOPES_LEAVING,  /* Canon does not wait for it any more; two pictures have to pass */
    SCOPES_READY,    /* ours, counts nothing */
    SCOPES_COUNTING,
    SCOPES_STOPPING, /* no address any more; the picture at work ends */
    SCOPES_LOST      /* a fault, "why" says which; after a pause again from SCOPES_SETTLING on */
};
enum scopes_why {
    SCOPES_FINE, SCOPES_NO_SETTING, SCOPES_JOINED_AGAIN, SCOPES_NO_PICTURES, SCOPES_NO_RIGHT, SCOPES_NO_MAP, SCOPES_SIZE,
    SCOPES_OTHER_PARAMETERS, SCOPES_NO_LAYER
};
/* One row in Canon's log at each change, once a second at most. It says why there is no diagram. A reason that is over within that
 * second is written all the same, and after it what is true then:
 *   R5SC S=state W=why R=refused V=value A=asked G=given     the first two of scopes_state, the others of scopes_opening */
#ifdef R5_SINGLE_PASS
/* In an image with the diagrams in 8K, S is a hexadecimal number: its lowest byte is that state, the byte above it the result of the last count (enum
 * pass_result), and from bit 16 on stands what that count still has open (PASS_OPEN_... of single_pass_machine.h) */
#endif
#define SCOPES_LOG_WORDS 8u
struct scopes_state {
    uint32_t state, why;
    uint32_t since, wait;       /* ticks in this state; the picture or the end that it waits for */
    uint32_t place, pictures;   /* Canon's place in its ring of pictures at the last look; how often it has changed */
    volatile uint32_t done;     /* maps that the unit has finished, counted in Canon's interrupt */
    uint32_t seen, quiet;       /* "done" at the last look; ticks without a new one */
    uint32_t writing, finishing; /* the map that gets the next pictures; the one whose last picture runs, SCOPES_MAPS: none */
    uint32_t maps;              /* finished since the unit began to count */
    uint32_t shown;             /* 1: a map of ours is on the screen */
#ifdef R5_VIDEO_MENU
    uint32_t expected;          /* 1: a diagram belongs over the picture now, and the unit is open or was closed for less than a second */
    uint32_t last[2];           /* the map that was shown last on the rear screen, and in the viewfinder */
    uint32_t display;           /* the display in use, read once for each tick (scopes_view.c) */
    uint32_t hidden[2];         /* 1: the layer is off by our order, on the rear screen and in the viewfinder */
#else
    uint32_t last;              /* the map that was shown last */
    uint32_t hidden;            /* 1: the layer is off by our order */
#endif
    uint32_t opening;           /* scopes_opening.given of this opening */
    uint32_t to_stop;           /* 1: the unit still has to stop, because the worker was not on its core (waveform_driver.c) */
    uint32_t away;              /* 1: the worker did not get back to core 0 */
    uint32_t elsewhere;         /* how often that was so, at any call for the unit */
    uint32_t longest;           /* the longest time without interrupts for one call, in microseconds */
    uint32_t left;              /* 1: Canon does not wait for the unit any more, by our write in this opening */
    uint32_t tries;             /* faults in a row */
    uint32_t scope;             /* the diagram that is counted: SCOPES_WAVEFORM ... */
    uint32_t width, height;     /* of the picture that is counted */
    uint32_t clip_stop;         /* 1: the recording buffer was nearly full; away until this clip ends (scopes_view.c) */
    uint32_t closed;            /* ticks with a live picture that should have the diagram, while the unit was closed */
    uint32_t trouble;           /* SCOPES_WIDE or SCOPES_FAULTY, from the last live view until a diagram is shown again */
    volatile uint32_t hindered; /* enum scopes_hindrance: that, or what the camera is set to now */
    uint32_t log_wait;          /* ticks until the next row may be written */
    uint32_t row_waits;         /* 1: "row" is still to be written */
    uint32_t row[SCOPES_LOG_WORDS], seen_row[SCOPES_LOG_WORDS]; /* the next row, or the last one; the words at the last tick */
    struct scopes_plan plan;
};
extern struct scopes_state scopes_state;
#endif
