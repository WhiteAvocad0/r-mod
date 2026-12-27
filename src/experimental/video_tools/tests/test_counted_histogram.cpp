/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The histogram from the numbers that Canon counts, and in playback from the points of the image (counted_histogram.c), with the real files for the window and its place.
 * Real: counted_histogram.c, scopes_plan.c, scopes_look.c, video_line.c.
 * Mocks: Canon's record with the numbers, in Canon's memory (support/counted_outside.h), the settings and the check of a pointer.
 * Limits: 1/32 of the points and one beside it, codes 0 and 1023, the end of a count, each word of the record wrong for ever and right again, numbers of two
 * pictures. */
#include "support/counted_outside.h"

#include <algorithm>

extern "C" {
#include "counted_picture.h"
}

namespace {
uint32_t values[VIDEO_SETTINGS]; /* what the pages in the menu say */
constexpr uint32_t RECORD = 0x20000u, TABLES = 0x30000u, SETTINGS = 0x40000u, TYPE = SETTINGS + 0x520u;
constexpr uint32_t LEVELS = 256u, BRIGHTNESS = 0u, RED = 1u, GREEN = 2u, BLUE = 3u;
uint32_t old_coding;
constexpr uint32_t POINTS = 1024u * 576u, LIGHT = 254u, LINE = 255u;
} // namespace

extern "C" {
struct video_settings_state video_settings_state;
uint32_t video_setting_used(uint32_t setting) { return values[setting]; }
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return !(pointer & 3u) && pointer >= 0x1000u && pointer <= 0x80000000u - bytes; }
/* test_counted_unit.cpp has the formula. Here red is the brightness and green and blue are the two codes of the colour */
void counted_unit_rgb(const struct counted_pair *pair, uint32_t old, uint32_t rgb[2][3])
{
    old_coding = old;
    for (uint32_t i = 0u; i < 2u; ++i) {
        rgb[i][0] = pair->y[i];
        rgb[i][1] = pair->cb;
        rgb[i][2] = pair->cr;
    }
}
}

namespace {

class Histogram : public ::testing::Test {
protected:
    Histogram()
    {
        canon_memory().clear();
        outside() = Outside();
        counted_histogram_state = {};
        scopes_state = {};
        std::fill(std::begin(values), std::end(values), 0u);
        tables(TABLES);
        canon_memory()[CANON_HISTOGRAM_COUNT] = RECORD;
        canon_memory()[RECORD + 4u] = POINTS;
        canon_memory()[CANON_GUI_SETTINGS] = SETTINGS;
    }
    void tables(uint32_t at)
    {
        base = at;
        for (uint32_t i = 0u; i < 4u; ++i)
            canon_memory()[RECORD + 8u + 4u * i] = at + 0x400u * i;
    }
    uint32_t &count(uint32_t table, uint32_t level) const { return canon_memory()[base + 0x400u * table + 4u * level]; }

