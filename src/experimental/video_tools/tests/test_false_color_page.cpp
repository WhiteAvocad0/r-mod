/* SPDX-License-Identifier: GPL-2.0-or-later */
/* False color with its page in the menu (false_color.c, false_color_levels.c, video_rows.c): "Show on" says on which displays the colours are, "Levels" for
 * which kind of picture. Canon's unit is that of support/level_unit.h, with a memory of what is in it.
 * Real: false_color.c, false_color_levels.c, level_ranges_driver.c, video_rows.c, video_settings.c, video_marker_numbers.c.
 * Mocks: Canon's unit for levels (support/level_unit.h).
 * Limits: each value of both rows, a damaged byte that is then right again, the brightest code of another curve. */
#include "support/level_unit.h"

#include <map>
#include <string>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

using ::testing::NiceMock;
using ::testing::Return;

constexpr uint32_t kRear = 0, kFinder = 1, kFinderRegisters = 0x10000, kSettings = 0x40000000, kControl = 0x41000000;
constexpr uint32_t kStandard = 0, kLog = 2, kPq = 3, kLog3 = 5, kNoClip = 65535; // Canon's numbers
enum { OFF, LCD, VF, BOTH };                                                        // of the row "Show on"

struct Unit : NiceMock<LevelUnit> {
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> levels[2]; // the ranges that are on
    Unit()
    {
        ON_CALL(*this, active).WillByDefault(Return(1));
        ON_CALL(*this, set_range).WillByDefault([this](uint32_t display, uint32_t range, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t from, uint32_t to) {
            set_[display][range] = {from, to};
            return 0u;
        });
        ON_CALL(*this, range_on).WillByDefault([this](uint32_t display, uint32_t range, uint32_t on) {
            if (on)
                levels[display][range] = set_[display][range];
            else
                levels[display].erase(range);
            if (range == 0)
                canon_memory()[CANON_LEVEL_UNIT_RANGES + display * kFinderRegisters] = on ? LEVEL_RANGE_ON | LEVEL_RANGE_OURS : 0;
            return 0u;
        });
    }

private:
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> set_[2];
};

class FalseColorPage : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        false_color_state = {};
        video_settings_state = {};
        canon_memory()[CANON_GUI_SETTINGS] = kSettings;
        canon_memory()[kSettings + 0x1F8] = 0x14; // a movie mode
        canon_memory()[CANON_DVCTRL] = kControl;
        for (const uint32_t display : {kRear, kFinder}) {
            canon_memory()[CANON_DISPLAY_BLOCK + display * kFinderRegisters] = 1;
            canon_memory()[CANON_LEVEL_UNIT + display * kFinderRegisters] = 0x80000000; // Canon's zebra is on
        }
        picture(kStandard, kNoClip);
    }
    static void picture(uint32_t gamma, uint32_t clip)
    {
        for (const uint32_t display : {kRear, kFinder}) {
            canon_memory()[kControl + CANON_PICTURE_ON_DISPLAY + 0x24 * display + 0xC] = gamma;
            canon_memory()[kControl + CANON_PICTURE_ON_DISPLAY + 0x24 * display + 0x14] = clip;
        }
    }
    static void choose(uint32_t setting, uint32_t value)
    {
        video_setting_choose(setting, value);
        video_settings_use();
    }
    /* On which displays the colours are when the user looks at each of them */
    uint32_t shown()
    {
        uint32_t displays = 0;
        for (const uint32_t display : {kFinder, kRear}) {
            canon_memory()[CANON_DISPLAY_DEVICE] = display;
            false_color_step();
            EXPECT_TRUE(unit.levels[!display].empty()) << "never on the other one";
            EXPECT_TRUE(unit.levels[display].empty() || unit.levels[display].size() == FALSE_RANGES);
            displays |= unit.levels[display].empty() ? 0 : 1u << display;
        }
        return displays;
    }
    uint32_t red_from()
    {
        canon_memory()[CANON_DISPLAY_DEVICE] = kRear;
        false_color_step();
        return unit.levels[kRear][FALSE_RED].first;
    }
    Unit unit;
};

TEST_F(FalseColorPage, show_on_says_where_the_colours_are)
{
    EXPECT_EQ(shown(), 0u) << "nothing before the file with the settings was read";
    video_settings_use();
    EXPECT_EQ(shown(), static_cast<uint32_t>(R5_FALSE_COLOR)) << "at the start as the image was built";
    for (const uint32_t choice : {OFF, LCD, VF, BOTH, OFF, BOTH, VF, LCD}) {
        choose(VIDEO_SET_FALSE_COLOR, choice);
        EXPECT_EQ(shown(), choice);
    }
}

