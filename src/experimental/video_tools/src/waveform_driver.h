/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: the waveform unit of the camera, and the layer of the display that shows its maps. Part of --scopes (scopes.h).
 *
 * All that works on this hardware is in four files:
 *   waveform_open_driver.c    may Canon open the unit with the live view? The answer to a hook in Canon's code
 *   memory_right_driver.c     the right of the unit to write into memory
 *   waveform_driver.c         the open unit: takes it over from Canon, sets it, gives it the memory for the next map, stops it
 *   waveform_layer_driver.c   the layer: shows a finished map over the live picture, and hides it
 *
 * They decide nothing about the diagram: scopes.c says when something is done, and the numbers come from scopes_plan.c and scopes_look.c. All
 * of it goes through Canon's own functions. A call for a closed unit stops the camera. waveform_driver.c asks and calls in one piece, on the core
 * of the task that closes it, so that this cannot happen.
 *
 * Where the unit cannot be used this way:
 *   8K MP4, 4K at 100p and 120p   Canon runs the live view through a path with two outputs at the same time, and this path never connects the
 *                                 unit. In all other movie modes, 8K RAW too, it has one output, and the unit is opened together with it.
 *                                 With --scopes-fast-modes other parts count a small copy of the live picture there (single_pass_diagram.h).
 *   photo mode                    two of the four hardware blocks on the way to the diagram have no power in the live view. A block without
 *                                 power must not be touched, because that stops the camera. So the unit stays closed.
 *
 * Worker task, but for waveform_open_driver.c, which answers on Canon's display task. */
#ifndef R5_WAVEFORM_DRIVER_H
#define R5_WAVEFORM_DRIVER_H
#include "scopes.h"
#include "video_menu.h"

/* With --video-menu there are two displays, and more than the diagram is chosen. "scope" then is one number for all of that: the diagram, the
 * display, and how often a setting has changed. So another choice of any kind is another scope, and the diagram begins anew with it. */
#ifdef R5_VIDEO_MENU
#define SCOPES_DIAGRAM(scope) ((scope) & VIDEO_SCOPE)
#define SCOPES_LAST scopes_state.last[scopes_state.plan.layer[0]] /* the map that was shown last on the display of the plan */
#else
#define SCOPES_DIAGRAM(scope) (scope)
#define SCOPES_LAST scopes_state.last
#endif

/* What the camera does now. The words are read one after the other, so two of them can be of different moments. */
struct waveform_live {
    uint32_t open;   /* the unit is open */
    uint32_t joined; /* Canon waits for it at every picture */
    uint32_t input;  /* pictures go into it */
    uint32_t right;  /* it may write into memory window 2 */
    uint32_t width, height;
};

/* ---- the unit (waveform_driver.c). What returns 0 has not done it. From the worker task only, with the interrupts on: it goes to core 1 and back ---- */
void waveform_look(struct waveform_live *live); /* at every tick; counts the pictures too */
uint32_t waveform_last_opening(void);           /* the number of the last opening with the unit */
uint32_t waveform_ours(void);                   /* 1: the unit is open, and it is the opening that the worker knows. For a decision, never for a call */
uint32_t waveform_same_picture(void);           /* 1: and the live view still has the size that is counted */
uint32_t waveform_leave(void);                  /* Canon does not wait for the unit any more */
uint32_t waveform_report(void);                 /* from now on the end of each map is counted in scopes_state.done */
uint32_t waveform_set_up(void);                 /* the settings of scopes_state.plan */
uint32_t waveform_write_next(void);             /* the next pictures go into the map behind scopes_state.writing */
void waveform_stop(void);                       /* it takes in no new picture; the one at work may still write */

/* ---- the layer (waveform_layer_driver.c) ---- */
void waveform_layer_hide(void);
uint32_t waveform_layer_show(uint32_t map); /* 1: Canon has refused it */
#endif
