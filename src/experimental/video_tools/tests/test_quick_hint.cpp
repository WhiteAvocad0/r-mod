/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The hint in the viewfinder (quick_hint.c): when it comes and goes, and that its words fit into a line.
 * Real: quick_hint.c, video_settings.c, video_marker_numbers.c, video_line.c.
 * Mocks: none.
 * Limits: one tick before the first second, three seconds in all, five looks and the sixth, the longest text. */
#include <gtest/gtest.h>
#include <string>

extern "C" {
#include "quick_row.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t SECOND = 50u;

class QuickHint : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        quick_hint_state = {};
    }
    /* So many ticks with the eye at the viewfinder; in how many of them the hint is there */
    static uint32_t look(uint32_t ticks)
    {
        uint32_t there = 0u;
        while (ticks--) {
            quick_hint_step(1u);
            there += quick_hint_state.on;
        }
        return there;
    }
    static void away() { quick_hint_step(0u); }
};

TEST_F(QuickHint, comes_after_a_second_and_stays_for_three)
{
    EXPECT_EQ(look(SECOND - 1u), 0u);
    EXPECT_EQ(look(1u), 1u);
    EXPECT_EQ(look(1000u), 3u * SECOND - 1u);
}

TEST_F(QuickHint, goes_at_once_with_the_eye_or_when_a_clip_begins)
{
    look(SECOND + 10u);
    away();
    EXPECT_EQ(quick_hint_state.on, 0u);
}

TEST_F(QuickHint, five_looks_and_a_short_one_does_not_count)
{
    for (int i = 0; i < 20; ++i) {
        EXPECT_EQ(look(SECOND - 1u), 0u);
        away();
    }
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(look(500u), 3u * SECOND) << i;
        away();
    }
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(look(500u), 0u);
        away();
    }
}

TEST_F(QuickHint, off_means_off_and_on_again_begins_anew)
{
    for (int i = 0; i < 6; ++i) {
        look(500u);
        away();
    }
    video_setting_choose(VIDEO_SET_QUICK_HINT, VIDEO_OFF);
    EXPECT_EQ(look(500u), 0u);
    video_setting_choose(VIDEO_SET_QUICK_HINT, VIDEO_ON);
    EXPECT_EQ(look(500u), 3u * SECOND);
}

TEST_F(QuickHint, names_the_button_that_was_chosen)
{
    for (const auto &[button, text] : {std::make_pair(VIDEO_BUTTON_DOF, "Hold the DOF button: scopes"), {VIDEO_BUTTON_SET, "Hold SET: scopes"},
                                      {VIDEO_BUTTON_MAGNIFY, "Hold Magnify: scopes"}}) {
        live_dialog_item items[QUICK_ITEMS] = {};
        ASSERT_EQ(quick_hint_items(button, items), 2u);
        EXPECT_EQ(items[0].kind, LIVE_ITEM_GROUND);
        EXPECT_EQ(items[1].kind, LIVE_ITEM_TEXT);
        EXPECT_STREQ(items[1].text, text);
        EXPECT_LE(std::string(text).size(), LIVE_TEXT_LETTERS);
        EXPECT_GE(items[1].y, items[0].y);
        EXPECT_LE(items[1].y + items[1].h, items[0].y + items[0].h);
        EXPECT_LE(items[0].x + items[0].w, 676);
        EXPECT_LE(items[0].y + items[0].h, 385) << "Canon's signs begin there";
    }
}
} // namespace
