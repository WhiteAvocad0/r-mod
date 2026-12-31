// SPDX-License-Identifier: GPL-2.0-or-later
// Size and gain are two things for both diagrams: how large it is, and how much of it is shown. From the choice to the words for the display.
// Several C files together: video_settings.c, scopes_plan.c, scopes_look.c, and video_rows.c for the sentence of a row that has no effect.
// Real: all of them, no mocks. Limits: each size with each gain, and the one pair that must never reach the display, twice the size with four times the gain.
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t kTwice = 1;
using Words = std::array<uint32_t, VIDEO_SETTINGS_WORDS>;

struct Look {
    uint32_t left, top, wide, high, first, cells; // on the display; and which part of the map it shows
};

class SizeAndGain : public ::testing::Test {
protected:
    void SetUp() override { video_settings_state = {}; }
    static void choose(uint32_t size, uint32_t gain) // of the vectorscope, one after the other as in the menu
    {
        video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_NORMAL);
        video_setting_choose(VIDEO_SET_VECTOR_GAIN, gain);
        video_setting_choose(VIDEO_SET_VECTOR_SIZE, size);
    }
    static Look look(uint32_t scope = SCOPES_VECTORSCOPE, uint32_t finder = 0)
    {
        scopes_plan plan = {};
        EXPECT_TRUE(scopes_plan_make(scope, 2048, 1080, &plan));
        scopes_look(&plan, scope, finder);
        uint32_t size[2];
        scopes_look_size(&plan, size);
        return {plan.layer[8], plan.layer[9], size[0], size[1], plan.layer[6], plan.layer[10]};
    }
    static Words saved()
    {
        volatile uint32_t words[VIDEO_SETTINGS_WORDS];
        Words copy;
        video_settings_to_file(words);
        std::copy(words, words + VIDEO_SETTINGS_WORDS, copy.begin());
        return copy;
    }
    /* A file with this gain and size of the vectorscope as numbers, from an image that knew "count" settings */
    static void read(uint32_t gain, uint32_t size, uint32_t count = VIDEO_SETTINGS)
    {
        Words words = {count};
        words[1 + VIDEO_SET_VECTOR_GAIN / 4] |= (gain + 1) << 8 * (VIDEO_SET_VECTOR_GAIN % 4);
        words[1 + VIDEO_SET_VECTOR_SIZE / 4] |= (size + 1) << 8 * (VIDEO_SET_VECTOR_SIZE % 4);
        video_settings_from_file(words.data());
        video_settings_use();
    }
    static std::pair<uint32_t, uint32_t> chosen()
    {
        return {video_setting_chosen(VIDEO_SET_VECTOR_SIZE), video_setting_chosen(VIDEO_SET_VECTOR_GAIN)};
    }
};
using Pair = std::pair<uint32_t, uint32_t>;

TEST_F(SizeAndGain, of_the_vectorscope_the_size_makes_the_window_larger_and_the_gain_its_middle)
{
    for (uint32_t size = 0; size <= VIDEO_FULLSCREEN; ++size)
        for (uint32_t gain = 0; gain <= VIDEO_GAIN_FOUR; ++gain) {
            if (size && gain == VIDEO_GAIN_FOUR)
                continue;
            SCOPED_TRACE(::testing::Message() << "size " << size << " gain " << gain);
            choose(size, gain);
            ASSERT_EQ(chosen(), Pair(size, gain));
            video_settings_use();
            const Look is = look();
            EXPECT_EQ(is.wide, size ? 512u : 256u);
            EXPECT_EQ(is.high, is.wide);
            EXPECT_EQ(is.cells, 256u >> gain);
            EXPECT_EQ(is.first, (256u - is.cells) / 2);
        }
}

TEST_F(SizeAndGain, only_fullscreen_stands_in_the_middle_of_the_picture)
{
    for (const uint32_t finder : {0u, 1u}) {
        const uint32_t middle = finder ? 800 : 512;
        for (const uint32_t side : {0u, 1u}) {
            choose(kTwice, 0);
            video_setting_choose(VIDEO_SET_VECTOR_SIDE, side);
            video_settings_use();
            const Look twice = look(SCOPES_VECTORSCOPE, finder);
            EXPECT_EQ(twice.left < middle - 256, side == 1u);
            EXPECT_EQ(twice.left > middle - 256, side == 0u);
            video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
            video_settings_use();
            const Look full = look(SCOPES_VECTORSCOPE, finder);
            EXPECT_EQ(full.left, middle - 256);
            EXPECT_EQ(full.top, twice.top);
        }
    }
}

