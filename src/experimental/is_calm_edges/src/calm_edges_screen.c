/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: one line of large letters at the lower edge of the live picture, drawn by Canon's own window system. So it is not in the clip.
 * It takes no button and no finger, and it stays away while a display or recorder is on the cable.
 *
 * Two tasks. The worker compares the line that is wanted with the one that is there. When they differ it asks for one of Canon's timers, which
 * calls apply() on Canon's GUI task; there the old dialog is deleted and the new one made, because Canon makes its dialogs on that task only.
 * One request at a time, and each word below has one writer. A refusal is never the end: the worker asks again after a pause.
 *
 * Canon makes a dialog by its number, from a table in its ROM. One word in the RAM, CANON_DIALOG_TABLE, leads to that table. It gets the address
 * of a copy with one more dialog, and that is the only word of Canon's that is changed here. At power off all of it is gone. */
#include "calm_edges_camera.h"
#include "../inc/calm_edges_screen_canon.h"

#define DIALOGS_MOST 621u /* memory for so many of Canon's dialogs: firmware 2.2.1 */
CANON_ASSERT(CANON_DIALOG_COUNT <= DIALOGS_MOST, "all of Canon's dialogs have a place");
/* Canon has 30 timers for everybody and stops the camera when somebody asks for one more. So they are counted before, and 8 stay free */
#define TIMERS 30u
#define TIMERS_FOR_CANON 8u
#define TIMER_MS 10u
/* Ticks of the worker */
#define SHORT_PAUSE 5u
#define LONG_PAUSE 250u /* after a refusal, and for a timer that is never called */
#define EVENT_END 0x804u    /* the live view ends, and Canon deletes the dialog after our answer */
#define EVENT_DELETE 0x805u /* a dialog is to go: "argument" says which */
#define PASS_ON 1u
#define OVER_QUICK_CONTROL 3u /* CANON_LIVE_VIEW_OVER */
#define OVER_MESSAGE 61u
#define CABLE_4K 4u           /* CANON_DISPLAY_MEMORY_USE */
/* In a dialog of Canon's: its number, and its event function */
#define DIALOG_NUMBER 0x08u
#define DIALOG_EVENT 0x54u

/* The place, in units of Canon's dialogs: 720 x 480 on the rear screen, 720 x 540 in the viewfinder */
#define LEFT 40u
#define TOP 368u
#define WIDTH 640u
#define HEIGHT 44u
#define POINTS 28u /* 16 were too small to be noticed while filming */

/* The form in which Canon keeps a dialog: a head, which is copied from its histogram dialog, then the items. An item is its kind with the count
 * of its properties, number, place and size, and then the properties: number, form, bytes and value */
#define MODEL 66u
#define HEAD_WORDS 19u
#define KIND_RECTANGLE 10u
#define KIND_TEXT 14u
#define RECTANGLE_PROPERTIES 7u
#define TEXT_PROPERTIES 9u
enum { FLAG = 0u, NUMBER = 1u, LETTERS = 2u, COLOUR = 3u, SMALL = 10u }; /* forms */
#define WHITE 0x40000001u
#define BLACK 0x40000002u
#define ROM 0xE0000000u
#define ROM_BYTES 0x04000000u
#define RESOURCE_WORDS (HEAD_WORDS + 4u + 2u * RECTANGLE_PROPERTIES + 4u + 2u * TEXT_PROPERTIES - 1u + (CE_LINE_MOST + 1u) / 4u)

static struct {
    /* worker */
    char asked[CE_LINE_MOST + 1u];     /* the line of the last request; it stays while the request is open */
    uint32_t asked_on, display;        /* 1: a line was asked for; and where */
    volatile uint32_t posted;          /* number of the last request */
    uint32_t seen, waited, pause, built;
    /* Canon's GUI task */
    volatile uint32_t begun, served;   /* requests: at work, answered */
    volatile uint32_t dialog, refused; /* Canon's dialog, 0: none; 1: the last request made none though one was wanted */
    uint32_t resource[RESOURCE_WORDS];
} S;
static uint32_t table[1u + DIALOGS_MOST + 1u];

CODE static uint32_t own(void) { return (uint32_t)(uintptr_t)table; }
CODE static uint32_t number(void) { return 1u + CANON_DIALOG_COUNT; }

