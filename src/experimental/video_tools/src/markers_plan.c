/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Opt-in --marker-lines and --marker-frame (markers.h): where the lines go. Numbers in, numbers out: this file reads no
 * memory of Canon's and draws nothing. The processor has no divide instruction and no library is linked, so every
 * division here is by a constant, which the compiler turns into a multiplication. */
#include "markers.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif
#if !defined(R5_MARKER_LINES) || !defined(R5_MARKER_FRAME)
#error "R5_MARKER_LINES and R5_MARKER_FRAME say which lines this image has"
#endif
#if R5_MARKER_LINES < 0 || R5_MARKER_LINES > 3 || (R5_MARKER_FRAME && (R5_MARKER_FRAME < 500 || R5_MARKER_FRAME > 3000))
#error "unknown lines, or a frame narrower than 1:2 or wider than 3:1"
#endif

#define THICKNESS 2u   /* of a line, and */
#define CROSS 30u      /* length of both lines of the cross: in pixels of a display that is */
#define LOOK_HIGH 540u /* so many pixels high */

/* The list while it is made, with what every line needs to know about the picture */
struct sheet {
    struct markers_box *boxes;
    uint32_t count;
    int32_t left, top, right, bottom; /* edges of the picture; right and bottom are the first pixel behind it */
    int32_t middle_x, middle_y;
    int32_t half; /* half the thickness of a line */
};

/* Half of a length on this display. The whole length is the nearest even number, so that it has a middle. */
CODE static int32_t half_length(uint32_t length, uint32_t display_high)
{
    /* length * display_high / LOOK_HIGH / 2, rounded to the nearest: add half of the divisor first */
    uint32_t half = (length * display_high + LOOK_HIGH) / (2u * LOOK_HIGH);
    return half ? (int32_t)half : 1;
}

/* Adds one line, cut at the edges of the picture. Nothing is added when nothing is left of it. */
CODE static void add_box(struct sheet *s, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (left < s->left)
        left = s->left;
    if (top < s->top)
        top = s->top;
    if (right > s->right)
        right = s->right;
    if (bottom > s->bottom)
        bottom = s->bottom;
    if (left >= right || top >= bottom)
        return;
    struct markers_box *box = &s->boxes[s->count++];
    box->x = (uint16_t)left;
    box->y = (uint16_t)top;
    box->w = (uint16_t)(right - left);
    box->h = (uint16_t)(bottom - top);
}

#if R5_MARKER_FRAME || (R5_MARKER_LINES & 2)
/* Two upright lines through the whole picture, as far left of its middle as right of it */
CODE static void add_upright_pair(struct sheet *s, int32_t distance)
{
    add_box(s, s->middle_x - distance - s->half, s->top, s->middle_x - distance + s->half, s->bottom);
    add_box(s, s->middle_x + distance - s->half, s->top, s->middle_x + distance + s->half, s->bottom);
}

/* Two level lines through the whole picture, as far above its middle as below it */
CODE static void add_level_pair(struct sheet *s, int32_t distance)
{
    add_box(s, s->left, s->middle_y - distance - s->half, s->right, s->middle_y - distance + s->half);
    add_box(s, s->left, s->middle_y + distance - s->half, s->right, s->middle_y + distance + s->half);
}
#endif

#if R5_MARKER_FRAME
/* The edges of the largest part of the picture that has the chosen ratio. Only two of its four edges lie inside the
 * picture, and only these are drawn. */
CODE static void add_frame(struct sheet *s, uint32_t w, uint32_t h)
{
    /* w / h against the ratio, multiplied out. In thousandths a picture of 1600 x 1200 stays far below 32 bits. */
    uint32_t have = 1000u * w, want = R5_MARKER_FRAME * h;
    uint32_t difference = have > want ? have - want : want - have;
    if (50u * difference <= want)
        return; /* the picture itself has this ratio, but for two percent: lines on its very edge would say nothing */
    if (have > want)
        add_upright_pair(s, (int32_t)(want / 2000u)); /* too wide: the height stays, the sides come in */
    else
        add_level_pair(s, (int32_t)(have / (2u * R5_MARKER_FRAME)));
}
#endif

CODE uint32_t markers_plan(const struct markers_picture *picture, struct markers_box *boxes)
{
    /* Field by field, because the image has no memset */
    struct sheet s;
    s.boxes = boxes;
    s.count = 0u;
    s.left = (int32_t)picture->x;
    s.top = (int32_t)picture->y;
    s.right = (int32_t)(picture->x + picture->w);
    s.bottom = (int32_t)(picture->y + picture->h);
    s.middle_x = (int32_t)(picture->x + picture->w / 2u);
    s.middle_y = (int32_t)(picture->y + picture->h / 2u);
    s.half = half_length(THICKNESS, picture->canvas_h);

#if R5_MARKER_FRAME
    add_frame(&s, picture->w, picture->h);
#endif
#if R5_MARKER_LINES & 2 /* MARKERS_GRID: the lines at the thirds lie a sixth to each side of the middle */
    add_upright_pair(&s, (int32_t)(picture->w / 6u));
    add_level_pair(&s, (int32_t)(picture->h / 6u));
#endif
#if R5_MARKER_LINES & 1 /* MARKERS_CENTER */
    int32_t arm = half_length(CROSS, picture->canvas_h);
    add_box(&s, s.middle_x - arm, s.middle_y - s.half, s.middle_x + arm, s.middle_y + s.half);
    add_box(&s, s.middle_x - s.half, s.middle_y - arm, s.middle_x + s.half, s.middle_y + arm);
#endif
    return s.count;
}
