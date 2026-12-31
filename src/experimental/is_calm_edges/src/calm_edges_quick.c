/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: Calm Edges as the fourth button of Digital IS in the quick control (Q) of the live picture, right of Canon's three
 * (calm_edges_choice.h).
 *
 * Canon can show up to nine buttons and has a layout for four. How many there are and what number each has it writes into its memory each time it
 * needs them: to draw, for the dial and for a touch. We add the fourth there. Canon takes the button with the number of its setting for the chosen
 * one. So the number 2 always stands on the button that the user has chosen, and the other one of the two has a number of ours: CE_OWN is Calm
 * Edges, CE_PLAIN is Canon's Enhanced while Calm Edges is on. In both cases Canon stores 2.
 *
 * In photo mode Canon has two buttons, Off and On, and we add none. */
#include "calm_edges_choice.h"

#define THIS_ENTRY 68u /* Canon's number of Digital IS in the quick control */
#define CANON_BUTTONS 3u
#define BUTTONS 4u
#define VALUE(i) (CANON_QUICK_BUTTONS + 8u * (i))
#define PAGE(i) (VALUE(i) + 4u)
#define COUNT (CANON_QUICK_BUTTONS + 408u)
#define LAYOUT (CANON_QUICK_BUTTONS + 412u) /* of the first page; up to four buttons the same number as their count */
#define NAME 0x1578u                        /* text number of Enhanced here and on the overview page; Canon names it only in the function of HOOK_VALUE_NAME */
#define NEVER_SHOWN 0xFFFFFFFFu
#define IMAGE 0x40000000u                   /* a picture, by its number */

static uint32_t canon_name; /* Canon's Enhanced in all languages */

/* The name above the buttons: ours while Calm Edges is on. Its number stays, so only the address behind it changes */
CODE struct ce_no ce_name_put(uint32_t ours)
{
    const uint32_t texts = ce_texts_find(), at = texts + 4u * NAME, text = texts ? CE_READ(at) : 0u;
    if (text != ce_own.text) {
        if (!ce_rom_ok(text))
            return (struct ce_no){CE_NO_TEXT, text};
        canon_name = text;
    }
    CE_WRITE(at, ours ? ce_own.text : canon_name);
    return CE_YES;
}

/* Canon draws only what differs from the last time, and the numbers of Enhanced and Calm Edges are the same for it: with these words it draws again.
 * Its signs of Digital IS on the live picture (items 23, 56 and 57 of the dialog, and one in a dialog of its own); also by the worker, a word each */
CODE void ce_signs_forget(void)
{
    CE_WRITE(CANON_SIGN_23_SHOWN, NEVER_SHOWN);
    CE_WRITE(CANON_SIGN_56_SHOWN, NEVER_SHOWN);
    CE_WRITE(CANON_SIGN_57_SHOWN, NEVER_SHOWN);
    CE_WRITE(CANON_SIGN_DIALOG_SHOWN, NEVER_SHOWN);
}

/* Everything that shows the choice; CtrlSrv only */
CODE void ce_shown_forget(void)
{
    (void)ce_name_put(ce_choice_read()); /* Canon may store its Enhanced for it only after this */
    CE_WRITE(CANON_QUICK_NAME_SHOWN, 0u);
    CE_WRITE(CANON_QUICK_ENTRY_SHOWN, NEVER_SHOWN);
    CE_WRITE(CANON_OVERVIEW_ENTRY_SHOWN, NEVER_SHOWN);
    ce_signs_forget();
}

/* Off, On, Enhanced on one page, and nothing else? */
CODE static struct ce_no buttons_ask(uint32_t buttons)
{
    if (buttons != CANON_QUICK_BUTTONS)
        return (struct ce_no){CE_NO_BUTTONS, buttons};
    const uint32_t count = CE_READ(COUNT), layout = CE_READ(LAYOUT);
    if (count != CANON_BUTTONS || layout != CANON_BUTTONS)
        return (struct ce_no){CE_NO_BUTTONS, count << 16 | (layout & 0xFFFFu)};
    for (uint32_t i = 0u; i < CANON_BUTTONS; ++i)
        if (CE_READ(VALUE(i)) != i || CE_READ(PAGE(i)))
            return (struct ce_no){CE_NO_BUTTONS, CE_READ(VALUE(i))};
    return CE_YES;
}

