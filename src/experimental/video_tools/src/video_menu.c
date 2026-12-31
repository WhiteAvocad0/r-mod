/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The two entries of Canon's Setup menu that choose the diagram and the framing lines (video_menu.h). Everything here runs on
 * Canon's task of the menu. */
#include "scopes.h"
#include "video_menu.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
const struct video_menu_api video_menu_api DATA = {
    native_read,
    (uint32_t(*)(uint32_t))CANON_MENU_DIALOG_OF_PAGE,
    (const uint32_t *(*)(uint32_t))CANON_MENU_ROW,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_MENU_NAME_ROW,
    (void (*)(uint32_t))CANON_DIALOG_DRAW,
};
#endif

/* ---- the names ----
 * Whole texts, one for each case: Canon copies them while the page is built, and nobody ever writes them. The longest has 30
 * letters, as many as Canon's own translations of the first entry. */
#define TEXT_BYTES 32u
#define NAMES(name)                                                                                                             \
    {                                                                                                                           \
        "Scope: " name, name ": movie mode only", name ": not with HDMI", name ": camera too hot", name ": not in 8K/4K 100p",  \
            name ": fault, retrying"                                                                                             \
    }
static const char scope_names[4][SCOPES_HINDRANCES][TEXT_BYTES] DATA = {
    {"Scope: Off", "Scope: Off", "Scope: Off", "Scope: Off", "Scope: Off", "Scope: Off"},
    NAMES("Waveform"),
    NAMES("RGB parade"),
    NAMES("Vectorscope"),
};
#if defined(R5_MARKERS) && R5_MARKERS
static const char markers_names[2][TEXT_BYTES] DATA = {"Markers: Off", "Markers: On"};
#endif

#define S video_choice_state

/* The menu can be opened before the file with the choice was read. Then the default stands there. */
CODE static uint32_t choice_now(void)
{
    const uint32_t choice = S.choice;
    return choice ? choice : VIDEO_DEFAULT;
}

CODE const char *video_menu_text(uint32_t text)
{
    if (text == CANON_TEXT_ID_MANUAL_URL) {
        const uint32_t hindered = scopes_state.hindered; /* the worker looks every 20 ms, in the menu too */
        const uint32_t scope = choice_now() & VIDEO_SCOPE;
        S.named_scope = scope + 1u;
        return scope_names[scope][hindered < SCOPES_HINDRANCES ? hindered : 0u];
    }
#if defined(R5_MARKERS) && R5_MARKERS
    if (text == CANON_TEXT_ID_CERTIFICATION_LOGO) {
        const uint32_t on = choice_now() & VIDEO_MARKERS ? 1u : 0u;
        S.named_markers = on + 1u;
        return markers_names[on];
    }
#endif
    return 0;
}

/* ---- SET ----
 * The file can be read while the page is open, and then the name on the screen is still the default. SET goes on from what the user
 * sees: when that is not the choice any more, it only puts the right name there, and the next SET changes it. */
#define ENTRY_NUMBER 0x7FFFFFFFu /* Canon leaves out the first bit too */

/* Canon asks for the names only when it builds a page. So the row gets its name again here, and is drawn: with the same two calls
 * that Canon makes then. Canon holds the picture while an entry is started, and shows the change right after it. */
CODE static void name_again(uint32_t entry)
{
    const uint32_t dialog = video_menu_api.dialog(video_menu_api.read(CANON_MENU_PAGE_STARTED));
    if (!dialog)
        return; /* started from somewhere else than a page of the menu: the next page has the name */
    for (uint32_t n = 0u; n < VIDEO_MENU_ROWS; ++n) {
        const uint32_t *row = video_menu_api.row(n);
        if ((row[0] & ENTRY_NUMBER) == entry) {
            video_menu_api.name(dialog, row[1] & 0xFFFFu, row[0]);
            video_menu_api.draw(dialog);
            return;
        }
    }
}

CODE uint32_t video_menu_next_scope(void)
{
    uint32_t now = S.choice, next;
    do { /* in one step, because the worker can put in the choice of the file at the same moment. Then all is asked again */
        const uint32_t from = now ? now : VIDEO_DEFAULT;
        if (S.named_scope && S.named_scope != (from & VIDEO_SCOPE) + 1u)
            break;
        next = (from & ~VIDEO_SCOPE) | ((from + 1u) & VIDEO_SCOPE) | VIDEO_SCOPE_SET;
    } while (!__atomic_compare_exchange_n(&S.choice, &now, next, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    S.named_scope = (choice_now() & VIDEO_SCOPE) + 1u;
    name_again(CANON_MENU_ENTRY_MANUAL_URL);
    return VIDEO_NOT_STARTED; /* no page was opened: Canon goes on with the menu as it is */
}

#if defined(R5_MARKERS) && R5_MARKERS
CODE uint32_t video_menu_next_markers(void)
{
    uint32_t now = S.choice, next;
    do {
        const uint32_t from = now ? now : VIDEO_DEFAULT;
        if (S.named_markers && S.named_markers != (from & VIDEO_MARKERS ? 2u : 1u))
            break;
        next = (from ^ VIDEO_MARKERS) | VIDEO_MARKERS_SET;
    } while (!__atomic_compare_exchange_n(&S.choice, &now, next, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    S.named_markers = choice_now() & VIDEO_MARKERS ? 2u : 1u;
    name_again(CANON_MENU_ENTRY_CERTIFICATION_LOGO);
    return VIDEO_NOT_STARTED;
}
#endif

/* Canon looks up here what an entry starts: its number, three words with conditions, and the function. Ours has no condition, as
 * Canon's records of the two entries. */
CODE uint32_t video_menu_record(uint32_t entry, uint32_t *record)
{
    uint32_t (*start)(void) = 0;
    entry &= ENTRY_NUMBER;
    if (entry == CANON_MENU_ENTRY_MANUAL_URL)
        start = video_menu_next_scope;
#if defined(R5_MARKERS) && R5_MARKERS
    if (entry == CANON_MENU_ENTRY_CERTIFICATION_LOGO)
        start = video_menu_next_markers;
#endif
    if (!start)
        return 0u;
    record[0] = entry;
    record[1] = record[2] = record[3] = 0u;
    record[4] = (uint32_t)(uintptr_t)start;
    return 1u;
}
