/* SPDX-License-Identifier: GPL-2.0-or-later */
/* For the pictures of the user guide, on a computer: the files of the video tools with an empty camera around them (camera.py).
 * Rows, buttons, sizes, places and lines come from the same C code as in the camera. The camera's functions do nothing here. */
#include "quick_row.c" /* the look of the row is made in there from the settings */
#include "counted.h"
#include "counted_picture.h"
#include "false_color.h"
#include "markers.h"
#include "scopes_trace.h"
#include "video_line.h"
#include "video_number_page.h"
#include "video_menu.h"
#include "video_panel.h"
#include "guide_camera.h"
#define U uint32_t

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
struct false_color_state false_color_state;

/* Canon's table of colours, into which the key to false color writes its own. A place that nobody uses holds this */
#define TABLE 0x10000u
#define UNUSED 0xFFFF00FFu
static U table[512], written[512];
static U in_table(U address)
{
    return address - TABLE < sizeof table;
}
/* Canon's copy of its settings, and its count of the live picture for its own histogram: places that no other word here has */
#define SETTINGS 0x20000u
#define SETTING_HISTOGRAM (SETTINGS + 0x520u) /* counted_histogram.c */
#define RECORD 0x30000u
#define COUNTS 0x40000u
#define LEVELS 256u
static U histogram_rgb, counted_points, counts[4u * LEVELS];
static U rd(U address)
{
    if (address == CANON_GUI_SETTINGS)
        return SETTINGS;
    if (address == SETTING_HISTOGRAM)
        return histogram_rgb;
    if (address == CANON_HISTOGRAM_COUNT)
        return RECORD;
    if (address == RECORD + 4u)
        return counted_points;
    if (address - (RECORD + 8u) < 16u)
        return COUNTS + (address - (RECORD + 8u)) * LEVELS;
    if (address - COUNTS < sizeof counts)
        return counts[(address - COUNTS) / 4u];
    if (address == CANON_GUI_COLOURS)
        return TABLE;
    if (address == CANON_GUI_COLOURS_READY)
        return 1u;
    if (!in_table(address))
        return 0u;
    const U n = (address - TABLE) / 4u;
    return written[n] ? table[n] : UNUSED;
}
static void wr(U address, U value)
{
    if (!in_table(address))
        return;
    table[(address - TABLE) / 4u] = value;
    written[(address - TABLE) / 4u] = 1u;
}
static unsigned active(void)
{
    return 1u;
}
const struct live_dialog_api live_dialog_api = {.read = rd, .write = wr};
const struct quick_row_api quick_row_api = {.read = rd, .active = active};
const struct video_page_api video_page_api = {.read = rd, .write = wr, .active = active};
const struct false_color_api false_color_api = {.read = rd, .active = active};
const struct video_number_api video_number_api = {.finger = 0};
const struct scopes_api scopes_api = {.read = rd, .write = wr, .active = active};
U live_table_ready(void) { return 1u; }
U live_table_in_use(void) { return 1u; }
U live_table_number(U owner) { return owner; }
void live_table_put(U owner, const U *resource) { (void)owner; (void)resource; }
U live_dialog_model_ok(U canon) { return canon != 0u; }
U scopes_clean_page(void) { return 0u; }
U scopes_pointer_ok(U pointer, U bytes) { return pointer && bytes; }
void counted_measure_again(void) {}
struct counted_state counted_state;
static U measures; /* what the measurement of the CIE diagram does */
U counted_measure_says(void) { return measures; }
U video_choice(void) { return video_choice_state.choice; }

/* What a dialog shows, instead of the form that Canon wants */
struct live_dialog_item guide_items[GUIDE_ITEMS];
U guide_count;
U live_dialog_write(U canon, const struct live_dialog_item *item, U count, U *out, U room)
{
    (void)canon; (void)out; (void)room;
    for (guide_count = 0u; guide_count < count && guide_count < GUIDE_ITEMS; ++guide_count)
        guide_items[guide_count] = item[guide_count];
    return 1u;
}
U guide_colour(U place)
{
    return table[place & 511u];
}

void guide_reset(void) /* as after the first start: nothing was chosen yet */
{
    volatile uint8_t *settings = (volatile uint8_t *)&video_settings_state;
    for (U i = 0u; i < sizeof video_settings_state; ++i)
        settings[i] = 0u;
    quick_row_state.free = quick_row_state.focus = 0u;
    settings = (volatile uint8_t *)&video_marker_state;
    for (U i = 0u; i < sizeof video_marker_state; ++i)
        settings[i] = 0u;
    video_page_state.ready = 1u;
    video_settings_use();
}

const char *guide_title(void) /* the name of the entry in Canon's menu, and of the first page */
{
    return video_menu_text(CANON_TEXT_ID_BATTERY_INFO);
}

U guide_pages(void) { return VIDEO_ROW_PAGES; }
U guide_has_tabs(U page) { return VIDEO_HAS_TABS(page); }
U guide_tab_space(void) { return VIDEO_TAB_SPACE; }
U guide_plan_words(void) { return GUIDE_PLAN_WORDS; }

