/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_CAMERA_H
#define R5_CALM_EDGES_CAMERA_H
#include <stdint.h>
#include "../inc/calm_edges_canon.h"
#include "../inc/calm_edges_entry.h"
#include "calm_edges.h"
/* Opt-in --calm-edges: calmer edges when the camera turns with a wide lens. ../docs/calm-edges.md says what it does and what it costs.
 *
 * With Canon's [Digital IS] on Enhanced, Canon bends each movie picture (perspective) to hold its edges still. Its angle for that leaks away in
 * a turn, and the edges wobble. Calm Edges is a choice of its own beside Off, On and Enhanced. While it is chosen, R Mod works the two numbers of
 * that bending out by itself, from the same sensor, and puts them in the place of Canon's. No order goes to lens, sensor unit or stabilizer.
 *
 *   calm_edges.c, _angle.c, _limit.c  the calculation, pure arithmetic
 *   calm_edges_hook.c                 for each picture, on Canon's task EIS: reads, calculates, writes the two words
 *   calm_edges_worker.c               every 20 ms: lens, movie mode and setting; what stands on the screen
 *   calm_edges_screen.c               the line over the live picture
 *   calm_edges_log.c                  --calm-edges log only: a text file of each clip, and the clips take turns
 *   calm_edges_choice.h               and its seven files: the choice in Canon's menu, quick control, overview page and dial functions, its symbol, and the
 *                                     file that keeps it
 *
 * R5_CALM_EDGES is 1 (on) or 2 (log). With 1 there is no memory for pictures and no code for files, and the clips never take turns. */
#if !defined(R5_CALM_EDGES) || (R5_CALM_EDGES != 1 && R5_CALM_EDGES != 2)
#error "R5_CALM_EDGES selects 1 (on) or 2 (log)"
#endif
#define CE_LOG (R5_CALM_EDGES == 2)

#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#define CE_STACK_NOW() ((uint32_t)(uintptr_t)__builtin_frame_address(0))
#else
#define CODE
#define DATA
extern uint32_t ce_host_stack; /* the test's camera */
#define CE_STACK_NOW() ce_host_stack
#endif
#define CE_BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST) /* the other task sees what was written before this point first */

/* Why a picture has Canon's words */
enum ce_why {
    CE_WHY_NONE,
    /* found by the worker */
    CE_WHY_NO_DATA, CE_WHY_TWO_PICTURES, CE_WHY_FISHEYE, CE_WHY_SHIFT, CE_WHY_UNCLEAR, CE_WHY_FOCAL, CE_WHY_LENS_STARTS, CE_WHY_SWITCH,
    CE_WHY_LENS_BENDS, CE_WHY_NO_BEND, CE_WHY_NOT_ENHANCED, CE_WHY_NOT_CHOSEN, CE_WHY_MOVIE_MODE, CE_WHY_SENSORS, CE_WHY_TABLE,
    CE_WHY_STACK,       /* Canon's task has too little stack left for the calculation, or nobody knows yet how much */
    CE_WHY_SETTLES,     /* lens or movie mode have changed a moment ago */
    CE_WHY_RANGE,       /* a focal length that is left to Canon */
    /* found by the hook, for one picture */
    CE_WHY_WORKER,      /* nobody has looked after the conditions for half a second */
    CE_WHY_OTHER_LENS, CE_WHY_OTHER_MODE,
    CE_WHY_THROUGH,     /* Canon lets this picture through as it is */
    CE_WHY_CANON_FADES, /* Canon's own words fade in or out, or are held on a tripod */
    CE_WHY_NO_ANGLE, CE_WHY_STEP, CE_WHY_WORDS,
    CE_WHY_RATE,        /* no turning rate that surely belongs to this picture */
    CE_WHY_WAITED,      /* the calculation has no angle before this one, or none that can be right */
    CE_WHY_BENT,        /* it has closed itself for 5 to 30 s: its result was one that no movement of a camera makes */
    CE_WHYS
};
#define CE_BIT(why) (UINT32_C(1) << CE_WHY_##why)
/* With these nobody knows how much room the picture has: Canon's words at once. With all others they come back softly */
#define CE_AT_ONCE (CE_BIT(OTHER_MODE) | CE_BIT(MOVIE_MODE) | CE_BIT(NOT_ENHANCED) | CE_BIT(WORDS))