CODE uint32_t ce_screen_live(void)
{
    const uint32_t over = CE_READ(CANON_LIVE_VIEW_OVER);
    return !CE_READ(CANON_GUI_MODE) && CE_READ(CANON_LIVE_VIEW_DIALOG) && over != OVER_QUICK_CONTROL && over != OVER_MESSAGE &&
           CE_READ(CANON_GUI_DISPLAY) <= 1u && CE_READ(CANON_DISPLAY_OUTPUT) <= 1u && !(CE_READ(CANON_DISPLAY_MEMORY_USE) & CABLE_4K);
}

/* ---- the table ---- */
CODE static uint32_t model(void) { return CANON_DIALOGS + CE_READ(CANON_DIALOGS + 4u * MODEL); }

/* Head and window of Canon's histogram dialog, over the whole screen, as we know them? */
CODE static uint32_t model_ok(void)
{
    const uint32_t m = model();
    return !(m & 3u) && m - ROM <= ROM_BYTES - 4u * HEAD_WORDS && CE_READ(m) == 1u && (CE_READ(m + 4u) & 0xFFFFu) == 1u &&
           !(CE_READ(m + 8u) >> 16) && CE_READ(m + 28u) == 52u && CE_READ(m + 32u) == 720u << 16 && (CE_READ(m + 36u) & 0xFFFFu) == 480u;
}

/* 1: Canon finds our dialog. A table that is neither Canon's nor ours is left alone. While our dialog is open its number has to be found, or a
 * change of the language would stop the camera: so this runs at every tick then */
CODE static uint32_t table_ready(void)
{
    if (CE_READ(CANON_DIALOG_TABLE) == own())
        return 1u;
    if (CE_READ(CANON_DIALOG_TABLE) != CANON_DIALOGS || CE_READ(CANON_DIALOGS) != CANON_DIALOG_COUNT || !model_ok())
        return 0u;
    if (!S.built) { /* the way from the start of the table to each dialog, a sum that may run over; ours leads to Canon's until it is written */
        for (uint32_t i = 1u; i <= 1u + CANON_DIALOG_COUNT; ++i)
            table[i] = CANON_DIALOGS + CE_READ(CANON_DIALOGS + 4u * (i <= CANON_DIALOG_COUNT ? i : MODEL)) - own();
        table[0] = CANON_DIALOG_COUNT + 1u;
        S.built = 1u;
    }
    if (CE_READ(CANON_DIALOG_TABLE) != CANON_DIALOGS) /* asked again, because the copy takes a while */
        return 0u;
    CE_BARRIER();
    ce_screen_api.write(CANON_DIALOG_TABLE, own());
    CE_BARRIER();
    return 1u;
}

/* ---- on Canon's GUI task ---- */
CODE static uint32_t *property(uint32_t *out, uint32_t what, uint32_t form, uint32_t value)
{
    *out++ = what << 8 | form << 16 | 4u << 24;
    *out++ = value;
    return out;
}

CODE static uint32_t *item(uint32_t *out, uint32_t kind, uint32_t properties, uint32_t name)
{
    *out++ = kind | properties << 16;
    *out++ = name;
    *out++ = LEFT | TOP << 16;
    *out++ = WIDTH | HEIGHT << 16;
    out = property(out, 0x03, FLAG, 0u); /* two things that Canon switches off in each of these items */
    return property(out, 0x04, FLAG, 0u);
}