    /* The whole map, from the lowest line on: how high is the light in this column */
    static uint32_t high(uint32_t x)
    {
        uint32_t line[COUNTED_WORDS + 1u] = {}, high = 0u;
        for (uint32_t row = COUNTED_ROWS; row--;) {
            counted_histogram_line(row, 0u, line);
            const Cell found = cell(line, x);
            EXPECT_EQ(found.quarter, x / 128u);
            EXPECT_TRUE(found.light == 0u || found.light == LIGHT);
            if (found.light) {
                EXPECT_EQ(high, COUNTED_ROWS - 1u - row) << "a hole in column " << x;
                ++high;
            }
        }
        EXPECT_EQ(line[COUNTED_WORDS], 0u);
        return high;
    }
    uint32_t base = 0u;
};

TEST_F(Histogram, CanonsSettingSaysBrightnessOrRgb)
{
    EXPECT_EQ(counted_histogram_rgb(), 0u);
    canon_memory()[TYPE] = 1u;
    EXPECT_EQ(counted_histogram_rgb(), 1u);
    canon_memory()[TYPE] = 2u;
    EXPECT_EQ(counted_histogram_rgb(), 0u);
    canon_memory()[CANON_GUI_SETTINGS] = 0u; /* right after the start */
    EXPECT_EQ(counted_histogram_rgb(), 0u);
}

/* Compared with a division: each level has two columns, and 1/32 of the points is the full height */
TEST_F(Histogram, BrightnessHasTwoColumnsForEachLevel)
{
    for (uint32_t level = 0u; level < LEVELS; ++level)
        count(BRIGHTNESS, level) = level * level * 3u / 8u; /* up to 24384, more than 1/32 */
    ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
    for (uint32_t x = 0u; x < 512u; x += x < 40u || x > 460u ? 1u : 17u) {
        const uint64_t want = uint64_t{count(BRIGHTNESS, x / 2u)} * 4096u / POINTS;
        ASSERT_EQ(high(x), std::min<uint64_t>(want, COUNTED_ROWS)) << x;
    }
}

TEST_F(Histogram, AllPointsInOneLevelFillItsColumnsWithAnyNumberOfPoints)
{
    for (const uint32_t points : {1024u, POINTS, 0x3FFFFFu}) {
        canon_memory()[RECORD + 4u] = points;
        count(BRIGHTNESS, 0u) = points;
        count(BRIGHTNESS, 1u) = points / 32u - 1u;
        count(BRIGHTNESS, 2u) = 0xFFFFFFFFu;
        ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
        EXPECT_EQ(high(0u), COUNTED_ROWS);
        EXPECT_LT(high(2u), COUNTED_ROWS);
        EXPECT_GE(high(2u), COUNTED_ROWS - 5u);
        EXPECT_EQ(high(4u), COUNTED_ROWS);
        EXPECT_EQ(high(6u), 0u);
    }
}

/* Just below, at and above 1/32 of the points, also when that is no whole number, and the first counts that can be seen: compared with a division */
TEST_F(Histogram, TheHeightAtItsLimits)
{
    for (const uint32_t points : {1024u, 1025u, 1055u, POINTS, 0x3FFFFFu})
        for (const uint32_t n : {0u, 1u, points / 4096u, points / 4096u + 1u, points / 32u - 1u, points / 32u, points / 32u + 1u, points / 32u + 2u}) {
            canon_memory()[RECORD + 4u] = points;
            count(BRIGHTNESS, 0u) = n;
            canon_memory()[RECORD + 8u] = TABLES;
            counted_histogram_state = {};
            ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
            EXPECT_EQ(high(0u), std::min<uint64_t>(uint64_t{n} * 4096u / points, COUNTED_ROWS)) << points << " " << n;
        }
}

TEST_F(Histogram, RgbHasThreePartsWithTheLargerOneOfTwoLevels)
{
    count(BRIGHTNESS, 0u) = POINTS; /* is not asked for */
    count(RED, 0u) = POINTS / 64u;
    count(GREEN, 101u) = POINTS / 128u;
    count(GREEN, 100u) = 5u;
    count(BLUE, 255u) = POINTS;
    ASSERT_EQ(counted_histogram_take(1u), uint32_t{COUNTED_FINE});
    for (uint32_t x = 0u; x < 512u; ++x)
        ASSERT_EQ(counted_histogram_state.bar[x], x == 0u ? 64u : x == 128u + 50u ? 32u : x == 383u ? 128u : 0u) << x;
    EXPECT_EQ(high(0u), 64u);
}

/* Canon gives each picture other tables. The same ones with the same numbers are the last picture still */
TEST_F(Histogram, OnlyAnotherPictureIsNew)
{
    count(BRIGHTNESS, 7u) = 1000u;
    ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
    for (int n = 0; n < 100; ++n)
        ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_OLD});
    count(BRIGHTNESS, 7u) = 1001u;
    EXPECT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
    tables(TABLES + 0x1000u);
    count(BRIGHTNESS, 7u) = 1001u; /* a scene that stands still */
    EXPECT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
}

