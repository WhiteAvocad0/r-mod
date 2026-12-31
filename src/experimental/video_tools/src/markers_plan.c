/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The choices and the place of the live picture give a list of coloured rectangles. A place can be negative
 * before clipping. Right and bottom are the first pixels beyond a rectangle. */
#include "markers.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif
#if !defined(R5_MARKER_LINES) || !defined(R5_MARKER_FRAME)
#error "R5_MARKER_LINES and R5_MARKER_FRAME say which lines this image has"
#endif
#if R5_MARKER_LINES < 0 || R5_MARKER_LINES > 3
#error "unknown framing lines"
#endif

#define REFERENCE_HIGH 1080u            /* height of the picture in which the user types places and sizes */
#define LOOK_HIGH 540u                  /* height of the display for which the thickness and the small shapes are given */
#define MILLION 1000000u

/* Keep the local areas and spots out of the stack frame of the calling function. */
#define OWN_STACK __attribute__((noinline))

/* Only the choices of the build start in yellow. */
const struct markers_settings markers_start DATA = {
    .show = MARKERS_PANEL | MARKERS_FINDER,
    .center = MARKERS_START_CENTER, .center_type = MARKERS_CROSS_1,
    .horizontal = MARKERS_OFF, .vertical = MARKERS_OFF, .grid = MARKERS_START_GRID,
    .aspect = MARKERS_START_ASPECT, .ratio = {MARKERS_START_RATIO, 100, 100},
    .safe = MARKERS_OFF, .safe_on_aspect = 0, .safe_percent = MARKERS_SIDE_95,
    .user = {
        {.size_by = MARKERS_PIXEL, .area = MARKERS_WHOLE, .magnification = 95, .width = 100, .height = 100,
         .ratio = {MARKERS_239, 100, 100}, .place_by = MARKERS_CENTER},
        {.size_by = MARKERS_PIXEL, .area = MARKERS_WHOLE, .magnification = 95, .width = 100, .height = 100,
         .ratio = {MARKERS_239, 100, 100}, .place_by = MARKERS_CENTER},
        {.size_by = MARKERS_PIXEL, .area = MARKERS_WHOLE, .magnification = 95, .width = 1000, .height = 1000,
         .ratio = {MARKERS_239, 100, 100}, .place_by = MARKERS_CENTER},
    },
};

/* Width : height in thousandths, rounded down; the custom ratio is not in the list */
static const uint16_t ratios[MARKERS_CUSTOM] DATA = {
    [MARKERS_4_3] = 1333, [MARKERS_13_9] = 1444, [MARKERS_14_9] = 1555, [MARKERS_16_9] = 1777, [MARKERS_1375] = 1375,
    [MARKERS_166] = 1660, [MARKERS_175] = 1750, [MARKERS_185] = 1850, [MARKERS_190] = 1900, [MARKERS_235] = 2350,
    [MARKERS_239] = 2390, [MARKERS_9_16] = 562, [MARKERS_4_5] = 800, [MARKERS_2_1] = 2000, [MARKERS_1_1] = 1000,
};

/* Part of each side in millionths. For a percent of the area it is the square root, so that the area has that percent */
static const uint32_t safe_parts[MARKERS_PERCENTS] DATA = {
    [MARKERS_SIDE_80] = 800000, [MARKERS_SIDE_88] = 880000, [MARKERS_SIDE_90] = 900000, [MARKERS_SIDE_93] = 930000,
    [MARKERS_SIDE_95] = 950000, [MARKERS_AREA_80] = 894427, [MARKERS_AREA_90] = 948683, [MARKERS_AREA_925] = 961769,
    [MARKERS_AREA_95] = 974679,
};

/* The shapes a picture of the camera can have. In a picture of that shape an aspect marker of the same ratio shows nothing */
struct shape {
    uint16_t ratio;                     /* as in the list above */
    uint16_t typed;                     /* the same shape typed by the user with two decimals */
    uint16_t reference_wide;            /* width of a picture of this shape that is REFERENCE_HIGH high */
};
static const struct shape shape_17_9 DATA = {1900, 1900, 2048};
static const struct shape shape_16_9 DATA = {1777, 1780, 1920};
static const struct shape shape_3_2 DATA = {1500, 1500, 1620};
static const struct shape shape_4_3 DATA = {1333, 1330, 1440};
static const struct shape shape_1_1 DATA = {1000, 1000, 1080};

