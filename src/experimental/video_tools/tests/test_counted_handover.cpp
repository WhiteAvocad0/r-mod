/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The waveform unit and the processor have the same maps and the same layer. Here the files of both work together, with the unit and Canon's layer as a
 * fake: the unit is never given a map while a diagram of the processor is there, nobody writes a map that is on the screen, and the names and values
 * of the menu lead to the right one of the two.
 * Real: counted.c, counted_histogram.c, counted_cie.c, counted_unit.c, counted_measure.c, scopes.c, scopes_plan.c, scopes_look.c, waveform_layer_driver.c,
 * video_settings.c, video_rows.c, video_line.c, video_marker_numbers.c.
 * Mocks: the unit, Canon's layer, the pictures, the view, and what draws lines and trace.
 * Limits: a last picture that takes a minute, a unit that Canon closes in the middle and opens again between two ticks, a refusal for ever and then not any
 * more. */
#include <gtest/gtest.h>

#include <vector>

extern "C" {
#include "counted.h"
#include "counted_picture.h"
#include "video_page.h"
#include "video_settings.h"
#include "waveform_driver.h"
}

namespace {

constexpr uint32_t RECORD = 0x20000u, TABLES = 0x30000u;

struct Camera {
    uint32_t view, picture, table, numbers; /* numbers 0: Canon counts nothing any more */
    uint32_t unit_map, refuse;              /* SCOPES_MAPS: the unit has no address; 1: Canon refuses the layer */
    std::vector<uint32_t> shown;            /* the maps in the order in which the layer got them */
    std::vector<uint32_t> columns;          /* and how many cells of a line it showed of each */
    uint32_t hidden;                        /* 1: we hide the layer */
    uint32_t tick, gone_at;                 /* Canon's display task takes it away a moment after the order */
    uint32_t stopped_at, unit_wrote;        /* the picture at the last stop. 1: until the second one after it the unit still writes */
    bool open, right, deaf, still;          /* the unit is open, and may write; a stop does not reach it; no new pictures come */
    uint32_t timer, opening;
    uint32_t image; /* in playback: which one, or 0 */
    uint32_t maps[SCOPES_MAPS][SCOPES_MAP_BYTES / 4u];
} camera;

uint32_t map_of(uint32_t low)
{
    for (uint32_t n = 0u; n < SCOPES_MAPS; ++n)
        if (low == SCOPES_MAP_LOW(n))
            return n;
    ADD_FAILURE() << "no map";
    return 0u;
}

uint32_t read_word(uint32_t address)
{
    if (address == CANON_REAR_MEMORY_RIGHT)
        return 0x100u;
    if (address == CANON_MICROSECOND_TIMER)
        return camera.timer -= 100u;
    if (address == CANON_HISTOGRAM_COUNT)
        return camera.numbers ? RECORD : 0u;
    if (address == RECORD + 4u)
        return 589824u;
    if (address >= RECORD + 8u && address < RECORD + 24u)
        return camera.table + (address - RECORD - 8u) * 0x100u;
    return address >= TABLES && address < TABLES + 0x4000u ? 2000u + camera.picture : 0u; /* no two pictures are the same */
}

bool on_screen(uint32_t n)
{
    return (!camera.hidden || camera.tick < camera.gone_at) && !camera.shown.empty() && n == camera.shown.back();
}

volatile uint32_t *map(uint32_t n)
{
    if (counted_state.kind) { /* the processor writes it. For the unit it may be the shown one too, which is only read, for a trace that fades */
        EXPECT_FALSE(on_screen(n));
        EXPECT_EQ(camera.unit_map, uint32_t{SCOPES_MAPS}) << "the unit still writes";
        EXPECT_FALSE(camera.open && camera.unit_wrote && camera.picture - camera.stopped_at < 2u) << "the last picture of the unit has not ended";
    }
    return camera.maps[n];
}

int show(const uint32_t *layer)
{
    if (camera.refuse)
        return 5;
    camera.shown.push_back(map_of(layer[SCOPES_LAYER_LOW]));
    camera.columns.push_back(layer[10]);
    return 0;
}

uint32_t hide(uint32_t who, uint32_t, uint32_t, uint32_t)
{
    EXPECT_EQ(who, 998u);
    camera.gone_at = camera.tick + 3u;
    return camera.hidden = 1u;
}

struct scopes_api bindings()
{
    struct scopes_api api = {};
    api.read = read_word;
    api.active = [] { return 1u; };
    api.log = [](const uint32_t *) {};
    api.map = map;
    api.colour = [](const uint32_t *) { return 0; };
    api.opacity = [](uint32_t, uint32_t) { return 0; };
    api.show = show;
    api.hide = hide;
    api.unhide = [](uint32_t, uint32_t, uint32_t, uint32_t) { return camera.hidden = 0u; };
    return api;
}

} // namespace