/* The same number in each level is no reason to see no change */
TEST_F(Histogram, AFlatPictureThatChangesIsNew)
{
    for (uint32_t number = 1u; number < 100u; ++number) {
        for (uint32_t level = 0u; level < LEVELS; ++level)
            count(BRIGHTNESS, level) = number;
        ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
    }
}

/* Each word of the record wrong for ever, and then right again */
TEST_F(Histogram, ARecordThatIsNotWholeCountsAsNone)
{
    const struct { uint32_t address, wrong; } words[] = {
        {CANON_HISTOGRAM_COUNT, 0u}, {CANON_HISTOGRAM_COUNT, RECORD + 1u}, {CANON_HISTOGRAM_COUNT, 0xF0000000u}, {RECORD + 4u, 0u}, {RECORD + 4u, 1023u},
        {RECORD + 4u, 0x400000u}, {RECORD + 8u, 0u}, {RECORD + 12u, TABLES + 0x800u}, {RECORD + 16u, TABLES}, {RECORD + 20u, 0xFFFFFFFCu},
    };
    uint32_t number = 0u;
    for (const auto &word : words) {
        const uint32_t right = canon_memory()[word.address];
        canon_memory()[word.address] = word.wrong;
        for (int n = 0; n < 50; ++n)
            ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_NO_NUMBERS}) << std::hex << word.address;
        canon_memory()[word.address] = right;
        count(BRIGHTNESS, 0u) = ++number;
        ASSERT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE}) << std::hex << word.address;
    }
}

/* Canon goes on to the next picture while the numbers are read */
TEST_F(Histogram, NumbersOfTwoPicturesAreNotMixed)
{
    for (const uint32_t what : {RECORD + 4u, RECORD + 8u}) {
        canon_memory().before_read = [&](uint32_t address) {
            if (address != TABLES + 4u * 200u)
                return;
            if (what == RECORD + 8u)
                tables(TABLES + 0x1000u);
            else
                canon_memory()[what] = POINTS - 1u;
        };
        EXPECT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_NO_NUMBERS});
        canon_memory().before_read = nullptr;
        tables(TABLES);
        count(BRIGHTNESS, 9u) = what;
        EXPECT_EQ(counted_histogram_take(0u), uint32_t{COUNTED_FINE});
    }
}

TEST_F(Histogram, LinesStandAtEachQuarterBelowTheColumns)
{
    for (const uint32_t rgb : {0u, 1u}) {
        const uint32_t last = rgb ? 383u : 511u;
        counted_histogram_plan(rgb, 0u);
        count(rgb ? RED : BRIGHTNESS, 0u) = POINTS / 64u + rgb; /* 64 lines high, in the first column */
        ASSERT_EQ(counted_histogram_take(rgb), uint32_t{COUNTED_FINE});
        uint32_t line[COUNTED_WORDS + 1u] = {};
        for (const uint32_t row : {0u, 127u}) {
            counted_histogram_line(row, 1u, line);
            for (uint32_t x = 0u; x <= last; ++x) {
                const bool bar = row == 127u && x < (rgb ? 1u : 2u), on = x % 128u < 2u || x >= last - 1u;
                ASSERT_EQ(cell(line, x).light, bar ? LIGHT : on ? LINE : 0u) << row << " " << x;
            }
        }
    }
}