TEST_F(SizeAndGain, a_step_through_one_leaves_the_other_as_it_is)
{
    choose(kTwice, 1);
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
    EXPECT_EQ(chosen(), Pair(VIDEO_FULLSCREEN, 1));
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, 0);
    EXPECT_EQ(chosen(), Pair(VIDEO_FULLSCREEN, 0));
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_SIZE), 0u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_GAIN), 0u);
}

/* Nobody has seen the layer enlarge a cell eight times */
TEST_F(SizeAndGain, eight_times_cannot_be_chosen_and_the_row_says_what_to_change)
{
    for (const uint32_t size : {kTwice, VIDEO_FULLSCREEN}) {
        choose(size, 0);
        EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_GAIN), 2u);
        video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR);
        EXPECT_EQ(chosen(), Pair(size, 0));
        EXPECT_EQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), nullptr);
    }
    choose(VIDEO_NORMAL, VIDEO_GAIN_FOUR);
    EXPECT_EQ(chosen(), Pair(VIDEO_NORMAL, VIDEO_GAIN_FOUR));
    EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_SIZE), 1u);
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, kTwice);
    EXPECT_EQ(chosen(), Pair(VIDEO_NORMAL, VIDEO_GAIN_FOUR));
    EXPECT_STREQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), "Set Gain to 1x or 2x to use this function.");
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, 1);
    EXPECT_EQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), nullptr);
}

TEST_F(SizeAndGain, whatever_the_words_say_the_layer_never_gets_eight_times)
{
    for (const uint32_t size : {kTwice, VIDEO_FULLSCREEN}) {
        video_settings_state.used[VIDEO_SET_VECTOR_SIZE] = static_cast<uint8_t>(size + 1);
        video_settings_state.used[VIDEO_SET_VECTOR_GAIN] = VIDEO_GAIN_FOUR + 1;
        const Look is = look();
        EXPECT_EQ(is.wide, 512u);
        EXPECT_EQ(is.cells, 256u);
    }
}

TEST_F(SizeAndGain, the_row_position_is_grey_while_the_diagram_has_one_place)
{
    for (const auto &[size, side] : {Pair(VIDEO_SET_VECTOR_SIZE, VIDEO_SET_VECTOR_SIDE), Pair(VIDEO_SET_WAVEFORM_SIZE, VIDEO_SET_WAVEFORM_SIDE)}) {
        EXPECT_EQ(video_row_grey(side), nullptr);
        video_setting_choose(size, VIDEO_FULLSCREEN);
        EXPECT_STREQ(video_row_grey(side), "Set Size to Normal or 2x to use this function.");
        video_setting_choose(size, kTwice);
        EXPECT_EQ(video_row_grey(side), nullptr);
    }
}

/* ---- the file ---- */

TEST_F(SizeAndGain, both_come_back_from_the_file)
{
    choose(VIDEO_FULLSCREEN, 1);
    const Words file = saved();
    video_settings_state = {};
    video_settings_from_file(file.data());
    EXPECT_EQ(chosen(), Pair(VIDEO_FULLSCREEN, 1));
}

TEST_F(SizeAndGain, a_file_with_fullscreen_as_the_fourth_gain_gives_the_size)
{
    read(3, 0xFFFFFFFF, VIDEO_SET_VECTOR_SIZE); // so the byte of the size is 0, and the image did not know it
    EXPECT_EQ(chosen(), Pair(VIDEO_FULLSCREEN, 0));
    EXPECT_EQ(look().wide, 512u);
}

/* A file that is wrong for ever: each choice must still be possible, and what is chosen then is right again after power off */
TEST_F(SizeAndGain, a_damaged_file_never_blocks_a_choice)
{
    for (uint32_t gain = 0; gain < 256; gain += gain < 4 ? 1 : 83)
        for (uint32_t size = 0; size < 256; size += size < 4 ? 1 : 83)
            for (uint32_t want = 0; want < 2; ++want) {
                SCOPED_TRACE(::testing::Message() << "gain " << gain << " size " << size);
                video_settings_state = {};
                read(gain, size);
                const Look is = look();
                EXPECT_TRUE(is.wide == 256 || is.wide == 512);
                const Pair pair = want ? Pair(VIDEO_FULLSCREEN, 1) : Pair(VIDEO_NORMAL, VIDEO_GAIN_FOUR);
                choose(pair.first, pair.second);
                EXPECT_EQ(chosen(), pair);
                const Words file = saved();
                video_settings_state = {};
                video_settings_from_file(file.data());
                EXPECT_EQ(chosen(), pair);
            }
}
} // namespace
