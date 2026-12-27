// SPDX-License-Identifier: GPL-2.0-or-later
// Drive the panel from the first page. Only the caller applies a choice.
// Real: video_panel_go.c, video_panel_lines.c, video_rows.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: none.
// Limits: the first and the last line, pages with five lines or fewer, the deepest way, a page that is not there, lines that go below the focus.
#include <gtest/gtest.h>
#include <set>

extern "C" {
#include "scopes.h"
#include "video_panel.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {
class PanelGo : public ::testing::Test {
protected:
    video_panel_way w = {};
    std::set<uint32_t> seen;

    void SetUp() override
    {
        scopes_state.hindered = 0;
        video_settings_state = {};
        video_panel_begin(&w);
    }

    void visible() const
    {
        video_panel_view v = {};
        v.page = w.page;
        v.list = w.list;
        const uint32_t count = video_panel_count(&v);
        EXPECT_LE(w.first, count > 5 ? count - 5 : 0u);
        if (w.focus != VIDEO_PANEL_HEAD) {
            EXPECT_LT(w.focus, count);
            EXPECT_LT(w.focus - w.first, 5u);
        }
    }

    uint32_t index(uint32_t setting) const
    {
        for (uint32_t n = 0; n < video_panel_rows(w.page); ++n)
            if (video_panel_row(w.page, n)->setting == setting)
                return n;
        ADD_FAILURE() << "no row for " << setting << " on page " << w.page;
        return 0;
    }

    uint32_t tap(uint32_t setting)
    {
        const uint32_t n = index(setting);
        if (n < w.first)
            video_panel_tap(&w, VIDEO_PANEL_UP);
        if (n >= w.first + 5)
            video_panel_tap(&w, VIDEO_PANEL_DOWN);
        EXPECT_LT(n - w.first, 5u);
        return video_panel_tap(&w, VIDEO_PANEL_LINE + n - w.first);
    }

    void visit()
    {
        const uint32_t page = w.page, depth = w.depth;
        if (!seen.insert(page).second)
            return;
        for (uint32_t n = 0; n < video_panel_rows(page); ++n) {
            const uint32_t setting = video_panel_row(page, n)->setting;
            if (setting < VIDEO_OPENS || setting >= VIDEO_OPENS + VIDEO_ROW_PAGES)
                continue;
            ASSERT_EQ(tap(setting), VIDEO_PANEL_GOES_ON);
            ASSERT_EQ(w.page, setting - VIDEO_OPENS);
            ASSERT_EQ(w.depth, depth + 1);
            EXPECT_EQ(w.focus, 0u);
            visit();
            ASSERT_EQ(video_panel_tap(&w, VIDEO_PANEL_BACK), VIDEO_PANEL_GOES_ON);
            ASSERT_EQ(w.page, page);
            EXPECT_EQ(w.depth, depth);
            EXPECT_EQ(w.focus, n);
            visible();
        }
    }

    void levels()
    {
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
        ASSERT_EQ(tap(VIDEO_OPENS + VIDEO_PAGE_WAVEFORM), VIDEO_PANEL_GOES_ON);
        ASSERT_EQ(tap(VIDEO_SET_WAVEFORM_LEVEL), VIDEO_PANEL_GOES_ON);
        ASSERT_EQ(w.list, index(VIDEO_SET_WAVEFORM_LEVEL) + 1);
    }
};

TEST_F(PanelGo, all_pages_and_back)
{
    EXPECT_EQ(w.page, VIDEO_PAGE_FIRST);
    EXPECT_EQ(w.focus, 0u);
    visit();
    EXPECT_EQ(seen.size(), VIDEO_PAGE_USER); // the pages of one user marker are only in the menu
    EXPECT_EQ(video_panel_back(&w), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.page, VIDEO_PAGE_FIRST);
    EXPECT_EQ(w.depth, 0u);
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_CLOSE), VIDEO_PANEL_CLOSES);
}

TEST_F(PanelGo, depth_limit_keeps_the_way_back)
{
    w.depth = VIDEO_PANEL_DEPTH;
    w.before[w.depth - 1] = {VIDEO_PAGE_TRACE, 1};
    EXPECT_EQ(tap(VIDEO_OPENS + VIDEO_PAGE_WAVEFORM), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.page, VIDEO_PAGE_FIRST);
    EXPECT_EQ(w.depth, VIDEO_PANEL_DEPTH);
    EXPECT_EQ(video_panel_back(&w), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.page, VIDEO_PAGE_TRACE);
    EXPECT_EQ(w.focus, 1u);
}

TEST_F(PanelGo, the_head_is_back_in_a_list_and_on_a_page_and_close_at_home)
{
    levels();
    for (unsigned i = 0; i < 2; ++i) {
        video_panel_move(&w, 0);
        ASSERT_EQ(w.focus, VIDEO_PANEL_HEAD);
        EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_GOES_ON);
        EXPECT_EQ(w.list, 0u);
        EXPECT_EQ(w.page, i ? VIDEO_PAGE_FIRST : VIDEO_PAGE_WAVEFORM);
        for (uint32_t n = w.focus; n; --n)
            video_panel_move(&w, 0);
    }
    video_panel_move(&w, 0);
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CLOSES);
}