CODE static struct ce_no fourth_ask(uint32_t buttons)
{
    const struct ce_no name = ce_name_put(ce_choice_now()); /* always: it has to be true with Canon's own buttons too */
    struct ce_no no = buttons_ask(buttons);
    if (!no.why)
        no = ce_caller_ask();
    if (!no.why)
        no = name;
    return no.why ? no : ce_symbol_ask();
}

CODE uint32_t ce_quick_buttons_entry(uint32_t entry)
{
    ce_overview_strip(entry == THIS_ENTRY); /* Canon takes them from the function that the overview page asks too */
    const uint32_t buttons = ce_quick_buttons_original(entry);
    ce_overview_strip(0u);
    if (entry != THIS_ENTRY)
        return buttons;
    const struct ce_no no = fourth_ask(buttons);
    if (no.why) {
        ce_refuse(CE_AT_BUTTONS, no);
        return buttons;
    }
    const uint32_t now = ce_choice_now();
    CE_WRITE(VALUE(2u), now ? CE_PLAIN : CE_CANONS_ENHANCED);
    CE_WRITE(VALUE(3u), now ? CE_CANONS_ENHANCED : CE_OWN);
    CE_WRITE(PAGE(3u), 0u);
    CE_WRITE(COUNT, BUTTONS);
    CE_WRITE(LAYOUT, BUTTONS);
    return buttons;
}

CODE uint32_t ce_quick_symbol_entry(uint32_t entry, uint32_t value, uint32_t symbol)
{
    if (entry != THIS_ENTRY || (value != CE_OWN && value != CE_PLAIN && value != CE_CANONS_ENHANCED))
        return ce_quick_symbol_original(entry, value, symbol);
    const uint32_t answer = ce_quick_symbol_original(entry, CE_CANONS_ENHANCED, symbol); /* size and place as Enhanced */
    if (value != CE_CANONS_ENHANCED && !ce_symbol_ask().why)
        CE_WRITE(symbol, IMAGE | CE_IMAGE_OTHER);
    return answer;
}

/* ---- a button was chosen ---- */
/* Are our four the last that Canon has asked for? It asks right before it takes the number of one */
CODE static uint32_t four_there(void)
{
    const uint32_t third = CE_READ(VALUE(2u)), fourth = CE_READ(VALUE(3u));
    return CE_READ(COUNT) == BUTTONS && ((third == CE_CANONS_ENHANCED && fourth == CE_OWN) || (third == CE_PLAIN && fourth == CE_CANONS_ENHANCED));
}

/* One of our four buttons, or a number of ours without them: is Calm Edges what is wanted? */
CODE static uint32_t wanted_find(uint32_t value)
{
    const struct ce_no no = four_there() ? ce_caller_ask() : (struct ce_no){CE_NO_BUTTONS, CE_READ(COUNT) << 16};
    if (no.why)
        ce_refuse(CE_AT_PICK, no); /* what we could not check is not switched on */
    return !no.why && (value == CE_OWN || (value == CE_CANONS_ENHANCED && ce_choice_now()));
}

CODE uint32_t ce_quick_pick_entry(uint32_t entry, uint32_t value)
{
    if (entry != THIS_ENTRY)
        return ce_quick_pick_original(entry, value);
    const uint32_t ours = value == CE_OWN || value == CE_PLAIN, before = ce_choice_now();
    if (!ours && value > CE_CANONS_ENHANCED) { /* no button has such a number: Canon does not get it */
        ce_refuse(CE_AT_PICK, (struct ce_no){CE_NO_VALUE, value});
        return 0u;
    }
    if (ours || four_there()) /* with Canon's own buttons, in photo mode, the choice rests */
        ce_choice_set(wanted_find(value));
    const uint32_t answer = ce_quick_pick_original(entry, ours ? CE_CANONS_ENHANCED : value);
    if (ce_choice_now() != before)
        ce_shown_forget();
    return answer;
}