struct area { uint32_t wide, high; };

/* A user marker in the reference picture: its size and its centre, y down */
struct spot {
    struct area size;
    int32_t x, y;
};

/* The list while it is made, with what every marker needs to know about the picture */
struct sheet {
    struct markers_box *boxes;
    uint32_t count;
    uint16_t colour;                    /* of the marker that is being added */
    int32_t left, top, right, bottom;   /* the picture; everything is cut here */
    int32_t middle_x, middle_y;
    int32_t thick;                      /* of every line, always even */
};

/* ---- Numbers ---- */

/* top / by, rounded down. The processor has no divide instruction, so bit by bit as on paper. by: 1 to 2^31 */
CODE static uint32_t divide(uint32_t top, uint32_t by)
{
    uint32_t result = 0, rest = 0;      /* the rest stays below by, so it has room for one more bit */
    for (uint32_t bit = 1u << 31; bit; bit >>= 1) {
        rest = rest << 1 | ((top & bit) != 0);
        if (rest >= by) {
            rest -= by;
            result |= bit;
        }
    }
    return result;
}

/* value * to / from, cut towards 0 also when the value is negative: from the reference picture to the display */
CODE static int32_t scale(int32_t value, uint32_t to, uint32_t from)
{
    if (value < 0)
        return -(int32_t)divide((uint32_t)-value * to, from);
    return (int32_t)divide((uint32_t)value * to, from);
}

/* A length of the look on this display: given for a display LOOK_HIGH high, here the nearest whole number of steps, at least one */
CODE static int32_t length(uint32_t pixels, uint32_t step, uint32_t display_high)
{
    /* Add half a step before rounding down. */
    uint32_t one = LOOK_HIGH * step;
    uint32_t steps = divide(pixels * display_high + one / 2u, one);
    return (int32_t)(step * (steps ? steps : 1u));
}

/* The larger one of two places */
CODE static int32_t larger(int32_t a, int32_t b) { return a > b ? a : b; }
/* The smaller one */
CODE static int32_t smaller(int32_t a, int32_t b) { return a < b ? a : b; }

/* ---- Rectangles ---- */

/* Adds one rectangle, cut at the edges of the picture. Nothing is added when nothing is left of it */
CODE static void add_box(struct sheet *sheet, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    /* The part that lies in the picture: a marker never stands on the black borders or beyond the display */
    left = larger(left, sheet->left);
    top = larger(top, sheet->top);
    right = smaller(right, sheet->right);
    bottom = smaller(bottom, sheet->bottom);
    if (left >= right || top >= bottom)
        return;
    struct markers_box *box = &sheet->boxes[sheet->count++];
    box->x = (uint16_t)left;
    box->y = (uint16_t)top;
    box->w = (uint16_t)(right - left);
    box->h = (uint16_t)(bottom - top);
    box->colour = sheet->colour;
}

/* An upright line whose middle is at x, from top to bottom */
CODE static void add_upright(struct sheet *sheet, int32_t x, int32_t top, int32_t bottom)
{
    add_box(sheet, x - sheet->thick / 2, top, x + sheet->thick / 2, bottom);
}

/* A level line whose middle is at y, from left to right */
CODE static void add_level(struct sheet *sheet, int32_t y, int32_t left, int32_t right)
{
    add_box(sheet, left, y - sheet->thick / 2, right, y + sheet->thick / 2);
}

/* Two upright lines through the whole picture, as far left of its middle as right of it */
CODE static void add_upright_pair(struct sheet *sheet, int32_t distance)
{
    add_upright(sheet, sheet->middle_x - distance, sheet->top, sheet->bottom);
    add_upright(sheet, sheet->middle_x + distance, sheet->top, sheet->bottom);
}

/* Two level lines through the whole picture, as far above its middle as below it */
CODE static void add_level_pair(struct sheet *sheet, int32_t distance)
{
    add_level(sheet, sheet->middle_y - distance, sheet->left, sheet->right);
    add_level(sheet, sheet->middle_y + distance, sheet->left, sheet->right);
}

