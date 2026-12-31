/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The driver of the level unit (level_ranges_driver.c): which registers it reads, and that a range goes into the unit whole or not at all.
 * Real: level_ranges_driver.c. Mock: Canon's functions of the unit, with a small model of its registers behind them (support/level_unit.h).
 * Limits: each of the six ranges and the numbers beside them, the levels 0 and 4095, a failure of each single call. */
#include "support/level_unit.h"

using ::testing::InSequence;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

constexpr uint32_t REAR = 0u, FINDER = 1u, FINDER_REGISTERS = 0x10000u;

class LevelRangesDriver : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        light(true);
    }
    void TearDown() override { EXPECT_FALSE(unit.quiet); }
    static void light(bool on) /* both displays */
    {
        for (uint32_t display : {REAR, FINDER})
            canon_memory()[CANON_DISPLAY_BLOCK + display * FINDER_REGISTERS] = on ? 1u : 0u;
    }
    StrictMock<LevelUnit> unit;
    const false_range levels{1564u, 1707u};
    const level_colour green{173u, 42u, 26u};
};

TEST_F(LevelRangesDriver, ADisplayIsOnWhenOneOfTheLowestThreeBitsIsSet)
{
    for (uint32_t bits : {1u, 2u, 4u, 7u}) {
        canon_memory()[CANON_DISPLAY_BLOCK] = 0xFFFFFFF8u | bits;
        canon_memory()[CANON_DISPLAY_BLOCK + FINDER_REGISTERS] = 0u;
        EXPECT_EQ(level_ranges_lit(REAR), bits);
        EXPECT_EQ(level_ranges_lit(FINDER), 0u);
    }
    canon_memory()[CANON_DISPLAY_BLOCK] = 0xFFFFFFF8u;
    canon_memory()[CANON_DISPLAY_BLOCK + FINDER_REGISTERS] = 1u;
    EXPECT_EQ(level_ranges_lit(REAR), 0u);
    EXPECT_NE(level_ranges_lit(FINDER), 0u);
}

TEST_F(LevelRangesDriver, TheOtherBitsOfTheseWordsSayNothing)
{
    for (uint32_t display : {REAR, FINDER}) {
        const uint32_t at = display * FINDER_REGISTERS;
        for (uint32_t word : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0xFFFFFFF8u, 0xFFFFFFFEu, 0xFFFFFFFFu}) {
            canon_memory()[CANON_DISPLAY_BLOCK + at] = word;
            EXPECT_EQ(level_ranges_lit(display), word & 7u) << word;
        }
        for (uint32_t word : {0u, 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFFFFFFu}) {
            canon_memory()[CANON_LEVEL_UNIT + at] = word;
            EXPECT_EQ(level_ranges_run(display) != 0u, word >= 0x80000000u) << word;
        }
        for (uint32_t upper = 0u; upper < 16u; ++upper) { /* bit 31: on, bit 30 is not known, bits 28 and 29: whose it is */
            canon_memory()[CANON_LEVEL_UNIT_RANGES + at] = upper << 28 | 0x0FFFFFFFu;
            EXPECT_EQ(level_ranges_first(display), upper << 28 & 0xB0000000u) << upper;
        }
    }
}

TEST_F(LevelRangesDriver, TheUnitRunsWhenItsHighestBitIsSet)
{
    canon_memory()[CANON_LEVEL_UNIT] = 0x7FFFFFFFu;
    canon_memory()[CANON_LEVEL_UNIT + FINDER_REGISTERS] = 0x80000000u;
    EXPECT_EQ(level_ranges_run(REAR), 0u);
    EXPECT_NE(level_ranges_run(FINDER), 0u);
}

TEST_F(LevelRangesDriver, TheFirstRangeSaysOnlyWhetherItIsOnAndWhose)
{
    canon_memory()[CANON_LEVEL_UNIT_RANGES] = 0xFFFFFFFFu;
    canon_memory()[CANON_LEVEL_UNIT_RANGES + FINDER_REGISTERS] = 0x4FFFFFFFu;
    EXPECT_EQ(level_ranges_first(REAR), LEVEL_RANGE_ON | LEVEL_RANGE_MODE);
    EXPECT_EQ(level_ranges_first(FINDER), 0u);
}