TEST_F(PanelGo, a_tap_moves_focus_and_three_values_step_round_without_writing)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_WAVEFORM);
    for (uint32_t next : {1u, 2u, 0u}) {
        const uint32_t old = video_setting_chosen(VIDEO_SET_WAVEFORM_GAIN);
        EXPECT_EQ(next == 1 ? tap(VIDEO_SET_WAVEFORM_GAIN) : video_panel_press(&w), VIDEO_PANEL_CHOOSES);
        EXPECT_EQ(w.focus, index(VIDEO_SET_WAVEFORM_GAIN));
        EXPECT_EQ(w.setting, VIDEO_SET_WAVEFORM_GAIN);
        EXPECT_EQ(w.value, next);
        EXPECT_EQ(w.list, 0u);
        EXPECT_EQ(video_setting_chosen(w.setting), old);
        video_setting_choose(w.setting, w.value);
    }
}

TEST_F(PanelGo, the_dial_goes_round_over_the_head_in_both_directions)
{
    levels();
    const uint32_t count = video_setting_values(VIDEO_SET_WAVEFORM_LEVEL);
    ASSERT_GT(count, 5u);
    for (uint32_t n = 0; n < count; ++n) {
        EXPECT_EQ(w.focus, n);
        visible();
        video_panel_move(&w, 1);
    }
    EXPECT_EQ(w.focus, VIDEO_PANEL_HEAD);
    for (uint32_t n = count; n; --n) {
        video_panel_move(&w, 0);
        EXPECT_EQ(w.focus, n - 1);
        visible();
    }
    video_panel_move(&w, 0);
    EXPECT_EQ(w.focus, VIDEO_PANEL_HEAD);
    video_panel_move(&w, 1);
    EXPECT_EQ(w.focus, 0u);
}

TEST_F(PanelGo, arrows_turn_a_screen_and_a_tap_chooses_the_line_there)
{
    levels();
    const uint32_t last = video_setting_values(VIDEO_SET_WAVEFORM_LEVEL) - 1;
    video_panel_tap(&w, VIDEO_PANEL_DOWN);
    EXPECT_EQ(w.first + 4, last);
    visible();
    video_panel_tap(&w, VIDEO_PANEL_UP);
    EXPECT_EQ(w.first, 0u);
    video_panel_tap(&w, VIDEO_PANEL_DOWN);
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_LINE + 4), VIDEO_PANEL_CHOOSES);
    EXPECT_EQ(w.value, last);
    EXPECT_EQ(w.setting, VIDEO_SET_WAVEFORM_LEVEL);
    EXPECT_EQ(w.list, 0u);
    EXPECT_EQ(w.focus, index(w.setting));
    EXPECT_EQ(video_setting_chosen(w.setting), 0u);
    video_setting_choose(w.setting, last);
    video_panel_press(&w);
    EXPECT_EQ(w.focus, last);
    visible();
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_CLOSE), VIDEO_PANEL_CLOSES);
}

TEST_F(PanelGo, a_long_list_of_the_framing_lines_opens_in_the_panel)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_EXTENDED);
    tap(VIDEO_OPENS + VIDEO_PAGE_MARKERS);
    tap(VIDEO_OPENS + VIDEO_PAGE_FRAMES);
    for (const uint32_t setting : {VIDEO_SET_MARKER_ASPECT, VIDEO_SET_MARKER_RATIO, VIDEO_SET_MARKER_SAFE, VIDEO_SET_MARKER_SAFE_PERCENT}) {
        SCOPED_TRACE(setting);
        const uint32_t last = video_setting_values(setting) - 1;
        ASSERT_EQ(tap(VIDEO_LONG + setting), VIDEO_PANEL_GOES_ON);
        ASSERT_NE(w.list, 0u);
        while (w.focus != last)
            video_panel_move(&w, 1);
        visible();
        EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CHOOSES);
        EXPECT_EQ(w.setting, setting);
        EXPECT_EQ(w.value, last);
        EXPECT_EQ(w.list, 0u);
        EXPECT_EQ(w.focus, index(VIDEO_LONG + setting));
    }
}

TEST_F(PanelGo, numbers_and_user_markers_are_set_in_the_menu)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_EXTENDED);
    tap(VIDEO_OPENS + VIDEO_PAGE_MARKERS);
    video_setting_choose(VIDEO_SET_MARKER_RATIO, video_setting_values(VIDEO_SET_MARKER_RATIO) - 1); /* Custom */
    for (const auto &[page, setting] : {std::pair<uint32_t, uint32_t>{VIDEO_PAGE_FRAMES, VIDEO_TYPED + VIDEO_MARKER_WIDE}, {VIDEO_PAGE_USERS, VIDEO_USER + 1u}}) {
        tap(VIDEO_OPENS + page);
        EXPECT_EQ(tap(setting), VIDEO_PANEL_GOES_ON);
        EXPECT_EQ(w.page, page);
        EXPECT_EQ(w.note, index(setting) + 1);
        EXPECT_STREQ(video_panel_reason(video_panel_row(page, index(setting))), "Set this in the menu, before the clip.");
        video_panel_back(&w);
    }
}