CODE static void resource_write(void)
{
    uint32_t *out = S.resource, bytes = 0u;
    const uint32_t m = model();
    for (uint32_t i = 0u; i < HEAD_WORDS; ++i)
        *out++ = CE_READ(m + 4u * i);
    S.resource[1] = 1u | 2u << 16; /* two items */
    S.resource[2] = RECTANGLE_PROPERTIES + TEXT_PROPERTIES;
    out = item(out, KIND_RECTANGLE, RECTANGLE_PROPERTIES, 2u);
    out = property(out, 0x09, FLAG, 1u);   /* filled */
    out = property(out, 0x0B, NUMBER, 1u); /* width of the edge */
    out = property(out, 0x10, COLOUR, BLACK);
    out = property(out, 0x11, COLOUR, BLACK);
    out = property(out, 0x12, COLOUR, BLACK);
    out = item(out, KIND_TEXT, TEXT_PROPERTIES, 3u);
    out = property(out, 0x08, COLOUR, WHITE);
    while (S.asked[bytes])
        ++bytes;
    bytes = (bytes + 4u) & ~3u; /* a zero at the end, and zeros up to a whole word */
    *out++ = 0x09u << 8 | LETTERS << 16 | bytes << 24;
    for (uint32_t i = 0u, end = 0u; i < bytes; i += 4u) {
        uint32_t four = 0u;
        for (uint32_t k = 0u; k < 4u; ++k) {
            end |= !S.asked[i + k];
            four |= end ? 0u : (uint32_t)(uint8_t)S.asked[i + k] << (8u * k);
        }
        *out++ = four;
    }
    out = property(out, 0x0D, NUMBER, 1u); /* in the middle */
    out = property(out, 0x0F, SMALL, 3u);  /* with an edge */
    out = property(out, 0x15, COLOUR, BLACK);
    out = property(out, 0x16, FLAG, 1u); /* the size is given in points */
    (void)property(out, 0x17, SMALL, POINTS);
}

CODE static uint32_t on_event(uint32_t dialog, uint32_t context, uint32_t event, uint32_t value, uint32_t argument);

/* 1: at this address is still the dialog that we made. Canon can have deleted it without telling and made one of its own there */
CODE static uint32_t still_ours(uint32_t dialog)
{
    return CE_READ(dialog) == CE_READ(CANON_DIALOG_TAG) && CE_READ(dialog + DIALOG_NUMBER) == number() &&
           CE_READ(dialog + DIALOG_EVENT) == (uint32_t)(uintptr_t)on_event;
}

/* Canon stops the camera when it is to delete something that is no dialog any more, so an address where ours is no longer is only forgotten */
CODE static void take_away(void)
{
    const uint32_t dialog = S.dialog;
    S.dialog = 0u;
    if (dialog && still_ours(dialog))
        ce_screen_api.destroy(dialog);
}

/* 1: made */
CODE static uint32_t make(void)
{
    if (CE_READ(CANON_DIALOG_TABLE) != own() || !model_ok())
        return 0u;
    resource_write();
    CE_BARRIER(); /* the whole dialog before the way to it */
    ((volatile uint32_t *)table)[number()] = (uint32_t)(uintptr_t)S.resource - own();
    CE_BARRIER();
    const uint32_t dialog = ce_screen_api.create(0u, 0u, on_event, number(), 0u);
    if (!dialog || (dialog & 1u))
        return 0u;
    if (!still_ours(dialog)) { /* another form than we know: nothing that we could find again later */
        ce_screen_api.destroy(dialog);
        return 0u;
    }
    S.dialog = dialog;
    ce_screen_api.pass_keys(dialog, 0u);
    ce_screen_api.place(dialog, S.display);
    ce_screen_api.show(dialog);
    ce_screen_api.draw(dialog);
    return 1u;
}

/* The worker gives up a request that is not called for five seconds. "begun" and "posted" are written and read crosswise with a barrier
 * between, so at least one of the two tasks sees the other. 0: it has been given up, and nothing may be touched */
CODE static uint32_t claim(uint32_t request)
{
    S.begun = request;
    CE_BARRIER();
    if (request == S.posted)
        return 1u;
    S.begun = 0u;
    return 0u;
}

CODE static void answer(uint32_t refused, uint32_t request)
{
    S.refused = refused;
    CE_BARRIER(); /* the answer before its number */
    S.served = request;
}

CODE static void apply(uint32_t time, uint32_t request)
{
    (void)time;
    if (!claim(request))
        return;
    take_away();
    /* The live picture is asked for once more, because it can have changed since the request: then the worker asks again soon */
    const uint32_t on = S.asked_on && ce_screen_live() && CE_READ(CANON_GUI_DISPLAY) == S.display;
    answer(on && !make(), request);
}

CODE static void cancelled(uint32_t time, uint32_t request)
{
    (void)time;
    if (claim(request))
        answer(0u, request);
}

CODE static uint32_t on_event(uint32_t dialog, uint32_t context, uint32_t event, uint32_t value, uint32_t argument)
{
    (void)context;
    (void)value;
    if (!dialog || dialog != S.dialog)
        return PASS_ON;
    if (event == EVENT_END)
        S.dialog = 0u;
    if (event != EVENT_DELETE)
        return PASS_ON;
    take_away();
    return argument == dialog ? 0u : PASS_ON;
}