extern "C" {
struct scopes_opening scopes_opening;
struct video_choice_state video_choice_state;
extern const struct counted_api counted_api = {[](uint32_t, uint32_t, uint32_t) {}};
extern const struct scopes_api scopes_api = bindings();

/* The live picture for the CIE diagram: gray, in the coding of BT.709 */
uint32_t live_picture(uint32_t, struct counted_picture *picture)
{
    *picture = {0x01000000u * (1u + camera.picture % 2u), 2u, 2560u, 0u, 0u, 1024u, 576u, PICTURE_709, PICTURE_64_940, PICTURE_SRGB, 0u, 0u};
    return 1u;
}
/* The same in playback, where it stands */
uint32_t playback_view(void) { return camera.image ? SCOPES_VISIBLE : 0u; }
uint32_t playback_picture(uint32_t, struct counted_picture *picture)
{
    *picture = {0x03000000u, 2u, 2560u, 0u, 0u, 1024u, 576u, PICTURE_709, PICTURE_64_940, PICTURE_SRGB, camera.image, 0u};
    return camera.image != 0u;
}
uint32_t picture_lines_ready(void) { return 1u; }
const uint8_t *picture_lines_copy(const struct counted_picture *, uint32_t)
{
    static uint8_t line[2560];
    const uint64_t bits = 512u | uint64_t(500u) << 10 | uint64_t(512u) << 20 | uint64_t(500u) << 30;
    for (uint32_t i = 0u; i < sizeof line; ++i)
        line[i] = uint8_t(bits >> 8u * (i % 5u));
    return line;
}

uint32_t scopes_view(void) { return camera.view; }
uint32_t scopes_signal(void) { return SCOPES_SIGNAL_NORMAL; }
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t) { return pointer != 0u; }
void scopes_lines_draw(const struct scopes_plan *, uint32_t, uint32_t, volatile uint32_t *) {}
void scopes_zebra(uint32_t *) {}
void scopes_lines_zebra(const struct scopes_plan *, uint32_t, const uint32_t *, uint32_t, volatile uint32_t *) {}
void scopes_trace_run(volatile uint32_t *, const volatile uint32_t *, uint32_t, uint32_t) {}
uint32_t video_choice(void) { return video_choice_state.choice; }
/* The unit: open all the time, a map with each picture */
void waveform_look(struct waveform_live *live)
{
    *live = {camera.open, 0u, 0u, camera.right, 2048u, 1080u};
    scopes_state.pictures = camera.picture;
}
uint32_t waveform_last_opening(void) { return camera.opening; }
uint32_t waveform_ours(void) { return camera.open; }
uint32_t waveform_same_picture(void)
{
    EXPECT_EQ(counted_state.kind, 0u);
    return 1u;
}
uint32_t waveform_leave(void) { return 1u; }
uint32_t waveform_report(void) { return 1u; }
uint32_t waveform_set_up(void) { return 1u; }
uint32_t waveform_write_next(void)
{
    EXPECT_EQ(counted_state.kind, 0u) << "the processor has the maps";
    do
        scopes_state.writing = (scopes_state.writing + 1u) % SCOPES_MAPS;
    while (scopes_state.writing == scopes_state.last[0] || scopes_state.writing == scopes_state.last[1]);
    camera.unit_map = scopes_state.writing;
    EXPECT_FALSE(on_screen(camera.unit_map));
    return 1u;
}
void waveform_stop(void)
{
    scopes_state.to_stop = camera.deaf && camera.open;
    if (scopes_state.to_stop)
        return;
    camera.unit_wrote |= camera.unit_map != SCOPES_MAPS;
    camera.unit_map = SCOPES_MAPS;
    camera.stopped_at = camera.picture;
}
}