/* A byte that no list has counts as the start value, and a right one counts again */
TEST_F(FalseColorPage, a_damaged_choice_counts_as_the_start_value_until_it_is_right_again)
{
    choose(VIDEO_SET_FALSE_COLOR, OFF);
    video_settings_state.menu[VIDEO_SET_FALSE_COLOR] = 200;
    video_settings_use();
    EXPECT_EQ(shown(), static_cast<uint32_t>(R5_FALSE_COLOR));
    video_settings_state.menu[VIDEO_SET_FALSE_COLOR] = 1 + OFF;
    video_settings_use();
    EXPECT_EQ(shown(), 0u);
}

TEST_F(FalseColorPage, another_level_goes_into_the_unit_at_once)
{
    choose(VIDEO_SET_FALSE_COLOR, LCD);
    picture(kLog3, 833);
    EXPECT_EQ(red_from(), 3264u);
    choose(VIDEO_SET_COLOUR_LEVELS, FALSE_COLOR_PQ);
    EXPECT_EQ(red_from(), 4u * (732 - 20)) << "833 is the brightest code of another curve";
    choose(VIDEO_SET_COLOUR_LEVELS, FALSE_COLOR_STANDARD);
    EXPECT_EQ(red_from(), 4012u);
    choose(VIDEO_SET_COLOUR_LEVELS, FALSE_COLOR_AUTO);
    EXPECT_EQ(red_from(), 3264u);
}

std::string ranges(uint32_t choice, uint32_t gamma, uint32_t clip)
{
    false_range range[FALSE_RANGES];
    false_color_levels_chosen(choice, gamma, clip, range);
    std::string text;
    for (const false_range &one : range)
        text += std::to_string(one.from) + "-" + std::to_string(one.to) + " ";
    return text;
}

TEST(FalseColorChoice, auto_takes_the_curve_of_the_picture)
{
    EXPECT_EQ(ranges(FALSE_COLOR_AUTO, kStandard, kNoClip), "0-111 112-127 1564-1707 2288-2435 3876-4011 4012-4095 ");
    EXPECT_EQ(ranges(FALSE_COLOR_AUTO, kLog, 1000), "0-535 536-567 1368-1447 1772-1867 3816-3931 3932-4095 ");
    EXPECT_EQ(ranges(FALSE_COLOR_AUTO, kPq, 613), "0-31 32-103 1516-1587 1840-1915 2280-2371 2372-4095 ");
    EXPECT_EQ(ranges(FALSE_COLOR_AUTO, kLog3, 833), "0-518 519-528 1367-1441 1727-1811 3147-3263 3264-4095 ");
}

/* The brightest code of the picture counts only when the picture has the curve that was chosen */
TEST(FalseColorChoice, by_hand_the_curve_is_always_the_chosen_one)
{
    const std::pair<uint32_t, uint32_t> chosen[] = {{FALSE_COLOR_STANDARD, kStandard}, {FALSE_COLOR_LOG_3, kLog3}, {FALSE_COLOR_PQ, kPq}};
    for (const auto &[choice, own] : chosen)
        for (const uint32_t gamma : {kStandard, 1u, kLog, kPq, 4u, kLog3, 255u})
            for (const uint32_t clip : {0u, 612u, 613u, 685u, 833u, 1020u, 1023u, 1024u, kNoClip})
                EXPECT_EQ(ranges(choice, gamma, clip), ranges(FALSE_COLOR_AUTO, own, gamma == own ? clip : kNoClip)) << choice << " " << gamma << " " << clip;
    EXPECT_NE(ranges(FALSE_COLOR_LOG_3, kStandard, 685).find("3893-4011 4012-4095"), std::string::npos);
    EXPECT_NE(ranges(FALSE_COLOR_PQ, kLog3, 1020).find("2848-4095"), std::string::npos);
}

TEST(FalseColorChoice, a_choice_that_does_not_exist_counts_as_auto)
{
    for (const uint32_t choice : {4u, 255u, 0xFFFFFFFFu})
        EXPECT_EQ(ranges(choice, kLog3, 833), ranges(FALSE_COLOR_AUTO, kLog3, 833));
}

TEST(FalseColorRows, without_a_display_the_other_rows_are_grey_and_say_why)
{
    video_settings_state = {};
    const video_page_rows &page = video_pages[VIDEO_PAGE_FALSE_COLOR];
    ASSERT_EQ(page.count, 3u);
    EXPECT_STREQ(page.title, "False Color");
    for (const uint32_t choice : {OFF, LCD, VF, BOTH}) {
        video_setting_choose(VIDEO_SET_FALSE_COLOR, choice);
        EXPECT_EQ(video_row_grey(page.rows[0].setting), nullptr);
        for (const uint32_t row : {1u, 2u}) {
            if (choice == OFF)
                EXPECT_STREQ(video_row_grey(page.rows[row].setting), "Set Show on to LCD or VF to use this function.");
            else
                EXPECT_EQ(video_row_grey(page.rows[row].setting), nullptr);
        }
    }
}
} // namespace
