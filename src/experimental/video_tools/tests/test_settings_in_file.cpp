// SPDX-License-Identifier: GPL-2.0-or-later
// Where the settings of the menu stand in the settings file (video_settings.c). The place of a setting never changes, or the file of another image would mean
// something else: the first 20 stand in one piece, and those that came later behind the places of the diagrams and the line of Select Line.
// Real: video_settings.c, video_marker_numbers.c.
// Mocks: none.
// Limits: files with no setting, one, all, one more and the highest number a word can have; each place that this image does not know, up to the last one.
#include <gtest/gtest.h>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"

struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t kFirstPiece = 20, kPlaces = 6, kLine = 7, kSecondPiece = 8; // numbers of the file. Never change one
/* The number of each setting that came after the first 20 */
const std::pair<uint32_t, uint32_t> kLater[] = {
    {VIDEO_SET_WAVEFORM_HDR_SCALE, 20},
    {VIDEO_SET_WAVEFORM_LINES, 21},
    {VIDEO_SET_FALSE_COLOR, 22},
    {VIDEO_SET_COLOUR_LEVELS, 23},
    {VIDEO_SET_MARKER_CENTER, 24},
    {VIDEO_SET_MARKER_CENTER_TYPE, 25},
    {VIDEO_SET_MARKER_HORIZONTAL, 26},
    {VIDEO_SET_MARKER_VERTICAL, 27},
    {VIDEO_SET_MARKER_GRID, 28},
    {VIDEO_SET_MARKER_ASPECT, 29},
    {VIDEO_SET_MARKER_RATIO, 30},
    {VIDEO_SET_MARKER_SAFE, 31},
    {VIDEO_SET_MARKER_SAFE_BASIS, 32},
    {VIDEO_SET_MARKER_SAFE_PERCENT, 33},
    {VIDEO_SET_USER_COLOUR, 34},
    {VIDEO_SET_USER_SIZE, 35},
    {VIDEO_SET_USER_AREA, 36},
    {VIDEO_SET_USER_RATIO, 37},
    {VIDEO_SET_USER_PLACE, 38},
    {VIDEO_SET_SCOPE_TAP, 49},
    {VIDEO_SET_QUICK_BUTTON, 50},
    {VIDEO_SET_QUICK_HINT, 51},
    {VIDEO_SET_MENU_COLOUR, 52},
};
constexpr uint32_t kSettings = 53; // 39 to 48: the same five of user markers 2 and 3

uint32_t word_of(uint32_t setting) { return setting < kFirstPiece ? 1 + setting / 4 : kSecondPiece + (setting - kFirstPiece) / 4; }

class SettingsInFile : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        video_marker_state = {};
    }
    static std::vector<uint32_t> written()
    {
        volatile uint32_t words[VIDEO_SETTINGS_WORDS];
        for (auto &word : words)
            word = 0xEEEEEEEE;
        video_settings_to_file(words);
        return {words, words + VIDEO_SETTINGS_WORDS};
    }
};

TEST_F(SettingsInFile, the_words_have_their_places)
{
    EXPECT_EQ(static_cast<uint32_t>(VIDEO_WORD_PLACES), kPlaces);
    EXPECT_EQ(static_cast<uint32_t>(VIDEO_WORD_LINE), kLine);
    EXPECT_EQ(static_cast<uint32_t>(VIDEO_WORD_ROWS), kSecondPiece);
    EXPECT_EQ(static_cast<uint32_t>(VIDEO_SETTINGS), kSettings);
    EXPECT_EQ(VIDEO_SETTINGS, kFirstPiece + std::size(kLater) + 2 * VIDEO_SET_OF_USER);
    for (const auto &[setting, number] : kLater)
        EXPECT_EQ(setting, number);
}

TEST_F(SettingsInFile, each_setting_has_a_byte_of_its_own)
{
    for (uint32_t setting = 0; setting < VIDEO_SETTINGS; ++setting) {
        SCOPED_TRACE(setting);
        std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
        words[0] = VIDEO_SETTINGS;
        words[word_of(setting)] = 2u << 8 * (setting % 4);
        SetUp();
        video_settings_from_file(words.data());
        for (uint32_t other = 0; other < VIDEO_SETTINGS; ++other)
            EXPECT_EQ(video_settings_state.stored[other] != 0, other == setting) << other;
        EXPECT_EQ(written(), words) << "and it goes back to where it was";
    }
}

TEST_F(SettingsInFile, a_file_of_an_older_image_gives_the_start_values)
{
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS, 0x02020202); // whatever stands there: that image did not know these words
    words[0] = kFirstPiece;
    video_settings_from_file(words.data());
    for (const auto &[setting, number] : kLater)
        EXPECT_EQ(video_settings_state.stored[setting], 0) << number;
}

