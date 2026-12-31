/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Which finger on the rear screen is ours (quick_row.h).
 *
 * Canon's task for its GUI events takes the touches one after the other, and the hook sees each of them first. A contact is all from a finger going down
 * to the last one going up; whoever has its beginning, we or Canon, has all of it, a second and a third finger too. So Canon gets a touch whole or not
 * at all, with one exception: when a finger's release is lost, or a finger rests while two others come and go, up to two touches can go the wrong way.
 * The reason: Canon can lose a release, and then a finger seems to be down that is not. So one that is silent is believed for one more contact only.
 * The hook never waits. It sees the keys too, and hands those on to quick_hold.c, which may give Canon one press before its release,
 * and to quick_keys.c. */
#include "quick_row.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_touch_state quick_touch_state;
#define S quick_touch_state
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* Canon's codes for touches. One finger: down, up, moved and three more; two fingers: from 0xC7 on */
#define TOUCH_FIRST 0xBFu
#define TOUCH_LAST 0xCFu
enum { ONE_DOWN = 0xBF, ONE_UP = 0xC0, ONE_MOVED = 0xC1, TWO_DOWN = 0xC7, TWO_UP = 0xC8 };
/* An event of one finger leads to 12 bytes {0, record}, and the record is {code - 0xBF, .., number of the finger, .., x and y in 720 x 480} */
#define OUTER_BYTES 12u
#define RECORD_BYTES 20u
#define RAM_FIRST 0x1000u
#define RAM_END 0x40000000u
/* A tap: at most so far from where it began, and shorter than a second */
#define TAP_STEPS 28u
#define TAP_TICKS 50u

enum { NO_CONTACT, ONE_FINGER, MORE_FINGERS, ENDING }; /* of "phase". ENDING: all are up, the next one that comes begins anew */
struct finger {
    uint32_t number, x, y;
};

CODE static uint32_t word(uint32_t address)
{
    return quick_row_api.read(address);
}

CODE static uint32_t in_ram(uint32_t address, uint32_t bytes)
{
    return !(address & 3u) && address >= RAM_FIRST && address <= RAM_END - bytes;
}

/* Canon uses its records in turn, so one that was used again for something else is refused */
CODE static uint32_t read_finger(const volatile uint32_t *slot, uint32_t code, struct finger *f)
{
    const uint32_t outer = slot[2];
    if (slot[3] != OUTER_BYTES || !in_ram(outer, OUTER_BYTES) || word(outer))
        return 0u;
    const uint32_t record = word(outer + 4u);
    if (!in_ram(record, RECORD_BYTES) || word(record) != code - TOUCH_FIRST)
        return 0u;
    const uint32_t point = word(record + 16u);
    f->number = word(record + 8u);
    f->x = point & 0xFFFFu;
    f->y = point >> 16;
    return f->x < 720u && f->y < 480u;
}

CODE static uint32_t inside(uint32_t box, const struct finger *f)
{
    return f->x - 4u * (box & 255u) < 4u * (box >> 16 & 255u) && f->y - 4u * (box >> 8 & 255u) < 4u * (box >> 24); /* before it: a large number */
}

CODE static uint32_t bit_of(const struct finger *f)
{
    return 1u << (f->number & 15u);
}
/* Fingers whose number Canon did not say, or that could not be read: one bit for each, 4 at the most */
#define UNKNOWN_FIRST 0x10000u
#define UNKNOWN_FINGERS 0xF0000u

CODE static uint32_t one_unknown_more(uint32_t down)
{
    return down | (((down | (UNKNOWN_FIRST - 1u)) + 1u) & UNKNOWN_FINGERS); /* the lowest bit that is free */
}

/* An event of a finger, so it is down. One that moves without a beginning is one whose beginning could not be read: from now on it has its number.
 * bit: 0 when this event cannot be read either */
CODE static void it_is_down(uint32_t code, uint32_t bit)
{
    const uint32_t unknown = code > ONE_UP && bit && !(S.down & bit) ? S.down & UNKNOWN_FINGERS : 0u, one = unknown & (0u - unknown);
    if (one) {
        S.down = (S.down & ~one) | bit;
        S.doubted &= ~one;
    }
    S.doubted &= ~bit;
}

/* A finger went up, "bit" when it is known which one. The others are still down, but not one that was silent since the last time this was asked */
CODE static uint32_t phase_after_up(uint32_t bit)
{
    if (!(S.down & bit)) { /* its beginning could not be read, or nobody knows which one it is: an unknown one, else the first finger last */
        const uint32_t unknown = S.down & UNKNOWN_FINGERS & ~S.doubted, others = S.down & ~(1u << (S.finger & 15u));
        const uint32_t from = unknown ? unknown : others ? others : S.down;
        bit = from & (0u - from);
    }
    S.down &= ~bit & ~S.doubted;
    S.doubted = S.down;
    return S.down ? MORE_FINGERS : ENDING;
}

