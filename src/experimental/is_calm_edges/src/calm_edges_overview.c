/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: Calm Edges as the fourth choice of the overview page, the black page with all settings: on its entry Digital IS with the dial, and
 * in the page behind that entry, which has a button for each choice (calm_edges_choice.h).
 *
 * Both ask three functions of Canon that serve all settings of the shooting screens: which values there are, which one is set, and set this one. At
 * the places in them that belong to Digital IS alone we add ours: the list 0, 1, 2, CE_OWN, always in this order, because Canon looks up a value in it
 * after the dial has set it. The place that sets is the gate: Canon gets 0, 1 or 2, and Calm Edges is on only when our own number came. So Enhanced,
 * wherever it is chosen, is Canon's.
 *
 * The page behind the entry knows three buttons, their items stand in a table in the ROM. While it opens it gets Canon's three. When it marks the
 * chosen one, the last thing it does before it is shown, we add the fourth and move all four to places that Canon has for four. From then on we mark,
 * and the touch of the fourth button is ours too. The dial of the page asks for the list again and finds four.
 *
 * The screen with dial functions behind the M-Fn button asks the same functions; calm_edges_dials.c says when it is that one. */
#include "calm_edges_choice.h"

#define CANON_CHOICES 3u
#define CHOICES 4u
#define FOURTH 3u
#define OVERVIEW 0xC049u /* CANON_GUI_MODE: a value is being chosen on the overview page; also Quick Control over the live picture */
#define SUBMENU 0xD06Eu  /* the page behind the entry */
#define MENUS 2u         /* the first digit of the modes of the menu */
/* CANON_SUBMENU, Canon's words of the page */
#define DIALOG CE_READ(CANON_SUBMENU)
#define CLOSING (CANON_SUBMENU + 8u)    /* not 0 while it closes */
#define SECOND_TAP (CANON_SUBMENU + 12u) /* 1: the finger is on the button that was marked already */
#define MARKED (CANON_SUBMENU + 20u)
#define LIST_COUNT (CANON_SUBMENU_LIST + 4u)
#define NAME_ITEM 6u
#define NAME_PROPERTY 11u
#define PROPERTY_TOUCH 0x000C0600u
#define TOUCH 563u
#define PROPERTY_PICTURE 0x080C0E00u /* and the picture of the marked button */
#define PROPERTY_PICTURE_MARKED 0x080C1000u
#define PROPERTY_COLOR 0x090C0F00u
#define PROPERTY_COLOR_MARKED 0x090C1100u
#define COLOR 0x400000FAu
#define COLOR_MARKED 0x40000081u
#define FRAME_COLOR 3u
#define PICTURE 0x40000000u
#define PICTURE_HEIGHT 52u
#define BACK_ITEM 50u
#define ENHANCED_TEXT 0x1579u /* the same word as 0x1578, but its address is never changed (calm_edges_quick.c) */

enum { PRESS = 1, RELEASE = 2, LEAVE = 16, CANCEL = 32, MOVE = 512 }; /* what a finger does */
/* The dialog has nine items of each kind, one for each button: frame, back, picture, and the place for a finger */
#define FRAME(i) (8u + (i))
#define BACK(i) (17u + (i))
#define PICTURED(i) (26u + (i))
#define FINGER(i) (35u + (i))
static const uint32_t names[CHOICES] DATA = {0x13u, 0x12u, ENHANCED_TEXT, CE_TEXT};

static struct {
    uint32_t strip;   /* not 0: Quick Control asks for its buttons, and calm_edges_quick.c adds the fourth itself */
    uint32_t opening; /* 1: the page behind the entry opens with Canon's three, and ours comes when it marks one */
} O;

CODE void ce_overview_strip(uint32_t asks) { O.strip = asks; }

/* Everything that a fourth choice needs here: who asks, our text, our symbol */
CODE static struct ce_no fourth_ask(void)
{
    struct ce_no no = ce_caller_ask();
    if (!no.why)
        no = ce_text_put();
    return no.why ? no : ce_symbol_ask();
}