TEST_F(SettingsInFile, a_file_of_a_newer_image_is_read_as_far_as_it_is_known)
{
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
    words[0] = 200;
    words[kSecondPiece] = 2;
    video_settings_from_file(words.data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_HDR_SCALE), VIDEO_SCALE_NITS);
}

/* The first word says how many settings the file has. Each number of them, also one behind the last place and the highest that a word can have: exactly so many
 * are read, and never more than there are places */
TEST_F(SettingsInFile, as_many_as_the_file_says_are_read)
{
    constexpr uint32_t room = VIDEO_SETTINGS_ROOM;
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
    for (uint32_t setting = 0; setting < room; ++setting)
        words[word_of(setting)] |= 1u << 8 * (setting % 4);
    std::vector<uint32_t> counts = {0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu};
    for (uint32_t count = 0; count <= room + 1; ++count)
        counts.push_back(count);
    for (const uint32_t count : counts) {
        std::fill(std::begin(video_settings_state.stored), std::end(video_settings_state.stored), uint8_t{0xEE}); // of a file that was read before
        words[0] = count;
        video_settings_from_file(words.data());
        for (uint32_t setting = 0; setting < room; ++setting)
            ASSERT_EQ(video_settings_state.stored[setting] != 0, setting < count) << count << " " << setting;
    }
}

/* Each place that this image does not know, up to the last one: the byte of a newer image stays, and the first word says that it is there */
TEST_F(SettingsInFile, each_place_of_a_newer_image_is_kept)
{
    for (uint32_t setting = kSettings; setting < VIDEO_SETTINGS_ROOM; ++setting) {
        SetUp();
        std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
        words[0] = setting + 1;
        words[word_of(setting)] = 0xFFu << 8 * (setting % 4);
        video_settings_from_file(words.data());
        EXPECT_EQ(written(), words) << setting;
        words[0] = setting; // that byte does not count
        video_settings_from_file(words.data());
        words[0] = kSettings;
        words[word_of(setting)] = 0;
        EXPECT_EQ(written(), words) << setting;
    }
}

/* The user changes something in this image: what only the newer one, or one with markers, knows is still there afterwards */
TEST_F(SettingsInFile, what_this_image_does_not_know_is_kept)
{
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
    words[0] = kSettings + 3;
    words[word_of(kSettings + 2)] = 5u << 8 * ((kSettings + 2) % 4);
    words[VIDEO_WORD_NUMBERS] = 0x12345678;
    words[VIDEO_SETTINGS_WORDS - 1] = 0x9ABC;
    video_settings_from_file(words.data());
    EXPECT_EQ(written(), words);
    video_setting_choose(VIDEO_SET_WAVEFORM_HDR_SCALE, VIDEO_SCALE_NITS);
    words[kSecondPiece] |= 2;
    EXPECT_EQ(written(), words);
}

/* The framing lines were on or off before they could be on one display. An older image reads the two new numbers as on, its start value */
TEST_F(SettingsInFile, the_displays_of_the_framing_lines_have_their_numbers)
{
    const uint32_t places[] = {1 + VIDEO_SET_MARKERS / 4, 8 * (VIDEO_SET_MARKERS % 4)};
    const uint32_t numbers[] = {VIDEO_SHOW_BOTH, 0, 1, 2}; // of the file from 0 on: what each one is in the list of the menu
    for (uint32_t number = 0; number < 4; ++number) {
        SetUp();
        std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
        words[0] = VIDEO_SETTINGS;
        words[places[0]] = (number + 1) << places[1];
        video_settings_from_file(words.data());
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), numbers[number]);
        EXPECT_EQ(written(), words);
        SetUp();
        video_setting_choose(VIDEO_SET_MARKERS, numbers[number]);
        EXPECT_EQ(written()[places[0]], number ? (number + 1) << places[1] : 0u);
    }
}

/* An image without the menu knows on and off only. On there means on where the menu had them */
TEST_F(SettingsInFile, the_choice_of_an_image_without_the_menu_keeps_the_display)
{
    const auto after = [](uint32_t stored, uint32_t choice) {
        video_settings_state = {};
        video_settings_state.stored[VIDEO_SET_MARKERS] = stored;
        video_settings_from_choice(choice, 0u);
        return video_setting_chosen(VIDEO_SET_MARKERS);
    };
    for (const uint32_t stored : {0u, 1u, 2u, 3u, 4u})
        EXPECT_EQ(after(stored, 0), 0u);
    EXPECT_EQ(after(0, VIDEO_MARKERS), VIDEO_SHOW_BOTH);
    EXPECT_EQ(after(1, VIDEO_MARKERS), VIDEO_SHOW_BOTH);
    EXPECT_EQ(after(2, VIDEO_MARKERS), 1u);
    EXPECT_EQ(after(3, VIDEO_MARKERS), 2u);
}
} // namespace