/* What camera.py reads of the plan, in this order */
static U plan_words(U scope, U out[GUIDE_PLAN_WORDS])
{
    const struct scopes_plan *const plan = &scopes_state.plan;
    U n = 0u, size[2];
    scopes_look_size(plan, size);
    out[n++] = scope;
    out[n++] = plan->area[6]; /* kind */
    out[n++] = plan->layer[4]; /* columns in memory */
    for (U i = 6u; i < 12u; ++i) /* first cell, place on the display, how many cells */
        out[n++] = plan->layer[i];
    out[n++] = size[0];
    out[n++] = size[1];
    out[n++] = plan->levels[0];
    out[n++] = plan->levels[1];
    out[n++] = plan->opacity;
    out[n++] = plan->spot;
    for (U i = 0u; i < 4u; ++i)
        out[n++] = plan->edges[i];
    out[n++] = plan->line;
    for (U i = 1u; i < 25u; ++i) /* six colours */
        out[n++] = plan->colour[i];
    return n;
}
_Static_assert(GUIDE_PLAN_WORDS == 20u + 24u, "camera.py PLAN");

/* The diagram that is chosen for this display, as the waveform unit counts it. Returns 0 when it is off there */
U guide_plan(U display, U out[GUIDE_PLAN_WORDS])
{
    struct scopes_plan *const plan = &scopes_state.plan;
    const U scope = video_choice_state.choice & VIDEO_SCOPE;
    if (!video_setting_is(VIDEO_SET_SCOPE_REAR + display, VIDEO_ON) || !scopes_plan_make(scope, SCOPES_SPOT_COLUMNS, SCOPES_SPOT_LINES, plan))
        return 0u;
    scopes_look(plan, scope, display);
    return plan_words(scope, out);
}

/* ---- the diagrams of the processor ---- */
/* The points of the live picture, as Canon counts them for its histogram */
static void count_for_canon(const uint8_t *points, U pairs)
{
    for (U i = 0u; i < 4u * LEVELS; ++i)
        counts[i] = 0u;
    counted_points = 2u * pairs;
    for (; pairs; --pairs, points += 5) {
        struct counted_pair pair;
        U rgb[2][3];
        counted_pair_read(&pair, points);
        counted_unit_rgb(&pair, 0u, rgb);
        for (U i = 0u; i < 2u; ++i) {
            ++counts[pair.y[i] >> 2];
            for (U c = 0u; c < 3u; ++c)
                ++counts[(1u + c) * LEVELS + (rgb[i][c] >> 2)];
        }
    }
}

static void plan_of(U kind, U display, U rgb)
{
    if (kind == VIDEO_KIND_HISTOGRAM)
        counted_histogram_plan(rgb, display);
    else if (kind == VIDEO_KIND_CIE)
        counted_cie_plan(display);
    else
        counted_unit_plan(display);
}

/* From the points of a picture to the map, in the order of counted_measure.c: every so many lines, so that 300 at the most are counted */
static U measure(const struct counted_picture *picture, const uint8_t *points, U kind, U rgb, U *map)
{
    static uint16_t cells[2][COUNTS_HALF];
    volatile uint16_t *const half[2] = {cells[0], cells[1]};
    const U pairs = picture->width / 2u;
    U lines = picture->height, step = 1u;
    for (U i = 0u; i < COUNTS_HALF; ++i)
        cells[0][i] = cells[1][i] = 0u;
    for (; lines > 300u; step *= 2u)
        lines = (lines + 1u) / 2u;
    if (kind == VIDEO_KIND_CIE && !counted_cie_begin(picture, picture->width * lines))
        return 0u;
    if (kind <= VIDEO_KIND_VECTOR)
        counted_unit_begin(picture, picture->width * lines);
    for (U y = 0u; y < picture->height; y += step) {
        const uint8_t *const line = points + 5u * pairs * y;
        if (kind == VIDEO_KIND_CIE)
            counted_cie_points(line, pairs, half);
        else if (kind == VIDEO_KIND_HISTOGRAM)
            counted_histogram_points(line, pairs, 0u, half);
        else
            counted_unit_points(line, pairs, half);
    }
    if (kind == VIDEO_KIND_CIE && video_setting_is(VIDEO_SET_VECTOR_SCALE, VIDEO_ON))
        counted_cie_lines(half);
    if (kind == VIDEO_KIND_HISTOGRAM)
        counted_histogram_bars(rgb, picture->width * lines, half);
    for (U row = 0u; row < COUNTED_ROWS; ++row) {
        if (kind == VIDEO_KIND_CIE)
            counted_cie_row(row, half, map + COUNTED_WORDS * row);
        else if (kind == VIDEO_KIND_HISTOGRAM)
            counted_histogram_line(row, video_setting_is(VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON), map + COUNTED_WORDS * row);
        else
            counted_unit_row(row, half, map + COUNTED_WORDS * row);
    }
    if (kind <= VIDEO_KIND_VECTOR)
        counted_unit_finish(map);
    return 1u;
}

