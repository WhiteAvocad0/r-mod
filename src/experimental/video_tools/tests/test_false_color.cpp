/* SPDX-License-Identifier: GPL-2.0-or-later */
/* When the colours of false color are on a display, and that they go again on every way out (false_color.c, with the real level_ranges_driver.c and
 * false_color_levels.c). Built for the rear screen, for the viewfinder and for both (R5_FALSE_COLOR).
 * Real: these three C files. Mocks: Canon's functions of the level unit, with a small model of the two units behind them, and Canon's memory.
 * Limits: each word that has to have one value, the addresses of two records at the edges of the memory, 5 refusals and the pauses after them, the three
 * seconds of the highlight alert, the moment at which a display goes off, and the numbers of the display. */
#include "support/false_colours.h"
#include "support/level_unit.h"

#include <array>
#include <cmath>

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t SETTINGS = 0x20000u, MODE = SETTINGS + 0x1F8u, SELECT = SETTINGS + 0x214u, MOVIE = 0x14u, CONTROL = 0x40000u, ON = LEVEL_RANGE_ON;
constexpr uint32_t STANDARD = 0u, LOG = 2u, PQ = 3u, LOG3 = 5u, REGISTERS = 0x10000u;
constexpr uint32_t DISPLAY = R5_FALSE_COLOR & FALSE_COLOR_REAR ? 0u : 1u, OTHER = 1u - DISPLAY; /* the first one that this image colours */
using Levels = std::array<std::pair<uint32_t, uint32_t>, FALSE_RANGES>;

Levels levels_of(uint32_t gamma, uint32_t clip)
{
    false_range range[FALSE_RANGES];
    Levels levels;
    false_color_levels(gamma, clip, range);
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i)
        levels[i] = {range[i].from, range[i].to};
    return levels;
}

class FalseColor : public ::testing::Test {
protected:
    struct Unit {
        uint32_t range[8] = {}; /* first word of each */
        Levels levels;
        std::array<std::array<uint32_t, 3>, FALSE_RANGES> colour = {};
    };
    void SetUp() override
    {
        canon_memory().clear();
        false_color_state = {};
        units[0] = units[1] = Unit();
        refuse = false;
        CanonMemory &m = canon_memory();
        m[CANON_GUI_SETTINGS] = SETTINGS;
        m[MODE] = MOVIE;
        m[CANON_DVCTRL] = CONTROL;
        look_at(DISPLAY);
        for (uint32_t display : {0u, 1u}) {
            zebra(display, true);
            picture(display, STANDARD, 1023u);
        }
        m.before_read = [this](uint32_t address) { /* the registers of a dark display are not there */
            for (uint32_t display : {0u, 1u}) {
                const uint32_t at = address - REGISTERS * display;
                if (at >= CANON_LEVEL_UNIT && at < CANON_LEVEL_UNIT_RANGES + 0x80u) {
                    EXPECT_TRUE(lit(display)) << display;
                    EXPECT_TRUE(canon.quiet) << "Canon can switch the display off between the question and this register";
                    canon_memory()[CANON_LEVEL_UNIT_RANGES + REGISTERS * display] = units[display].range[0];
                }
            }
        };
        ON_CALL(canon, active).WillByDefault(Return(1u));
        ON_CALL(canon, set_range).WillByDefault([this](uint32_t d, uint32_t i, uint32_t mode, uint32_t, uint32_t, uint32_t, uint32_t from, uint32_t to) {
            if (refused(d))
                return 1u;
            units[d].range[i] = (units[d].range[i] & ON) | mode << 28;
            units[d].levels.at(i) = {from, to};
            return 0u;
        });
        ON_CALL(canon, set_colour).WillByDefault([this](uint32_t d, uint32_t i, uint32_t y, uint32_t cb, uint32_t cr) {
            if (refused(d))
                return 1u;
            units[d].colour.at(i) = {y, cb, cr};
            return 0u;
        });
        ON_CALL(canon, range_on).WillByDefault([this](uint32_t d, uint32_t i, uint32_t on) {
            if (refused(d))
                return 1u;
            units[d].range[i] = (units[d].range[i] & ~ON) | (on ? ON : 0u);
            return 0u;
        });
    }
    void TearDown() override { EXPECT_FALSE(canon.quiet); }
    bool refused(uint32_t display)
    {
        EXPECT_TRUE(canon.quiet) << "Canon can switch the display off between the question and the call";
        return refuse || !lit(display) || (refuse_call && --refuse_call == 0u);
    }
    static void light(uint32_t display, bool on) { canon_memory()[CANON_DISPLAY_BLOCK + REGISTERS * display] = 0xF8u | on; }
    static bool lit(uint32_t display) { return canon_memory()[CANON_DISPLAY_BLOCK + REGISTERS * display] & 7u; }
    /* The user looks at this display, and Canon has the other one off */
    static void look_at(uint32_t display)
    {
        canon_memory()[CANON_DISPLAY_DEVICE] = display;
        light(display, true);
        light(!display, false);
    }
    /* What Canon does at each picture with its zebra on or off */
    static void zebra(uint32_t display, bool on) { canon_memory()[CANON_LEVEL_UNIT + REGISTERS * display] = on ? ON : 0u; }
    static void picture(uint32_t display, uint32_t gamma, uint32_t clip)
    {
        const uint32_t record = CONTROL + CANON_PICTURE_ON_DISPLAY + 0x24u * display;
        canon_memory()[record + 0xCu] = 0xAB00u | gamma; /* the other bits are not ours */
        canon_memory()[record + 0x14u] = 0xCD0000u | clip;
    }
    static void tick(uint32_t n = 1u)
    {
        while (n--)
            false_color_step();
    }
    /* How many of the six ranges are on. Canon's two are never touched */
    uint32_t shown(uint32_t display = DISPLAY) const
    {
        const Unit &unit = units[display];
        EXPECT_EQ(unit.range[6] | unit.range[7], 0u);
        return static_cast<uint32_t>(std::count_if(unit.range, unit.range + 6, [](uint32_t word) { return word & ON; }));
    }
    void expect_no_calls()
    {
        EXPECT_CALL(canon, set_range).Times(0);
        EXPECT_CALL(canon, set_colour).Times(0);
        EXPECT_CALL(canon, range_on).Times(0);
    }
    void calls_again() { ::testing::Mock::VerifyAndClearExpectations(&canon); }