/* A frame of four lines; the place and the size are those of its outer edge */
CODE static void add_frame(struct sheet *sheet, int32_t left, int32_t top, int32_t wide, int32_t high)
{
    int32_t right = left + wide, bottom = top + high, thick = sheet->thick;
    add_box(sheet, left, top, right, top + thick);
    add_box(sheet, left, bottom - thick, right, bottom);
    add_box(sheet, left, top, left + thick, bottom);
    add_box(sheet, right - thick, top, right, bottom);
}

/* A mask: all of the picture but an open window. A window without a size leaves nothing open */
CODE static void add_outside(struct sheet *sheet, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    add_box(sheet, sheet->left, sheet->top, sheet->right, top);
    add_box(sheet, sheet->left, bottom, sheet->right, sheet->bottom);
    add_box(sheet, sheet->left, sheet->top, left, sheet->bottom);
    add_box(sheet, right, sheet->top, sheet->right, sheet->bottom);
}

/* 1: a mask (dark outside), not the colour of a line */
CODE static uint32_t is_mask(uint32_t colour) { return colour >= MARKERS_MASK_100; }

/* ---- Shapes and ratios ---- */

/* The shape that comes nearest to a picture; the limits lie between the shapes, because pictures are a few points off */
CODE static const struct shape *shape_of(uint32_t wide, uint32_t high)
{
    /* Limits of wide / high: 1.83, 1.7, 1.4, 1.2. Multiplied out, so that nothing has to be divided */
    if (18u * wide > 33u * high)
        return &shape_17_9;
    if (10u * wide >= 17u * high)
        return &shape_16_9;
    if (10u * wide >= 14u * high)
        return &shape_3_2;
    if (10u * wide >= 12u * high)
        return &shape_4_3;
    return &shape_1_1;
}

/* The chosen ratio in thousandths */
CODE static uint32_t ratio_of(const struct markers_ratio *ratio)
{
    if (ratio->choice < MARKERS_CUSTOM)
        return ratios[ratio->choice];
    return divide(1000u * ratio->wide, ratio->high);
}

/* Makes an area narrower or lower until it has the ratio: the largest part that fits into it */
CODE static void fit(struct area *area, uint32_t ratio)
{
    /* Too wide: the height stays and the sides come in. Else the width stays; a height that would grow by rounding stays too */
    if (divide(1000u * area->wide, area->high) > ratio) {
        area->wide = divide(area->high * ratio, 1000u);
        return;
    }
    uint32_t high = divide(1000u * area->wide, ratio);
    if (high < area->high)
        area->high = high;
}

/* The part of the picture that the aspect marker marks. @return 0: that is the whole picture, because it has this ratio already */
CODE static uint32_t fit_part(const struct markers_settings *settings, const struct markers_picture *picture, struct area *part)
{
    const struct shape *shape = shape_of(picture->w, picture->h);
    uint32_t ratio = ratio_of(&settings->ratio);
    part->wide = picture->w;
    part->high = picture->h;
    if (ratio == shape->ratio || ratio == shape->typed)
        return 0;
    fit(part, ratio);
    return 1;
}

/* ---- The markers of the whole picture ---- */

/* What another shape of film or post would show: a line at each side of that part, or a mask that also covers the places of the lines */
CODE OWN_STACK static void add_aspect(struct sheet *sheet, const struct markers_settings *settings, const struct markers_picture *picture)
{
    struct area part;
    if (settings->aspect == MARKERS_OFF || !fit_part(settings, picture, &part))
        return;
    int32_t half_wide = (int32_t)(part.wide / 2u), half_high = (int32_t)(part.high / 2u), half_line = sheet->thick / 2;
    uint32_t narrower = part.wide < picture->w;
    sheet->colour = settings->aspect;
    /* The lines lie with their middle on the edge of the part. A mask begins at the inner side of that line: so it covers its place too */
    if (is_mask(settings->aspect)) {
        if (narrower)
            add_outside(sheet, sheet->middle_x - half_wide + half_line, sheet->top, sheet->middle_x + half_wide - half_line, sheet->bottom);
        else
            add_outside(sheet, sheet->left, sheet->middle_y - half_high + half_line, sheet->right, sheet->middle_y + half_high - half_line);
    } else if (narrower) {
        add_upright_pair(sheet, half_wide);
    } else {
        add_level_pair(sheet, half_high);
    }
}