namespace {

class Handover : public ::testing::Test {
protected:
    Handover()
    {
        camera = Camera();
        camera.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;
        camera.unit_map = SCOPES_MAPS;
        camera.open = camera.right = true;
        camera.opening = 1u;
        camera.numbers = 1u;
        camera.table = TABLES;
        counted_state = {};
        counted_histogram_state = {};
        counted_measure_state = {};
        scopes_state = {};
        video_settings_state = {};
    }
    void ticks(int count)
    {
        while (count--) {
            if (++camera.tick % 2u == 0u && !camera.still) { /* a picture each 40 ms, and Canon counts each one into other tables */
                ++camera.picture;
                camera.table = TABLES + camera.picture % 2u * 0x1000u;
                scopes_state.done += camera.unit_map != SCOPES_MAPS;
            }
            video_settings_use();
            scopes_step();
            counted_step();
        }
    }
    static void choose(uint32_t kind)
    {
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        camera.shown.clear();
        camera.columns.clear();
    }
};

TEST_F(Handover, FromTheUnitToTheProcessorAndBack)
{
    ticks(100);
    EXPECT_GT(camera.shown.size(), 10u);
    for (int n = 0; n < 5; ++n) {
        choose(VIDEO_KIND_HISTOGRAM);
        ticks(1);
        EXPECT_EQ(camera.unit_map, SCOPES_MAPS);
        EXPECT_EQ(camera.hidden, 1u);
        ticks(100);
        EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
        EXPECT_EQ(camera.unit_map, SCOPES_MAPS);
        EXPECT_EQ(camera.hidden, 0u);
        EXPECT_GE(camera.shown.size(), 20u); /* 12 in a second */
        choose(n % 2 ? VIDEO_KIND_VECTOR : 0u);
        ticks(1);
        EXPECT_EQ(counted_state.kind, 0u);
        EXPECT_EQ(camera.hidden, 1u);
        ticks(60);
        EXPECT_NE(camera.unit_map, SCOPES_MAPS);
        ASSERT_FALSE(camera.columns.empty());
        EXPECT_EQ(camera.columns.back(), n % 2 ? 256u : 512u);
        EXPECT_EQ(camera.hidden, 0u);
    }
}

TEST_F(Handover, WithoutCanonsNumbersNothingIsShownAndTheUnitStillWorksAfterwards)
{
    camera.numbers = 0u;
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(2000);
    EXPECT_TRUE(camera.shown.empty());
    EXPECT_EQ(scopes_state.shown, 0u);
    choose(0u);
    ticks(60);
    EXPECT_FALSE(camera.shown.empty());
    camera.numbers = 1u;
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(60);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

TEST_F(Handover, ARefusedLayerIsNoFaultOfTheUnit)
{
    camera.refuse = 1u;
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(600);
    EXPECT_EQ(scopes_state.state, uint32_t{SCOPES_READY});
    EXPECT_EQ(scopes_state.trouble, 0u);
    camera.refuse = 0u;
    ticks(300);
    EXPECT_EQ(scopes_state.shown, 1u);
}

/* The unit loses its right to write, so scopes.c gives up at once. Its last picture still runs, for a minute. Then all is right again */
TEST_F(Handover, AfterAFaultTheProcessorWaitsForTheLastPictureOfTheUnit)
{
    ticks(100);
    camera.right = false;
    camera.still = true;
    ticks(1);
    ASSERT_EQ(scopes_state.state, uint32_t{SCOPES_LOST});
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(3000);
    EXPECT_EQ(counted_state.kind, 0u);
    EXPECT_TRUE(camera.shown.empty());
    camera.still = false;
    ticks(20);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
    EXPECT_FALSE(camera.shown.empty());
    choose(VIDEO_KIND_CIE); /* it uses other maps, also the one that the unit had */
    ticks(100);
    EXPECT_EQ(camera.shown.size(), 1u);
    camera.right = true;
    choose(0u);
    ticks(1000);
    EXPECT_NE(camera.unit_map, SCOPES_MAPS);
    EXPECT_EQ(camera.hidden, 0u);
}

TEST_F(Handover, APictureThatStandsStillAfterANormalStopHoldsNothingUp)
{
    ticks(100);
    choose(VIDEO_KIND_HISTOGRAM);
    for (int n = 0; n < 20 && scopes_state.state != SCOPES_READY; ++n)
        ticks(1);
    ASSERT_EQ(scopes_state.state, uint32_t{SCOPES_READY});
    camera.still = true;
    ticks(10);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

TEST_F(Handover, AStopThatMissesTheUnitKeepsTheMapsForIt)
{
    ticks(100);
    camera.deaf = true;
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(3000);
    EXPECT_NE(camera.unit_map, SCOPES_MAPS);
    EXPECT_EQ(counted_state.kind, 0u);
    camera.deaf = false;
    ticks(200);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

/* Canon closes the unit in the middle: it writes nothing any more, and the next live view opens it again */
TEST_F(Handover, CanonClosesTheUnitWhileItCounts)
{
    ticks(100);
    camera.open = false;
    camera.unit_map = SCOPES_MAPS;
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(20);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
    camera.open = true;
    choose(0u);
    ticks(100);
    EXPECT_NE(camera.unit_map, SCOPES_MAPS);
}

/* The unit has an address, and waits for a picture that does not come. Canon closes it, for a while or between two ticks, and opens it again, and still
 * no picture comes: nobody writes any more, so the diagram has to come. First it must not, for as long as the old opening lasts */
TEST_F(Handover, AfterANewOpeningNobodyWaitsForThePicturesOfTheOldOne)
{
    for (const bool deaf : {false, true})
        for (const int closed : {0, 1, 3}) { /* ticks; after half a second without new numbers a histogram goes anyway */
            SCOPED_TRACE(testing::Message() << deaf << " " << closed);
            camera.right = true;
            choose(0u);
            ticks(1000);
            ASSERT_NE(camera.unit_map, SCOPES_MAPS);
            camera.still = true;
            camera.right = deaf; /* a fault, or a stop that misses the unit */
            camera.deaf = deaf;
            ticks(1);
            choose(VIDEO_KIND_HISTOGRAM);
            ticks(3000);
            EXPECT_EQ(counted_state.kind, 0u);
            EXPECT_TRUE(camera.shown.empty());
            camera.unit_map = SCOPES_MAPS;
            camera.unit_wrote = 0u;
            camera.open = closed == 0;
            ticks(closed);
            camera.open = true;
            ++camera.opening;
            ticks(20);
            EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
            EXPECT_FALSE(camera.shown.empty());
            camera.still = camera.deaf = false;
        }
}

/* All of it for the CIE diagram: from the unit, one measurement with the real counts, measured again, and back */
TEST_F(Handover, TheCieDiagramIsMeasuredOnceAndStands)
{
    ticks(100);
    choose(VIDEO_KIND_CIE);
    ticks(100);
    ASSERT_EQ(camera.shown.size(), 1u);
    EXPECT_EQ(camera.columns.back(), 256u);
    EXPECT_EQ(camera.unit_map, SCOPES_MAPS);
    EXPECT_EQ(camera.hidden, 0u);
    /* White is at x 0.3127, y 0.3290: column 96, line 155, and all of the picture is there */
    const uint32_t *const line = camera.maps[camera.shown.back()] + COUNTED_WORDS * 77u;
    const uint32_t bit = 10u * (256u + 96u);
    EXPECT_EQ((line[bit / 32u] >> bit % 32u | uint64_t(line[bit / 32u + 1u]) << (32u - bit % 32u)) >> 2 & 0xFFu, 254u);
    counted_measure_again();
    ticks(100);
    ASSERT_EQ(camera.shown.size(), 2u);
    EXPECT_NE(camera.shown[0], camera.shown[1]);
    video_setting_choose(VIDEO_SET_VECTOR_SIDE, 1u); /* the same map at the other side */
    ticks(100);
    ASSERT_EQ(camera.shown.size(), 3u);
    EXPECT_EQ(camera.shown[1], camera.shown[2]);
    choose(VIDEO_KIND_HISTOGRAM);
    ticks(60);
    EXPECT_EQ(camera.columns.back(), 512u);
    choose(VIDEO_KIND_VECTOR);
    ticks(60);
    EXPECT_NE(camera.unit_map, SCOPES_MAPS);
    EXPECT_EQ(camera.hidden, 0u);
}

/* Each diagram over an image in playback, the next image, and back to the live picture, which belongs to the unit again */
TEST_F(Handover, InPlaybackTheProcessorMakesEachDiagram)
{
    ticks(100);
    camera.view = 0u;
    camera.image = 5u;
    const struct { uint32_t kind, counted, columns; } all[] = {
        {0u, COUNTED_OF_UNIT, 512u}, {VIDEO_KIND_VECTOR, COUNTED_OF_UNIT, 256u}, {VIDEO_KIND_HISTOGRAM, COUNTED_HISTOGRAM, 512u}, {VIDEO_KIND_CIE, COUNTED_CIE, 256u}};
    for (const auto &one : all) {
        choose(one.kind);
        ticks(150);
        EXPECT_EQ(counted_state.kind, one.counted);
        ASSERT_EQ(camera.shown.size(), 1u) << one.kind; /* once, and then it stands */
        EXPECT_EQ(camera.columns.back(), one.columns);
        EXPECT_EQ(camera.unit_map, SCOPES_MAPS);
        EXPECT_EQ(camera.hidden, 0u);
        ++camera.image;
        ticks(1);
        EXPECT_EQ(camera.hidden, 1u);
        ticks(150);
        EXPECT_EQ(camera.shown.size(), 2u);
        EXPECT_EQ(camera.hidden, 0u);
    }
    camera.image = 0u; /* the index */
    ticks(1);
    EXPECT_EQ(camera.hidden, 1u);
    choose(0u);
    camera.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;
    ticks(60);
    EXPECT_NE(camera.unit_map, SCOPES_MAPS);
    EXPECT_EQ(camera.hidden, 0u);
}

/* In photo mode the switches of the two displays are there too: they switch the diagram over a photo */
TEST_F(Handover, TheSwitchesOfTheDisplaysAreNeverGrey)
{
    scopes_state.hindered = SCOPES_PHOTOS;
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_REAR), nullptr);
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_FINDER), nullptr);
}