/* The window is that of the waveform with its size and side, whatever type and gain the waveform has */
TEST_F(Histogram, StandsInTheWindowOfTheWaveform)
{
    for (const uint32_t finder : {0u, 1u})
        for (const uint32_t side : {0u, 1u})
            for (const uint32_t size : {0u, 1u, 2u}) {
                values[VIDEO_SET_WAVEFORM_SIDE] = side;
                values[VIDEO_SET_WAVEFORM_SIZE] = size;
                values[VIDEO_SET_WAVEFORM_GAIN] = 0u;
                struct scopes_plan want = {};
                ASSERT_TRUE(scopes_plan_make(SCOPES_WAVEFORM, 2048u, 1080u, &want));
                scopes_look(&want, SCOPES_WAVEFORM, finder);
                values[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_YPBPR;
                values[VIDEO_SET_WAVEFORM_GAIN] = VIDEO_GAIN_FOUR;
                counted_histogram_plan(0u, finder);
                values[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_LINE;
                EXPECT_TRUE(std::equal(want.layer, want.layer + 14, scopes_state.plan.layer));
                EXPECT_EQ(scopes_state.plan.opacity, want.opacity);
                EXPECT_EQ(scopes_state.plan.colour[0], finder);
            }
}

/* The waveform draws its spot with the cells that are lines here */
TEST_F(Histogram, ASpotOfTheWaveformDoesNotColourTheLines)
{
    counted_histogram_plan(0u, 0u);
    const std::array<uint32_t, 4> lines = {scopes_state.plan.colour[5], scopes_state.plan.colour[6], scopes_state.plan.colour[7], scopes_state.plan.colour[8]};
    values[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_SPOT;
    counted_histogram_plan(0u, 0u);
    EXPECT_TRUE(std::equal(lines.begin(), lines.end(), scopes_state.plan.colour + 5));
    EXPECT_EQ(lines[0], lines[1]);
    EXPECT_EQ(scopes_state.plan.spot, 0u);
}

/* Select Line marks its line in the live picture, for the waveform only */
TEST_F(Histogram, SelectLineOfTheWaveformMarksNothing)
{
    values[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_ONE_LINE;
    video_settings_state.line_used = 0x8000u;
    counted_histogram_plan(0u, 0u);
    EXPECT_EQ(scopes_state.plan.line, 0u);
    EXPECT_NE(scopes_state.plan.area[6], SCOPES_ONE_LINE);
}

TEST_F(Histogram, BrightnessIsGrayAndRgbHasItsColours)
{
    using Colour = std::array<uint32_t, 4>;
    const auto quarter = [](uint32_t n) {
        const uint32_t *at = scopes_state.plan.colour + 9u + 4u * n;
        return Colour{at[0], at[1], at[2], at[3]};
    };
    counted_histogram_plan(0u, 0u);
    for (uint32_t n = 0u; n < 4u; ++n)
        EXPECT_EQ(quarter(n), (Colour{220u, 220u, 220u, 255u}));
    values[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_YPBPR;
    counted_histogram_plan(1u, 0u);
    EXPECT_EQ(quarter(0u), (Colour{255u, 0u, 0u, 255u}));
    EXPECT_EQ(quarter(1u), (Colour{0u, 255u, 0u, 255u}));
    EXPECT_EQ(quarter(2u), (Colour{0u, 0u, 255u, 255u}));
    EXPECT_EQ(scopes_state.plan.layer[10], 384u);
}

/* ---- an image in playback ---- */

class ImageHistogram : public Histogram {
protected:
    ImageHistogram() { std::fill(std::begin(counts), std::end(counts), uint16_t{0u}); }
    /* So many pairs, all alike */
    void count_pairs(uint32_t y0, uint32_t y1, uint32_t cb, uint32_t cr, uint32_t pairs, uint32_t old = 0u)
    {
        const uint64_t bits = cb | uint64_t{y0} << 10 | uint64_t{cr} << 20 | uint64_t{y1} << 30;
        std::vector<uint8_t> bytes;
        for (uint32_t i = 0u; i < 5u * pairs; ++i)
            bytes.push_back(uint8_t(bits >> 8u * (i % 5u)));
        counted_histogram_points(bytes.data(), pairs, old, half);
    }
    static uint16_t counts[2u * COUNTS_HALF];
    volatile uint16_t *half[2] = {counts, counts + COUNTS_HALF};
};
uint16_t ImageHistogram::counts[2u * COUNTS_HALF];

/* Four codes are one level, each point is in the brightness and in each colour, and nothing else is written */
TEST_F(ImageHistogram, EachPointIsCountedInFourTables)
{
    count_pairs(1023u, 0u, 400u, 603u, 10u, 1u);
    EXPECT_EQ(old_coding, 1u);
    count_pairs(3u, 4u, 0u, 1023u, 1u);
    EXPECT_EQ(old_coding, 0u);
    const std::vector<std::pair<uint32_t, uint32_t>> expected = {{255u, 20u},        {0u, 22u},          {1u, 2u},           {256u + 255u, 20u}, {256u, 22u}, {257u, 2u},
                                                                 {512u + 100u, 40u}, {512u, 4u},         {768u + 150u, 40u}, {768u + 255u, 4u}};
    uint32_t sum = 0u, wanted = 0u;
    for (const auto &[at, count] : expected) {
        EXPECT_EQ(counts[at], count) << at;
        wanted += count;
    }
    for (const uint32_t count : counts)
        sum += count;
    EXPECT_EQ(sum, wanted);
}

/* 1023 is the highest code and 255 the highest level: four codes for each, also at the end */
TEST_F(ImageHistogram, TheCodesAtTheEdgesOfALevel)
{
    for (const uint32_t code : {0u, 3u, 4u, 511u, 512u, 1019u, 1020u, 1022u, 1023u}) {
        std::fill(std::begin(counts), std::end(counts), uint16_t{0});
        count_pairs(code, code, code, code, 1u);
        for (uint32_t table = 0u; table < 4u; ++table)
            EXPECT_EQ(counts[256u * table + code / 4u], 4u) << code << " " << table;
    }
}

/* A count ends before it reaches the bit of the lines, however many points come */
TEST_F(ImageHistogram, ACountStopsAtItsEnd)
{
    for (const uint32_t before : {COUNTS_MOST - 4u, COUNTS_MOST - 2u, COUNTS_MOST}) {
        std::fill(std::begin(counts), std::end(counts), uint16_t{0});
        counts[25] = uint16_t(before);
        count_pairs(100u, 100u, 0u, 0u, 3u);
        EXPECT_EQ(counts[25], COUNTS_MOST) << before;
        EXPECT_EQ(counts[24] + counts[26], 0u);
    }
}

/* The same height as over the live picture: 1/32 of the points fills it */
TEST_F(ImageHistogram, TheBarsOfTheBrightness)
{
    constexpr uint32_t ALL = 1024u * 144u;
    counts[10] = uint16_t(2u * ALL / 64u); /* half of the height */
    counts[11] = uint16_t(2u * ALL / 32u);
    counts[12] = COUNTS_MOST; /* a sky of one level: more than a count can hold */
    counts[255] = 2u;
    counted_histogram_bars(0u, ALL, half);
    for (uint32_t x = 0u; x < 512u; ++x) {
        const uint32_t level = x / 2u;
        EXPECT_EQ(high(x), level == 10u ? 64u : level == 11u || level == 12u ? 128u : 0u) << x;
    }
}

TEST_F(ImageHistogram, TheBarsOfTheThreeColours)
{
    constexpr uint32_t ALL = 1024u * 144u;
    counts[7] = COUNTS_MOST;             /* the brightness is not in this diagram */
    counts[256u + 20u] = uint16_t(ALL / 32u);  /* red: two levels are one column, and the larger one counts */
    counts[256u + 21u] = uint16_t(ALL / 64u);
    counts[512u + 41u] = uint16_t(ALL / 16u);
    counts[768u + 254u] = uint16_t(ALL / 64u);
    counted_histogram_bars(1u, ALL, half);
    for (uint32_t x = 0u; x < 512u; ++x)
        EXPECT_EQ(high(x), x == 10u ? 64u : x == 128u + 20u ? 128u : x == 256u + 127u ? 32u : 0u) << x;
}

} // namespace
