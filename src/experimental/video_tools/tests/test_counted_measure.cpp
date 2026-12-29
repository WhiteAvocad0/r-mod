/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A measurement in portions (counted_measure.c): empty the counts, count lines, make the map, a few milliseconds of each tick. The pictures, their lines and
 * the arithmetic are fakes; only the maps are real memory.
 * Real: counted_measure.c.
 * Mocks: the pictures, their lines, the settings, the arithmetic and the timer; memory in support/counted_outside.h.
 * Limits: 8 ms of a tick and 4 ms in a clip, with one portion more at most, a tick without any time, a timer that stands, jumps or runs over its end, three
 * equal ticks before the beginning, 300 lines, images of 128 and 4096 lines, a picture that goes or changes at each stage; words of the live picture that
 * are wrong for up to three ticks, again and again and for ever, four ticks for another picture, and 25 without the right one; eight wrong
 * looks in a tick. */
#include "support/counted_outside.h"

#include <algorithm>
#include <set>

extern "C" {
#include "counted_picture.h"
}

namespace {

constexpr uint32_t WITH_LINES = COUNTED_CIE | COUNTED_DETAIL, WITHOUT = COUNTED_CIE, HALF_WORDS = COUNTS_HALF / 2u;

struct World {
    bool there = true, ready = true, copies = true, known = true;
    struct counted_picture picture = {0x01000000u, 2u, 2560u, 0u, 0u, 1024u, 576u, 0u, 5u, 0u, 0u, 0u};
    uint32_t timer = 1000000u, a_portion = 500u; /* microseconds */
    uint32_t points = 0u, outlines = 0u, bars = 0u, finished = 0u, finder = 0u;
    std::vector<uint32_t> lines, rows, places;
    std::set<uint32_t> tops; /* y of the pictures from which lines came */
    uint32_t scale = 1u; /* the row of the menu: On */
    volatile uint32_t *drawn_in = nullptr;
    uint8_t line[8] = {};
    uint32_t looks = 0u, ticks = 0u; /* so far */
    bool (*glance)(struct counted_picture *seen) = nullptr; /* what this look at the live picture finds instead; false: no picture */
} world;

} // namespace

extern "C" {
uint32_t live_picture(uint32_t finder, struct counted_picture *picture)
{
    world.finder = finder;
    *picture = world.picture;
    world.picture.low += 0x800000u; /* the next one lies elsewhere */
    ++world.looks;
    return world.there && (!world.glance || world.glance(picture));
}
uint32_t playback_picture(uint32_t finder, struct counted_picture *picture)
{
    world.finder = finder;
    *picture = world.picture;
    return world.there;
}
uint32_t video_setting_is(uint32_t setting, uint32_t value)
{
    EXPECT_EQ(setting, uint32_t{VIDEO_SET_WAVEFORM_SCALE});
    return (value == VIDEO_ON) == (world.scale != 0u);
}
uint32_t picture_lines_ready(void) { return world.ready; }
const uint8_t *picture_lines_copy(const struct counted_picture *picture, uint32_t line)
{
    world.timer -= world.a_portion;
    if (!world.copies)
        return nullptr;
    world.lines.push_back(line);
    world.places.push_back(picture->low);
    world.tops.insert(picture->y);
    return world.line;
}
uint32_t counted_cie_begin(const struct counted_picture *, uint32_t points)
{
    world.points = points;
    return world.known;
}
void counted_cie_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const half[2])
{
    EXPECT_EQ(points, world.line);
    EXPECT_EQ(pairs, world.picture.width / 2u);
    half[0][0] = half[0][0] + 1u;
    half[1][COUNTS_HALF - 1u] = half[1][COUNTS_HALF - 1u] + 1u;
}
void counted_cie_lines(volatile uint16_t *const half[2])
{
    EXPECT_EQ(reinterpret_cast<volatile uint32_t *>(half[0]), outside().maps[1].data());
    EXPECT_EQ(reinterpret_cast<volatile uint32_t *>(half[1]), outside().maps[2].data());
    ++world.outlines;
}
static void draw(uint32_t row, volatile uint32_t *map)
{
    world.timer -= world.a_portion;
    if (row == 0u)
        world.drawn_in = map;
    EXPECT_EQ(map, world.drawn_in + COUNTED_WORDS * row);
    world.rows.push_back(row);
}
void counted_cie_row(uint32_t row, volatile uint16_t *const half[2], volatile uint32_t *map)
{
    EXPECT_EQ(reinterpret_cast<volatile uint32_t *>(half[0]), outside().maps[1].data());
    draw(row, map);
}
/* The diagrams of the unit, in playback */
void counted_unit_begin(const struct counted_picture *picture, uint32_t points)
{
    EXPECT_EQ(picture->image, world.picture.image);
    world.points = points;
}
void counted_unit_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const[2])
{
    EXPECT_EQ(points, world.line);
    EXPECT_EQ(pairs, world.picture.width / 2u);
}
void counted_unit_row(uint32_t row, volatile uint16_t *const[2], volatile uint32_t *map) { draw(row, map); }
void counted_unit_finish(volatile uint32_t *map)
{
    EXPECT_EQ(world.rows.size(), COUNTED_ROWS);
    EXPECT_EQ(map, world.drawn_in);
    ++world.finished;
}
/* and the histogram there */
void counted_histogram_points(const uint8_t *points, uint32_t pairs, uint32_t old, volatile uint16_t *const[2])
{
    EXPECT_EQ(points, world.line);
    EXPECT_EQ(pairs, world.picture.width / 2u);
    EXPECT_EQ(old, uint32_t{world.picture.matrix == PICTURE_601});
}
void counted_histogram_bars(uint32_t rgb, uint32_t points, volatile uint16_t *const[2])
{
    EXPECT_TRUE(world.rows.empty());
    world.points = points;
    world.bars = 1u + rgb;
}
void counted_histogram_line(uint32_t row, uint32_t scale, volatile uint32_t *line)
{
    EXPECT_EQ(scale, world.scale);
    draw(row, line);
}
}

