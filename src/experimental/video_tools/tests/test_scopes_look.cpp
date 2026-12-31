/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Size, place, opacity and range of levels of a diagram as chosen in the menu (scopes_look.c): every size, gain and side on both displays, and with the
 * quick row every place that a finger can point at.
 * Real: scopes_look.c and video_line.c. Mock: the settings of the user (support/chosen_settings.h), as video_settings.c gives them: already checked.
 * Limits: each value of each setting, the first and last line of Select Line, the edges of the live picture for the place of a finger, damaged places. */
#include "support/chosen_settings.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

extern "C" {
#include "scopes.h"
}

using ::testing::ElementsAre;

namespace {

struct Display {
    uint32_t left, right, middle, middle_x;
};
const Display displays[2] = {{132u, 900u, 341u, 512u}, {176u, 1480u, 600u, 800u}};

/* A plan as scopes_plan_make() writes it for the rear screen */
scopes_plan usual(uint32_t scope)
{
    scopes_plan plan{};
    const bool vector = scope == SCOPES_VECTORSCOPE;
    plan.area[2] = 2048u;
    plan.area[6] = vector ? 8u : scope == SCOPES_PARADE ? 4u : 0u;
    plan.layer[4] = vector ? 256u : 512u;
    plan.layer[5] = plan.layer[11] = vector ? 256u : 128u;
    plan.layer[10] = vector ? 256u : scope == SCOPES_PARADE ? 384u : 512u;
    plan.levels[0] = plan.levels[1] = plan.spot = plan.line = 99u;
    std::fill(std::begin(plan.colour), std::end(plan.colour), 7u);
    return plan;
}

scopes_plan look(uint32_t scope, uint32_t finder = 0u)
{
    scopes_plan plan = usual(scope);
    scopes_look(&plan, scope, finder);
    return plan;
}

std::vector<uint32_t> size_of(const scopes_plan &plan)
{
    uint32_t size[2];
    scopes_look_size(&plan, size);
    return {size[0], size[1]};
}

class ScopesLook : public ::testing::Test {
protected:
    void SetUp() override { chosen = ChosenSettings(); }
    /* Is this where the diagram has to be on its display? */
    static void expect_place(const scopes_plan &plan, uint32_t finder, bool left, bool full)
    {
        const std::vector<uint32_t> size = size_of(plan);
        const Display &d = displays[finder];
        EXPECT_EQ(plan.layer[0], finder);
        EXPECT_EQ(plan.colour[0], finder);
        EXPECT_EQ(plan.layer[8], full ? d.middle_x - size[0] / 2u : left ? d.left : d.right - size[0]);
        EXPECT_EQ(plan.layer[9], d.middle - size[1] / 2u);
        if (!full && !finder) {
            EXPECT_EQ(plan.layer[8] % 16u, 4u); /* elsewhere it has narrow gaps */
        }
    }
};

TEST_F(ScopesLook, TheWaveformHasItsSizeAndPlaceWithEachGain)
{
    const std::vector<uint32_t> sizes[2][3] = {{{256u, 128u}, {512u, 256u}, {1024u, 512u}}, {{192u, 128u}, {384u, 256u}, {768u, 512u}}};
    for (uint32_t parade = 0u; parade < 2u; ++parade)
        for (uint32_t size = 0u; size < 3u; ++size)
            for (uint32_t gain = 0u; gain < 3u; ++gain)
                for (uint32_t side = 0u; side < 2u; ++side)
                    for (uint32_t finder = 0u; finder < 2u; ++finder) {
                        SCOPED_TRACE(::testing::Message() << parade << size << gain << side << finder);
                        chosen.value[VIDEO_SET_WAVEFORM_SIZE] = size;
                        chosen.value[VIDEO_SET_WAVEFORM_GAIN] = gain;
                        chosen.value[VIDEO_SET_WAVEFORM_SIDE] = side;
                        const scopes_plan plan = look(parade ? SCOPES_PARADE : SCOPES_WAVEFORM, finder);
                        EXPECT_EQ(size_of(plan), sizes[parade][size]); /* the line that a gain leaves out moves nothing */
                        EXPECT_EQ(plan.layer[11], gain ? 127u : 128u);
                        EXPECT_EQ(plan.layer[12], (std::vector<uint32_t>{0x20u, 0x01u, 0x06u})[size]); /* half as wide; twice as high; twice as wide and four times as high */
                        expect_place(plan, finder, side != 0u, size == 2u);
                    }
}

/* The size changes the window, the gain the part of the map in it. Both together would enlarge a cell eight times: then the size counts */
TEST_F(ScopesLook, TheVectorscopeHasItsSizeAndShowsItsMiddleWithAGain)
{
    chosen.value[VIDEO_SET_WAVEFORM_GAIN] = chosen.value[VIDEO_SET_WAVEFORM_SIZE] = 2u; /* nothing of the waveform counts here */
    chosen.value[VIDEO_SET_WAVEFORM_LEVEL] = 3u;
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_YPBPR;
    const uint32_t enlarge[3][3] = {{0u, 0x03u, 0x0Cu}, {0x03u, 0x0Cu, 0x03u}, {0x03u, 0x0Cu, 0x03u}}; /* once, twice, four times, in both directions */
    for (uint32_t size = 0u; size < 3u; ++size)
        for (uint32_t gain = 0u; gain < 3u; ++gain)
            for (uint32_t side = 0u; side < 2u; ++side)
                for (uint32_t finder = 0u; finder < 2u; ++finder) {
                    SCOPED_TRACE(::testing::Message() << size << gain << side << finder);
                    chosen.value[VIDEO_SET_VECTOR_SIZE] = size;
                    chosen.value[VIDEO_SET_VECTOR_GAIN] = gain;
                    chosen.value[VIDEO_SET_VECTOR_SIDE] = side;
                    const scopes_plan plan = look(SCOPES_VECTORSCOPE, finder);
                    const uint32_t window = size ? 512u : 256u, cells = 256u >> (size && gain == VIDEO_GAIN_FOUR ? 0u : gain);
                    EXPECT_THAT(size_of(plan), ElementsAre(window, window));
                    EXPECT_EQ(plan.layer[12], enlarge[size][gain]);
                    EXPECT_EQ(plan.layer[10], cells);
                    EXPECT_EQ(plan.layer[11], cells);
                    EXPECT_EQ(plan.layer[6], (256u - cells) / 2u);
                    EXPECT_EQ(plan.layer[7], (256u - cells) / 2u);
                    EXPECT_EQ(plan.layer[4], 256u); /* the memory stays as the unit writes it */
                    EXPECT_THAT(plan.levels, ElementsAre(0u, 0u));
                    EXPECT_EQ(plan.area[6], 8u);
                    expect_place(plan, finder, side != 0u, size == VIDEO_FULLSCREEN);
                }
}

/* With half of the levels and more than 50 percent Canon's function stops the camera */
TEST_F(ScopesLook, TheFirstLevelNeverGoesTooHigh)
{
    const uint32_t percents[7] = {0u, 15u, 30u, 45u, 50u, 60u, 75u};
    for (uint32_t gain = 0u; gain < 3u; ++gain)
        for (uint32_t level = 0u; level < 7u; ++level) {
            chosen.value[VIDEO_SET_WAVEFORM_GAIN] = gain;
            chosen.value[VIDEO_SET_WAVEFORM_LEVEL] = level;
            const scopes_plan plan = look(SCOPES_WAVEFORM);
            const uint32_t percent = !gain ? 0u : gain == 1u && percents[level] > 50u ? 50u : percents[level];
            EXPECT_THAT(plan.levels, ElementsAre(gain, percent)) << gain << " " << level;
        }
}

TEST_F(ScopesLook, YPbPrIsTheParadeWithOtherSignalsAndColours)
{
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_YPBPR;
    const scopes_plan plan = look(SCOPES_PARADE);
    EXPECT_EQ(plan.area[6], 2u);
    const uint32_t want[3][3] = {{0u, 255u, 0u}, {0u, 0u, 255u}, {255u, 0u, 0u}}; /* Y green, Pb blue, Pr red */
    for (uint32_t quarter = 0u; quarter < 3u; ++quarter)
        for (uint32_t i = 0u; i < 3u; ++i)
            EXPECT_EQ(plan.colour[9u + 4u * quarter + i], want[quarter][i]) << quarter << " " << i;
    for (uint32_t opacity : {12u, 16u, 20u, 21u, 22u, 23u, 24u}) /* those of the three quarters, and all of the fourth */
        EXPECT_EQ(plan.colour[opacity], 7u) << opacity;
    EXPECT_EQ(look(SCOPES_WAVEFORM).area[6], 0u); /* one line is one line */
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_RGB;
    EXPECT_EQ(look(SCOPES_PARADE).area[6], 4u);
    EXPECT_EQ(look(SCOPES_PARADE).colour[10], 7u); /* as it was: these colours are those of scopes_plan.c, and here the test has put a 7 in their places */
}

/* The square is in the middle of the picture, and has the same place in both sizes of it */
TEST_F(ScopesLook, ASpotIsTheMiddleOfThePictureInRed)
{
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_SPOT;
    chosen.value[VIDEO_SET_VECTOR_TYPE] = VIDEO_VECTOR_SPOT;
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_VECTORSCOPE})
        for (uint32_t larger = 1u; larger <= 2u; ++larger) {
            scopes_plan plan = usual(scope);
            plan.area[2] = 2048u * larger;
            scopes_look(&plan, scope, 0u);
            EXPECT_EQ(plan.spot, SCOPES_SPOT_ON);
            EXPECT_THAT(plan.edges, ElementsAre(916u * larger, 1132u * larger, 432u * larger, 648u * larger));
            EXPECT_EQ(plan.edges[0] + plan.edges[1], 2048u * larger);
            EXPECT_EQ(plan.edges[2] + plan.edges[3], 1080u * larger);
            EXPECT_EQ(std::vector<uint32_t>(plan.colour + 5, plan.colour + 8), std::vector<uint32_t>({255u, 0u, 0u}));
        }
}