/* Safe area: a frame around the chosen part, or a mask outside it */
CODE OWN_STACK static void add_safe(struct sheet *sheet, const struct markers_settings *settings, const struct markers_picture *picture)
{
    if (settings->safe == MARKERS_OFF)
        return;
    struct area base;
    base.wide = picture->w;
    base.high = picture->h;
    if (settings->safe_on_aspect && settings->aspect != MARKERS_OFF)
        (void)fit_part(settings, picture, &base);
    uint32_t part = safe_parts[settings->safe_percent];
    int32_t wide = (int32_t)divide(base.wide * part, MILLION), high = (int32_t)divide(base.high * part, MILLION);
    sheet->colour = settings->safe;
    /* The mask covers all outside of the part. The frame lies outside of it too, so its outer edge is one line further on each side */
    if (is_mask(settings->safe)) {
        add_outside(sheet, sheet->middle_x - wide / 2, sheet->middle_y - high / 2, sheet->middle_x + wide / 2, sheet->middle_y + high / 2);
    } else {
        wide += 2 * sheet->thick;
        high += 2 * sheet->thick;
        add_frame(sheet, sheet->middle_x - wide / 2, sheet->middle_y - high / 2, wide, high);
    }
}

/* The simple lines: the grid divides the picture into thirds, the other two go through its middle */
CODE OWN_STACK static void add_lines(struct sheet *sheet, const struct markers_settings *settings, const struct markers_picture *picture)
{
    if (settings->grid != MARKERS_OFF) {
        sheet->colour = settings->grid;
        add_upright_pair(sheet, (int32_t)divide(picture->w, 6u));
        add_level_pair(sheet, (int32_t)divide(picture->h, 6u));
    }
    if (settings->horizontal != MARKERS_OFF) {
        sheet->colour = settings->horizontal;
        add_level(sheet, sheet->middle_y, sheet->left, sheet->right);
    }
    if (settings->vertical != MARKERS_OFF) {
        sheet->colour = settings->vertical;
        add_upright(sheet, sheet->middle_x, sheet->top, sheet->bottom);
    }
}

/* A filled square on the middle of the picture */
CODE static void add_dot(struct sheet *sheet, int32_t side)
{
    int32_t left = sheet->middle_x - side / 2, top = sheet->middle_y - side / 2;
    add_box(sheet, left, top, left + side, top + side);
}

/* A cross on the middle of the picture. Only the outer ends of its lines are there, each as long as arm; arm = whole: no gap */
CODE static void add_cross(struct sheet *sheet, int32_t whole, int32_t arm)
{
    int32_t left = sheet->middle_x - whole / 2, top = sheet->middle_y - whole / 2;
    add_level(sheet, sheet->middle_y, left, left + arm);
    add_upright(sheet, sheet->middle_x, top, top + arm);
    if (arm == whole)
        return;
    add_level(sheet, sheet->middle_y, left + whole - arm, left + whole);
    add_upright(sheet, sheet->middle_x, top + whole - arm, top + whole);
}

/* The small shape that shows where the middle is */
CODE OWN_STACK static void add_center(struct sheet *sheet, const struct markers_settings *settings, uint32_t display_high)
{
    if (settings->center == MARKERS_OFF)
        return;
    /* At LOOK_HIGH: a cross of 30, open arms of 10 and dots of 2 and 4. Centred lengths have a step of 2. */
    int32_t whole = length(30u, 2u, display_high);
    sheet->colour = settings->center;
    switch (settings->center_type) {
    case MARKERS_CROSS_1:
        add_cross(sheet, whole, whole);
        break;
    case MARKERS_CROSS_2:
        add_cross(sheet, whole, length(10u, 1u, display_high));
        break;
    case MARKERS_DOT_1:
        add_dot(sheet, length(2u, 2u, display_high));
        break;
    default:
        add_dot(sheet, length(4u, 2u, display_high));
        break;
    }
}

/* ---- User markers ---- */

