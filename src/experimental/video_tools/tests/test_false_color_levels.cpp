/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Which brightness gets which colour (false_color_levels.c). The levels are compared with the published curves, calculated here with logarithms.
 * Real: false_color_levels.c alone, it only calculates. Limits: every curve and an unknown one, a brightest code of 612 / 613 and 1023 / 1024, each of the
 * ten ISO speeds of Canon Log 3, the ends 0 and 4095 of the unit, and the memory beside the six ranges. */
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdlib>

extern "C" {
#include "false_color.h"
}

namespace {

/* Canon's numbers of the curves */
constexpr uint32_t STANDARD = 0u, CANON_LOG = 2u, HDR_PQ = 3u, CANON_LOG_3 = 5u;
constexpr uint32_t NO_CLIP = 65535u;

using Ranges = std::array<false_range, FALSE_RANGES>;

Ranges levels(uint32_t gamma, uint32_t clip)
{
    Ranges range{};
    false_color_levels(gamma, clip, range.data());
    return range;
}

void expect_range(const false_range &range, uint32_t from, uint32_t to)
{
    EXPECT_EQ(range.from, from);
    EXPECT_EQ(range.to, to);
}

/* The two curves as Canon has published them, x = 1 at 90 % reflection: the signal from 0 to 1 */
double canon_log(double x)
{
    return 0.45310179 * std::log10(10.1596 * x + 1.0) + 0.12512248;
}
double canon_log_3(double x)
{
    return x > 0.014 ? 0.36726845 * std::log10(14.98325 * x + 1.0) + 0.12240537 : 1.9754798 * x + 0.12512219;
}

/* From dark to bright, no level with two colours, the whole range from 0 to 4095 */
TEST(FalseColorLevels, TheRangesNeverOverlapWhateverCanonSays)
{
    for (uint32_t gamma = 0u; gamma < 256u; gamma += gamma < 8u ? 1u : 31u)
        for (uint32_t clip = 0u; clip <= NO_CLIP; clip += clip < 1100u ? 1u : 4957u) {
            const Ranges r = levels(gamma, clip);
            ASSERT_EQ(r[FALSE_PURPLE].from, 0u);
            ASSERT_EQ(r[FALSE_RED].to, 4095u);
            ASSERT_EQ(r[FALSE_BLUE].from, r[FALSE_PURPLE].to + 1u) << gamma << " " << clip;
            ASSERT_EQ(r[FALSE_RED].from, r[FALSE_YELLOW].to + 1u) << gamma << " " << clip;
            for (uint32_t i = 0u; i < FALSE_RANGES; ++i) {
                ASSERT_LE(r[i].from, r[i].to) << gamma << " " << clip << " " << i;
                ASSERT_TRUE(i == 0u || r[i - 1u].to < r[i].from) << gamma << " " << clip << " " << i;
            }
        }
}

TEST(FalseColorLevels, TheCamerasOwnCurveAlwaysEndsAtTheHighestCode)
{
    for (uint32_t gamma : {STANDARD, 1u, 4u, 6u, 255u})
        for (uint32_t clip : {0u, 700u, 1023u, NO_CLIP}) {
            const Ranges r = levels(gamma, clip);
            expect_range(r[FALSE_PURPLE], 0u, 111u);
            expect_range(r[FALSE_BLUE], 112u, 127u);
            expect_range(r[FALSE_GREEN], 1564u, 1707u);
            expect_range(r[FALSE_PINK], 2288u, 2435u);
            expect_range(r[FALSE_YELLOW], 3876u, 4011u);
            expect_range(r[FALSE_RED], 4012u, 4095u);
        }
}

TEST(FalseColorLevels, CanonLogHasGreenAtMiddleGrayAndPinkOneStopAbove)
{
    const Ranges r = levels(CANON_LOG, NO_CLIP);
    const double tenth = std::pow(2.0, 0.1); /* a tenth of a stop to each side; four levels are one code of the picture */
    EXPECT_NEAR(r[FALSE_GREEN].from / 4.0, 1023.0 * canon_log(0.2 / tenth), 1.0);
    EXPECT_NEAR(r[FALSE_GREEN].to / 4, 1023.0 * canon_log(0.2 * tenth), 1.0);
    EXPECT_NEAR(r[FALSE_PINK].from / 4.0, 1023.0 * canon_log(0.4 / tenth), 1.0);
    EXPECT_NEAR(r[FALSE_PINK].to / 4, 1023.0 * canon_log(0.4 * tenth), 1.0);
}

TEST(FalseColorLevels, CanonLog3HasTheEndsOfItsIsoSpeed)
{
    for (int k = 0; k < 10; ++k) {
        const double brightest = 16.0 * std::pow(2.0, (k - 9) / 3.0);
        const Ranges r = levels(CANON_LOG_3, 685u + 37u * static_cast<uint32_t>(k));
        EXPECT_NEAR(r[FALSE_PURPLE].to, 4092.0 * canon_log_3(0.00015 * brightest), 0.51) << k;
        EXPECT_NEAR(r[FALSE_BLUE].to, 4092.0 * canon_log_3(0.0004 * brightest), 0.51) << k;
        EXPECT_NEAR(r[FALSE_YELLOW].from, 4092.0 * canon_log_3(0.75 * brightest), 0.51) << k;
        EXPECT_NEAR(r[FALSE_RED].from, 4092.0 * canon_log_3(0.90 * brightest), 0.51) << k;
        expect_range(r[FALSE_GREEN], 1367u, 1441u);
        expect_range(r[FALSE_PINK], 1727u, 1811u);
    }
}

TEST(FalseColorLevels, CanonLog3TakesTheIsoSpeedWhoseBrightestCodeIsNearest)
{
    for (int clip = 613; clip <= 1023; ++clip) {
        int nearest = 0;
        for (int k = 1; k < 10; ++k)
            if (std::abs(clip - (685 + 37 * k)) < std::abs(clip - (685 + 37 * nearest)))
                nearest = k;
        const Ranges got = levels(CANON_LOG_3, static_cast<uint32_t>(clip));
        const Ranges want = levels(CANON_LOG_3, 685u + 37u * static_cast<uint32_t>(nearest));
        ASSERT_EQ(got[FALSE_RED].from, want[FALSE_RED].from) << clip;
        ASSERT_EQ(got[FALSE_PURPLE].to, want[FALSE_PURPLE].to) << clip;
    }
}

TEST(FalseColorLevels, YellowAndRedAreCountedDownFromTheBrightestCode)
{
    for (uint32_t clip : {613u, 614u, 800u, 1022u, 1023u}) {
        const Ranges log = levels(CANON_LOG, clip), pq = levels(HDR_PQ, clip);
        EXPECT_EQ(log[FALSE_YELLOW].from, 4u * (clip - 46u));
        EXPECT_EQ(log[FALSE_RED].from, 4u * (clip - 17u));
        EXPECT_EQ(pq[FALSE_YELLOW].from, 4u * (clip - 43u));
        EXPECT_EQ(pq[FALSE_RED].from, 4u * (clip - 20u));
    }
}

/* Four levels of the unit are one code of the picture. Canon Log has 0 at code 128 and PQ at 0 */
TEST(FalseColorLevels, TheDarkEndsAndTheMiddleOfLogAndPq)
{
    const std::pair<uint32_t, std::array<std::pair<uint32_t, uint32_t>, 4>> curves[] = {
        {CANON_LOG, {{{0u, 535u}, {536u, 567u}, {1368u, 1447u}, {1772u, 1867u}}}}, {HDR_PQ, {{{0u, 31u}, {32u, 103u}, {1516u, 1587u}, {1840u, 1915u}}}}};
    for (const auto &[gamma, want] : curves)
        for (uint32_t clip : {613u, 614u, 1022u, 1023u}) { /* only yellow and red follow the brightest code */
            SCOPED_TRACE(::testing::Message() << gamma << " " << clip);
            const Ranges r = levels(gamma, clip);
            expect_range(r[FALSE_PURPLE], want[0].first, want[0].second);
            expect_range(r[FALSE_BLUE], want[1].first, want[1].second);
            expect_range(r[FALSE_GREEN], want[2].first, want[2].second);
            expect_range(r[FALSE_PINK], want[3].first, want[3].second);
        }
}

TEST(FalseColorLevels, NothingIsWrittenBesideTheSixRanges)
{
    for (uint32_t gamma : {STANDARD, CANON_LOG, HDR_PQ, CANON_LOG_3, 255u})
        for (uint32_t clip : {0u, 613u, 1023u, NO_CLIP}) {
            std::array<false_range, FALSE_RANGES + 2u> range;
            range.fill({4711u, 4712u});
            false_color_levels(gamma, clip, range.data() + 1);
            expect_range(range.front(), 4711u, 4712u);
            expect_range(range.back(), 4711u, 4712u);
        }
}

TEST(FalseColorLevels, ABrightestCodeThatCannotBeCountsAsNone)
{
    for (uint32_t gamma : {CANON_LOG, HDR_PQ, CANON_LOG_3}) {
        const uint32_t usual = levels(gamma, NO_CLIP)[FALSE_RED].from;
        for (uint32_t clip : {0u, 1u, 612u, 1024u, 4095u})
            EXPECT_EQ(levels(gamma, clip)[FALSE_RED].from, usual) << gamma << " " << clip;
        EXPECT_NE(levels(gamma, 613u)[FALSE_RED].from, usual) << gamma;
    }
    EXPECT_EQ(levels(HDR_PQ, NO_CLIP)[FALSE_RED].from, 4u * (732u - 20u));
    EXPECT_EQ(levels(CANON_LOG, NO_CLIP)[FALSE_RED].from, 4u * (1020u - 17u));
}

} // namespace