TEST_F(LevelRangesDriver, ARangeIsSwitchedOnLastSoItNeverHasAWrongColour)
{
    for (uint32_t display : {REAR, FINDER}) {
        InSequence order;
        EXPECT_CALL(unit, set_range(display, FALSE_GREEN, 2u, 0u, 1u, 7u, 1564u, 1707u)).WillOnce(Return(0u));
        EXPECT_CALL(unit, set_colour(display, FALSE_GREEN, 173u, 42u, 26u)).WillOnce(Return(0u));
        EXPECT_CALL(unit, range_on(display, FALSE_GREEN, 1u)).WillOnce(Return(0u));
        EXPECT_EQ(level_range_paint(display, FALSE_GREEN, &levels, &green), 0u);
    }
}

TEST_F(LevelRangesDriver, TheLowestAndTheHighestLevelGoToTheFirstAndTheLastRange)
{
    const std::pair<uint32_t, false_range> ends[] = {{FALSE_PURPLE, {0u, 111u}}, {FALSE_RED, {4012u, 4095u}}}; /* 12 bits */
    for (const auto &[number, range] : ends) {
        EXPECT_CALL(unit, set_range(REAR, number, 2u, 0u, 1u, 7u, range.from, range.to)).WillOnce(Return(0u));
        EXPECT_CALL(unit, set_colour(REAR, number, 173u, 42u, 26u)).WillOnce(Return(0u));
        EXPECT_CALL(unit, range_on(REAR, number, 1u)).WillOnce(Return(0u));
        EXPECT_EQ(level_range_paint(REAR, number, &range, &green), 0u);
    }
}

TEST_F(LevelRangesDriver, NothingIsWrittenAfterARefusedRange)
{
    EXPECT_CALL(unit, set_range).WillOnce(Return(1u));
    EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
}

TEST_F(LevelRangesDriver, ARangeWithoutItsColourStaysOff)
{
    EXPECT_CALL(unit, set_range).WillOnce(Return(0u));
    EXPECT_CALL(unit, set_colour).WillOnce(Return(1u));
    EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
}

TEST_F(LevelRangesDriver, ARefusedSwitchIsReported)
{
    EXPECT_CALL(unit, set_range).WillOnce(Return(0u));
    EXPECT_CALL(unit, set_colour).WillOnce(Return(0u));
    EXPECT_CALL(unit, range_on(REAR, FALSE_GREEN, 1u)).WillOnce(Return(1u));
    EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
}

TEST_F(LevelRangesDriver, SwitchingOffAsksCanonEachTimeAnew)
{
    InSequence order;
    EXPECT_CALL(unit, range_on(FINDER, FALSE_RED, 0u)).Times(3).WillRepeatedly(Return(1u));
    EXPECT_CALL(unit, range_on(FINDER, FALSE_RED, 0u)).WillOnce(Return(0u));
    for (int i = 0; i < 3; ++i)
        EXPECT_NE(level_range_off(FINDER, FALSE_RED), 0u);
    EXPECT_EQ(level_range_off(FINDER, FALSE_RED), 0u);
}

/* ---- Canon switches the display off at any moment ---- */

/* A register that is read, or a call, while the display is off counts as a fault. "when": how many moments Canon waits */
class DisplayGoesOff : public LevelRangesDriver {
protected:
    void SetUp() override
    {
        LevelRangesDriver::SetUp();
        canon_memory()[CANON_LEVEL_UNIT_RANGES] = LEVEL_RANGE_ON | LEVEL_RANGE_OURS;
        canon_memory()[CANON_LEVEL_UNIT] = 0x80000000u;
        canon_memory().before_read = [this](uint32_t address) { faults += address != CANON_DISPLAY_BLOCK && !lit(); };
        const auto call = [this] { return faults += !lit(), 0u; };
        EXPECT_CALL(unit, set_range).WillRepeatedly(call);
        EXPECT_CALL(unit, set_colour).WillRepeatedly(call);
        EXPECT_CALL(unit, range_on).WillRepeatedly(call);
    }
    static bool lit() { return canon_memory()[CANON_DISPLAY_BLOCK]; }
    void goes_off(uint32_t when)
    {
        light(true);
        moments = 0u;
        unit.moment = [this, when] {
            if (moments++ >= when)
                light(false);
        };
    }
    uint32_t moments = 0u;
    int faults = 0;
};