/* The size of a user marker in the reference picture. spots: the markers before it, from which it may take its area */
CODE OWN_STACK static void user_size(struct spot *spot, const struct markers_user *user, const struct spot *spots, uint32_t reference_wide)
{
    struct area *size = &spot->size;
    if (user->size_by == MARKERS_PIXEL) {
        size->wide = user->width;
        size->high = user->height;
        return;
    }
    /* A part of another area: the whole picture, or a user marker with a smaller number, whose size is known already */
    size->wide = reference_wide;
    size->high = REFERENCE_HIGH;
    if (user->area != MARKERS_WHOLE) {
        size->wide = spots[user->area - MARKERS_OF_1].size.wide;
        size->high = spots[user->area - MARKERS_OF_1].size.high;
    }
    if (user->size_by == MARKERS_AREA_RATIO) {
        fit(size, ratio_of(&user->ratio));
    } else {
        size->wide = divide(size->wide * user->magnification, 100u);
        size->high = divide(size->high * user->magnification, 100u);
    }
    /* An extreme ratio or a small area can leave nothing */
    if (!size->wide)
        size->wide = 1;
    if (!size->high)
        size->high = 1;
}

/* The centre of a user marker in the reference picture. Its size is known already; spots: the markers before it */
CODE static void user_place(struct spot *spot, const struct markers_user *user, const struct spot *spots, uint32_t reference_wide)
{
    if (user->place_by == MARKERS_CENTER) {
        spot->x = (int32_t)(reference_wide / 2u) + user->x;
        spot->y = (int32_t)(REFERENCE_HIGH / 2u) - user->y;             /* the user counts upwards */
    } else if (user->place_by == MARKERS_UPPER_LEFT) {
        spot->x = user->left + (int32_t)(spot->size.wide / 2u);
        spot->y = user->top + (int32_t)(spot->size.high / 2u);
    } else {
        spot->x = spots[user->place_by - MARKERS_ON_1].x;
        spot->y = spots[user->place_by - MARKERS_ON_1].y;
    }
}

/* Brings a user marker from the reference picture to the display: a frame that lies half inside and half outside of its edge */
CODE OWN_STACK static void user_frame(struct sheet *sheet, const struct spot *spot, const struct markers_picture *picture, uint32_t reference_wide)
{
    /* From the picture 1080 high to the one on this display: the corner from the middle and the size, each scaled */
    int32_t left = scale(spot->x - (int32_t)(spot->size.wide / 2u), picture->w, reference_wide);
    int32_t top = scale(spot->y - (int32_t)(spot->size.high / 2u), picture->h, REFERENCE_HIGH);
    int32_t wide = scale((int32_t)spot->size.wide, picture->w, reference_wide);
    int32_t high = scale((int32_t)spot->size.high, picture->h, REFERENCE_HIGH);
    int32_t thick = sheet->thick;
    add_frame(sheet, sheet->left + left - thick / 2, sheet->top + top - thick / 2, wide + thick, high + thick);
}

/* The three frames of the user. All sizes and places are calculated, because a marker may count from one that is Off */
CODE OWN_STACK static void add_users(struct sheet *sheet, const struct markers_settings *settings, const struct markers_picture *picture)
{
    uint32_t reference_wide = shape_of(picture->w, picture->h)->reference_wide;
    struct spot spots[MARKERS_USERS];
    for (uint32_t i = 0; i < MARKERS_USERS; i++) {
        user_size(&spots[i], &settings->user[i], spots, reference_wide);
        user_place(&spots[i], &settings->user[i], spots, reference_wide);
    }
    for (uint32_t i = MARKERS_USERS; i-- > 0;) {                        /* marker 1 last: it lies on top */
        if (settings->user[i].colour == MARKERS_OFF)
            continue;
        sheet->colour = settings->user[i].colour;
        user_frame(sheet, &spots[i], picture, reference_wide);
    }
}

/* The whole list, from the bottom to the top. settings: they have been through markers_check(); boxes: room for MARKERS_BOXES.
 * @return the count of rectangles */