    NiceMock<LevelUnit> canon;
    Unit units[2];
    bool refuse = false;
    uint32_t refuse_call = 0u; /* this call from now on is refused; 0: none */
};

TEST_F(FalseColor, WithTheZebraAllSixRangesComeWithTheirLevelsAndColours)
{
    {
        InSequence order; /* and nothing else is called, on no other display */
        for (uint32_t i = 0u; i < FALSE_RANGES; ++i) {
            EXPECT_CALL(canon, set_range(DISPLAY, i, _, _, _, _, _, _));
            EXPECT_CALL(canon, set_colour(DISPLAY, i, _, _, _));
            EXPECT_CALL(canon, range_on(DISPLAY, i, 1u));
        }
    }
    tick();
    EXPECT_EQ(shown(), 6u);
    EXPECT_EQ(units[DISPLAY].levels, levels_of(STANDARD, 1023u));
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i) { /* ITU-R BT.709, 8 bits, narrow range */
        const double r = false_colours[i].red / 255.0, g = false_colours[i].green / 255.0, b = false_colours[i].blue / 255.0;
        const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        EXPECT_NEAR(units[DISPLAY].colour[i][0], 16.0 + 219.0 * y, 0.51) << i;
        EXPECT_NEAR(units[DISPLAY].colour[i][1], 128.0 + 224.0 * (b - y) / 1.8556, 0.51) << i;
        EXPECT_NEAR(units[DISPLAY].colour[i][2], 128.0 + 224.0 * (r - y) / 1.5748, 0.51) << i;
    }
}

TEST_F(FalseColor, WhileNothingChangesNothingIsWritten)
{
    tick();
    EXPECT_EQ(false_color_state.complete[DISPLAY], 1u);
    expect_no_calls();
    tick(1000u);
}

TEST_F(FalseColor, TheZebraSwitchesThem)
{
    for (bool on : {false, true, false, true}) {
        zebra(DISPLAY, on);
        tick();
        EXPECT_EQ(shown(), on ? 6u : 0u);
        EXPECT_EQ(false_color_state.complete[DISPLAY], on);
    }
}

TEST_F(FalseColor, ANewPictureGetsNewLevels)
{
    tick();
    const std::pair<uint32_t, uint32_t> pictures[] = {{LOG3, 1020u}, {LOG3, 800u}, {PQ, 732u}, {LOG, 1020u}, {STANDARD, 1023u}};
    for (const auto &[gamma, clip] : pictures) {
        picture(DISPLAY, gamma, clip);
        tick();
        EXPECT_EQ(units[DISPLAY].levels, levels_of(gamma, clip));
        EXPECT_EQ(shown(), 6u);
    }
}