TEST_F(DisplayGoesOff, NoRegisterIsReadAndNothingIsCalledThen)
{
    uint32_t ran = 0u, painted = 0u, dark = 0u;
    for (uint32_t when = 0u; when < 20u; ++when) {
        goes_off(when);
        ran += level_ranges_run(REAR) != 0u; /* it runs in this test, so 0 says that the display was off before it could be read */
        goes_off(when);
        const uint32_t first = level_ranges_first(REAR);
        EXPECT_TRUE(first == LEVEL_RANGES_DARK || first == (LEVEL_RANGE_ON | LEVEL_RANGE_OURS)) << first;
        dark += first == LEVEL_RANGES_DARK;
        goes_off(when);
        painted += level_range_paint(REAR, FALSE_GREEN, &levels, &green) == 0u;
        goes_off(when);
        (void)level_range_off(REAR, FALSE_GREEN);
        EXPECT_EQ(faults, 0) << when;
    }
    for (uint32_t answers : {ran, painted, dark}) /* both answers have to come up here */
        EXPECT_TRUE(answers > 0u && answers < 20u) << answers;
}

/* Proof that the test above can fail */
TEST_F(DisplayGoesOff, TheQuestionAloneWouldNotBeEnough)
{
    for (uint32_t when = 0u; when < 4u; ++when) {
        goes_off(when);
        if (level_ranges_lit(REAR))
            false_color_api.range_on(REAR, FALSE_GREEN, 1u);
    }
    EXPECT_GT(faults, 0);
}

TEST_F(DisplayGoesOff, AnUnreadRangeIsNotTakenForOneOfCanons)
{
    light(false);
    for (int tick = 0; tick < 100; ++tick) {
        EXPECT_EQ(level_ranges_first(REAR), LEVEL_RANGES_DARK);
        EXPECT_EQ(level_ranges_run(REAR), 0u);
        EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
        EXPECT_NE(level_range_off(REAR, FALSE_GREEN), 0u);
    }
    light(true);
    EXPECT_EQ(level_ranges_first(REAR), LEVEL_RANGE_ON | LEVEL_RANGE_OURS);
    EXPECT_NE(level_ranges_run(REAR), 0u);
    EXPECT_EQ(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
}

TEST_F(DisplayGoesOff, OnTheOtherCoreNothingIsTouched)
{
    unit.core = 1u;
    for (int tick = 0; tick < 100; ++tick) {
        EXPECT_EQ(level_ranges_first(REAR), LEVEL_RANGES_DARK);
        EXPECT_EQ(level_ranges_run(REAR), 0u);
        EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
        EXPECT_NE(level_range_off(REAR, FALSE_GREEN), 0u);
    }
    unit.core = 0u;
    EXPECT_EQ(level_ranges_first(REAR), LEVEL_RANGE_ON | LEVEL_RANGE_OURS);
    EXPECT_EQ(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
}

TEST_F(DisplayGoesOff, TheInterruptsGoBackAsTheyWere)
{
    unit.quiet = true;
    (void)level_ranges_first(REAR);
    EXPECT_TRUE(unit.quiet);
    EXPECT_EQ(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
    EXPECT_TRUE(unit.quiet);
    unit.core = 1u;
    EXPECT_NE(level_range_paint(REAR, FALSE_GREEN, &levels, &green), 0u);
    EXPECT_TRUE(unit.quiet);
    unit.core = 0u;
    light(false);
    (void)level_range_off(REAR, FALSE_GREEN);
    EXPECT_TRUE(unit.quiet);
    unit.quiet = false;
}

} // namespace