/* The line is a part of the height, 65536 is all of it, so it stays in its place when the unit gets another number of lines */
TEST_F(ScopesLook, SelectLineCountsOneLineOfThePicture)
{
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_ONE_LINE;
    const struct { uint32_t part, lines, line; } cases[] = {{0u, 1080u, 0u}, {32768u, 1080u, 540u}, {65535u, 1080u, 1079u}, {32768u, 720u, 360u},
                                                            {32768u, 2160u, 1080u}, {65535u, 2160u, 2158u}, {16384u, 2160u, 540u}, {0u, 2160u, 0u}, {1u, 1080u, 0u},
                                                            {1u, 2160u, 0u}, {65534u, 1080u, 1079u}, {65534u, 2160u, 2158u}}; /* of 2160 only even ones */
    for (const auto &c : cases) {
        scopes_plan plan = usual(SCOPES_WAVEFORM);
        plan.area[3] = c.lines;
        video_settings_state.line_used = c.part;
        scopes_look(&plan, SCOPES_WAVEFORM, 0u);
        EXPECT_EQ(plan.area[6], SCOPES_ONE_LINE);
        EXPECT_EQ(plan.line, c.line) << c.part << " of " << c.lines;
        EXPECT_EQ(plan.spot, 0u);
    }
    for (uint32_t scope : {SCOPES_PARADE, SCOPES_VECTORSCOPE}) {
        EXPECT_NE(look(scope).area[6], SCOPES_ONE_LINE);
        EXPECT_EQ(look(scope).line, 0u);
    }
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_LINE;
    EXPECT_EQ(look(SCOPES_WAVEFORM).area[6], 0u);
    EXPECT_EQ(look(SCOPES_WAVEFORM).line, 0u);
}