/* The rows that do nothing for it say why, and only while it is chosen */
TEST_F(Handover, RowsOfTheMenuThatItDoesNotUseAreGrey)
{
    const uint32_t rows[] = {VIDEO_SET_WAVEFORM_GAIN, VIDEO_SET_WAVEFORM_LEVEL, VIDEO_SET_TRACE_ATTACK, VIDEO_SET_TRACE_PERSISTENCE};
    for (const uint32_t kind : {VIDEO_KIND_HISTOGRAM, VIDEO_KIND_CIE}) {
        choose(kind);
        EXPECT_STREQ(video_row_grey(rows[0]), "Set WFM Function to Waveform Monitor to use this function.");
        EXPECT_STREQ(video_row_grey(rows[1]), "Set WFM Function to Waveform Monitor to use this function.");
        EXPECT_STREQ(video_row_grey(VIDEO_SET_VECTOR_GAIN), "Set WFM Function to Vectorscope to use this function.");
        EXPECT_STREQ(video_row_grey(VIDEO_NUMBER), "Set WFM Function to Waveform Monitor to use this function."); /* Select Line */
        EXPECT_STREQ(video_row_grey(rows[2]), "Not available for Histogram and CIE Diagram.");
        EXPECT_STREQ(video_row_grey(rows[3]), "Not available for Histogram and CIE Diagram.");
    }
    for (const uint32_t used : {VIDEO_SET_WAVEFORM_SIZE, VIDEO_SET_WAVEFORM_SIDE, VIDEO_SET_WAVEFORM_SCALE, VIDEO_SET_SCOPE_KIND, VIDEO_SET_SCOPE_REAR})
        EXPECT_EQ(video_row_grey(used), nullptr) << used;
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
    for (const uint32_t kind : {0u, VIDEO_KIND_VECTOR}) {
        choose(kind);
        for (const uint32_t row : rows)
            EXPECT_EQ(video_row_grey(row), nullptr) << row;
    }
}

