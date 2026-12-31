/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The choices for this look: those of the pages in Canon's menu, or the start values of an image without them. */
#include "markers.h"
#ifdef R5_VIDEO_MENU
#include "video_settings.h"
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#ifdef R5_VIDEO_MENU
CODE static uint16_t setting(uint32_t which)
{
    return (uint16_t)video_setting_used(which);
}

CODE static uint16_t number(uint32_t which)
{
    return (uint16_t)video_marker_used(which); /* a negative one is itself again in its place */
}

/* The lists of the menu have the order of the values in markers.h */
CODE void markers_choices(struct markers_settings *settings)
{
    volatile struct markers_settings *to = settings; /* keep the compiler from calling memcpy */
    to->show = setting(VIDEO_SET_MARKERS);
    to->center = setting(VIDEO_SET_MARKER_CENTER);
    to->center_type = setting(VIDEO_SET_MARKER_CENTER_TYPE);
    to->horizontal = setting(VIDEO_SET_MARKER_HORIZONTAL);
    to->vertical = setting(VIDEO_SET_MARKER_VERTICAL);
    to->grid = setting(VIDEO_SET_MARKER_GRID);
    to->aspect = setting(VIDEO_SET_MARKER_ASPECT);
    to->safe = setting(VIDEO_SET_MARKER_SAFE);
    to->safe_on_aspect = setting(VIDEO_SET_MARKER_SAFE_BASIS);
    to->safe_percent = setting(VIDEO_SET_MARKER_SAFE_PERCENT);
    to->ratio.choice = setting(VIDEO_SET_MARKER_RATIO);
    to->ratio.wide = number(VIDEO_MARKER_WIDE);
    to->ratio.high = number(VIDEO_MARKER_HIGH);
    for (uint32_t i = 0u; i < MARKERS_USERS; ++i) {
        volatile struct markers_user *u = &to->user[i];
        const uint32_t list = VIDEO_SET_OF_USER * i, typed = VIDEO_MARKER_OF_USER * i;
        u->colour = setting(VIDEO_SET_USER_COLOUR + list);
        u->size_by = setting(VIDEO_SET_USER_SIZE + list);
        u->area = setting(VIDEO_SET_USER_AREA + list);
        u->magnification = number(VIDEO_MARKER_MAGNIFICATION + typed);
        u->width = number(VIDEO_MARKER_WIDTH + typed);
        u->height = number(VIDEO_MARKER_HEIGHT + typed);
        u->ratio.choice = setting(VIDEO_SET_USER_RATIO + list);
        u->ratio.wide = number(VIDEO_MARKER_USER_WIDE + typed);
        u->ratio.high = number(VIDEO_MARKER_USER_HIGH + typed);
        u->place_by = setting(VIDEO_SET_USER_PLACE + list);
        u->x = (int16_t)number(VIDEO_MARKER_X + typed);
        u->y = (int16_t)number(VIDEO_MARKER_Y + typed);
        u->left = (int16_t)number(VIDEO_MARKER_LEFT + typed);
        u->top = (int16_t)number(VIDEO_MARKER_TOP + typed);
    }
}
#else
CODE static void ratio(volatile struct markers_ratio *to, const struct markers_ratio *from)
{
    to->choice = from->choice;
    to->wide = from->wide;
    to->high = from->high;
}

CODE void markers_choices(struct markers_settings *settings)
{
    volatile struct markers_settings *to = settings; /* keep the compiler from calling memcpy */
    const struct markers_settings *from = &markers_start;
    to->show = from->show;
    to->center = from->center;
    to->center_type = from->center_type;
    to->horizontal = from->horizontal;
    to->vertical = from->vertical;
    to->grid = from->grid;
    to->aspect = from->aspect;
    to->safe = from->safe;
    to->safe_on_aspect = from->safe_on_aspect;
    to->safe_percent = from->safe_percent;
    ratio(&to->ratio, &from->ratio);
    for (uint32_t i = 0u; i < MARKERS_USERS; ++i) {
        volatile struct markers_user *u = &to->user[i];
        const struct markers_user *start = &from->user[i];
        u->colour = start->colour;
        u->size_by = start->size_by;
        u->area = start->area;
        u->magnification = start->magnification;
        u->width = start->width;
        u->height = start->height;
        ratio(&u->ratio, &start->ratio);
        u->place_by = start->place_by;
        u->x = start->x;
        u->y = start->y;
        u->left = start->left;
        u->top = start->top;
    }
}
#endif