TEST_F(ScopesLook, OnlyTheTypesWithASpotHaveOne)
{
    for (uint32_t type : {VIDEO_TYPE_LINE, VIDEO_TYPE_RGB, VIDEO_TYPE_YPBPR}) {
        chosen.value[VIDEO_SET_WAVEFORM_TYPE] = type;
        EXPECT_EQ(look(type == VIDEO_TYPE_LINE ? SCOPES_WAVEFORM : SCOPES_PARADE).spot, 0u);
    }
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_SPOT;
    EXPECT_EQ(look(SCOPES_VECTORSCOPE).spot, 0u); /* each diagram has a type of its own */
    EXPECT_EQ(look(SCOPES_PARADE).spot, 0u);
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_LINE;
    chosen.value[VIDEO_SET_VECTOR_TYPE] = VIDEO_VECTOR_SPOT;
    EXPECT_EQ(look(SCOPES_WAVEFORM).spot, 0u);
}

TEST_F(ScopesLook, TheOpacityIsThatOfTheMenu)
{
    const uint32_t percent[6] = {60u, 100u, 80u, 60u, 40u, 20u}; /* standard, and then as the menu says */
    for (uint32_t i = 0u; i < 6u; ++i) {
        chosen.value[VIDEO_SET_SCOPE_OPACITY] = i;
        EXPECT_EQ(look(SCOPES_WAVEFORM).opacity, percent[i] * 255u / 100u);
        EXPECT_EQ(look(SCOPES_VECTORSCOPE).opacity, percent[i] * 255u / 100u);
    }
}

