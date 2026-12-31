/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Opt-in --scopes (scopes.h): may the waveform unit be open, and is the plain live picture on a display that shows the diagram? Only
 * reads, at every tick anew, so each answer ends as soon as its reason is over. */
#include "scopes.h"
#ifdef R5_VIDEO_MENU
#include "video_settings.h"
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define RAM_FIRST 0x1000u
#define RAM_END 0x80000000u
/* Canon's copy of the settings for its GUI (CANON_GUI_SETTINGS) */
#define SETTING_MODE 0x1F8u /* mode dial */
#define SETTING_MODE_MOVIE 0x14u
#define SETTING_MODE_BASIC 0x32u    /* here Canon shows its basic displays on every page */
#define SETTING_MOVIE_SELECT 0x214u /* 1: movies are chosen */
#ifdef R5_VIDEO_MENU
/* CANON_SETTING_ZEBRA: Canon's zebra, four words: on, which patterns, and for each pattern the number of its level in Canon's list */
#define ZEBRA_PATTERNS 4u
#define ZEBRA_LEVEL_1 8u
#define ZEBRA_LEVEL_2 12u
#define ZEBRA_WORDS_BYTES 16u
#define ONLY_ZEBRA_1 0u
#define ONLY_ZEBRA_2 1u
#define BOTH_ZEBRAS 2u
#define LEVEL_1_LAST 18u /* 0 to 18: 5 to 95 % */
#define LEVEL_2_FIRST 10u /* 10 to 20: 50 to 100 % */
#define LEVEL_2_LAST 20u
#endif
/* CANON_LIVE_VIEW_OVER: what stands over the live picture */
#define OVER_QUICK_CONTROL 3u
#define OVER_MESSAGE 61u
#define DISPLAY_REAR 0u
#define DISPLAY_FINDER 1u /* higher numbers are displays on a cable */
#define ASKED_FOR_4K 4u   /* bit of CANON_DISPLAY_MEMORY_USE: 4K over HDMI */
#define INFO_PAGE_COUNT 4u
/* From CANON_MOVIE_RECORDER to the level of the recording buffer, 0 to 100 */
#define RECORDER_MAIN 0x28u
#define MAIN_BUFFER 0x2304u
/* CANON_DVCTRL + CANON_PICTURE_ON_DISPLAY: Canon's record of the picture on the rear screen */
#define PICTURE_CURVE 0xCu
#ifdef R5_VIDEO_MENU
#define FINDER_PICTURE 36u /* the viewfinder's record comes next */
#define DISPLAY scopes_state.display /* one answer for the whole tick: Canon can go to the other display at any moment */
#else
#define FINDER_PICTURE 0u
#define DISPLAY word(CANON_DISPLAY_DEVICE)
#endif
#define CURVE_CANON_LOG 2u
#define CURVE_HDR_PQ 3u
#define CURVE_CANON_LOG_3 5u
#define BUFFER_MOST 75u

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

CODE uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes)
{
    return !(pointer & 3u) && pointer >= RAM_FIRST && pointer <= RAM_END - bytes;
}

CODE static uint32_t movie_mode(uint32_t settings)
{
    return word(settings + SETTING_MODE) == SETTING_MODE_MOVIE || word(settings + SETTING_MOVIE_SELECT) == 1u;
}

/* The camera's recorder comes first: when its buffer is nearly full, the unit leaves it the memory until the clip has ended. */
CODE static uint32_t clip_needs_all(void)
{
    if (!word(CANON_RECORDING_STATE)) {
        scopes_state.clip_stop = 0u;
        return 0u;
    }
    const uint32_t recorder = word(CANON_MOVIE_RECORDER);
    const uint32_t main = scopes_pointer_ok(recorder, RECORDER_MAIN + 4u) ? word(recorder + RECORDER_MAIN) : 0u;
    if (scopes_pointer_ok(main, MAIN_BUFFER + 4u) && word(main + MAIN_BUFFER) > BUFFER_MOST)
        scopes_state.clip_stop = 1u;
    return scopes_state.clip_stop;
}

/* 1: one of the pages that INFO goes through, and all of its displays are switched off in Canon's menu. Two words for each page:
 * is it in use, and which displays are on. */
CODE static uint32_t info_page_empty(uint32_t settings)
{
#ifdef R5_VIDEO_MENU
    if (DISPLAY != DISPLAY_REAR) /* these are the pages of the rear screen */
        return 0u;
#endif
    const uint32_t page = word(CANON_INFO_PAGE);
    if (page >= INFO_PAGE_COUNT || word(CANON_INFO_PAGES + 8u * page) != 1u || word(CANON_INFO_PAGES + 8u * page + 4u))
        return 0u;
    return word(settings + SETTING_MODE) != SETTING_MODE_BASIC && word(settings + CANON_SETTING_ALWAYS_BASIC) != 1u;
}

