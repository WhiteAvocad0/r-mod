/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Part of --scopes with --video-menu: how the diagram looks, as it was chosen on R Mod's pages in Canon's menu. scopes_plan_make() has written the
 * usual words for the unit and the layer; here some of them are changed. Numbers only: nothing is read from the camera.
 *
 *   waveform     size, place, one trace or three signals side by side, a spot, one line of the picture, and which range of levels fills the height
 *   vectorscope  size, place, a spot, and how much its middle is enlarged
 *   both         the display, and how much of the picture they hide */
#include "scopes.h"
#include "video_line.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* Where a diagram may stand on a display, in its points: from "left" to "right", and its middle at half the height of the live picture.
 * Rear screen: 1024 x 682 points, picture 1024 x 576 from line 53 on. Canon's symbols end in column 119 at the left and begin at about 905 at
 * the right. Viewfinder: 1600 x 1200, picture 1408 x 792 from 96, 204 on; Canon's symbols beside a diagram end in column 99.
 *
 * On the rear screen each diagram begins 4 points after a multiple of 16, whatever its width; only Fullscreen stands exactly in the middle. At
 * multiples of 8 a waveform of half the width had a narrow gap in each 8 points; at such a place it was seen without gaps on an EOS R5 with 2.2.1.
 * In the viewfinder nobody has looked for the gaps yet; there it begins at multiples of 8. */
static const struct { uint32_t left, right, middle, middle_x; } displays[2] DATA = {{132u, 900u, 341u, 512u}, {176u, 1480u, 600u, 800u}};

/* How the layer enlarges the cells of the map: a bit each for twice, four times, half; bits 0, 2, 4 the height, 1, 3, 5 the width */
static const uint8_t waveform_enlarge[] DATA = {0x20u, 0x01u, 0x06u};   /* normal: half as wide; 2x: twice as high; fullscreen: twice as wide, four times as high */
static const uint8_t vector_enlarge[] DATA = {0u, 0x03u, 0x0Cu};        /* once, twice, four times in both */

static const uint8_t opacities[] DATA = {153u, 255u, 204u, 153u, 102u, 51u}; /* of 255: standard, then 100, 80, 60, 40, 20 % */
static const uint8_t percents[] DATA = {0u, 15u, 30u, 45u, 50u, 60u, 75u};
#define PERCENT_TWICE 50u /* above it the half of the levels does not fit, and Canon's function stops the camera */
#define VECTOR_CELLS 256u

/* The unit counts the middle of the picture a second time, for the same diagram, and gives these cells the value 255, which is a colour of its own.
 * Both sizes of the live picture have the square in the same place; scopes_marks.c shows it there. */
CODE static void spot(struct scopes_plan *plan)
{
    static const uint16_t edges[4] DATA = {SCOPES_SPOT_LEFT, SCOPES_SPOT_RIGHT, SCOPES_SPOT_TOP, SCOPES_SPOT_BOTTOM};
    uint32_t *const second = plan->colour + 5; /* behind the display and the background */
    plan->spot = SCOPES_SPOT_ON;
    for (uint32_t i = 0u; i < 4u; ++i)
        plan->edges[i] = (uint32_t)edges[i] << (plan->area[2] > SCOPES_SPOT_COLUMNS);
    second[0] = 255u; /* red */
    second[1] = second[2] = 0u;
}

/* The unit counts a quarter as before; the gain shows the middle of the map in the same window, and each cell larger. A larger size makes the window and
 * each cell twice as large. */
CODE static void vectorscope(struct scopes_plan *plan)
{
    uint32_t *const layer = plan->layer;
    const uint32_t larger = video_setting_used(VIDEO_SET_VECTOR_SIZE) != VIDEO_NORMAL;
    uint32_t gain = video_setting_used(VIDEO_SET_VECTOR_GAIN);
    if (larger && gain == VIDEO_GAIN_FOUR) /* whatever the settings say: see video_setting_values() */
        gain = VIDEO_GAIN_NONE;
    const uint32_t cells = VECTOR_CELLS >> gain;
    layer[6] = layer[7] = (VECTOR_CELLS - cells) / 2u;
    layer[10] = layer[11] = cells;
    layer[12] = vector_enlarge[gain + larger];
    if (video_setting_used(VIDEO_SET_VECTOR_TYPE) == VIDEO_VECTOR_SPOT)
        spot(plan);
}

/* Y, Pb and Pr in place of red, green and blue: how bright, how much blue, how much red. In their usual colours */
CODE static void ypbpr(struct scopes_plan *plan)
{
    plan->area[6] = SCOPES_YPBPR;
    uint32_t *quarter = plan->colour + 9; /* behind the display, the background and the lines */
    for (uint32_t i = 0u; i < 3u; ++i, quarter += 4) {
        quarter[0] = i == 2u ? 255u : 0u;
        quarter[1] = i == 0u ? 255u : 0u;
        quarter[2] = i == 1u ? 255u : 0u;
    }
}

/* Which part of the levels fills the height. The unit counts all that is darker into the lowest line, where it would look like a dark part of
 * the picture, so this line is not shown. */
