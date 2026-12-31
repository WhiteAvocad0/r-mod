/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Which live picture there is for the processor (live_picture.c), from the words in Canon's memory.
 * Real: live_picture.c.
 * Mocks: Canon's memory (support/counted_outside.h) and the check of a pointer.
 * Limits: parts of 256 columns and lines and one less, each first and last column of a group of 8, the highest place below 4 GB, words that change between
 * two looks, pointers that are none. */
#include "support/counted_outside.h"

extern "C" {
#include "counted_picture.h"

uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return !(pointer & 3u) && pointer >= 0x1000u && pointer <= 0x80000000u - bytes; }
}

namespace {

constexpr uint32_t WAYS = 0x20000u, COUNT = 0x30000u, VIEW = 0x40000u, CONTROL = 0x50000u;
constexpr uint32_t WAY = WAYS + 0x118u + 0x98u, LOW = 0x01234500u; /* the second way is in use */

class LivePicture : public ::testing::Test {
protected:
    LivePicture()
    {
        canon_memory().clear();
        memory(CANON_HISTOGRAM_WAYS) = WAYS;
        memory(CANON_HISTOGRAM_WAY) = 1u;
        memory(CANON_HISTOGRAM_COUNT) = COUNT;
        memory(CANON_LIVE_VIEW_PATH) = VIEW;
        memory(CANON_DVCTRL) = CONTROL;
        memory(VIEW + 0x40u) = LOW;
        memory(VIEW + 0x44u) = 2u;
        way({1024u, 1024u, 576u, 1024u, 576u, 0u, 0u});
        coding(0u, 2u, 5u, PICTURE_PQ);
        coding(1u, 0u, 4u, PICTURE_SRGB);
    }
    static uint32_t &memory(uint32_t address) { return canon_memory()[address]; }
    static void way(std::array<uint32_t, 7> words)
    {
        for (uint32_t i = 0u; i < 7u; ++i)
            memory(WAY + 4u * i) = words[i];
        memory(COUNT + 4u) = words[3] * words[4];
    }
    static void coding(uint32_t finder, uint32_t matrix, uint32_t range, uint32_t curve)
    {
        const uint32_t at = CONTROL + 0x1C34u + 0x24u * finder;
        memory(at) = matrix;
        memory(at + 4u) = range;
        memory(at + 0xCu) = curve;
    }
    static std::vector<uint32_t> part(uint32_t finder = 0u)
    {
        struct counted_picture p = {};
        return live_picture(finder, &p) ? words({p.pitch, p.x, p.y, p.width, p.height}) : words({});
    }
};
using Words = std::vector<uint32_t>;

TEST_F(LivePicture, OnTheRearScreen)
{
    struct counted_picture p = {};
    ASSERT_EQ(live_picture(0u, &p), 1u);
    EXPECT_EQ(p.low, LOW);
    EXPECT_EQ(p.high, 2u);
    EXPECT_EQ(p.matrix, uint32_t{PICTURE_2020});
    EXPECT_EQ(p.range, uint32_t{PICTURE_64_940});
    EXPECT_EQ(p.curve, uint32_t{PICTURE_PQ});
    EXPECT_EQ(p.guessed, 0u);
    EXPECT_EQ(part(), (Words{2560u, 0u, 0u, 1024u, 576u}));
    memory(CANON_HISTOGRAM_WAY) = 3u; /* there is no fourth way: the same part, but only guessed */
    ASSERT_EQ(live_picture(0u, &p), 1u);
    EXPECT_EQ(p.guessed, 1u);
    EXPECT_EQ(part(), (Words{2560u, 0u, 0u, 1024u, 576u}));
}

TEST_F(LivePicture, InTheViewfinderInBothOfItsWidths)
{
    way({1600u, 1600u, 900u, 1600u, 844u, 0u, 28u});
    EXPECT_EQ(part(1u), (Words{4000u, 0u, 28u, 1600u, 844u}));
    way({1408u, 1408u, 792u, 1408u, 792u, 0u, 0u});
    EXPECT_EQ(part(1u), (Words{3520u, 0u, 0u, 1408u, 792u}));
    struct counted_picture p = {};
    ASSERT_EQ(live_picture(1u, &p), 1u);
    EXPECT_EQ(p.matrix, uint32_t{PICTURE_709});
    EXPECT_EQ(p.curve, uint32_t{PICTURE_SRGB});
}

/* Only the lowest byte is the curve. What stands above it can change without another picture */
TEST_F(LivePicture, TheCurveIsAByte)
{
    coding(0u, 2u, 5u, 0xA5A5A500u | PICTURE_PQ);
    struct counted_picture p = {};
    ASSERT_EQ(live_picture(0u, &p), 1u);
    EXPECT_EQ(p.curve, uint32_t{PICTURE_PQ});
}

/* Black bars stay out, and the columns are cut to whole groups of 8 inside the part */
TEST_F(LivePicture, APartOfThePicture)
{
    way({1024u, 1024u, 682u, 1000u, 540u, 11u, 70u});
    EXPECT_EQ(part(), (Words{2560u, 16u, 70u, 992u, 540u}));
}

/* Whole groups of 8 columns inside the part, whatever its first and its last column are */
TEST_F(LivePicture, EachFirstAndLastColumn)
{
    for (uint32_t x = 0u; x <= 9u; ++x)
        for (uint32_t width = 263u; width <= 273u; ++width) {
            way({1024u, 1024u, 576u, width, 300u, x, 276u});
            uint32_t from = x, to = x + width;
            while (from % 8u)
                ++from;
            while ((to - from) % 8u)
                --to;
            EXPECT_EQ(part(), (Words{2560u, from, 276u, to - from, 300u})) << x << " " << width;
        }
}

/* The smallest part is 256 x 256, and it can end with the last column and line of the picture, not behind it */
TEST_F(LivePicture, ThePartAtTheEdgesOfThePicture)
{
    const struct { std::array<uint32_t, 7> words; bool good; } all[] = {
        {{1024u, 1024u, 682u, 256u, 256u, 768u, 426u}, true}, {{1024u, 1024u, 682u, 256u, 256u, 769u, 426u}, false}, {{1024u, 1024u, 682u, 256u, 256u, 768u, 427u}, false},
        {{1024u, 1024u, 682u, 255u, 256u, 0u, 0u}, false},    {{1024u, 1024u, 682u, 256u, 255u, 0u, 0u}, false},     {{1024u, 1024u, 682u, 1024u, 682u, 0u, 0u}, true},
        {{1024u, 1024u, 683u, 1024u, 682u, 0u, 0u}, false},
    };
    for (const auto &one : all) {
        way(one.words);
        EXPECT_EQ(part() != Words{}, one.good) << ::testing::PrintToString(one.words);
    }
}

/* The picture must not end behind 4 GB: with 2560 x 576 bytes the highest place is a multiple of 256 below that */
TEST_F(LivePicture, TheHighestPlace)
{
    const uint32_t beyond = 0u - 2560u * 576u;
    ASSERT_EQ(beyond % 256u, 0u);
    for (const uint32_t low : {beyond - 256u, beyond, beyond + 256u, 0xFFFFFF00u}) {
        memory(VIEW + 0x40u) = low;
        EXPECT_EQ(part() != Words{}, low < beyond) << low;
    }
}

/* Without the words of the way the points say how many lines the whole width has: 16:9 or 17:9 */
TEST_F(LivePicture, WithoutTheWordsOfTheWay)
{
    memory(CANON_HISTOGRAM_WAYS) = 0u;
    EXPECT_EQ(part(), (Words{2560u, 0u, 0u, 1024u, 576u}));
    memory(COUNT + 4u) = 1024u * 540u;
    EXPECT_EQ(part(), (Words{2560u, 0u, 0u, 1024u, 540u}));
    memory(COUNT + 4u) = 1600u * 844u;
    EXPECT_EQ(part(1u), (Words{4000u, 0u, 0u, 1600u, 844u}));
    for (const uint32_t points : {0u, 1024u * 577u, 1024u * 503u, 1024u * 540u + 1u}) {
        memory(COUNT + 4u) = points;
        EXPECT_EQ(part(), Words{}) << points;
    }
}

/* A word of the way that cannot be right: these words do not count, and here the points do not fit another way either */
TEST_F(LivePicture, WordsThatDoNotFitTogether)
{
    const std::array<uint32_t, 7> good = {1024u, 1024u, 682u, 1000u, 500u, 8u, 70u};
    way(good);
    ASSERT_NE(part(), Words{});
    for (const auto &[word, wrong] : std::vector<std::pair<uint32_t, uint32_t>>{
             {0u, 640u}, {0u, 0xFFFFFFFFu}, {1u, 1025u}, {1u, 900u}, {2u, 683u}, {2u, 400u}, {3u, 255u}, {3u, 1025u}, {4u, 255u}, {4u, 683u}, {4u, 499u},
             {5u, 25u}, {5u, 0xFFFFFFF8u}, {6u, 183u}, {6u, 0xFFFFFFF0u}}) {
        way(good);
        memory(COUNT + 4u) = 1000u * 500u;
        memory(WAY + 4u * word) = wrong;
        EXPECT_EQ(part(), Words{}) << word << " " << wrong;
    }
    way(good);
    for (const uint32_t wrong : {3u, 0xFFFFFFFFu}) {
        memory(CANON_HISTOGRAM_WAY) = wrong;
        EXPECT_EQ(part(), Words{});
    }
    memory(CANON_HISTOGRAM_WAY) = 1u; /* right again */
    EXPECT_NE(part(), Words{});
}

/* In photo mode there is no copy: the place is 0. And no place that Canon's copy unit does not take, or that can sleep */
TEST_F(LivePicture, WithoutAPlaceThereIsNoPicture)
{
    for (const auto &[low, high] : std::vector<std::pair<uint32_t, uint32_t>>{{0u, 0u}, {LOW, 0u}, {LOW, 4u}, {LOW, 5u}, {LOW, 6u}, {LOW, 0xFFFFFFFFu},
                                                                              {LOW + 0x80u, 2u}, {0xFFFF0000u, 2u}}) {
        memory(VIEW + 0x40u) = low;
        memory(VIEW + 0x44u) = high;
        EXPECT_EQ(part(), Words{}) << low << " " << high;
    }
    for (const uint32_t low : {0u, LOW}) { /* a low word of 0 is a good place */
        memory(VIEW + 0x40u) = low;
        memory(VIEW + 0x44u) = 3u;
        EXPECT_NE(part(), Words{}) << low;
    }
}

/* Canon goes on to the next picture between the two words */
TEST_F(LivePicture, APlaceThatChangesWhileItIsReadDoesNotCount)
{
    canon_memory().before_read = [](uint32_t address) {
        if (address == VIEW + 0x44u)
            canon_memory()[VIEW + 0x40u] += 0x100000u;
    };
    EXPECT_EQ(part(), Words{});
    static uint32_t reads;
    reads = 0u;
    canon_memory().before_read = [](uint32_t address) { /* only the high word, after it was read */
        if (address == VIEW + 0x44u && reads++ == 1u)
            canon_memory()[VIEW + 0x44u] = 3u;
    };
    EXPECT_EQ(part(), Words{});
    EXPECT_NE(part(), Words{}); /* and then it stays */
    canon_memory().before_read = nullptr;
    EXPECT_NE(part(), Words{});
}

TEST_F(LivePicture, PointersThatAreNotThereYet)
{
    for (const uint32_t pointer : {CANON_HISTOGRAM_COUNT, CANON_LIVE_VIEW_PATH, CANON_DVCTRL})
        for (const uint32_t wrong : {0u, 0xE0000000u, 0x20002u}) {
            const uint32_t right = memory(pointer);
            memory(pointer) = wrong;
            EXPECT_EQ(part(), Words{}) << pointer << " " << wrong;
            memory(pointer) = right;
            EXPECT_NE(part(), Words{});
        }
    coding(0u, 4u, 0u, 0u); /* nothing was on this display yet */
    EXPECT_EQ(part(), Words{});
}

} // namespace