#ifdef R5_QUICK_ROW
CODE uint32_t scopes_clean_page(void)
{
    const uint32_t settings = word(CANON_GUI_SETTINGS);
    return scopes_pointer_ok(settings, CANON_SETTING_ALWAYS_BASIC + 4u) && info_page_empty(settings);
}
#endif

/* The display in use has a diagram: the rear screen, and with --video-menu each of the two on which it was switched on */
CODE static uint32_t display_has_one(uint32_t display)
{
#ifdef R5_VIDEO_MENU
    return display <= DISPLAY_FINDER && video_setting_is(display == DISPLAY_FINDER ? VIDEO_SET_SCOPE_FINDER : VIDEO_SET_SCOPE_REAR, VIDEO_ON);
#else
    return display == DISPLAY_REAR;
#endif
}

CODE static uint32_t plain_picture(uint32_t settings)
{
    const uint32_t over = word(CANON_LIVE_VIEW_OVER);
    return display_has_one(DISPLAY) && !word(CANON_GUI_MODE) && over != OVER_QUICK_CONTROL && over != OVER_MESSAGE &&
           word(CANON_LIVE_VIEW_MAGNIFICATION) == 1u && !info_page_empty(settings);
}

/* What the user has set, or the camera's state, that rules the diagram out: enum scopes_hindrance, 0 for nothing */
CODE static uint32_t hindrance(uint32_t settings)
{
    if (word(CANON_CAMERA_HEAT))
        return SCOPES_HOT;
    if (word(CANON_DISPLAY_OUTPUT) > DISPLAY_FINDER || (word(CANON_DISPLAY_MEMORY_USE) & ASKED_FOR_4K))
        return SCOPES_CABLE;
    return scopes_pointer_ok(settings, CANON_SETTING_ALWAYS_BASIC + 4u) && movie_mode(settings) ? SCOPES_NOTHING : SCOPES_PHOTOS;
}

/* Read at each map anew. Without a record, or with an unknown number, it counts as the normal picture. */
CODE uint32_t scopes_signal(void)
{
    const uint32_t control = word(CANON_DVCTRL);
    if (!scopes_pointer_ok(control, CANON_PICTURE_ON_DISPLAY + FINDER_PICTURE + PICTURE_CURVE + 4u))
        return SCOPES_SIGNAL_NORMAL;
#ifdef R5_VIDEO_MENU
    const uint32_t picture = CANON_PICTURE_ON_DISPLAY + (DISPLAY == DISPLAY_FINDER ? FINDER_PICTURE : 0u);
#else
    const uint32_t picture = CANON_PICTURE_ON_DISPLAY;
#endif
    const uint32_t curve = word(control + picture + PICTURE_CURVE) & 0xFFu; /* a byte, as in false_color.c */
    if (curve == CURVE_HDR_PQ)
        return SCOPES_SIGNAL_PQ;
    return curve == CURVE_CANON_LOG || curve == CURVE_CANON_LOG_3 ? SCOPES_SIGNAL_LOG : SCOPES_SIGNAL_NORMAL;
}

#ifdef R5_VIDEO_MENU
/* Read at each map anew, so a word that is wrong for a while leaves out its line for as long. Whether the stripes are on does not count: the line
 * shows where they would begin. */
CODE void scopes_zebra(uint32_t percent[2])
{
    const uint32_t settings = word(CANON_GUI_SETTINGS), zebra = settings + CANON_SETTING_ZEBRA;
    percent[0] = percent[1] = 0u;
    if (!scopes_pointer_ok(settings, CANON_SETTING_ZEBRA + ZEBRA_WORDS_BYTES))
        return;
    const uint32_t patterns = word(zebra + ZEBRA_PATTERNS), first = word(zebra + ZEBRA_LEVEL_1), second = word(zebra + ZEBRA_LEVEL_2);
    if ((patterns == ONLY_ZEBRA_1 || patterns == BOTH_ZEBRAS) && first <= LEVEL_1_LAST)
        percent[0] = 5u * first + 5u;
    if ((patterns == ONLY_ZEBRA_2 || patterns == BOTH_ZEBRAS) && second >= LEVEL_2_FIRST && second <= LEVEL_2_LAST)
        percent[1] = 5u * second;
}
#endif

CODE uint32_t scopes_view(void)
{
#ifdef R5_VIDEO_MENU
    DISPLAY = word(CANON_DISPLAY_DEVICE);
#endif
    const uint32_t settings = word(CANON_GUI_SETTINGS), stop = clip_needs_all(), hindered = hindrance(settings);
    scopes_state.hindered = hindered ? hindered : scopes_state.trouble; /* for the entry in Canon's menu */
    if (hindered || stop || word(CANON_ERROR_NUMBER))
        return 0u;
#ifdef R5_VIDEO_MENU
    if (plain_picture(settings) && DISPLAY == DISPLAY_FINDER)
        return SCOPES_MAY_OPEN | SCOPES_VISIBLE | SCOPES_ON_FINDER;
#endif
    return SCOPES_MAY_OPEN | (plain_picture(settings) ? SCOPES_VISIBLE : 0u);
}