/* What the worker has found out for the hook. ".number" and ".again" are the same only in a whole one */
struct ce_conditions {
    uint32_t number;      /* grows with each change, 0: there are none yet */
    uint32_t why;
    uint32_t lens;        /* the lens that all this belongs to, ce_lens_number() */
    uint32_t state;       /* and what Canon had made of it, ce_lens_state() */
    uint32_t strength;    /* enum calm_edges_lens */
    uint32_t focal;       /* mm, of the lens that was measured; 0: a zoom may change it */
    uint32_t mode;        /* ce_mode() */
    uint32_t other_drive; /* the movie mode to which REC changes, or from which it came, with the same picture; 0: none. ce_mode_fits() */
    uint32_t canon_period; /* us, as Canon says it: another one means another picture rate */
    uint32_t before;      /* the mode before this one, for the log */
    uint32_t period;      /* us from picture to picture */
    uint32_t rated;       /* 1: the turn of the camera comes from the mean turning rate, 0: from Canon's angle */
    uint32_t own;         /* 1: our words, 0: Canon's, ours are only worked out. Always 1 without the log */
    uint32_t keep;        /* 1: the clip that begins gets a log */
    uint32_t task, floor; /* Canon's task for which this holds, and the lowest address that its stack may have when it calls us. 0: not known, or
                           * too little: the hook only says how deep it is */
    uint32_t source[2], output[2]; /* struct calm_edges_picture. The shown part is the larger one of this mode and .other_drive */
    uint32_t again;
};
/* Why ours had to begin anew. REASON: one that lasted too long */
enum ce_broke { CE_BROKE_LENS = 1u, CE_BROKE_MODE = 2u, CE_BROKE_NO_REC = 4u, CE_BROKE_RATE = 8u, CE_BROKE_REASON = 16u };
#define CE_STEPS 200u /* of the leak of Canon's angle */
struct ce_shared {
    struct ce_conditions conditions[4];
    volatile uint32_t current, alive;     /* which of them; the clock at the last tick of the worker */
    volatile uint32_t chosen;             /* by the worker: 1: Calm Edges is what the user has chosen, and Canon's setting is Enhanced */
    volatile uint32_t clip;               /* by the worker: not 0: a clip runs, or has ended a moment ago */
    volatile uint32_t rests;              /* by the worker: 1: Calm Edges has not been chosen for two seconds, so both hooks only let Canon go on. Never with the
                                           * log: there the hook counts every recording */
    uint16_t loss[CE_STEPS];              /* what the angle loses 4000 times a second at each step, 1/65536; 0 until it is read */
    volatile uint32_t read_frame, read_time; /* by the hook: the last angle, for the time between two pictures */
    volatile uint32_t task, place, deepest; /* by the hook: Canon's record of its task, the address of its stack at the last call and at the deepest one; 0: not called yet */
};
extern struct ce_shared ce_shared;

#if CE_LOG
#define CE_SLOW_US 200u   /* the calculation takes about 80 to 130: longer ones were held up by other work of the camera */
#define CE_PICTURES 1560u /* of a clip: 52 s at 30 pictures a second */
enum { CE_USED = 1u, CE_CHOSEN = 2u, CE_ANGLED = 4u, CE_SHARES = 8u }; /* .flags: a word of ours stands in it; it is a clip for ours; it had an angle; the lens shares */
struct ce_row {
    uint32_t frame, time; /* number of the picture; the clock when its angle was read */
    int32_t rate[2];      /* up/down, left/right: 1144 = 1 degree/s, zero point taken off */
    uint32_t angle, lens, canon, ours; /* two numbers of 16 bits: left/right high, up/down low */
    uint16_t focal, strength, model;
    uint8_t share[2], quality, why, flags, spare;
};
/* Was the camera asleep before a clip, or did it start anew? Canon stops the motion sensors when the camera sleeps with the display off. A new start, also the one after an
 * auto power off, begins with an empty memory: then all of this and the number of the clip begin anew. The clock, us */
struct ce_sleep {
    uint32_t started, awake;      /* the first look of the worker; 1: the sensors were on at the last look */
    uint32_t times, from, until;  /* how often they slept since; the last time */
};
extern struct ce_sleep ce_sleep; /* calm_edges_worker.c */
enum ce_clip_state { CE_CLIP_FREE, CE_CLIP_RUNS, CE_CLIP_ENDED }; /* FREE: the hook may begin one. RUNS: the hook's. ENDED: the worker's */
/* Every recording gets a number, also one without a log. Written by the hook, but for .state (above) and .stops */
struct ce_clip {
    volatile uint32_t state, count, lost;    /* pictures kept; without room */
    volatile uint32_t begun, number;         /* recordings since the start of the camera; the one in here */
    volatile uint32_t missed;                /* recordings that should have a log and get none: how many in the high half, the number of the last one in the
                                              * low half. One word, so that both always belong together, whenever the worker looks */
    volatile uint32_t stops;                 /* by the worker: ends of a recording. Pictures may be missing between two of them */
    volatile uint32_t busy;                  /* 1: a call of the hook is under way, and it may still write in here */
    volatile uint32_t began, last;           /* the clock at the first and the last picture */
    volatile uint32_t longest, longest_ever; /* us of the longest call: in this clip, and since the start of the camera */
    volatile uint32_t slow, latest;          /* calls of this clip longer than CE_SLOW_US; us from the angle to the end of the latest call. Canon needs both words
                                              * before its next picture */
    volatile uint32_t frame, frame_at;       /* number of the last picture, also without room, and the clock when it came first */
    struct ce_conditions first;              /* as they were when it began */
    struct ce_sleep sleep;                   /* the same: what comes during the clip does not count */
    uint32_t focal, limit[2];
    struct ce_row row[CE_PICTURES];
};
extern struct ce_clip ce_clip;
#endif

