/* SPDX-License-Identifier: GPL-2.0-or-later */
/* calm_edges: how far the picture may be bent, see calm_edges_part.h: a limit for each axis, and the corners, which must not leave the picture that is there. */
#include "calm_edges_part.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define LEAK_LIMIT 100u                         /* 1/1000 Hz at the limit, grows with the square from 3/4 of it on. More of it moves the edges during a slow turn */
#define OVER_MOST 563u                          /* it ends at 1.3 of the limit: 0.48 Hz */
#define LOAD_MOST (CALM_EDGES_ONE * CALM_EDGES_ONE)
#define POINTS_MOST 8192u                       /* more than half the width of any picture */
#define NEED_MOST 0x1FFFFF

/* Soft limit, its leak (step E7) */
CODE uint32_t calm_edges_limit_leak(int32_t value, int32_t limit)
{
    uint32_t size = (uint32_t)(value < 0 ? -value : value), most = (uint32_t)limit, knee = most - (most >> 2);
    if (size <= knee)
        return 0u;
    uint32_t over = size - knee < most ? size - knee : most;
    over = calm_edges_divide(over << 10, most);  /* 256 at the limit */
    over = over < OVER_MOST ? over : OVER_MOST;
    return LEAK_LIMIT * (over * over) >> 16;
}

/* Soft limit (step E7) */
CODE int32_t calm_edges_limit_soften(int32_t value, int32_t limit)
{
    int32_t size = value < 0 ? -value : value, knee = limit - (limit >> 2);
    if (size >= knee + (limit >> 1))
        size = limit;
    else if (size > knee) {
        uint32_t over = (uint32_t)(size - knee);
        size -= (int32_t)calm_edges_divide(over * over, (uint32_t)limit);
    }
    return value < 0 ? -size : size;
}

/* One edge for one corner. The picture unit takes the point at / (1 - need) for this corner; that must lie inside the source.
 * @param at place of the corner in x or y without the bending, from the center point, 1/256 point @param room from there to the edge of the source
 * @param need how much the bending shortens the divisor there, 2^20 = 1; above 0 */
CODE static uint32_t calm_edges_edge_load(int32_t at, int32_t room, int32_t need)
{
    int32_t free = room - (at < 0 ? -at : at);
    if (free <= 0)
        return LOAD_MOST;                       /* Canon's shift alone uses all of it */
    uint32_t part = calm_edges_divide((uint32_t)free << 8, (uint32_t)room >> 8);            /* 65536 = 1 */
    uint32_t load = calm_edges_divide((uint32_t)need << 10, part << 4 | 1u);
    return load < LOAD_MOST ? load : LOAD_MOST;
}

/* one corner: the larger load of the two edges that meet there */
CODE static uint32_t calm_edges_point_load(const struct calm_edges_picture *picture, int32_t x, int32_t y, int32_t need)
{
    uint32_t load = 0u;
    for (uint32_t a = 0u; a < CALM_EDGES_AXES; a++) {
        const int32_t *row = &picture->matrix[CALM_EDGES_MATRIX_X_BY_X + 3u * a];
        int32_t center = picture->matrix[CALM_EDGES_MATRIX_CENTER_X + a];
        int64_t at = ((int64_t)row[0] * x + (int64_t)row[1] * y) / 0x20000 + row[2];       /* 2^25 = 1, and 1/256 point */
        int32_t place = calm_edges_number_limit(at, (int32_t)(4u * POINTS_MOST) * 256);
        int32_t room = (int32_t)picture->source[a] - (place < 0 ? -center : center);
        uint32_t one = room <= 0 ? LOAD_MOST : calm_edges_edge_load(place, room * 256, need);
        load = one > load ? one : load;
    }
    return load;
}

/* Room of the corners (step E8) */
CODE uint32_t calm_edges_corner_load(const struct calm_edges_picture *picture, int32_t bend_x, int32_t bend_y)
{
    uint32_t load = 0u;
    for (uint32_t corner = 0u; corner < 4u; corner++) {
        int32_t x = (int32_t)picture->output[0], y = (int32_t)picture->output[1];
        x = (corner & 1u ? -x : x) - picture->matrix[CALM_EDGES_MATRIX_CENTER_X];
        y = (corner & 2u ? -y : y) - picture->matrix[CALM_EDGES_MATRIX_CENTER_Y];
        int64_t need = -((int64_t)bend_x * x + (int64_t)bend_y * y) / 1024;                 /* a word is 1/2^30 for each point */
        if (need <= 0)
            continue;                           /* this corner moves inwards */
        uint32_t one = calm_edges_point_load(picture, x, y, calm_edges_number_limit(need, NEED_MOST));
        load = one > load ? one : load;
    }
    return load + (load >> 3) + (load >> 6);    /* 8/7: aim at 7/8 of the room */
}