/* ---- on the worker ---- */
/* 1: no request is open, and a new one may be made. Canon frees a timer only after its call, so one tick later than the answer */
CODE static uint32_t request_free(void)
{
    const uint32_t served = S.served, request = S.posted;
    CE_BARRIER();
    if (request != served) {
        if (++S.waited < LONG_PAUSE)
            return 0u;
        S.posted = request + 1u; /* given up: a call that comes later does nothing */
        CE_BARRIER();
        if (S.begun == request) { /* but one that has begun is never given up */
            S.posted = request;
            return 0u;
        }
        S.served = S.seen = request + 1u;
        S.waited = 0u;
        S.pause = LONG_PAUSE;
        return 0u;
    }
    if (S.seen == served)
        return 1u;
    S.seen = served;
    S.waited = 0u;
    S.pause = S.refused ? LONG_PAUSE : SHORT_PAUSE;
    return 0u;
}

CODE static uint32_t timers_free(void)
{
    const uint32_t queue = CE_READ(CANON_GUI_TIMERS); /* Canon keeps the free ones as messages in a queue */
    uint32_t spare = 0u;
    return queue && !(queue & 1u) && !ce_screen_api.count(queue, &spare) && spare <= TIMERS && spare > TIMERS_FOR_CANON;
}

CODE static void ask(const char *text, uint32_t on)
{
    if (!timers_free() || (on && !table_ready())) {
        S.pause = LONG_PAUSE;
        return;
    }
    for (uint32_t i = 0u; on && i <= CE_LINE_MOST; ++i)
        ((volatile char *)S.asked)[i] = text[i];
    S.display = CE_READ(CANON_GUI_DISPLAY);
    S.asked_on = on;
    const uint32_t request = S.posted + 1u;
    S.posted = request;
    CE_BARRIER();
    const uint32_t timer = ce_screen_api.timer(TIMER_MS, apply, cancelled, request);
    if (timer && !(timer & 1u))
        return;
    S.posted = request - 1u;
    S.pause = LONG_PAUSE;
}

CODE static uint32_t same_line(const char *text)
{
    for (uint32_t i = 0u; i <= CE_LINE_MOST; ++i) {
        if (text[i] != S.asked[i])
            return 0u;
        if (!text[i])
            break;
    }
    return 1u;
}

/* "text" has room for CE_LINE_MOST letters and a zero */
CODE uint32_t ce_screen_step(const char *text)
{
    const uint32_t dialog = S.dialog, lost = dialog && !table_ready(); /* lost: somebody has put a third table there, so the dialog has to go */
    const uint32_t on = !lost && text[0] && ce_screen_live();
    if (!request_free())
        return 0u;
    const uint32_t ours = dialog && still_ours(dialog);
    if (on ? ours && same_line(text) && S.display == CE_READ(CANON_GUI_DISPLAY) : !dialog)
        return on;
    if (S.pause && (on || S.refused)) { /* a line that has to go goes without the short pause */
        --S.pause;
        return 0u;
    }
    ask(text, on);
    return 0u;
}

#ifdef OBSERVER_FIRMWARE
CODE static void native_write(uint32_t address, uint32_t value) { *(volatile uint32_t *)(uintptr_t)address = value; }
const struct ce_screen_api ce_screen_api DATA = {
    native_write,
    (uint32_t(*)(uint32_t, uint32_t *))CANON_QUEUE_COUNT,
    (uint32_t(*)(uint32_t, ce_call, ce_call, uint32_t))CANON_GUI_TIMER,
    (uint32_t(*)(uint32_t, uint32_t, ce_handler, uint32_t, uint32_t))CANON_DIALOG_CREATE,
    (void (*)(uint32_t, uint32_t))CANON_DIALOG_PASS_KEYS,
    (void (*)(uint32_t, uint32_t))CANON_DIALOG_PLACE,
    (void (*)(uint32_t))CANON_DIALOG_SHOW,
    (void (*)(uint32_t))CANON_DIALOG_DRAW,
    (void (*)(uint32_t))CANON_DIALOG_DELETE,
};
#endif