TEST_F(FalseColor, AWrongValueTakesThemAwayForAsLongAsItIsWrong)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {
        {CANON_ERROR_NUMBER, 70u}, {CANON_GUI_MODE, 0x2002u}, {CANON_GUI_SETTINGS, 0u}, {CANON_GUI_SETTINGS, 0x20001u},
        {CANON_GUI_SETTINGS, 0xE0000000u}, {MODE, 3u}, {CANON_LEVEL_UNIT + REGISTERS * DISPLAY, 0x7FFFFFFFu}};
    for (const auto &[address, value] : wrong) {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " = " << value);
        SetUp();
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        expect_no_calls();
        tick(1000u);
        calls_again();
        canon_memory()[address] = good;
        tick();
        EXPECT_EQ(shown(), 6u);
        canon_memory()[address] = value;
        tick();
        EXPECT_EQ(shown(), 0u);
    }
}

TEST_F(FalseColor, WithoutARecordOfThePictureNothingIsWritten)
{
    expect_no_calls();
    for (uint32_t pointer : {0u, 2u, 0xE0000000u, 0x7FFFFFF0u}) {
        canon_memory()[CANON_DVCTRL] = pointer;
        tick(10u);
    }
}

TEST_F(FalseColor, MoviesCanBeChosenByTheSwitchToo)
{
    canon_memory()[MODE] = 3u;
    canon_memory()[SELECT] = 1u;
    tick();
    EXPECT_EQ(shown(), 6u);
}

TEST_F(FalseColor, OnlyTheRightValueOfAWordCounts)
{
    const std::pair<uint32_t, uint32_t> beside[] = {{CANON_ERROR_NUMBER, 1u}, {CANON_ERROR_NUMBER, ~0u}, {CANON_GUI_MODE, 1u}, {CANON_GUI_MODE, ~0u},
                                                    {MODE, MOVIE - 1u}, {MODE, MOVIE + 1u}, {MODE, ~0u}};
    for (const auto &[address, value] : beside) {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " = " << value);
        SetUp();
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        tick(20u);
        EXPECT_EQ(shown(), 0u);
        canon_memory()[address] = good;
        tick();
        EXPECT_EQ(shown(), 6u);
    }
    canon_memory()[MODE] = 3u;
    for (uint32_t other : {0u, 2u, ~0u}) {
        canon_memory()[SELECT] = other;
        tick();
        EXPECT_EQ(shown(), 0u) << other;
    }
}

/* The settings are read up to byte 0x218, and the two records of pictures end 0x48 bytes behind their beginning. The memory ends at 0x80000000 */
TEST_F(FalseColor, ARecordAtTheEdgeOfTheMemoryIsReadOnlyWhenAllOfItLiesInIt)
{
    const struct {
        uint32_t address, bytes;
    } records[] = {{CANON_GUI_SETTINGS, 0x218u}, {CANON_DVCTRL, CANON_PICTURE_ON_DISPLAY + 0x48u}};
    for (const auto &r : records) {
        const uint32_t last = 0x80000000u - r.bytes;
        const std::pair<uint32_t, bool> places[] = {{0xFFCu, false}, {0x1000u, true}, {0x1001u, false}, {last - 4u, true}, {last, true}, {last + 1u, false},
                                                    {last + 4u, false}, {~0u, false}};
        for (const auto &[at, right] : places) {
            SCOPED_TRACE(::testing::Message() << std::hex << r.address << " = " << at);
            SetUp();
            canon_memory()[r.address] = at;
            canon_memory()[at + 0x1F8u] = MOVIE;
            canon_memory().close(at, right ? 0u : r.bytes);
            tick(10u);
            EXPECT_EQ(shown(), right ? 6u : 0u);
        }
    }
}

/* Another number for the same curve and the same end of it is no reason to write to the unit again */
TEST_F(FalseColor, OnlyOtherRangesAreWrittenAgain)
{
    const struct {
        uint32_t gamma, clip, other_gamma, other_clip;
        bool written;
    } cases[] = {{STANDARD, 1023u, STANDARD, 0u, false}, {STANDARD, 1023u, 1u, 1023u, false}, {6u, 1023u, 255u, 65535u, false},
                 {LOG, 613u, LOG, 614u, true}, {LOG, 1023u, LOG, 1024u, true}, {STANDARD, 1023u, LOG, 1023u, true}};
    for (const auto &c : cases) {
        SCOPED_TRACE(::testing::Message() << c.other_gamma << " " << c.other_clip);
        SetUp();
        picture(DISPLAY, c.gamma, c.clip);
        tick();
        EXPECT_CALL(canon, set_range).Times(c.written ? 6 : 0);
        picture(DISPLAY, c.other_gamma, c.other_clip);
        tick(100u);
        calls_again();
        EXPECT_EQ(units[DISPLAY].levels, levels_of(c.other_gamma, c.other_clip));
        EXPECT_EQ(shown(), 6u);
    }
}