#ifdef R5_QUICK_ROW
/* The place for a finger at x, y: in the live picture, which has 1024 x 576 points from line 53 on, and under the finger where there is room */
void expect_in_the_picture(uint32_t scope, int32_t x, int32_t y)
{
    scopes_plan plan = look(scope);
    const std::vector<uint32_t> size = size_of(plan);
    const int32_t wide = static_cast<int32_t>(size[0]) / 2, high = static_cast<int32_t>(size[1]) / 2;
    const uint32_t vector = scope == SCOPES_VECTORSCOPE, place = scopes_look_free(&plan, x, y);
    ASSERT_NE(place, 0u); /* that is "not moved" */
    ASSERT_LE(place, VIDEO_PLACE_BITS);
    chosen.place[vector] = place;
    scopes_look_place(&plan, scope);
    chosen.place[vector] = 0u;
    const uint32_t left = plan.layer[8], top = plan.layer[9];
    ASSERT_GE(left, 4u);
    ASSERT_LE(left + size[0], 1016u);
    ASSERT_GE(top, 53u);
    ASSERT_LE(top + size[1], 53u + 576u);
    ASSERT_EQ(left % 16u, 4u);
    if (x - wide >= 4 && x + wide <= 1012) {
        ASSERT_NEAR(static_cast<int32_t>(left) + wide, x, 16);
    }
    if (y - high >= 56 && y + high <= 628) {
        ASSERT_NEAR(static_cast<int32_t>(top) + high, y, 4);
    }
}

TEST_F(ScopesLook, AFingerNeverMovesADiagramOutOfThePicture)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE})
        for (uint32_t size = 0u; size < 2u; ++size) {
            chosen.value[VIDEO_SET_WAVEFORM_SIZE] = chosen.value[VIDEO_SET_VECTOR_SIZE] = size;
            for (int32_t x = -300; x < 1400; x += 13)
                for (int32_t y = -300; y < 1000; y += 11)
                    ASSERT_NO_FATAL_FAILURE(expect_in_the_picture(scope, x, y)) << scope << " " << size << " " << x << " " << y;
        }
}

