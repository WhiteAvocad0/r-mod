// SPDX-License-Identifier: GPL-2.0-or-later
// Sizes and places of the markers that the user types: which ones can be, where they stand in the settings file, and what the lines get of them and of the lists
// (video_marker_numbers.c, video_settings.c, markers_choices.c with the menu).
// Real: video_marker_numbers.c, video_settings.c, markers_choices.c, markers_plan.c, video_line.c.
// Mocks: none.
// Limits: the lowest and the highest number of each kind and the ones beside them, every good value of the file and one in 111 of the others, a count of the
// choices that goes through 0.
#include <gtest/gtest.h>

#include <cstring>

extern "C" {
#include "markers.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"

struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t kFirstWord = 19; // of the settings in the file: behind 64 bytes of settings. Never change it
struct Number {
    uint32_t number;
    int32_t lowest, highest, start;
    uint32_t step, point;
};
/* Never change the order: it is that of the file. The same nine again for user markers 2 and 3 */
const Number kNumbers[] = {
    {0, 1, 999, 100, 1, 1},     {1, 1, 999, 100, 1, 1},     {2, 2, 2048, 100, 2, 0}, {3, 2, 1080, 100, 2, 0}, {4, 50, 150, 95, 1, 0}, {5, 1, 999, 100, 1, 1},
    {6, 1, 999, 100, 1, 1},     {7, -1024, 1024, 0, 1, 0},  {8, -540, 540, 0, 1, 0}, {9, 0, 2048, 0, 1, 0},   {10, 0, 1080, 0, 1, 0},
};

class MarkerNumbers : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        video_marker_state = {};
    }
    static std::vector<Number> all()
    {
        std::vector<Number> out(std::begin(kNumbers), std::end(kNumbers));
        for (uint32_t user = 1; user < 3; ++user)
            for (uint32_t n = 2; n < 11; ++n) {
                Number number = kNumbers[n];
                number.number += 9 * user;
                if (user == 2 && n < 4)
                    number.start = 1000;
                out.push_back(number);
            }
        return out;
    }
    static std::vector<uint32_t> written()
    {
        volatile uint32_t words[VIDEO_SETTINGS_WORDS] = {};
        video_settings_to_file(words);
        return {words, words + VIDEO_SETTINGS_WORDS};
    }
    static uint32_t half(const std::vector<uint32_t> &words, uint32_t number) { return words[kFirstWord + number / 2] >> 16 * (number % 2) & 0xFFFF; }
};

TEST_F(MarkerNumbers, have_their_ranges_and_start_values)
{
    EXPECT_EQ(static_cast<uint32_t>(VIDEO_WORD_NUMBERS), kFirstWord);
    ASSERT_EQ(static_cast<uint32_t>(VIDEO_MARKER_NUMBERS), all().size());
    for (const Number &want : all()) {
        const video_number range = video_marker_range(want.number);
        EXPECT_EQ(std::make_tuple(range.lowest, range.highest, range.step, range.point), std::make_tuple(want.lowest, want.highest, want.step, want.point)) << want.number;
        EXPECT_EQ(video_marker_chosen(want.number), want.start) << want.number;
        EXPECT_EQ(video_marker_used(want.number), want.start) << want.number << ": before anything is known";
    }
}

TEST_F(MarkerNumbers, come_back_from_the_file)
{
    for (const Number &of : all())
        for (const int32_t value : {of.lowest, of.lowest + static_cast<int32_t>(of.step), of.highest}) {
            SetUp();
            video_marker_choose(of.number, value);
            EXPECT_EQ(video_marker_chosen(of.number), value);
            EXPECT_EQ(video_settings_state.count, value == of.start ? 0u : 1u);
            EXPECT_EQ(video_marker_used(of.number), of.start) << "not before the menu is closed";
            const std::vector<uint32_t> words = written();
            EXPECT_EQ(half(words, of.number), value == of.start ? 0u : static_cast<uint32_t>(value - of.lowest + 1));
            SetUp();
            video_settings_from_file(words.data());
            video_settings_use();
            for (const Number &other : all())
                EXPECT_EQ(video_marker_used(other.number), other.number == of.number ? value : other.start) << other.number;
        }
}

TEST_F(MarkerNumbers, that_cannot_be_are_not_taken)
{
    for (const Number &of : all()) {
        video_marker_choose(of.number, of.lowest - 1);
        video_marker_choose(of.number, of.highest + 1);
        EXPECT_EQ(video_marker_chosen(of.number), of.start);
    }
    EXPECT_EQ(video_settings_state.count, 0u);
}