/* ---- two displays ---- */

TEST_F(FalseColor, OnlyTheDisplaysOfThisImageAreColoured)
{
    for (uint32_t display : {0u, 1u}) {
        SetUp();
        look_at(display);
        tick(5u);
        EXPECT_EQ(shown(display), R5_FALSE_COLOR >> display & 1u ? 6u : 0u);
        EXPECT_EQ(shown(!display), 0u);
    }
}

/* Canon's word is 0 for the rear screen and 1 for the viewfinder. No other number may lead to a unit that is not there */
TEST_F(FalseColor, AnUnknownDisplayCountsAsTheRearScreen)
{
    for (uint32_t number : {2u, ~0u}) {
        SetUp();
        light(0u, true);
        light(1u, true);
        canon_memory()[CANON_DISPLAY_DEVICE] = number;
        tick(5u);
        EXPECT_EQ(shown(0u), R5_FALSE_COLOR & FALSE_COLOR_REAR ? 6u : 0u);
        EXPECT_EQ(shown(1u), 0u);
    }
}

TEST_F(FalseColor, TheOtherDisplayIsCleanedAsSoonAsItIsLit)
{
    const uint32_t there = R5_FALSE_COLOR >> OTHER & 1u ? 6u : 0u;
    tick();
    look_at(OTHER);
    tick(3u);
    EXPECT_EQ(shown(DISPLAY), 6u); /* nothing can be written to a dark display */
    EXPECT_EQ(shown(OTHER), there);
    EXPECT_EQ(false_color_state.complete[DISPLAY], 0u);
    expect_no_calls(); /* whatever the dark one still has */
    tick(100u);
    calls_again();
    light(DISPLAY, true);
    tick();
    EXPECT_EQ(shown(DISPLAY), 0u);
    EXPECT_EQ(shown(OTHER), there);
}

TEST_F(FalseColor, ADarkDisplayIsNeitherReadNorWritten)
{
    light(DISPLAY, false);
    expect_no_calls();
    tick(100u);
    calls_again();
    light(DISPLAY, true);
    tick();
    EXPECT_EQ(shown(), 6u);
}

/* At each single moment of a tick that paints or cleans: no dark display is touched (the model of the unit looks at that), and all is right again later */
TEST_F(FalseColor, TheDisplayGoesOffAtAnyMoment)
{
    for (const bool colours : {true, false}) {
        uint32_t at = 0u, moments = 0u;
        do {
            SCOPED_TRACE(::testing::Message() << (colours ? "painting, moment " : "cleaning, moment ") << at);
            SetUp();
            if (!colours) {
                tick();
                zebra(DISPLAY, false);
            }
            moments = 0u;
            canon.moment = [&] {
                if (moments++ == at)
                    light(DISPLAY, false);
            };
            tick();
            canon.moment = nullptr;
            tick(3u);
            light(DISPLAY, true);
            tick(200u);
            EXPECT_EQ(shown(), colours ? 6u : 0u);
            EXPECT_EQ(false_color_state.used[DISPLAY], colours);
        } while (moments > at++);
        EXPECT_GT(at, 12u);
    }
}

TEST_F(FalseColor, WhenCanonSwitchesRange0OffWithTheDisplayAllAreWrittenAgain)
{
    tick();
    units[DISPLAY].range[0] = 0u;
    tick();
    EXPECT_EQ(shown(), 6u);
}

/* ---- refusals ---- */

TEST_F(FalseColor, AfterRefusalsTheyComeBackByThemselves)
{
    refuse = true;
    tick(4u);
    refuse = false;
    tick();
    EXPECT_EQ(shown(), 6u);
    EXPECT_EQ(false_color_state.refused, 0u);
}