/* A diagram of 256 x 128 points: its left edge goes from 4 to 756 in steps of 16, its upper one from 56 to 500 in steps of 4 */
TEST_F(ScopesLook, TheEdgesOfThePictureAndTheStepsOfThePlace)
{
    scopes_plan plan = look(SCOPES_WAVEFORM);
    const auto corner = [&plan](int32_t x, int32_t y) {
        chosen.place[0] = scopes_look_free(&plan, x, y);
        scopes_look_place(&plan, SCOPES_WAVEFORM);
        const std::pair<uint32_t, uint32_t> at = {plan.layer[8], plan.layer[9]};
        EXPECT_EQ(scopes_look_free(&plan, static_cast<int32_t>(at.first + 128u), static_cast<int32_t>(at.second + 64u)), chosen.place[0]) << "it stays where it is";
        return at;
    };
    const std::pair<int32_t, uint32_t> columns[] = {{INT32_MIN / 2, 4u}, {131, 4u}, {132, 4u}, {133, 4u}, {143, 4u}, {144, 20u}, {145, 20u}, {879, 740u}, {880, 756u},
                                                    {883, 756u}, {884, 756u}, {885, 756u}, {INT32_MAX / 2, 756u}};
    for (const auto &[x, left] : columns)
        EXPECT_EQ(corner(x, 341).first, left) << x;
    const std::pair<int32_t, uint32_t> lines[] = {{INT32_MIN / 2, 56u}, {119, 56u}, {120, 56u}, {121, 56u}, {123, 56u}, {124, 60u}, {125, 60u}, {563, 496u}, {564, 500u},
                                                  {565, 500u}, {INT32_MAX / 2, 500u}};
    for (const auto &[y, top] : lines)
        EXPECT_EQ(corner(512, y).second, top) << y;
}

/* 0 is "not moved". The largest number is no place of ours, but could come from a damaged file */
TEST_F(ScopesLook, TheSmallestAndTheLargestNumberOfAPlace)
{
    const struct {
        uint32_t place;
        std::vector<uint32_t> corner;
    } places[] = {{0u, {644u, 213u}}, {1u, {4u, 56u}}, {0xFFFEu, {756u, 372u}}, {0xFFFFu, {756u, 372u}}};
    for (const auto &p : places) {
        chosen.place[1] = p.place;
        const scopes_plan rear = look(SCOPES_VECTORSCOPE), finder = look(SCOPES_VECTORSCOPE, 1u);
        EXPECT_EQ((std::vector<uint32_t>{rear.layer[8], rear.layer[9]}), p.corner) << p.place;
        EXPECT_EQ((std::vector<uint32_t>{finder.layer[8], finder.layer[9]}), (std::vector<uint32_t>{1480u - 256u, 600u - 128u})) << "a finger counts for the rear screen";
    }
}

TEST_F(ScopesLook, APlaceOfTheFingerCountsForItsOwnDiagramOnTheRearScreen)
{
    chosen.place[0] = VIDEO_PLACE(400u, 300u);
    const uint32_t side = displays[0].right - 256u;
    EXPECT_NE(look(SCOPES_WAVEFORM).layer[8], side);
    EXPECT_EQ(look(SCOPES_VECTORSCOPE).layer[8], side);
    EXPECT_EQ(look(SCOPES_WAVEFORM, 1u).layer[8], displays[1].right - 256u);
    chosen.value[VIDEO_SET_WAVEFORM_SIZE] = VIDEO_FULLSCREEN;
    EXPECT_EQ(look(SCOPES_WAVEFORM).layer[8], 0u); /* there is one place for Fullscreen */
}

TEST_F(ScopesLook, ADamagedPlaceIsPutIntoThePictureToo)
{
    chosen.place[1] = 0xFFFFu;
    const scopes_plan plan = look(SCOPES_VECTORSCOPE);
    EXPECT_LE(plan.layer[8] + 256u, 1016u);
    EXPECT_LE(plan.layer[9] + 256u, 629u);
}
#endif

} // namespace