namespace {

class Measure : public ::testing::Test {
protected:
    Measure()
    {
        world = World();
        canon_memory().clear();
        canon_memory().before_read = [](uint32_t address) {
            if (address == CANON_MICROSECOND_TIMER)
                canon_memory()[CANON_MICROSECOND_TIMER] = world.timer -= 10u;
        };
        outside() = Outside();
        counted_measure_state = {};
    }
    static uint32_t step(uint32_t shown = SCOPES_MAPS, uint32_t choice = WITH_LINES)
    {
        ++world.ticks;
        return counted_measure_step(choice, shown);
    }
    /* Ticks until the picture that is there now counts as another one, and not only as a passing one */
    static int until_other(uint32_t shown = SCOPES_MAPS)
    {
        for (int n = 1; n <= 100; ++n) {
            const uint32_t why = step(shown);
            if (why == COUNTED_OTHER)
                return n;
            EXPECT_EQ(why, uint32_t{COUNTED_FINE});
        }
        return 0;
    }
    /* Ticks until the first line is copied, or drawn; a measurement that never comes so far fails the test here */
    static void step_until_first(const std::vector<uint32_t> &lines, uint32_t choice = WITH_LINES)
    {
        for (int n = 0; n < 500 && lines.empty(); ++n)
            ASSERT_EQ(step(SCOPES_MAPS, choice), uint32_t{COUNTED_FINE});
        ASSERT_FALSE(lines.empty());
    }
    /* Ticks until a map is complete; 0: none came */
    static int until_ready(uint32_t shown = SCOPES_MAPS, uint32_t choice = WITH_LINES, int most = 500)
    {
        for (int n = 1; n <= most; ++n) {
            const uint32_t why = step(shown, choice);
            if (why == COUNTED_READY)
                return n;
            EXPECT_EQ(why, uint32_t{COUNTED_FINE});
        }
        return 0;
    }
};

TEST_F(Measure, CountsLinesFromTheWholePictureAndMakesTheMap)
{
    outside().maps[1].fill(0xFFFFFFFFu); /* what the waveform unit has left there */
    outside().maps[2].fill(0xFFFFFFFFu);
    outside().maps[1].back() = outside().maps[2].back() = 0u;
    ASSERT_GT(until_ready(), 0);
    ASSERT_EQ(world.lines.size(), 288u);
    for (uint32_t i = 0u; i < 288u; ++i)
        EXPECT_EQ(world.lines[i], 2u * i);
    EXPECT_EQ(world.points, 1024u * 288u);
    EXPECT_EQ(std::set<uint32_t>(world.places.begin(), world.places.end()).size(), 288u); /* each line from the newest picture */
    EXPECT_EQ(world.outlines, 1u);
    ASSERT_EQ(world.rows.size(), COUNTED_ROWS);
    EXPECT_EQ(world.drawn_in, outside().maps[0].data());
    EXPECT_EQ(counted_measure_state.map, 0u);
    /* Both halves were emptied, and nothing behind them was touched */
    const auto &low = outside().maps[1], &high = outside().maps[2];
    EXPECT_EQ(low[0], 288u);
    EXPECT_EQ(high[HALF_WORDS - 1u], 288u << 16);
    EXPECT_EQ(std::count(low.begin(), low.begin() + HALF_WORDS, 0u), HALF_WORDS - 1u);
    EXPECT_EQ(std::count(high.begin(), high.begin() + HALF_WORDS, 0u), HALF_WORDS - 1u);
    EXPECT_EQ(low[HALF_WORDS], 0xFFFFFFFFu);
}

/* One measurement, and then nothing more is copied, until the button asks for the next one */
TEST_F(Measure, StandsUntilItIsAskedForAgain)
{
    EXPECT_EQ(counted_measure_says(), uint32_t{COUNTED_RESTS});
    step();
    EXPECT_EQ(counted_measure_says(), uint32_t{COUNTED_RESTS}); /* no picture was accepted yet */
    ASSERT_GT(until_ready(), 0);
    world.lines.clear();
    for (int n = 0; n < 1000; ++n)
        EXPECT_EQ(step(0u), uint32_t{COUNTED_FINE});
    EXPECT_TRUE(world.lines.empty());
    EXPECT_EQ(counted_measure_says(), uint32_t{COUNTED_STANDS});
    counted_measure_again();
    EXPECT_EQ(counted_measure_says(), uint32_t{COUNTED_RESTS});
    ASSERT_GT(until_ready(0u), 0);
    EXPECT_EQ(world.lines.size(), 288u);
    EXPECT_EQ(counted_measure_state.map, 3u); /* the old one stays on the screen meanwhile */
    counted_measure_again();
    ASSERT_GT(until_ready(3u), 0);
    EXPECT_EQ(counted_measure_state.map, 0u);
}

TEST_F(Measure, ASecondPressDuringAMeasurementChangesNothing)
{
    for (int n = 0; n < 8; ++n)
        step();
    const size_t lines = world.lines.size();
    ASSERT_GT(lines, 0u);
    EXPECT_EQ(counted_measure_says(), uint32_t{COUNTED_WORKS});
    counted_measure_again();
    ASSERT_GT(until_ready(), 0);
    EXPECT_EQ(world.lines.size(), 288u);
}

TEST_F(Measure, WithoutTheLines)
{
    ASSERT_GT(until_ready(SCOPES_MAPS, WITHOUT), 0);
    EXPECT_EQ(world.outlines, 0u);
}

TEST_F(Measure, FewerLinesOfALargerPicture)
{
    world.picture.width = 1600u;
    world.picture.height = 900u;
    ASSERT_GT(until_ready(), 0);
    EXPECT_EQ(world.lines.size(), 225u);
    EXPECT_EQ(world.lines.back(), 896u);
    EXPECT_EQ(world.points, 1600u * 225u);
}

/* The share of a tick is 8 ms, and 4 ms in a clip. One portion can go over it, no second one */
TEST_F(Measure, TakesItsShareOfEachTickOnly)
{
    int ticks[2];
    for (const uint32_t clip : {0u, 1u}) {
        counted_measure_reset();
        canon_memory()[CANON_RECORDING_STATE] = clip * 3u;
        const uint32_t share = clip ? 4000u : 8000u;
        ticks[clip] = 0;
        for (uint32_t why = COUNTED_FINE; why != COUNTED_READY; ++ticks[clip]) {
            const uint32_t before = world.timer;
            why = step();
            ASSERT_LE(before - world.timer, share + world.a_portion + 30u);
            ASSERT_LT(ticks[clip], 200);
        }
    }
    EXPECT_NEAR(ticks[1], 2 * ticks[0], 8);
}

/* A clip that begins in the middle of a tick has its larger share at once: at most the portion that runs goes on */
TEST_F(Measure, AClipThatBeginsInTheMiddleOfATickCountsAtOnce)
{
    ASSERT_EQ(step(), uint32_t{COUNTED_FINE});
    for (int n = 0; n < 6; ++n)
        step();
    static uint32_t begins, last;
    begins = world.timer - 5000u;
    last = 0u;
    canon_memory().before_read = [](uint32_t address) {
        canon_memory()[CANON_MICROSECOND_TIMER] = world.timer;
        if (address == CANON_RECORDING_STATE && world.timer <= begins) {
            canon_memory()[CANON_RECORDING_STATE] = 3u;
            last = world.timer;
        }
    };
    step();
    EXPECT_NE(last, 0u);
    EXPECT_GE(world.timer, begins - 2u * world.a_portion - 30u);
}

/* A timer that stands still for ever: the number of portions ends each tick, and the measurement too */
TEST_F(Measure, ATimerThatStandsStillDoesNotHoldTheWorker)
{
    canon_memory().before_read = nullptr;
    canon_memory()[CANON_MICROSECOND_TIMER] = 77u;
    const int ticks = until_ready();
    EXPECT_GT(ticks, 0);
    EXPECT_LT(ticks, 10);
}

TEST_F(Measure, TheTimerMayRunOver)
{
    world.timer = 5000u; /* goes below 0 in the first tick with work */
    EXPECT_GT(until_ready(), 5);
}

TEST_F(Measure, WaitsForAPictureWithoutAnEnd)
{
    world.there = false;
    for (int n = 0; n < 1000; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
    world.there = true;
    EXPECT_GT(until_ready(), 0);
}

/* Lost in the middle and there again: it goes on where it was */
TEST_F(Measure, APictureThatIsAwayForAMoment)
{
    for (int n = 0; n < 8; ++n)
        step();
    ASSERT_GT(world.lines.size(), 0u);
    world.there = false;
    for (int n = 0; n < 5; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
    world.there = true;
    EXPECT_GT(until_ready(), 0);
    EXPECT_EQ(world.lines.size(), 288u);
}

/* Another movie mode or other colours: what was counted does not fit. Each of the words says so, also when the diagram stands already */
TEST_F(Measure, AnotherPictureIsMeasuredAnew)
{
    for (uint32_t counted_picture::*const word :
         {&counted_picture::pitch, &counted_picture::x, &counted_picture::y, &counted_picture::width, &counted_picture::height, &counted_picture::matrix,
          &counted_picture::range, &counted_picture::curve}) {
        counted_measure_reset();
        world.lines.clear();
        for (int n = 0; n < 8; ++n)
            step();
        ASSERT_GT(world.lines.size(), 0u);
        world.picture.*word += 8u;
        world.lines.clear();
        EXPECT_EQ(until_other(), 4); /* the one before can still stand on the screen */
        EXPECT_TRUE(world.lines.empty()); /* no line of the new one into the old counts */
        ASSERT_GT(until_ready(), 0);
        EXPECT_EQ(world.lines.front(), 0u);
        world.picture.*word -= 8u;
        world.lines.clear();
        EXPECT_EQ(until_other(0u), 4); /* the diagram that stands goes */
        EXPECT_GT(until_ready(0u), 0);
        EXPECT_EQ(world.lines.front(), 0u);
    }
    world.there = false; /* with a diagram that stands a picture that is away is no other picture. How long that is good, counted.c says */
    for (int n = 0; n < 100; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
    world.there = true;
    world.lines.clear();
    for (int n = 0; n < 100; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
    EXPECT_TRUE(world.lines.empty());
}

/* The change comes after the last line was counted: the map that is drawn then is never ready */
TEST_F(Measure, AnotherPictureWhileTheMapIsDrawnIsMeasuredAnew)
{
    ASSERT_NO_FATAL_FAILURE(step_until_first(world.rows));
    ASSERT_LT(world.rows.size(), COUNTED_ROWS);
    ++world.picture.curve;
    uint32_t why = COUNTED_FINE;
    for (int n = 0; n < 100 && !why; ++n)
        why = step();
    EXPECT_EQ(why, uint32_t{COUNTED_OTHER});
    world.lines.clear();
    world.rows.clear();
    EXPECT_GT(until_ready(), 0);
    EXPECT_EQ(world.lines.size(), 288u);
}

/* At the end of the drawing the picture is away, or another one and then away. That does not say that the map still belongs to what is there: it waits,
 * nothing is written behind it, and it is shown when its picture was there again */
TEST_F(Measure, AFinishedMapWaitsUntilItsPictureIsThereAgain)
{
    for (const bool changed : {false, true}) {
        counted_measure_reset();
        world.lines.clear();
        world.rows.clear();
        ASSERT_NO_FATAL_FAILURE(step_until_first(world.rows));
        if (changed) {
            world.glance = [](struct counted_picture *seen) { ++seen->curve; return true; };
            for (int n = 0; n < 100 && world.rows.size() < COUNTED_ROWS; ++n)
                ASSERT_EQ(step(), uint32_t{COUNTED_FINE});
        }
        world.there = false;
        for (int n = 0; n < 100; ++n)
            ASSERT_NE(step(), uint32_t{COUNTED_READY});
        EXPECT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
        world.there = true;
        world.glance = nullptr;
        EXPECT_EQ(step(), uint32_t{COUNTED_READY});
        EXPECT_EQ(world.rows.size(), COUNTED_ROWS);
        EXPECT_EQ(world.lines.size(), 288u);
    }
}

/* While each tick has a picture that was never there before no line is counted. As soon as one stays it is measured */
TEST_F(Measure, APictureThatIsNeverTheSame)
{
    for (int n = 0; n < 200; ++n) {
        ++world.picture.height;
        EXPECT_NE(step(), uint32_t{COUNTED_READY});
    }
    EXPECT_TRUE(world.lines.empty());
    uint32_t why = COUNTED_FINE;
    for (int n = 0; n < 100 && why != COUNTED_READY; ++n)
        why = step();
    EXPECT_EQ(why, uint32_t{COUNTED_READY});
}

/* Two pictures take turns for ever, and in the 25th tick, where the last one is taken, a third is there and never again. After half a second without it the
 * measurement begins anew and takes one of the two; so does a finished diagram of a third one, which goes from the screen */
TEST_F(Measure, APictureThatNeverComesAgainIsGivenUp)
{
    world.glance = [](struct counted_picture *seen) { seen->y += world.ticks == 25u ? 16u : world.ticks % 2u * 8u; return true; };
    uint32_t why = COUNTED_FINE;
    for (int n = 0; n < 500 && why != COUNTED_READY; ++n)
        why = step();
    ASSERT_EQ(why, uint32_t{COUNTED_READY});
    EXPECT_EQ(world.lines.size(), 288u);
    EXPECT_EQ(world.tops.size(), 1u);
    for (int n = 0; n < 1000; ++n)
        ASSERT_EQ(step(0u), uint32_t{COUNTED_FINE});
    world.glance = [](struct counted_picture *seen) { seen->y += 24u + world.ticks % 2u * 8u; return true; };
    EXPECT_EQ(until_other(0u), 25);
    world.lines.clear();
    world.tops.clear();
    ASSERT_GT(until_ready(0u), 0);
    EXPECT_EQ(world.lines.size(), 288u);
    EXPECT_EQ(world.tops.size(), 1u);
}

/* A guess that is another one each time is no picture at all: nothing is begun */
TEST_F(Measure, AGuessThatIsNeverTheSame)
{
    outside().maps[1].fill(1u);
    world.glance = [](struct counted_picture *seen) { seen->guessed = 1u; seen->height += world.looks; return true; };
    for (int n = 0; n < 200; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
    EXPECT_EQ(outside().maps[1][0], 1u);
    world.glance = nullptr;
    EXPECT_GT(until_ready(), 0);
}

/* ---- words of the live picture that do not belong together: Canon is writing them ---- */
constexpr uint32_t counted_picture::*const GEOMETRY_AND_COLOURS[] = {&counted_picture::pitch, &counted_picture::x,      &counted_picture::y,
                                                                     &counted_picture::width, &counted_picture::height, &counted_picture::matrix,
                                                                     &counted_picture::range, &counted_picture::curve};
uint32_t counted_picture::*passing;

/* One look that found other words began the measurement anew, so the diagram never came. Now it comes, whichever word it is, and only lines of one picture
 * are counted, each once. The right words are there in the first tick and in the 25th, where a picture that never stays is taken */
TEST_F(Measure, WordsThatChangeForeverDoNotHoldTheDiagramBack)
{
    using Glance = bool (*)(struct counted_picture *);
    static const Glance glances[] = {
        [](struct counted_picture *seen) { seen->*passing += world.looks % 2u ? 0u : 8u; return true; },       /* each second look */
        [](struct counted_picture *seen) { seen->*passing += world.looks % 97u ? 0u : 8u; return true; },      /* now and then */
        [](struct counted_picture *seen) { seen->*passing += world.ticks % 2u ? 0u : 8u; return true; },       /* each second tick */
        [](struct counted_picture *seen) { seen->*passing += world.ticks % 4u == 1u ? 0u : 8u; return true; }, /* three ticks of four */
    };
    for (const Glance glance : glances)
        for (uint32_t counted_picture::*const word : GEOMETRY_AND_COLOURS) {
            world = World();
            outside() = Outside();
            counted_measure_state = {};
            passing = word;
            world.glance = glance;
            ASSERT_GT(until_ready(), 0);
            ASSERT_EQ(world.lines.size(), 288u);
            EXPECT_EQ(outside().maps[1][0], 288u);
            EXPECT_EQ(world.rows.size(), COUNTED_ROWS);
            world.lines.clear();
            for (int n = 0; n < 1000; ++n) /* and it stands */
                ASSERT_EQ(step(0u), uint32_t{COUNTED_FINE});
            EXPECT_TRUE(world.lines.empty());
        }
}

/* Two wrong pictures take turns, and between them the right one is there for twelve ticks: at the beginning, and when a wrong one is counted already. The
 * right one is taken and stays */
TEST_F(Measure, WrongPicturesThatChangeNeverReplaceTheRightOne)
{
    for (const uint32_t wrong_at_first : {0u, 12u}) {
        world = World();
        counted_measure_state = {};
        static uint32_t before;
        before = wrong_at_first;
        world.glance = [](struct counted_picture *seen) {
            const uint32_t tick = world.ticks <= before ? 0u : (world.ticks - 1u - before) % 26u;
            seen->y += tick == 0u ? 8u : tick == 13u ? 16u : 0u;
            return true;
        };
        for (uint32_t n = 0; n < wrong_at_first; ++n)
            EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
        EXPECT_EQ(world.lines.empty(), wrong_at_first == 0u);
        if (wrong_at_first) {
            EXPECT_EQ(until_other(), 5); /* the first of these ticks still has the wrong one */
        }
        world.lines.clear();
        world.tops.clear();
        ASSERT_GT(until_ready(), 0);
        EXPECT_EQ(world.lines.size(), 288u);
        EXPECT_EQ(world.tops, std::set<uint32_t>{0u});
        for (int n = 0; n < 1000; ++n)
            ASSERT_EQ(step(0u), uint32_t{COUNTED_FINE});
    }
}

/* Canon's words for the part were there once: a guess is no picture then, however long it stays. counted.c ends the measurement after half a second, and
 * the next one takes the guess */
TEST_F(Measure, AGuessDoesNotReplaceCanonsWords)
{
    ASSERT_NO_FATAL_FAILURE(step_until_first(world.lines));
    const size_t lines = world.lines.size();
    world.glance = [](struct counted_picture *seen) { seen->guessed = 1u; seen->y += 18u; return true; };
    for (int n = 0; n < 100; ++n)
        ASSERT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
    EXPECT_EQ(world.lines.size(), lines);
    counted_measure_reset();
    world.tops.clear();
    ASSERT_GT(until_ready(), 0);
    EXPECT_EQ(world.tops, std::set<uint32_t>{18u});
    world.glance = nullptr; /* and Canon's words take their place again */
    EXPECT_EQ(until_other(0u), 4);
    world.tops.clear();
    ASSERT_GT(until_ready(0u), 0);
    EXPECT_EQ(world.tops, std::set<uint32_t>{0u});
}

/* Ticks without a picture between those with another one neither count nor begin the count anew */
TEST_F(Measure, AnotherPictureThatIsAwayInBetween)
{
    ASSERT_GT(until_ready(), 0);
    ++world.picture.curve;
    for (int n = 0; n < 3; ++n) {
        EXPECT_EQ(step(0u), uint32_t{COUNTED_FINE});
        world.there = false;
        EXPECT_EQ(step(0u), uint32_t{COUNTED_NO_PICTURE});
        world.there = true;
    }
    EXPECT_EQ(step(0u), uint32_t{COUNTED_OTHER});
}

/* The same when there is no picture at most looks */
TEST_F(Measure, APictureThatIsAwayAgainAndAgainDoesNotHoldTheDiagramBack)
{
    world.glance = [](struct counted_picture *) { return world.ticks % 3u == 0u && world.looks % 4u == 0u; };
    uint32_t why = COUNTED_FINE;
    for (int n = 0; n < 500 && why != COUNTED_READY; ++n) {
        why = step();
        ASSERT_NE(why, uint32_t{COUNTED_OTHER});
    }
    EXPECT_EQ(why, uint32_t{COUNTED_READY});
    EXPECT_EQ(world.lines.size(), 288u);
}

/* The first look of all found the wrong words, and they never come again */
TEST_F(Measure, APassingPictureAtTheBeginningIsForgotten)
{
    world.glance = [](struct counted_picture *seen) { seen->height += world.looks == 1u ? 8u : 0u; return true; };
    EXPECT_GT(until_ready(), 0);
    EXPECT_EQ(world.points, 1024u * 288u);
}

/* A tick ends after eight looks that did not find the picture, also when others between them did */
TEST_F(Measure, ATickHasEightWrongLooksAtMost)
{
    ASSERT_NO_FATAL_FAILURE(step_until_first(world.lines));
    for (const bool there : {false, true}) {
        world.there = there;
        world.glance = [](struct counted_picture *seen) { ++seen->range; return true; };
        world.looks = 0u;
        step();
        EXPECT_EQ(world.looks, 8u);
    }
    world.glance = [](struct counted_picture *seen) { seen->range += world.looks % 2u; return true; };
    world.a_portion = 1u;
    world.looks = 0u;
    world.lines.clear();
    step();
    EXPECT_EQ(world.lines.size(), 7u);
    EXPECT_EQ(world.looks, 15u);
}

TEST_F(Measure, SaysWhyItCannotBegin)
{
    world.known = false;
    for (int n = 0; n < 3; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
    EXPECT_EQ(step(), uint32_t{COUNTED_CODING});
    world.known = true;
    world.ready = false;
    EXPECT_EQ(step(), uint32_t{COUNTED_NO_COPY});
    world.ready = true;
    EXPECT_GT(until_ready(), 0);
}

TEST_F(Measure, SaysWhenCanonRefusesALine)
{
    for (int n = 0; n < 8; ++n)
        step();
    world.copies = false;
    for (int n = 0; n < 10; ++n)
        EXPECT_EQ(step(), uint32_t{COUNTED_NO_COPY});
    world.copies = true;
    EXPECT_GT(until_ready(), 0);
    EXPECT_EQ(world.lines.size(), 288u);
}

/* The timer counts down. When it jumps to a higher number, a tick ends there, and the measurement goes on in the next one */
TEST_F(Measure, ATimerThatJumpsUpEndsOnlyItsTick)
{
    ASSERT_NO_FATAL_FAILURE(step_until_first(world.lines));
    world.lines.clear();
    static uint32_t reads;
    reads = 0u;
    canon_memory().before_read = [](uint32_t address) {
        if (address == CANON_MICROSECOND_TIMER)
            canon_memory()[CANON_MICROSECOND_TIMER] = reads++ ? 0xFFFFFFFFu : 0xFFFFFFFEu; /* 1 more than before is 0xFFFFFFFF less */
    };
    EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
    EXPECT_EQ(world.lines.size(), 1u);
    canon_memory().before_read = [](uint32_t address) {
        if (address == CANON_MICROSECOND_TIMER)
            canon_memory()[CANON_MICROSECOND_TIMER] = world.timer -= 10u;
    };
    EXPECT_GT(until_ready(), 0);
}

/* Canon's tasks use up the time of each tick before its first portion: one is done all the same */
TEST_F(Measure, ATickWithoutTimeDoesOnePortion)
{
    canon_memory().before_read = [](uint32_t address) {
        if (address == CANON_MICROSECOND_TIMER)
            canon_memory()[CANON_MICROSECOND_TIMER] = world.timer -= 30000u;
    };
    EXPECT_EQ(until_ready(SCOPES_MAPS, WITH_LINES, 1000), int(4u + 64u + 288u + COUNTED_ROWS));
}

/* It has to be the same picture in four ticks. The live one can be away in between, an image that was away begins anew */
TEST_F(Measure, APictureThatIsAwayBeforeTheBeginning)
{
    for (const uint32_t choice : {WITH_LINES, WITH_LINES | COUNTED_PLAYBACK})
        for (int seen = 1; seen <= 3; ++seen) {
            const auto step = [choice] { return Measure::step(SCOPES_MAPS, choice); };
            counted_measure_reset();
            for (int n = 0; n < seen; ++n)
                EXPECT_EQ(step(), uint32_t{COUNTED_FINE});
            world.there = false;
            EXPECT_EQ(step(), uint32_t{COUNTED_NO_PICTURE});
            world.there = true;
            world.known = false; /* so that the beginning says that it is one */
            for (int n = 0; n < 3 - (choice & COUNTED_PLAYBACK ? 0 : seen); ++n)
                EXPECT_EQ(step(), uint32_t{COUNTED_FINE}) << seen;
            EXPECT_EQ(step(), uint32_t{COUNTED_CODING}) << seen;
            world.known = true;
        }
}

/* ---- in playback ---- */

class Playback : public Measure {
protected:
    static constexpr uint32_t UNIT = COUNTED_OF_UNIT | COUNTED_PLAYBACK, HISTOGRAM = COUNTED_HISTOGRAM | COUNTED_PLAYBACK;
    Playback()
    {
        world.picture.image = 0x91180003u;
        world.picture.height = 682u;
    }
    static void anew()
    {
        counted_measure_reset();
        world.lines.clear();
        world.places.clear();
        world.rows.clear();
    }
};

TEST_F(Playback, AnImageIsCountedOnceWithTheDiagramOfTheUnit)
{
    ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
    EXPECT_EQ(world.lines.size(), 171u); /* every fourth */
    EXPECT_EQ(world.points, 1024u * 171u);
    EXPECT_EQ(std::set<uint32_t>(world.places.begin(), world.places.end()).size(), 1u);
    EXPECT_EQ(world.rows.size(), COUNTED_ROWS);
    EXPECT_EQ(world.finished, 1u);
    EXPECT_EQ(world.outlines + world.bars, 0u);
    EXPECT_EQ(world.finder, 0u);
    world.lines.clear();
    for (int n = 0; n < 1000; ++n)
        ASSERT_EQ(step(0u, UNIT), uint32_t{COUNTED_FINE});
    EXPECT_TRUE(world.lines.empty());
    anew();
    ASSERT_GT(until_ready(SCOPES_MAPS, UNIT | SCOPES_ON_FINDER), 0);
    EXPECT_EQ(world.finder, 1u);
}

/* An image that is another one in each tick is never begun */
TEST_F(Playback, BeginsWhenTheImageHasBeenTheSameForAMoment)
{
    outside().maps[1].fill(1u);
    for (int n = 0; n < 200; ++n) {
        ++world.picture.image;
        EXPECT_EQ(step(SCOPES_MAPS, UNIT), uint32_t{COUNTED_FINE});
    }
    EXPECT_EQ(outside().maps[1][0], 1u);
    EXPECT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
}

TEST_F(Playback, TheHistogramOfAnImage)
{
    for (const uint32_t rgb : {0u, 1u})
        for (const uint32_t matrix : {uint32_t{PICTURE_709}, uint32_t{PICTURE_601}}) {
            anew();
            world.picture.matrix = matrix;
            ASSERT_GT(until_ready(SCOPES_MAPS, HISTOGRAM | (rgb ? COUNTED_DETAIL : 0u)), 0);
            EXPECT_EQ(world.bars, 1u + rgb);
            EXPECT_EQ(world.points, 1024u * 171u);
            EXPECT_EQ(world.rows.size(), COUNTED_ROWS);
            EXPECT_EQ(world.finished, 0u);
        }
}

/* At most 300 lines, spread evenly: every one, every second, every fourth and so on. 128 and 4096 are the lowest and the highest image */
TEST_F(Playback, TheNumberOfLinesAtEachLimitOfTheHeight)
{
    for (const uint32_t height : {128u, 299u, 300u, 301u, 599u, 600u, 601u, 1199u, 1200u, 1201u, 2399u, 2400u, 2401u, 4095u, 4096u}) {
        anew();
        world.picture.width = 1600u;
        world.picture.height = height;
        ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
        uint32_t apart = 1u;
        while (300u * apart < height)
            apart *= 2u;
        std::vector<uint32_t> want;
        for (uint32_t line = 0u; line < height; line += apart)
            want.push_back(line);
        EXPECT_EQ(world.lines, want) << height;
        EXPECT_EQ(world.points, 1600u * want.size()) << height;
    }
}

TEST_F(Playback, TheHistogramWithoutItsScale)
{
    world.scale = 0u;
    ASSERT_GT(until_ready(SCOPES_MAPS, HISTOGRAM), 0);
    EXPECT_EQ(world.rows.size(), COUNTED_ROWS); /* the fake of the lines looks at the scale of each */
}

TEST_F(Playback, TheCieDiagramOfAnImage)
{
    ASSERT_GT(until_ready(SCOPES_MAPS, WITH_LINES | COUNTED_PLAYBACK), 0);
    EXPECT_EQ(world.outlines, 1u);
    EXPECT_EQ(std::set<uint32_t>(world.places.begin(), world.places.end()).size(), 1u);
}

/* The diagram says at once that it does not belong to what is there now, and the new image is counted */
TEST_F(Playback, AnotherImageEndsTheDiagram)
{
    for (uint32_t counted_picture::*const word : {&counted_picture::image, &counted_picture::low, &counted_picture::high, &counted_picture::width}) {
        anew();
        ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
        world.picture.*word += 32u;
        EXPECT_EQ(step(0u, UNIT), uint32_t{COUNTED_OTHER});
        world.rows.clear();
        EXPECT_GT(until_ready(0u, UNIT), 0);
        world.picture.*word -= 32u;
    }
}

/* Away for long, and then there again */
TEST_F(Playback, AnImageThatIsGoneEndsTheDiagram)
{
    ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
    world.there = false;
    EXPECT_EQ(step(0u, UNIT), uint32_t{COUNTED_OTHER});
    for (int n = 0; n < 500; ++n)
        ASSERT_EQ(step(0u, UNIT), uint32_t{COUNTED_NO_PICTURE});
    world.there = true;
    world.rows.clear();
    EXPECT_GT(until_ready(0u, UNIT), 0);
}

/* The next image comes after the last line of the old one was counted: the finished map is not said to be ready, and the new image is counted */
TEST_F(Playback, AnotherImageWhileTheMapIsDrawnBeginsAnew)
{
    for (const bool gone : {false, true}) {
        anew();
        ASSERT_NO_FATAL_FAILURE(step_until_first(world.rows, UNIT));
        world.there = !gone;
        ++world.picture.image;
        world.lines.clear();
        uint32_t why = COUNTED_FINE;
        for (int n = 0; n < 100 && !why; ++n)
            why = step(SCOPES_MAPS, UNIT);
        ASSERT_EQ(why, uint32_t{COUNTED_OTHER});
        world.there = true;
        world.rows.clear();
        ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
        EXPECT_EQ(world.lines.size(), 171u);
    }
}

/* The next image comes while one is counted: no point of the first one is in the diagram of the second */
TEST_F(Playback, AnotherImageDuringTheCountBeginsAnew)
{
    for (int n = 0; n < 8; ++n)
        ASSERT_EQ(step(SCOPES_MAPS, UNIT), uint32_t{COUNTED_FINE});
    ASSERT_GT(world.lines.size(), 0u);
    ++world.picture.image;
    world.picture.low += 0x800000u;
    world.lines.clear();
    world.places.clear();
    EXPECT_EQ(step(SCOPES_MAPS, UNIT), uint32_t{COUNTED_OTHER});
    ASSERT_GT(until_ready(SCOPES_MAPS, UNIT), 0);
    EXPECT_EQ(world.lines.size(), 171u);
    EXPECT_EQ(std::count(world.places.begin(), world.places.end(), world.picture.low), 171);
}

} // namespace