/* A wrong number in the file counts as the start value, this one alone, and for as long as it is wrong */
TEST_F(MarkerNumbers, wrong_ones_of_a_file_give_the_start_value)
{
    for (const Number &of : all()) {
        std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
        const uint32_t size = static_cast<uint32_t>(of.highest - of.lowest);
        for (const uint32_t wrong : {size + 2, 0x8000u, 0xFFFFu, of.step == 2 ? 2u : 0xFFFEu}) {
            words[0] = VIDEO_SETTINGS;
            words[kFirstWord + of.number / 2] = wrong << 16 * (of.number % 2);
            video_settings_from_file(words.data());
            for (const Number &other : all())
                EXPECT_EQ(video_marker_chosen(other.number), other.start) << other.number << " with " << wrong;
        }
        words[kFirstWord + of.number / 2] = (size + 1) << 16 * (of.number % 2);
        video_settings_from_file(words.data());
        EXPECT_EQ(video_marker_chosen(of.number), of.highest) << "right again";
    }
}

/* Everything that the file can hold for a number: its lowest one is 1, the next one 2 and so on, and what is no step or lies behind the highest one gives the
 * start value */
TEST_F(MarkerNumbers, each_value_of_the_file)
{
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
    words[0] = VIDEO_SETTINGS;
    for (const Number &of : all()) {
        std::map<uint32_t, int32_t> good;
        for (int32_t value = of.lowest; value <= of.highest; value += static_cast<int32_t>(of.step))
            good[static_cast<uint32_t>(value - of.lowest) + 1] = value;
        for (uint32_t kept = 0; kept <= 0xFFFF; kept += kept < 2200 || kept > 0xFFF0 ? 1 : 111) {
            words[kFirstWord + of.number / 2] = kept << 16 * (of.number % 2);
            video_marker_from_file(words.data() + kFirstWord);
            const auto want = good.find(kept);
            ASSERT_EQ(video_marker_chosen(of.number), want == good.end() ? of.start : want->second) << of.number << " " << kept;
        }
        words[kFirstWord + of.number / 2] = 0;
    }
}

TEST_F(MarkerNumbers, chosen_before_the_file_was_read_stay)
{
    std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
    video_marker_choose(VIDEO_MARKER_WIDTH, 300);
    words[kFirstWord + 1] = 11 | 13 << 16; // 12 and 14
    video_settings_from_file(words.data());
    EXPECT_EQ(video_marker_chosen(VIDEO_MARKER_WIDTH), 300);
    EXPECT_EQ(video_marker_chosen(VIDEO_MARKER_HEIGHT), 14);
}

TEST_F(MarkerNumbers, count_as_a_choice_also_when_the_count_goes_around)
{
    video_settings_state.count = 0xFFFFFFFF;
    video_marker_choose(VIDEO_MARKER_WIDTH, 300);
    EXPECT_EQ(video_settings_state.count, 0u);
}

/* ---- what the lines get ---- */
class MarkerChoices : public MarkerNumbers {
protected:
    static markers_settings choices()
    {
        markers_settings got;
        std::memset(&got, 0xEE, sizeof got);
        video_settings_use();
        markers_choices(&got);
        return got;
    }
};

TEST_F(MarkerChoices, begin_with_the_choices_of_the_build)
{
    const markers_settings got = choices();
    EXPECT_EQ(std::memcmp(&got, &markers_start, sizeof got), 0);
    EXPECT_EQ(got.center, R5_MARKER_LINES & 1 ? MARKERS_YELLOW : MARKERS_OFF);
    EXPECT_EQ(got.aspect, R5_MARKER_FRAME ? MARKERS_YELLOW : MARKERS_OFF);
}