TEST_F(FalseColor, ARefusalThatLastsIsAskedAgainAfter2And5And10SecondsForEver)
{
    std::vector<uint32_t> tries;
    uint32_t now = 0u;
    refuse = true;
    ON_CALL(canon, set_range).WillByDefault([&] {
        tries.push_back(now);
        return 1u;
    });
    for (; now < 4000u; ++now)
        tick();
    std::vector<uint32_t> expected = {0u, 1u, 2u, 3u, 4u, 104u, 354u};
    while (expected.back() + 500u < 4000u)
        expected.push_back(expected.back() + 500u);
    EXPECT_EQ(tries, expected);
}

TEST_F(FalseColor, ARefusalInTheMiddleLeavesNoHalfScale)
{
    for (uint32_t call = 1u; call <= 18u; ++call) {
        SetUp();
        refuse_call = call;
        tick();
        EXPECT_EQ(shown(), 0u) << call;
        EXPECT_EQ(false_color_state.used[DISPLAY], 0u);
        EXPECT_EQ(false_color_state.complete[DISPLAY], 0u);
        tick();
        EXPECT_EQ(shown(), 6u);
    }
}

TEST_F(FalseColor, RangesThatCouldNotBeSwitchedOffAreTriedAgain)
{
    for (uint32_t call = 1u; call <= 6u; ++call) { /* the sixth is range 0 */
        SetUp();
        tick();
        zebra(DISPLAY, false);
        refuse_call = call;
        tick();
        EXPECT_GT(shown(), 0u) << call;
        EXPECT_EQ(false_color_state.used[DISPLAY], 1u);
        tick();
        EXPECT_EQ(shown(), 0u);
        EXPECT_EQ(false_color_state.used[DISPLAY], 0u);
    }
}

/* ---- Canon's highlight alert in playback uses range 0 too ---- */

TEST_F(FalseColor, WhileTheHighlightAlertBlinksNothingIsPainted)
{
    canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
    expect_no_calls();
    for (uint32_t second = 0u; second < 10u; ++second) {
        units[DISPLAY].range[0] = second & 1u ? ON : 0u;
        tick(50u);
    }
    calls_again();
    canon_memory()[CANON_HIGHLIGHT_ALERT] = units[DISPLAY].range[0] = 0u;
    tick();
    EXPECT_EQ(shown(), 6u);
}

TEST_F(FalseColor, ItsRangeStaysWhenTheColoursGo)
{
    tick();
    canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
    canon_memory()[CANON_GUI_MODE] = 0x2002u;
    units[DISPLAY].range[0] = ON; /* set by Canon since */
    tick();
    EXPECT_EQ(units[DISPLAY].range[0], ON);
    EXPECT_EQ(shown(), 1u);
    EXPECT_EQ(false_color_state.used[DISPLAY], 0u);
}

/* The first word of a range: on, a bit that is not looked at, and two for whose it is. Canon's alert uses 0 */
TEST_F(FalseColor, OnlyARangeOfTheAlertItselfStays)
{
    for (uint32_t mode = 0u; mode < 4u; ++mode) {
        SetUp();
        tick();
        canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
        canon_memory()[CANON_GUI_MODE] = 0x2002u;
        units[DISPLAY].range[0] = ON | mode << 28;
        tick();
        EXPECT_EQ(shown(), mode ? 0u : 1u) << mode;
    }
}

/* It is on for a second and off for a second, so each change begins the three seconds anew */
TEST_F(FalseColor, AChangeInTheLastMomentBeginsTheThreeSecondsAnew)
{
    canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
    tick(149u);
    units[DISPLAY].range[0] = ON;
    tick(150u);
    EXPECT_EQ(shown(), 1u); /* only that of the alert */
    tick();
    EXPECT_EQ(shown(), 6u);
}

TEST_F(FalseColor, OurOwnRangeGoesAlsoWhileTheAlertIsSaidToBeOn)
{
    tick();
    canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
    canon_memory()[CANON_GUI_MODE] = 0x2002u;
    tick();
    EXPECT_EQ(shown(), 0u);
}

TEST_F(FalseColor, AnAlertThatIsWrongForEverCountsForThreeSeconds)
{
    canon_memory()[CANON_HIGHLIGHT_ALERT] = 1u;
    tick(149u);
    EXPECT_EQ(shown(), 0u);
    tick();
    EXPECT_EQ(shown(), 6u);
    expect_no_calls();
    tick(1000u);
}

TEST_F(FalseColor, AfterFailedBootChecksNothingIsDone)
{
    EXPECT_CALL(canon, active).WillRepeatedly(Return(0u));
    expect_no_calls();
    tick(100u);
}

} // namespace