/* Is it one of the two screens, or the one behind the M-Fn button with our four? "list": where Canon wants to know the place of the values, or 0 */
CODE static struct ce_no screen_ask(uint32_t list)
{
    const uint32_t mode = CE_READ(CANON_GUI_MODE), dials = ce_dials_ask(list);
    if (dials != CE_DIALS_OURS && (dials == CE_DIALS_CANONS || CE_READ(CANON_DIAL_FUNCTIONS) || (mode != OVERVIEW && mode != SUBMENU)))
        return (struct ce_no){CE_NO_MODE, mode};
    return fourth_ask();
}

/* Are our four on the page behind the entry? */
CODE static uint32_t four_there(void) { return CE_READ(CANON_SUBMENU_LIST) == ce_own.values && CE_READ(LIST_COUNT) == CHOICES; }

/* ---- which values there are ---- */
CODE uint32_t ce_choices_entry(uint32_t list)
{
    const uint32_t count = ce_choices_original(list), opens = list == CANON_SUBMENU_LIST;
    if (opens)
        O.opening = 0u;
    if (O.strip || count != CANON_CHOICES) /* two in photo mode */
        return count;
    if (opens) {
        const struct ce_no no = fourth_ask();
        const uint32_t mode = CE_READ(CANON_GUI_MODE);
        O.opening = !no.why && mode >> 12 != MENUS; /* from there the page has another look and sets its value late */
        if (!O.opening)
            ce_refuse(CE_AT_CHOICES, no.why ? no : (struct ce_no){CE_NO_MODE, mode});
        return count;
    }
    const struct ce_no no = screen_ask(list);
    if (no.why) {
        if (no.why != CE_NO_MODE)
            ce_refuse(CE_AT_CHOICES, no);
        return count;
    }
    for (uint32_t i = 0u; i < CHOICES; ++i)
        CE_WRITE(ce_own.values + 4u * i, i < FOURTH ? i : CE_OWN);
    CE_WRITE(list, ce_own.values);
    return CHOICES;
}

/* ---- which one is set ---- */
/* "from": where Canon goes on. The entry of the overview page looks for the picture of the value and has none for a number of ours: it gets Canon's,
 * and the symbol behind it is ours (calm_edges_symbol.c) */
CODE uint32_t ce_value_show(uint32_t value, uint32_t from)
{
    if (value != CE_CANONS_ENHANCED || !ce_choice_read() || O.strip || O.opening || (from | 1u) == CANON_OVERVIEW_ENTRY_ASKS)
        return value;
    return screen_ask(0u).why ? value : CE_OWN;
}

/* ---- set this one ---- */
/* Gives what Canon is to store: 0, 1 or 2 */
CODE uint32_t ce_value_take(uint32_t value, uint32_t now)
{
    if (value != CE_OWN && value > CE_CANONS_ENHANCED) {
        ce_refuse(CE_AT_VALUE, (struct ce_no){CE_NO_VALUE, value});
        return now; /* what is set already */
    }
    const uint32_t before = ce_choice_read();
    if (value == CE_OWN) {
        const struct ce_no no = screen_ask(0u);
        if (no.why)
            ce_refuse(CE_AT_VALUE, no); /* what we could not check is not switched on */
        ce_choice_set(!no.why);
    } else if (!ce_overview_api.photo()) { /* in photo mode the choice rests */
        ce_choice_set(0u);
    }
    if (ce_choice_read() != before)
        ce_shown_forget();
    return value == CE_OWN ? CE_CANONS_ENHANCED : value;
}