/* Each choice is in the word that has its name: here each one has a value that no other one of the same kind has */
TEST_F(MarkerChoices, each_name_has_its_own_choice)
{
    const std::pair<uint32_t, uint32_t> lists[] = {
        {VIDEO_SET_MARKERS, 1},         {VIDEO_SET_MARKER_CENTER, 1}, {VIDEO_SET_MARKER_CENTER_TYPE, 3}, {VIDEO_SET_MARKER_HORIZONTAL, 7},
        {VIDEO_SET_MARKER_VERTICAL, 6}, {VIDEO_SET_MARKER_GRID, 5},   {VIDEO_SET_MARKER_ASPECT, 11},     {VIDEO_SET_MARKER_SAFE, 9},
        {VIDEO_SET_MARKER_SAFE_BASIS, 1}, {VIDEO_SET_MARKER_SAFE_PERCENT, 8}, {VIDEO_SET_MARKER_RATIO, 15},
    };
    for (const auto &[setting, value] : lists)
        video_setting_choose(setting, value);
    video_marker_choose(VIDEO_MARKER_WIDE, 1);
    video_marker_choose(VIDEO_MARKER_HIGH, 999);
    for (uint32_t user = 0; user < 3; ++user) {
        const uint32_t of = VIDEO_SET_OF_USER * user, number = 9 * user;
        video_setting_choose(VIDEO_SET_USER_COLOUR + of, 2 + user);
        video_setting_choose(VIDEO_SET_USER_SIZE + of, user);
        video_setting_choose(VIDEO_SET_USER_AREA + of, user);
        video_setting_choose(VIDEO_SET_USER_RATIO + of, 15 - user);
        video_setting_choose(VIDEO_SET_USER_PLACE + of, 1 + user);
        const int32_t n = static_cast<int32_t>(user);
        const std::pair<uint32_t, int32_t> numbers[] = {
            {VIDEO_MARKER_WIDTH, 2048 - 2 * n}, {VIDEO_MARKER_HEIGHT, 1080 - 2 * n}, {VIDEO_MARKER_MAGNIFICATION, 50 + n}, {VIDEO_MARKER_USER_WIDE, 999 - n},
            {VIDEO_MARKER_USER_HIGH, 1 + n},    {VIDEO_MARKER_X, -1024 + n},         {VIDEO_MARKER_Y, 540 - n},            {VIDEO_MARKER_LEFT, 2048 - n},
            {VIDEO_MARKER_TOP, 1080 - n},
        };
        for (const auto &[which, value] : numbers)
            video_marker_choose(which + number, value);
    }
    const markers_settings got = choices();
    EXPECT_EQ(std::make_tuple(got.show, got.center, got.center_type, got.horizontal, got.vertical, got.grid), std::make_tuple(1, 1, 3, 7, 6, 5));
    EXPECT_EQ(std::make_tuple(got.aspect, got.safe, got.safe_on_aspect, got.safe_percent), std::make_tuple(11, 9, 1, 8));
    EXPECT_EQ(std::make_tuple(got.ratio.choice, got.ratio.wide, got.ratio.high), std::make_tuple(15, 1, 999));
    for (int n = 0; n < 3; ++n) {
        const markers_user &user = got.user[n];
        EXPECT_EQ(std::make_tuple(user.colour, user.size_by, user.area, user.place_by), std::make_tuple(2 + n, n, n, 1 + n)) << n;
        EXPECT_EQ(std::make_tuple(user.ratio.choice, user.ratio.wide, user.ratio.high), std::make_tuple(15 - n, 999 - n, 1 + n)) << n;
        EXPECT_EQ(std::make_tuple(user.width, user.height, user.magnification), std::make_tuple(2048 - 2 * n, 1080 - 2 * n, 50 + n)) << n;
        EXPECT_EQ(std::make_tuple(user.x, user.y, user.left, user.top), std::make_tuple(-1024 + n, 540 - n, 2048 - n, 1080 - n)) << n;
    }
}

/* Each value of each list and each end of each number changes its own word of the choices, and is one that the calculator takes */
TEST_F(MarkerChoices, each_one_goes_to_its_place)
{
    const auto words = [](const markers_settings &of) {
        std::vector<uint16_t> out(sizeof of / 2);
        std::memcpy(out.data(), &of, sizeof of);
        return out;
    };
    const std::vector<uint16_t> start = words(choices());
    std::set<size_t> places;
    const auto expect_one = [&](uint16_t want, const std::string &what) {
        markers_settings got = choices();
        const std::vector<uint16_t> now = words(got);
        size_t changed = 0, place = 0;
        for (size_t i = 0; i < now.size(); ++i)
            if (now[i] != start[i]) {
                ++changed;
                place = i;
            }
        ASSERT_EQ(changed, 1u) << what;
        EXPECT_EQ(now[place], want) << what;
        EXPECT_EQ(markers_check(&got), 0u) << what;
        places.insert(place);
    };
    std::vector<uint32_t> lists = {VIDEO_SET_MARKERS};
    for (uint32_t setting = VIDEO_SET_MARKER_CENTER; setting < VIDEO_SET_SCOPE_TAP; ++setting)
        lists.push_back(setting);
    for (const uint32_t setting : lists) {
        const uint32_t first = video_setting_chosen(setting);
        for (uint32_t value = 0; value < video_setting_most(setting); ++value) {
            if (value == first)
                continue;
            video_setting_choose(setting, value);
            expect_one(value, "setting " + std::to_string(setting) + " value " + std::to_string(value));
        }
        SetUp();
    }
    for (const Number &of : all())
        for (const int32_t value : {of.lowest, of.highest}) {
            if (value == of.start)
                continue;
            video_marker_choose(of.number, value);
            expect_one(static_cast<uint16_t>(value), "number " + std::to_string(of.number));
            SetUp();
        }
    EXPECT_EQ(places.size(), start.size() - 1) << "all but the area of user marker 1, which is always the whole picture";
}

/* The word for all tools says whether there are lines at all, on whichever display */
TEST_F(MarkerChoices, off_is_off_and_one_display_is_on)
{
    for (const uint32_t displays : {0u, 1u, 2u, 3u}) {
        video_setting_choose(VIDEO_SET_MARKERS, displays);
        EXPECT_EQ(choices().show, displays);
        EXPECT_EQ(video_choice_state.choice & VIDEO_MARKERS, displays ? VIDEO_MARKERS : 0u);
    }
}
} // namespace
