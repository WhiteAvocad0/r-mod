/* SPDX-License-Identifier: GPL-2.0-or-later */
/* An image with the CIE diagram but without the histogram: the list of the menu has no gap, and still the file says the same in all images. The numbers of
 * the file are written out here, because files on the cards of users have them.
 * Real: video_settings.c, video_rows.c, video_marker_numbers.c, video_line.c.
 * Mocks: none.
 * Limits: the last kind of diagram in the list and in the file, a kind that this image does not have, a damaged byte. */
#include <gtest/gtest.h>

extern "C" {
#include "scopes.h"
#include "video_page.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t WORD = 1u + VIDEO_SET_SCOPE_KIND / 4u, SHIFT = 8u * (VIDEO_SET_SCOPE_KIND % 4u);

class Settings : public ::testing::Test {
protected:
    Settings()
    {
        video_settings_state = {};
        video_choice_state = {};
    }
    static uint32_t written()
    {
        uint32_t words[VIDEO_SETTINGS_WORDS] = {};
        video_settings_to_file(words);
        return words[WORD] >> SHIFT & 0xFFu;
    }
    static uint32_t chosen_after(uint32_t byte)
    {
        uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
        words[WORD] = byte << SHIFT;
        video_settings_from_file(words);
        return video_setting_chosen(VIDEO_SET_SCOPE_KIND);
    }
};

TEST_F(Settings, TheListHasNoGap)
{
    EXPECT_EQ(video_setting_most(VIDEO_SET_SCOPE_KIND), 3u);
    const struct video_page_rows &page = video_pages[VIDEO_PAGE_FIRST];
    for (uint32_t i = 0u; i < page.count; ++i)
        if (page.rows[i].setting == VIDEO_SET_SCOPE_KIND) {
            EXPECT_STREQ(page.rows[i].values[2], "CIE Diagram");
        }
}

TEST_F(Settings, TheFileHasTheNumberOfAllImages)
{
    EXPECT_EQ(written(), 0u); /* never chosen */
    const uint32_t in_file[] = {1u, 2u, 4u};
    for (uint32_t kind = 0u; kind < 3u; ++kind) {
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind == 0u ? 1u : 0u);
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        EXPECT_EQ(written(), in_file[kind]);
        video_settings_state = {};
        EXPECT_EQ(chosen_after(in_file[kind]), kind);
    }
}

/* The histogram of another image, and a damaged byte: the start value, and the other settings stay. In the file it is still there for the image that has it,
 * also when something else is chosen here, until another diagram is chosen */
TEST_F(Settings, WhatThisImageDoesNotHaveCountsAsNeverChosenAndIsKept)
{
    for (const uint32_t byte : {3u, 5u, 0xFFu}) {
        video_settings_state = {};
        EXPECT_EQ(chosen_after(byte), 0u) << byte;
        video_setting_choose(VIDEO_SET_SCOPE_OPACITY, 2u);
        EXPECT_EQ(written(), byte);
        video_setting_choose(VIDEO_SET_SCOPE_KIND, 1u);
        EXPECT_EQ(written(), 2u);
    }
    for (uint32_t byte = 0u; byte < 256u; ++byte) {
        video_settings_state = {};
        chosen_after(byte);
        EXPECT_EQ(written(), byte);
    }
    video_settings_state = {};
    uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
    words[1u + VIDEO_SET_VECTOR_GAIN / 4u] = 3u << 8u * (VIDEO_SET_VECTOR_GAIN % 4u);
    video_settings_from_file(words);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR);
}

/* Each byte that the file can have for the size, the gain and the diagram. Here 4x stays beside a larger size, for the CIE diagram has that size and no gain */
TEST_F(Settings, EachByteOfTheSizeWithEachOfTheGainAndEachDiagram)
{
    const uint32_t bytes[] = {0u, 1u, 2u, 3u, 4u, 5u, 0x7Fu, 0x80u, 0xFFu};
    for (const uint32_t kind : bytes)
        for (const uint32_t size : bytes)
            for (const uint32_t gain : bytes) {
                SCOPED_TRACE(::testing::Message() << "diagram " << kind << " size " << size << " gain " << gain);
                uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
                words[WORD] |= kind << SHIFT;
                words[1u + VIDEO_SET_VECTOR_SIZE / 4u] |= size << 8u * (VIDEO_SET_VECTOR_SIZE % 4u);
                words[1u + VIDEO_SET_VECTOR_GAIN / 4u] |= gain << 8u * (VIDEO_SET_VECTOR_GAIN % 4u);
                video_settings_state = {};
                video_settings_from_file(words);
                const uint32_t byte = gain == 4u ? VIDEO_FULLSCREEN + 1u : size; /* Fullscreen was the fourth gain once */
                const bool cie = kind == 4u, larger = byte == 2u || byte == 3u, four = gain == 3u; /* 4: its number in the file */
                EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), cie ? VIDEO_KIND_CIE : kind == 2u ? VIDEO_KIND_VECTOR : 0u);
                EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), larger && (cie || !four) ? byte - 1u : VIDEO_NORMAL);
                EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), four ? VIDEO_GAIN_FOUR : gain == 2u ? 1u : VIDEO_GAIN_NONE);
                EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_SIZE), four && !cie ? 1u : 3u);
                EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_GAIN), larger && !four ? 2u : 3u);
            }
}

/* It has the size of the vectorscope but no gain, so the gain 4x of the vectorscope keeps no size from it. Neither choice changes the other: the
 * vectorscope has its gain and the size Normal, and the size comes back for the CIE diagram and with another gain, also from the file */
TEST_F(Settings, EachSizeCanBeChosenForCie)
{
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR);
    EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_SIZE), 1u);
    EXPECT_STREQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), "Set Gain to 1x or 2x to use this function.");
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE);
    EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_SIZE), 3u);
    EXPECT_EQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), nullptr);
    EXPECT_STREQ(video_row_grey(VIDEO_SET_VECTOR_GAIN), "Set WFM Function to Vectorscope to use this function.");
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR); /* nothing was chosen, so it is as before */
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE);
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    for (int again = 0; again < 2; ++again) {
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), VIDEO_NORMAL);
        EXPECT_STREQ(video_row_grey(VIDEO_SET_VECTOR_SIZE), "Set Gain to 1x or 2x to use this function.");
        video_settings_use();
        EXPECT_EQ(video_setting_used(VIDEO_SET_VECTOR_SIZE), VIDEO_NORMAL);
        uint32_t words[VIDEO_SETTINGS_WORDS] = {};
        video_settings_to_file(words);
        video_settings_state = {};
        video_settings_from_file(words);
    }
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), VIDEO_FULLSCREEN);
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_NONE);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), VIDEO_FULLSCREEN);
}

/* For the waveform unit it is "no diagram" */
TEST_F(Settings, TheUnitRests)
{
    for (uint32_t kind = 3u; kind--;) {
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        video_settings_use();
        EXPECT_EQ(video_choice_state.choice & VIDEO_SCOPE, kind == 0u ? SCOPES_WAVEFORM : kind == 1u ? SCOPES_VECTORSCOPE : 0u);
    }
}

} // namespace