/* The name of a value on the overview page and in Quick Control. The whole of Canon's function */
CODE uint32_t ce_name_entry(uint32_t value)
{
    if (value == CE_CANONS_ENHANCED)
        (void)ce_name_put(ce_choice_now()); /* asked for by Canon wherever this name stands on these screens, so it is never the one of before */
    if (value == CE_OWN)
        return ce_text_put().why ? 0x1578u : CE_TEXT;
    return value == 0u ? 0x13u : value == 1u ? 0x12u : value == CE_CANONS_ENHANCED ? 0x1578u : 0u;
}

/* ---- the page behind the entry ---- */
CODE static void word_put(uint32_t property, uint32_t value, uint32_t item) { ce_overview_api.data(DIALOG, property, &value, 4u, item); }

/* Enhanced and Calm Edges change places when the choice does (calm_edges_symbol.c). "now": the button that is marked, and whose choice holds when the
 * page is drawn */
CODE static uint32_t picture_find(uint32_t i, uint32_t now)
{
    if (i < CE_CANONS_ENHANCED)
        return PICTURE | (i ? 0x4A1u : 0x4A9u); /* On, Off */
    return PICTURE | ((i == FOURTH) == (now == FOURTH) ? CE_IMAGE_ENHANCED : CE_IMAGE_OTHER);
}

CODE static void picture_put(uint32_t i, uint32_t now)
{
    const uint32_t picture = picture_find(i, now);
    word_put(PROPERTY_PICTURE, picture, PICTURED(i));
    word_put(PROPERTY_PICTURE_MARKED, picture, PICTURED(i));
    ce_overview_api.picture_place(DIALOG, picture, 0u, ce_overview_api.width(DIALOG, BACK(i)), PICTURE_HEIGHT, PICTURED(i));
}

/* What Canon has done for its three when it opened the page, for the fourth; and all four to the places for four */
CODE static void four_put(uint32_t now)
{
    const uint32_t framed = ce_overview_api.framed();
    for (uint32_t i = 0u; i < CHOICES; ++i)
        CE_WRITE(ce_own.values + 4u * i, i < FOURTH ? i : CE_OWN);
    CE_WRITE(CANON_SUBMENU_LIST, ce_own.values);
    CE_WRITE(LIST_COUNT, CHOICES);
    word_put(PROPERTY_TOUCH, TOUCH, FINGER(FOURTH));
    for (uint32_t i = 0u; i < CHOICES; ++i) {
        const uint16_t items[4] = {FRAME(i), BACK(i), PICTURED(i), FINGER(i)};
        ce_overview_api.place(CANON_FOUR_PLACES + 16u * i, items);
        picture_put(i, now);
    }
    if (framed) {
        ce_overview_api.show(DIALOG, FINGER(FOURTH), 1u);
        ce_overview_api.show(DIALOG, BACK(FOURTH), 1u);
    }
    ce_overview_api.show(DIALOG, PICTURED(FOURTH), 1u);
    word_put(PROPERTY_COLOR, COLOR, PICTURED(FOURTH));
    word_put(PROPERTY_COLOR_MARKED, COLOR_MARKED, PICTURED(FOURTH));
    ce_overview_api.color(DIALOG, ce_overview_api.color_of(0u, RELEASE), FRAME(FOURTH));
    if (framed)
        ce_overview_api.color(DIALOG, FRAME_COLOR, BACK(FOURTH));
}

/* As Canon's own function, for four */
CODE static void mark(uint32_t now)
{
    const uint32_t before = CE_READ(MARKED);
    if (before != now && before < CHOICES) {
        ce_overview_api.show(DIALOG, FRAME(before), 0u);
        if (ce_overview_api.framed())
            ce_overview_api.show(DIALOG, BACK(before), 1u);
    }
    if ((before == FOURTH) != (now == FOURTH))
        picture_put(CE_CANONS_ENHANCED, now), picture_put(FOURTH, now);
    ce_overview_api.focus(DIALOG, PICTURED(now));
    ce_overview_api.show(DIALOG, FRAME(now), 1u);
    ce_overview_api.show(DIALOG, BACK(now), 0u);
    if (now == FOURTH)
        ce_overview_api.help_hide(DIALOG); /* Canon has none for ours, and the one of the button before would stay */
    ce_choice_api.text(DIALOG, NAME_PROPERTY, names[now], NAME_ITEM);
    CE_WRITE(MARKED, now);
}

