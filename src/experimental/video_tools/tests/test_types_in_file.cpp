// SPDX-License-Identifier: GPL-2.0-or-later
// The types of the waveform have a place in the list of the menu and a number in the settings file (video_settings.c). The place can change when a type is
// added, the number never: a file of an older image has to mean the same diagram.
// Real: video_settings.c, no mocks. Limits: the first and the last number of a type, 0, the first one above and 255.
#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"

struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t kSettingsBefore = 18; // an image that had Line, RGB and YPbPr only
/* Never change a number here. A new type gets a new line with the next number */
const std::vector<std::pair<uint32_t, uint32_t>> kNumbers = {
    {VIDEO_TYPE_LINE, 0}, {VIDEO_TYPE_RGB, 1}, {VIDEO_TYPE_YPBPR, 2}, {VIDEO_TYPE_SPOT, 3}, {VIDEO_TYPE_ONE_LINE, 4},
};

class TypesInFile : public ::testing::Test {
protected:
    void SetUp() override { video_settings_state = {}; }
    static uint32_t read(uint32_t byte, uint32_t count = VIDEO_SETTINGS)
    {
        uint32_t words[VIDEO_SETTINGS_WORDS] = {count};
        words[1 + VIDEO_SET_WAVEFORM_TYPE / 4] = byte << 8 * (VIDEO_SET_WAVEFORM_TYPE % 4);
        video_settings_from_file(words);
        return video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE);
    }
    static uint32_t written()
    {
        volatile uint32_t words[VIDEO_SETTINGS_WORDS];
        video_settings_to_file(words);
        return words[1 + VIDEO_SET_WAVEFORM_TYPE / 4] >> 8 * (VIDEO_SET_WAVEFORM_TYPE % 4) & 0xFF;
    }
};

TEST_F(TypesInFile, each_type_has_its_number_for_ever)
{
    EXPECT_EQ(kNumbers.size(), video_setting_most(VIDEO_SET_WAVEFORM_TYPE));
    for (const auto &[type, number] : kNumbers) {
        SetUp();
        EXPECT_EQ(read(number + 1), type);
        EXPECT_EQ(written(), number + 1) << "it stays as it is when another setting is saved";
        SetUp();
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, type);
        EXPECT_EQ(written(), type == VIDEO_TYPE_LINE ? 0 : number + 1); // the first one is there without a choice
    }
}

TEST_F(TypesInFile, a_file_of_an_older_image_means_the_same_diagram)
{
    EXPECT_EQ(read(1, kSettingsBefore), static_cast<uint32_t>(VIDEO_TYPE_LINE));
    EXPECT_EQ(read(2, kSettingsBefore), static_cast<uint32_t>(VIDEO_TYPE_RGB));
    EXPECT_EQ(read(3, kSettingsBefore), static_cast<uint32_t>(VIDEO_TYPE_YPBPR));
}

TEST_F(TypesInFile, a_number_that_nobody_knows_gives_the_first_type_until_another_is_chosen)
{
    for (const uint32_t byte : {0u, 6u, 7u, 200u, 255u}) {
        SetUp();
        EXPECT_EQ(read(byte), static_cast<uint32_t>(VIDEO_TYPE_LINE)) << byte;
        EXPECT_EQ(written(), byte) << "a newer image finds its type again";
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB);
        EXPECT_EQ(written(), 2u);
    }
}

/* The word of an image without the pages knows the waveform and the parade only */
TEST_F(TypesInFile, the_choice_of_an_image_without_the_pages_goes_over_it)
{
    read(1); // Line
    video_settings_from_choice(SCOPES_PARADE, 0u);
    EXPECT_EQ(written(), 2u);
    read(3); // YPbPr is a parade too
    video_settings_from_choice(SCOPES_PARADE, 0u);
    EXPECT_EQ(written(), 3u);
    video_settings_from_choice(SCOPES_WAVEFORM, 0u);
    EXPECT_EQ(written(), 1u);
}
} // namespace