/* Canon's two zebra levels in percent, 0: none. The lines of the waveform ask for them, over the live picture and in playback */
static U zebra_levels[2];
void guide_zebra(const U percent[2])
{
    zebra_levels[0] = percent[0];
    zebra_levels[1] = percent[1];
}
void scopes_zebra(uint32_t percent[2])
{
    percent[0] = zebra_levels[0];
    percent[1] = zebra_levels[1];
}

/* The diagram that is chosen, when the processor makes it. points: packed as Canon packs a picture. picture: width, height, and how its colors are coded.
 * rgb: Canon's setting for the histogram. playback: the picture is an image in playback. Returns 0 when there is none */
U guide_counted(U display, U rgb, U playback, const uint8_t *points, const U picture[5], U out[GUIDE_PLAN_WORDS], U *map)
{
    const U kind = video_setting_used(VIDEO_SET_SCOPE_KIND);
    const struct counted_picture p = {.width = picture[0], .height = picture[1], .matrix = picture[2], .range = picture[3], .curve = picture[4]};
    if (!video_setting_is(VIDEO_SET_SCOPE_REAR + display, VIDEO_ON) || (!playback && kind <= VIDEO_KIND_VECTOR))
        return 0u;
    histogram_rgb = rgb;
    plan_of(kind, display, rgb);
    if (kind != VIDEO_KIND_HISTOGRAM || playback)
        return measure(&p, points, kind, rgb, map) ? plan_words(video_choice_state.choice & VIDEO_SCOPE, out) : 0u;
    count_for_canon(points, p.width / 2u * p.height);
    counted_histogram_state.table = counted_histogram_state.sum = 0u; /* else the same picture is an old one */
    if (counted_histogram_take(rgb) != COUNTED_FINE)
        return 0u;
    for (U row = 0u; row < COUNTED_ROWS; ++row)
        counted_histogram_line(row, video_setting_is(VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON), map + COUNTED_WORDS * row);
    return plan_words(SCOPES_WAVEFORM, out);
}

/* What the processor does with a diagram that was counted: first the trace, then the lines, in the order of scopes.c. signal: SCOPES_SIGNAL_... */
void guide_finish(U *map, U signal)
{
    U zebra[2];
    const struct scopes_plan *const plan = &scopes_state.plan;
    const U scope = video_choice_state.choice & VIDEO_SCOPE, vector = scope == SCOPES_VECTORSCOPE;
    scopes_trace_run(map, 0, video_setting_used(VIDEO_SET_TRACE_ATTACK), 0u, SCOPES_CELL_LINE(plan));
    const U scale = video_setting_is(vector ? VIDEO_SET_VECTOR_SCALE : VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON);
    scopes_zebra(zebra);
    if (!vector && video_setting_is(VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA))
        scopes_lines_zebra(plan, scopes_look_signal(signal), zebra, scale, map);
    else if (scale)
        scopes_lines_draw(plan, scope, scopes_look_signal(signal), map);
}

/* ---- the markers ---- */
/* The boxes that are chosen for a display: "picture" as struct markers_picture. Returns how many, 0 also when they are not shown there */
U guide_markers(U display, const struct markers_picture *picture, struct markers_box *boxes)
{
    struct markers_settings settings;
    markers_choices(&settings);
    (void)markers_check(&settings);
    return settings.show >> display & 1u ? markers_plan(&settings, picture, boxes) : 0u;
}

/* ---- buttons and pages over the live picture ---- */
/* The quick row, or only the button that opens it: into guide_items. measure, of the CIE diagram: 0 there is none, 1 it is being measured, 2 it stands */
void guide_row(U display, U row, U free, U focus, U measure)
{
    counted_state.kind = measure ? COUNTED_CIE : COUNTED_NONE;
    measures = measure == 2u ? COUNTED_STANDS : measure ? COUNTED_WORKS : COUNTED_RESTS;
    quick_row_state.free = free;
    quick_row_state.focus = focus;
    guide_count = quick_row_items(display, row ? look_now(display, row) : 0u, row == QUICK_LINE_NUMBER ? quick_line_number() : 0u, guide_items);
}
_Static_assert(QUICK_ITEMS <= GUIDE_ITEMS && VIDEO_PANEL_ITEMS <= GUIDE_ITEMS, "room for the row and for the panel");

/* The panel while recording: the page, 1 + the row whose list is open, the line with the focus */
void guide_panel(U display, U page, U list, U first, U focus, U right)
{
    static struct video_panel_words words;
    const struct video_panel_view view = {page, list, first, focus, 0u, right, 0u, display, quick_line_number()};
    guide_count = video_panel_items(&view, &words, guide_items);
}

/* The hint in the viewfinder, for the button that is chosen */
void guide_hint(void)
{
    guide_count = quick_hint_items(video_setting_chosen(VIDEO_SET_QUICK_BUTTON), guide_items);
}