CODE uint32_t ce_submenu_mark_entry(uint32_t now)
{
    const uint32_t opening = O.opening;
    O.opening = 0u;
    if (opening) {
        if (now == CE_CANONS_ENHANCED && ce_choice_read())
            now = FOURTH;
        four_put(now);
    } else if (!four_there()) {
        return ce_submenu_mark_original(now);
    }
    mark(now < CHOICES ? now : 0u);
    return 0u;
}

/* The finger is on the button that was marked before it came: when it goes up there, the page closes */
CODE static void press(void)
{
    uint32_t focus = 0u;
    ce_overview_api.help_hide(DIALOG);
    ce_overview_api.focus_read(DIALOG, &focus);
    CE_WRITE(SECOND_TAP, ce_overview_api.touched(DIALOG) == FINGER(FOURTH) && (focus & 0xFFFFu) == PICTURED(FOURTH));
}

/* A finger on the fourth button, as Canon's own function does it for its three */
CODE static void fourth_tap(uint32_t event)
{
    if (event == RELEASE) {
        ce_overview_api.sound();
        if (CE_READ(SECOND_TAP) == 1u) {
            ce_overview_api.close(FINGER(FOURTH));
            return;
        }
    }
    if (event == PRESS)
        press();
    else if (event != MOVE)
        CE_WRITE(SECOND_TAP, 0u);
    if ((event == PRESS || event == MOVE) && CE_READ(MARKED) != FOURTH) {
        mark(FOURTH);
        ce_overview_api.set(CE_ENTRY_DIGITAL_IS, CE_OWN);
    }
    ce_overview_api.color(DIALOG, ce_overview_api.color_of(0u, event), FRAME(FOURTH));
    ce_overview_api.draw(DIALOG);
}

CODE uint32_t ce_submenu_tap_entry(uint32_t item, uint32_t event)
{
    if ((item & 0xFFFFu) != FINGER(FOURTH) || !four_there())
        return ce_submenu_tap_original(item, event);
    const uint32_t known = event == PRESS || event == RELEASE || event == LEAVE || event == CANCEL || event == MOVE;
    if (known && !CE_READ(CLOSING) && ce_overview_api.touched(DIALOG) != BACK_ITEM)
        fourth_tap(event);
    return 0u;
}

#ifdef OBSERVER_FIRMWARE
const struct ce_overview_api ce_overview_api DATA = {
    (uint32_t(*)(void))CANON_PHOTO_MODE, (uint32_t(*)(uint32_t, uint32_t))CANON_SETTING_SET, (uint32_t(*)(void))CANON_BUTTONS_FRAMED,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_ITEM_SHOW, (void (*)(uint32_t, uint32_t))CANON_ITEM_FOCUS,
    (void (*)(uint32_t, uint32_t, const uint32_t *, uint32_t, uint32_t))CANON_ITEM_DATA, (void (*)(uint32_t, const uint16_t *))CANON_SUBMENU_PLACE,
    (uint32_t(*)(uint32_t, uint32_t))CANON_ITEM_WIDTH, (void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_PICTURE_PLACE,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_ITEM_COLOR, (uint32_t(*)(uint32_t, uint32_t))CANON_COLOR_OF,
    (uint32_t(*)(uint32_t))CANON_DIALOG_TOUCHED, (void (*)(uint32_t, uint32_t *))CANON_DIALOG_FOCUS, (void (*)(uint32_t))CANON_HELP_HIDE,
    (void (*)(void))CANON_TOUCH_SOUND, (void (*)(uint32_t))CANON_SUBMENU_CLOSE, (void (*)(uint32_t))CANON_DIALOG_DRAW,
};
#endif