/* A new contact. f: 0 when it begins with two fingers or nobody knows where: then it is Canon's */
CODE static void begin(const struct finger *f)
{
    uint32_t number = QUICK_CONTACT_NUMBER(S.contact) + 1u;
    number = number > 1023u ? 1u : number; /* never 0: quick_touch_tap() has 0 for "none" */
    uint32_t contact = number << 19, area = QUICK_AREAS;
    if (f) {
        contact |= f->y << 10 | f->x;
        /* Between two ticks of the worker Canon can have opened a screen of its own there */
        for (area = live_dialog_picture(0u) ? 0u : QUICK_AREAS; area < QUICK_AREAS; ++area) {
            S.began_in = S.box[area];
            if (S.began_in && inside(S.began_in, f))
                break;
        }
        S.finger = f->number;
    }
    S.ours = area < QUICK_AREAS;
    S.point = contact | (S.ours ? QUICK_FINGER_DOWN : 0u);
    BARRIER(); /* the worker sees the number of the contact, and then a point with this number */
    S.contact = contact | (S.ours ? area + 1u : 0u) << 29;
    S.began = S.ticks;
    S.no_tap = 0u;
    S.down = f ? bit_of(f) : UNKNOWN_FIRST;
    S.doubted = 0u;
}

CODE static uint32_t far(uint32_t a, uint32_t b)
{
    return a - b + TAP_STEPS > 2u * TAP_STEPS;
}

/* Our one finger moves or goes up; nothing happens at another event. A tap ends on the field on which it began, and the field is still there */
CODE static void follow(uint32_t code, const struct finger *f)
{
    const uint32_t contact = S.contact;
    if (!S.ours || S.phase != ONE_FINGER || (code != ONE_UP && code != ONE_MOVED))
        return;
    S.point = (code == ONE_UP ? 0u : QUICK_FINGER_DOWN) | QUICK_CONTACT_NUMBER(contact) << 19 | f->y << 10 | f->x;
    if (far(f->x, QUICK_CONTACT_X(contact)) || far(f->y, QUICK_CONTACT_Y(contact)))
        S.no_tap = 1u;
    if (code == ONE_UP && !S.no_tap && S.ticks - S.began < TAP_TICKS && S.box[QUICK_CONTACT_AREA(contact)] == S.began_in && inside(S.began_in, f))
        S.tapped = contact;
}

/* f: 0 when the record was not good */
CODE static void one_finger(uint32_t code, const struct finger *f)
{
    const uint32_t down = S.phase == ONE_FINGER || S.phase == MORE_FINGERS, same = f && f->number == S.finger, bit = f ? bit_of(f) : 0u;
    /* The same finger again without having gone up: its release was lost. The number of one that went up can come again while others are down */
    if (code == ONE_DOWN && (!down || (same && (S.down & bit)))) {
        begin(f);
        S.phase = ONE_FINGER;
        return;
    }
    if (same)
        follow(code, f);
    if (code == ONE_DOWN || !f) { /* a second finger, or nobody knows how far it went: no tap any more, and it moves nothing */
        S.no_tap = 1u;
        S.point = S.point & ~QUICK_FINGER_DOWN;
        S.phase = down ? MORE_FINGERS : S.phase;
    }
    if (code == ONE_DOWN)
        S.down = f ? S.down | bit : one_unknown_more(S.down);
    it_is_down(code, bit);
    if (code == ONE_UP && down)
        S.phase = phase_after_up(bit);
}

CODE static void two_fingers(uint32_t code)
{
    if (code == TWO_DOWN) {
        if (S.phase != ONE_FINGER && S.phase != MORE_FINGERS)
            begin(0);
        else
            S.down = one_unknown_more(S.down);
        S.phase = MORE_FINGERS;
    } else if (code == TWO_UP) {
        S.phase = phase_after_up(0u);
    }
    S.no_tap = 1u;
    S.point = S.point & ~QUICK_FINGER_DOWN; /* it moves nothing any more */
}

CODE uint32_t quick_touch_take(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1];
    if (slot[0])
        return 0u;
    if (code - TOUCH_FIRST > TOUCH_LAST - TOUCH_FIRST)
        return quick_hold_take(slot) || quick_keys_take(slot);
    struct finger f;
    if (code < TWO_DOWN)
        one_finger(code, read_finger(slot, code, &f) ? &f : 0);
    else
        two_fingers(code);
    return S.ours;
}

CODE uint32_t quick_touch_tap(void)
{
    const uint32_t tap = S.tapped;
    S.ticks = S.ticks + 1u;
    if (tap == S.seen)
        return 0u;
    S.seen = tap;
    return tap;
}