CODE uint32_t markers_plan(const struct markers_settings *settings, const struct markers_picture *picture, struct markers_box *boxes)
{
    if (!picture->w || !picture->h)
        return 0u;
    /* Edges and middle in display pixels, once for all markers. Field by field: the image has no memset. */
    struct sheet sheet;
    sheet.boxes = boxes;
    sheet.count = 0;
    sheet.colour = MARKERS_OFF;
    sheet.left = (int32_t)picture->x;
    sheet.top = (int32_t)picture->y;
    sheet.right = (int32_t)(picture->x + picture->w);
    sheet.bottom = (int32_t)(picture->y + picture->h);
    sheet.middle_x = (int32_t)(picture->x + picture->w / 2u);
    sheet.middle_y = (int32_t)(picture->y + picture->h / 2u);
    sheet.thick = length(2u, 2u, picture->canvas_h);

    /* What comes later lies on top. A safe area mask can cover the aspect lines. */
    add_aspect(&sheet, settings, picture);
    add_safe(&sheet, settings, picture);
    add_lines(&sheet, settings, picture);
    add_center(&sheet, settings, picture->canvas_h);
    add_users(&sheet, settings, picture);
    return sheet.count;
}

/* ---- The check of the choices ---- */

/* Puts the start value in place of a value outside least to most. @return 1 when it did */
CODE static uint32_t repair(uint16_t *value, uint32_t least, uint32_t most, uint16_t start)
{
    if (*value >= least && *value <= most)
        return 0;
    *value = start;
    return 1;
}

/* The same for a place, which can be negative */
CODE static uint32_t repair_place(int16_t *value, int32_t least, int32_t most, int16_t start)
{
    if (*value >= least && *value <= most)
        return 0;
    *value = start;
    return 1;
}

/* A ratio. The two custom numbers are checked always, because the user can change to Custom later */
CODE static uint32_t repair_ratio(struct markers_ratio *ratio, const struct markers_ratio *start)
{
    return repair(&ratio->choice, 0, MARKERS_CUSTOM, start->choice)
         + repair(&ratio->wide, 1, 999, start->wide)
         + repair(&ratio->high, 1, 999, start->high);
}

/* One user marker. before: how many markers have a smaller number; only from those it may take its area and its place */
CODE static uint32_t repair_user(struct markers_user *user, const struct markers_user *start, uint32_t before)
{
    uint32_t wrong = repair(&user->colour, 0, MARKERS_WHITE, start->colour)
                   + repair(&user->size_by, 0, MARKERS_AREA_MAGNIFIED, start->size_by)
                   + repair(&user->area, 0, MARKERS_WHOLE + before, start->area)
                   + repair(&user->magnification, 50, 150, start->magnification)
                   + repair(&user->width, 2, 2048, start->width)
                   + repair(&user->height, 2, 1080, start->height)
                   + repair_ratio(&user->ratio, &start->ratio)
                   + repair(&user->place_by, 0, MARKERS_UPPER_LEFT + before, start->place_by)
                   + repair_place(&user->x, -1024, 1024, start->x)
                   + repair_place(&user->y, -540, 540, start->y)
                   + repair_place(&user->left, 0, 2048, start->left)
                   + repair_place(&user->top, 0, 1080, start->top);
    /* Only even sizes have a middle; an odd one is no fault of the user */
    user->width = (uint16_t)(user->width & ~1u);
    user->height = (uint16_t)(user->height & ~1u);
    return wrong;
}

/* Looks at every choice and puts the start value in place of each that is out of its range. @return how many that were */
CODE uint32_t markers_check(struct markers_settings *settings)
{
    const struct markers_settings *start = &markers_start;
    uint32_t wrong = repair(&settings->show, 0, MARKERS_PANEL | MARKERS_FINDER, start->show)
                   + repair(&settings->center, 0, MARKERS_WHITE, start->center)
                   + repair(&settings->center_type, 0, MARKERS_DOT_2, start->center_type)
                   + repair(&settings->horizontal, 0, MARKERS_WHITE, start->horizontal)
                   + repair(&settings->vertical, 0, MARKERS_WHITE, start->vertical)
                   + repair(&settings->grid, 0, MARKERS_WHITE, start->grid)
                   + repair(&settings->aspect, 0, MARKERS_MASK_25, start->aspect)
                   + repair(&settings->safe, 0, MARKERS_MASK_25, start->safe)
                   + repair(&settings->safe_on_aspect, 0, 1, start->safe_on_aspect)
                   + repair(&settings->safe_percent, 0, MARKERS_AREA_95, start->safe_percent)
                   + repair_ratio(&settings->ratio, &start->ratio);
    for (uint32_t i = 0; i < MARKERS_USERS; i++)
        wrong += repair_user(&settings->user[i], &start->user[i], i);
    return wrong;
}