TEST_F(PanelGo, the_highest_levels_go_away_with_the_gain)
{
    levels();
    video_panel_move(&w, 0);
    video_panel_move(&w, 0);
    const uint32_t high = w.focus;
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, 1);
    const uint32_t count = video_setting_values(VIDEO_SET_WAVEFORM_LEVEL);
    ASSERT_LT(count, high + 1);
    video_panel_fit(&w);
    visible();
    EXPECT_EQ(w.focus, count - 1);
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CHOOSES);
    EXPECT_EQ(w.value, count - 1);
    EXPECT_EQ(w.list, 0u);
}

TEST_F(PanelGo, a_list_that_turns_grey_cannot_choose)
{
    levels();
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_NONE);
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.list, 0u);
    EXPECT_EQ(w.note, index(VIDEO_SET_WAVEFORM_LEVEL) + 1);
    video_panel_back(&w);
    EXPECT_EQ(w.note, 0u);
}

TEST_F(PanelGo, the_note_lasts_until_the_next_input)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_WAVEFORM);
    EXPECT_EQ(tap(VIDEO_NUMBER), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.note, index(VIDEO_NUMBER) + 1);
    EXPECT_EQ(w.note, w.focus + 1);
    video_panel_move(&w, 0);
    EXPECT_EQ(w.note, 0u);
    tap(VIDEO_NUMBER);
    EXPECT_NE(w.note, 0u);
    video_panel_tap(&w, VIDEO_PANEL_NOTHING);
    EXPECT_EQ(w.note, 0u);
    tap(VIDEO_NUMBER);
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_ONE_LINE);
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_OPENS_LINE);
    EXPECT_EQ(w.note, 0u);
}

TEST_F(PanelGo, reset_is_only_there_while_either_diagram_has_moved)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_EXTENDED);
    const uint32_t usual = video_panel_rows(w.page);
    for (uint32_t vector : {0u, 1u}) {
        video_place_choose(vector, VIDEO_PLACE(80, 120));
        ASSERT_EQ(video_panel_rows(w.page), usual + 1);
        EXPECT_EQ(tap(VIDEO_RESETS), VIDEO_PANEL_RESETS);
        EXPECT_EQ(w.focus, usual);
        EXPECT_NE(video_place(vector), 0u);
        video_place_choose(vector, 0);
        video_panel_fit(&w);
        EXPECT_EQ(video_panel_rows(w.page), usual);
        EXPECT_EQ(video_panel_row(w.page, usual), nullptr);
        EXPECT_EQ(w.focus, usual - 1);
        visible();
    }
}

/* With five lines or fewer there is nothing to turn to. A finger can still be on an arrow that has just gone */
TEST_F(PanelGo, an_arrow_does_nothing_where_all_lines_are_in_sight)
{
    tap(VIDEO_OPENS + VIDEO_PAGE_EXTENDED);
    tap(VIDEO_OPENS + VIDEO_PAGE_TRACE);
    ASSERT_LE(video_panel_rows(w.page), 5u);
    video_panel_move(&w, 1);
    for (const uint32_t arrow : {VIDEO_PANEL_UP, VIDEO_PANEL_DOWN}) {
        EXPECT_EQ(video_panel_tap(&w, arrow), VIDEO_PANEL_GOES_ON);
        EXPECT_EQ(w.first, 0u);
        EXPECT_EQ(w.focus, 1u);
    }
}

/* The first number behind the pages, and the largest: no line, so only the head can have the focus, and it closes the panel */
TEST_F(PanelGo, a_page_that_is_not_there_has_only_its_head)
{
    for (const uint32_t page : {uint32_t{VIDEO_ROW_PAGES}, 0xFFFFFFFFu}) {
        w.page = page;
        w.focus = 3;
        w.first = 2;
        w.note = 4;
        EXPECT_EQ(video_panel_rows(page), 0u);
        EXPECT_EQ(video_panel_row(page, 0), nullptr);
        video_panel_fit(&w);
        EXPECT_EQ(w.focus, uint32_t{VIDEO_PANEL_HEAD});
        EXPECT_EQ(w.first, 0u);
        EXPECT_EQ(w.note, 0u);
        for (const uint32_t down : {0u, 1u}) {
            video_panel_move(&w, down);
            EXPECT_EQ(w.focus, uint32_t{VIDEO_PANEL_HEAD});
        }
        EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CLOSES);
    }
}
} // namespace