CODE static void range_of_levels(struct scopes_plan *plan)
{
    const uint32_t gain = video_setting_used(VIDEO_SET_WAVEFORM_GAIN);
    uint32_t percent = percents[video_setting_used(VIDEO_SET_WAVEFORM_LEVEL)];
    if (!gain)
        return;
    if (gain != VIDEO_GAIN_FOUR && percent > PERCENT_TWICE) /* whatever the settings say: see PERCENT_TWICE */
        percent = PERCENT_TWICE;
    plan->levels[0] = gain;
    plan->levels[1] = percent;
    plan->layer[11] -= 1u;
}

CODE static void waveform(struct scopes_plan *plan, uint32_t scope)
{
    const uint32_t type = video_setting_used(VIDEO_SET_WAVEFORM_TYPE);
    if (scope == SCOPES_PARADE && type == VIDEO_TYPE_YPBPR)
        ypbpr(plan);
    if (scope == SCOPES_WAVEFORM && type == VIDEO_TYPE_SPOT)
        spot(plan);
    if (scope == SCOPES_WAVEFORM && type == VIDEO_TYPE_ONE_LINE) {
        plan->area[6] = SCOPES_ONE_LINE;
        plan->line = video_line_number(video_settings_state.line_used, plan->area[3]);
    }
    range_of_levels(plan);
    plan->layer[12] = waveform_enlarge[video_setting_used(VIDEO_SET_WAVEFORM_SIZE)];
}

/* What the lines of a waveform stand for. HDR PQ gives each brightness a code of its own, so there they can stand at brightnesses too */
CODE uint32_t scopes_look_signal(uint32_t signal)
{
    return signal == SCOPES_SIGNAL_PQ && video_setting_used(VIDEO_SET_WAVEFORM_HDR_SCALE) == VIDEO_SCALE_NITS ? SCOPES_SIGNAL_PQ_NITS : signal;
}

/* Width and height of the diagram on the display. The line that range_of_levels() leaves out counts too, so the place stays the same. */
CODE void scopes_look_size(const struct scopes_plan *plan, uint32_t size[2])
{
    const uint32_t larger = plan->layer[12], lines = (plan->layer[11] + 1u) & ~1u;
    size[0] = plan->layer[10] << (larger >> 1 & 1u) << (larger >> 2 & 2u) >> (larger >> 5 & 1u);
    size[1] = lines << (larger & 1u) << (larger >> 1 & 2u);
}

#ifdef R5_QUICK_ROW
/* The live picture on the rear screen, with some points left free at each side */
#define FREE_LEFT 4
#define FREE_RIGHT 1012
#define FREE_TOP 56
#define FREE_BOTTOM 628

CODE static uint32_t inside(int32_t at, int32_t first, int32_t last)
{
    return (uint32_t)(at < first ? first : at > last ? last : at);
}

/* The corner of a diagram whose middle is to be at x, y: all of it stays inside the picture, and it begins at a column as the others do */
CODE static void free_corner(const uint32_t size[2], int32_t x, int32_t y, uint32_t corner[2])
{
    const int32_t width = (int32_t)size[0], height = (int32_t)size[1];
    corner[0] = (inside(x - width / 2, FREE_LEFT, FREE_RIGHT - width) & ~15u) + 4u;
    corner[1] = inside(y - height / 2, FREE_TOP, FREE_BOTTOM - height) & ~3u;
}

CODE uint32_t scopes_look_free(const struct scopes_plan *plan, int32_t x, int32_t y)
{
    uint32_t size[2], corner[2];
    scopes_look_size(plan, size);
    free_corner(size, x, y, corner);
    return VIDEO_PLACE(corner[0] + size[0] / 2u, corner[1] + size[1] / 2u);
}
#endif

/* Fullscreen stands in the middle of the live picture, the others where the user has moved them, or at the right or left */
CODE void scopes_look_place(struct scopes_plan *plan, uint32_t scope)
{
    const uint32_t vector = scope == SCOPES_VECTORSCOPE, finder = plan->layer[0];
    uint32_t size[2], *const corner = plan->layer + 8;
    scopes_look_size(plan, size);
    corner[1] = displays[finder].middle - size[1] / 2u;
    if (video_setting_used(vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) == VIDEO_FULLSCREEN) {
        corner[0] = displays[finder].middle_x - size[0] / 2u;
        return;
    }
#ifdef R5_QUICK_ROW
    const uint32_t place = finder ? 0u : video_place(vector);
    if (place) {
        free_corner(size, (int32_t)VIDEO_PLACE_X(place), (int32_t)VIDEO_PLACE_Y(place), corner);
        return;
    }
#endif
    const uint32_t left = video_setting_used(vector ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE);
    corner[0] = left ? displays[finder].left : displays[finder].right - size[0];
}

CODE void scopes_look(struct scopes_plan *plan, uint32_t scope, uint32_t finder)
{
    const uint32_t vector = scope == SCOPES_VECTORSCOPE;
    plan->levels[0] = plan->levels[1] = 0u;
    plan->spot = plan->line = 0u;
    plan->opacity = opacities[video_setting_used(VIDEO_SET_SCOPE_OPACITY)];
    plan->colour[0] = plan->layer[0] = finder;
    if (vector)
        vectorscope(plan);
    else
        waveform(plan, scope);
    scopes_look_place(plan, scope);
}