/* ---- by worker and hook ---- */
/* Do two times differ by at most 2^-part of the second one? */
static inline uint32_t ce_near(uint32_t a, uint32_t b, uint32_t part) { return (a > b ? a - b : b - a) <= b >> part; }
/* Are the sizes right for this mode too? With "Standby: Low res." the camera shows normal 4K and goes to 4K HQ only when a clip begins: another
 * number, but the same part of the same picture. PARTNER: such a change. It counts only for REC and at the same picture rate, and the worker
 * finds that out within half a second. Until then the hook goes on, but not over several pictures with another rate */
enum ce_fits { CE_FITS_NOT, CE_FITS, CE_FITS_PARTNER };
uint32_t ce_mode_fits(const struct ce_conditions *now, uint32_t mode); /* calm_edges_worker.c */
/* Does Canon's time between the last two pictures belong to the same picture rate? It is the plain difference of two moments: when the movie mode
 * changes the sensor stops, and the first ones after it are wrong */
uint32_t ce_rate_fits(const struct ce_conditions *now); /* calm_edges_worker.c */
/* The real sizes of the picture in this movie mode, as struct calm_edges_picture has them, from Canon's table. 0: not known, all are 0 then */
uint32_t ce_area_find(uint32_t drive, uint32_t *source, uint32_t *output); /* calm_edges_worker.c */

enum { CE_LENS_SHARES = 1u, CE_LENS_TARGET = 2u, CE_LENS_STABILIZER = 4u, CE_LENS_SWITCH = 8u, CE_LENS_READY = 16u, CE_LENS_BENDS = 128u, CE_LENS_TOLD = 0x400u };
/* The bits of it on which own words hang */
#define CE_LENS_COUNTS (CE_LENS_SHARES | CE_LENS_STABILIZER | CE_LENS_SWITCH | CE_LENS_READY | CE_LENS_BENDS | CE_LENS_TOLD)
uint32_t ce_lens_state(void);

/* How far a picture may be bent, in counts. "ours": calm_edges_limit_find(), "canon": Canon's limit now, for the same axis */
int32_t ce_limit_find(uint32_t lens, int32_t ours, int32_t canon); /* calm_edges_hook.c */

/* ---- called by calm_edges_hooks.S, task EIS. The entry of the worker: calm_edges_entry.h ---- */
void calm_edges_angle_receive(uint32_t frame, int32_t up, int32_t side);
void calm_edges_words_receive(uint32_t frame, int32_t *matrix);

/* ---- the line over the live picture (calm_edges_screen.c) ---- */
#define CE_LINE_MOST 43u /* letters */
/* 1: "text" can be read now. Empty: no line */
uint32_t ce_screen_step(const char *text);
/* 1: the live picture of a movie is on the rear screen or in the viewfinder, without a menu or a message over it, and nothing is on the cable */
uint32_t ce_screen_live(void);

const char *ce_why_text(uint32_t why); /* at most 26 letters */

/* ---- the stack of Canon's task EIS (calm_edges_worker.c) ---- */
struct ce_stack { uint32_t bytes, free, never; }; /* all of it; free when Canon calls us; never used by anybody since the task began. 0: not known */
void ce_stack_read(struct ce_stack *stack);

#if CE_LOG
/* The last change of the movie mode, and the last time that ours had to begin anew, for the log, by the worker. The log takes a copy when a clip
 * ends, as the camera then changes back */
enum ce_change_state { CE_CHANGE_NONE, CE_CHANGE_WAITS, CE_CHANGE_ACCEPTED, CE_CHANGE_REFUSED };
struct ce_change {
    uint32_t state, number;   /* number of the recording that made the change, 0: none did. The first change that is decided counts for it */
    uint32_t looks, odd;      /* looks for which it was not a good one; Canon's time between two pictures that did not fit meanwhile, 0: none */
    uint32_t broke, broke_at; /* enum ce_broke, and the clock then */
};
extern struct ce_change ce_change; /* calm_edges_worker.c */

/* ---- the log (calm_edges_log.c) ---- */
enum ce_event { CE_EVENT_NONE, CE_EVENT_SAVED, CE_EVENT_SHORT, CE_EVENT_MISSED, CE_EVENT_GONE, CE_EVENT_FULL, CE_EVENT_ERROR, CE_EVENT_NAMES };
uint32_t ce_log_clip(void);          /* number of the recording that the last event is about, 0: the hook has not seen it */
uint32_t ce_log_misses(void);        /* so many recordings the event CE_EVENT_MISSED is about; the number is the one of the last */
enum ce_doing { CE_DOING_NOTHING, CE_DOING_WRITES, CE_DOING_WAITS }; /* WAITS: there is no card */
/* Once a tick. "chosen": Calm Edges is chosen now. Returns what has happened to a log since the last call */
uint32_t ce_log_step(uint32_t chosen, uint32_t says);
uint32_t ce_log_doing(void);
uint32_t ce_log_own(void);            /* 1: the next clip, or the one that runs, is for our words */
uint32_t ce_log_number(void);         /* of the last file */
void ce_log_name(char *to, uint32_t number); /* CEDGE001.CSV and a zero */
#endif
#endif
