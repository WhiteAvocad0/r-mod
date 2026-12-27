/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The words for the waveform unit and its layer (scopes_plan.c), for each diagram and each size of the live picture.
 * Real: scopes_plan.c alone, it only calculates. Limits: both sizes of the picture that the unit can scale and all of their neighbours, the numbers of the
 * diagrams, and the size of a map in the memory. */
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstring>

extern "C" {
#include "scopes.h"
}

using ::testing::ElementsAre;

namespace {

struct Size {
    uint32_t width, height;
};
const Size movie_sizes[] = {{2048u, 1080u}, {4096u, 2160u}};

scopes_plan plan_of(uint32_t scope, Size size = movie_sizes[0])
{
    scopes_plan plan{};
    EXPECT_EQ(scopes_plan_make(scope, size.width, size.height, &plan), 1u);
    return plan;
}

TEST(ScopesPlan, ThePictureIsCountedAtItsOwnSize)
{
    for (const Size &size : movie_sizes) {
        EXPECT_THAT(plan_of(SCOPES_WAVEFORM, size).area, ElementsAre(0u, 0u, size.width, size.height, size.width, size.height, 0u, 512u));
        EXPECT_THAT(plan_of(SCOPES_PARADE, size).area, ElementsAre(0u, 0u, size.width, size.height, size.width, size.height, 4u, 512u));
        EXPECT_THAT(plan_of(SCOPES_VECTORSCOPE, size).area, ElementsAre(0u, 0u, size.width, size.height, size.width, size.height, 8u, 256u));
    }
}

/* Canon's function stops the camera for a size that the unit cannot scale */
TEST(ScopesPlan, AnotherSizeOrDiagramIsRefusedAndLeavesThePlanAlone)
{
    scopes_plan plan = {}, before = {};
    std::memset(&plan, 0xA5, sizeof plan);
    std::memcpy(&before, &plan, sizeof plan);
    for (const Size &size : {Size{0u, 0u}, {2048u, 1152u}, {2048u, 2160u}, {4096u, 1080u}, {8192u, 4320u}, {1920u, 1080u}, {2047u, 1080u}, {2049u, 1080u},
                             {2048u, 1079u}, {2048u, 1081u}, {4095u, 2160u}, {4097u, 2160u}, {4096u, 2159u}, {4096u, 2161u}, {0u, 1080u}, {2048u, 0u},
                             {UINT32_MAX, 1080u}, {2048u, UINT32_MAX}, {UINT32_MAX, UINT32_MAX}})
        EXPECT_EQ(scopes_plan_make(SCOPES_WAVEFORM, size.width, size.height, &plan), 0u) << size.width << " x " << size.height;
    for (uint32_t scope : {0u, 4u, UINT32_MAX})
        EXPECT_EQ(scopes_plan_make(scope, 2048u, 1080u, &plan), 0u) << scope;
    EXPECT_EQ(std::memcmp(&plan, &before, sizeof plan), 0);
}

TEST(ScopesPlan, EachDiagramStandsAtTheRightInTheMiddleOfThePicture)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE}) { /* and its place does not depend on the size of the movie */
        const scopes_plan full_hd = plan_of(scope), uhd = plan_of(scope, movie_sizes[1]);
        EXPECT_EQ(std::memcmp(full_hd.layer, uhd.layer, sizeof uhd.layer), 0);
        EXPECT_EQ(std::memcmp(full_hd.colour, uhd.colour, sizeof uhd.colour), 0);
    }
    /* display, 0, address of the map, cells of a line in memory, lines, first cell, place, cells and lines shown, enlarged, 0 */
    EXPECT_THAT(plan_of(SCOPES_WAVEFORM).layer, ElementsAre(0u, 0u, 0u, 0u, 512u, 128u, 0u, 0u, 388u, 213u, 512u, 128u, 1u, 0u));
    EXPECT_THAT(plan_of(SCOPES_PARADE).layer, ElementsAre(0u, 0u, 0u, 0u, 512u, 128u, 0u, 0u, 516u, 213u, 384u, 128u, 1u, 0u));
    EXPECT_THAT(plan_of(SCOPES_VECTORSCOPE).layer, ElementsAre(0u, 0u, 0u, 0u, 256u, 256u, 0u, 0u, 644u, 213u, 256u, 256u, 0u, 0u));
}

TEST(ScopesPlan, TheLayerReadsWhatTheUnitWrites)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE}) {
        const scopes_plan plan = plan_of(scope);
        EXPECT_EQ(plan.area[7], plan.layer[4]);
        EXPECT_LE(plan.layer[4] * plan.layer[5] * 10u, 8u * SCOPES_MAP_BYTES);
    }
}

/* The display, then six times red, green, blue and opacity: background, lines, and the four quarters of a line of the map */
TEST(ScopesPlan, TheTraceIsGreenAndTheParadeHasTheColoursOfItsSignals)
{
    const auto quarter = [](const scopes_plan &plan, uint32_t n) {
        const uint32_t *c = plan.colour + 1u + 4u * (2u + n);
        return std::vector<uint32_t>(c, c + 4);
    };
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_VECTORSCOPE})
        for (uint32_t n = 0u; n < 4u; ++n)
            EXPECT_THAT(quarter(plan_of(scope), n), ElementsAre(0u, 255u, 0u, 255u));
    const scopes_plan parade = plan_of(SCOPES_PARADE);
    EXPECT_THAT(quarter(parade, 0u), ElementsAre(255u, 0u, 0u, 255u));
    EXPECT_THAT(quarter(parade, 1u), ElementsAre(0u, 255u, 0u, 255u));
    EXPECT_THAT(quarter(parade, 2u), ElementsAre(0u, 0u, 255u, 255u));
    EXPECT_THAT(quarter(parade, 3u), ElementsAre(0u, 255u, 0u, 255u)); /* it is not shown */
    EXPECT_EQ(parade.colour[0], 0u);
    EXPECT_THAT(std::vector<uint32_t>(parade.colour + 1, parade.colour + 9), ElementsAre(0u, 0u, 0u, 153u, 176u, 176u, 176u, 255u));
}

/* From Y, Cb, Cr to red, green, blue by ITU-R BT.709: 0x1000 is 1, and a negative factor is 0x8000 less its amount */
TEST(ScopesPlan, TheMatrixIsThatOfTheStandard)
{
    const auto factor = [](uint32_t n) { return (static_cast<double>(scopes_matrix[n]) - (scopes_matrix[n] >= 0x4000u ? 0x8000 : 0)) / 4096.0; };
    const double red = 0.2126, green = 0.7152, blue = 0.0722;
    const double want[9] = {1.0, 0.0, 2.0 * (1.0 - red),
                            1.0, -2.0 * (1.0 - blue) * blue / green, -2.0 * (1.0 - red) * red / green,
                            1.0, 2.0 * (1.0 - blue), 0.0};
    for (uint32_t i = 0u; i < 9u; ++i)
        EXPECT_NEAR(factor(4u + i), want[i], 0.0004) << i;
    EXPECT_THAT(std::vector<uint32_t>(scopes_matrix, scopes_matrix + 4), ElementsAre(0u, 0u, 1023u, 0u)); /* the whole range, from 0 to 1023 */
}

} // namespace