/* The menu: each name leads to its value, and for the unit the last two are "no diagram" */
TEST_F(Handover, TheMenuNamesIt)
{
    ASSERT_EQ(video_setting_values(VIDEO_SET_SCOPE_KIND), uint32_t{VIDEO_KINDS});
    const struct video_page_rows &page = video_pages[VIDEO_PAGE_FIRST];
    uint32_t found = 0u;
    for (uint32_t i = 0u; i < page.count; ++i)
        if (page.rows[i].setting == VIDEO_SET_SCOPE_KIND) {
            ++found;
            EXPECT_STREQ(page.rows[i].values[VIDEO_KIND_HISTOGRAM], "Histogram");
            EXPECT_STREQ(page.rows[i].values[VIDEO_KIND_CIE], "CIE Diagram");
            EXPECT_STREQ(page.rows[i].values[VIDEO_KIND_VECTOR], "Vectorscope");
        }
    EXPECT_EQ(found, 1u);
    choose(VIDEO_KIND_HISTOGRAM);
    video_settings_use();
    EXPECT_EQ(video_choice() & VIDEO_SCOPE, 0u);
    EXPECT_TRUE(video_choice() & VIDEO_CHOSEN);
    choose(VIDEO_KINDS); /* no such value */
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), VIDEO_KIND_HISTOGRAM);
}

} // namespace
