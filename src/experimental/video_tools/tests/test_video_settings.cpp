/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What the user has chosen on R Mod's pages (video_settings.c): the lists, what counts when, and the words of the file. Built for an image with the pages,
 * and for one with the quick row, where a finger can move a diagram.
 * Real: video_settings.c alone. Limits: for each setting its first and last value and the ones above; files with fewer settings, as many and more; the
 * first and the last line and place, and words of a damaged file. */
#include "support/file_numbers.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include "scopes.h"
#include "video_line.h"
#include "video_settings.h"
}
struct video_choice_state video_choice_state;

namespace {

constexpr auto &settings = setting_values;

/* The last value of each setting that can be chosen together with those of the others: a larger vectorscope has a gain of 2x at most */
uint32_t last_value(uint32_t setting) { return setting == VIDEO_SET_VECTOR_GAIN ? 1u : settings[setting].values - 1u; }
using Words = std::array<uint32_t, VIDEO_SETTINGS_WORDS>;

class VideoSettings : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        video_choice_state = {};
    }
    /* The words of a file with these bytes (value + 1) */
    static Words file(uint32_t count, const std::map<uint32_t, uint32_t> &bytes)
    {
        Words words{count};
        for (const auto &[setting, byte] : bytes)
            words[word_in_file(setting)] |= byte << 8u * (setting % 4u);
        return words;
    }
    static Words saved()
    {
        volatile uint32_t words[VIDEO_SETTINGS_WORDS];
        Words copy;
        video_settings_to_file(words);
        std::copy(words, words + VIDEO_SETTINGS_WORDS, copy.begin());
        return copy;
    }
    static uint32_t choice()
    {
        video_settings_use();
        return video_choice_state.choice;
    }
};

TEST_F(VideoSettings, UntilAnythingIsKnownTheStartValueIsShownAndNoneCounts)
{
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s) {
        SCOPED_TRACE(s);
        EXPECT_EQ(video_setting_most(s), settings[s].values);
        EXPECT_EQ(video_setting_values(s), s == VIDEO_SET_WAVEFORM_LEVEL ? VIDEO_LEVELS_TWICE : settings[s].values);
        EXPECT_EQ(video_setting_chosen(s), settings[s].start);
        EXPECT_EQ(video_setting_used(s), settings[s].start);
        for (uint32_t value = 0u; value < settings[s].values; ++value)
            EXPECT_EQ(video_setting_is(s, value), 0u);
    }
}

TEST_F(VideoSettings, AChoiceCountsForTheToolsFromTheNextTickOn)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR); /* so that each level can be chosen */
    video_settings_use();
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
        for (uint32_t value = settings[s].values; value--;) {
            SCOPED_TRACE(::testing::Message() << s << " " << value);
            const uint32_t before = video_setting_used(s);
            video_setting_choose(s, value);
            EXPECT_EQ(video_setting_chosen(s), value);
            EXPECT_EQ(video_setting_used(s), before);
            video_settings_use();
            EXPECT_EQ(video_setting_used(s), value);
            for (uint32_t other = 0u; other < settings[s].values; ++other)
                EXPECT_EQ(video_setting_is(s, other), other == value);
            if (s == VIDEO_SET_WAVEFORM_GAIN)
                video_setting_choose(s, VIDEO_GAIN_FOUR);
        }
}

/* The vectorscope has Gain 4x at Size Normal only. Both can meet all the same: one from the file, and the other one chosen in the first seconds, before the file
 * was read. Then the size counts and the gain begins at 1x, whichever of the two came from the file, and the user can choose again */
TEST_F(VideoSettings, WhenGain4xMeetsALargerSizeTheSizeCounts)
{
    for (const uint32_t size : {1u, 2u}) /* 2x, Fullscreen */
        for (const bool gain_from_file : {false, true}) {
            SCOPED_TRACE(::testing::Message() << size << " " << gain_from_file);
            SetUp();
            const uint32_t early = gain_from_file ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_VECTOR_GAIN, late = gain_from_file ? VIDEO_SET_VECTOR_GAIN : VIDEO_SET_VECTOR_SIZE;
            const uint32_t early_value = gain_from_file ? size : VIDEO_GAIN_FOUR, late_value = gain_from_file ? VIDEO_GAIN_FOUR : size;
            video_setting_choose(early, early_value);
            EXPECT_EQ(video_setting_chosen(early), early_value);
            video_settings_from_file(file(VIDEO_SETTINGS, {{late, late_value + 1u}}).data());
            video_settings_use();
            EXPECT_EQ(video_setting_used(VIDEO_SET_VECTOR_SIZE), size);
            EXPECT_EQ(video_setting_used(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_NONE);
            EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR) << "4x is not in the list now";
            const Words words = saved(); /* the same after power off */
            SetUp();
            video_settings_from_file(words.data());
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), size);
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_NONE);
            video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_NORMAL);
            video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR);
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR);
        }
}

/* Each byte that the file can have for the size with each for the gain, a good one, the first behind the list and the highest: which two count, and what can be
 * chosen then. A gain of 4x keeps the size Normal, a larger size leaves no 4x, and a byte that the list does not have is the start value. A fourth gain is the
 * size Fullscreen, from before the size had a byte of its own */
TEST_F(VideoSettings, EachByteOfTheSizeWithEachOfTheGain)
{
    for (const uint32_t size : {0u, 1u, 2u, 3u, 4u, 5u, 0x7Fu, 0x80u, 0xFFu})
        for (const uint32_t gain : {0u, 1u, 2u, 3u, 4u, 5u, 0x7Fu, 0x80u, 0xFFu}) {
            SCOPED_TRACE(::testing::Message() << "size " << size << " gain " << gain);
            SetUp();
            video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_VECTOR_SIZE, size}, {VIDEO_SET_VECTOR_GAIN, gain}}).data());
            const uint32_t byte = gain == 4u ? VIDEO_FULLSCREEN + 1u : size;
            const bool larger = byte == 2u || byte == 3u, four = gain == 3u && !larger;
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), larger ? byte - 1u : VIDEO_NORMAL);
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), four ? VIDEO_GAIN_FOUR : gain == 2u ? 1u : VIDEO_GAIN_NONE);
            EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_SIZE), four ? 1u : 3u);
            EXPECT_EQ(video_setting_values(VIDEO_SET_VECTOR_GAIN), larger ? 2u : 3u);
        }
}

/* The first value behind the end of each list, the next one and the highest of all: nothing changes */
TEST_F(VideoSettings, NoListHasAValueBehindItsEnd)
{
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
        for (const uint32_t value : {video_setting_values(s), video_setting_values(s) + 1u, 0xFEu, 0xFFu, 0x100u, 0xFFFFFFFFu}) {
            video_setting_choose(s, value);
            ASSERT_EQ(video_setting_chosen(s), settings[s].start) << s << " " << value;
        }
    EXPECT_EQ(video_settings_state.count, 0u);
}

/* The count of what was chosen, by which the file is written, goes on from 0 after its highest number */
TEST_F(VideoSettings, TheCountOfChoicesGoesAround)
{
    const auto counted = [](const auto &choose) {
        video_settings_state.count = 0xFFFFFFFFu;
        choose();
        return video_settings_state.count;
    };
    EXPECT_EQ(counted([] { video_setting_choose(VIDEO_SET_SCOPE_OPACITY, 1u); }), 0u);
    EXPECT_EQ(counted([] { video_line_choose(0u); }), 0u);
    EXPECT_EQ(counted([] { video_setting_choose(VIDEO_SET_SCOPE_OPACITY, 1u); }), 0xFFFFFFFFu) << "it was chosen already";
}

/* A diagram begins anew after a change of its settings. Those of the buttons and of the finger, from the tap on, change none */
TEST_F(VideoSettings, WhichSettingsChangeADiagram)
{
    video_settings_use();
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s) {
        if (settings[s].values < 2u)
            continue;
        video_setting_choose(s, settings[s].start ? 0u : 1u);
        video_settings_state.changes = 0xFFFFFFFFu; /* it goes around too */
        video_settings_use();
        EXPECT_EQ(video_settings_state.changes, s < VIDEO_SET_SCOPE_TAP ? 0u : 0xFFFFFFFFu) << s;
        video_settings_state.changes = 5u;
        video_settings_use();
        EXPECT_EQ(video_settings_state.changes, 5u) << s;
    }
}

TEST_F(VideoSettings, OnlyARealChangeIsCounted)
{
    video_settings_use();
    const uint32_t changes = video_settings_state.changes;
    video_settings_use();
    EXPECT_EQ(video_settings_state.changes, changes);
    video_setting_choose(VIDEO_SET_SCOPE_KIND, 0u); /* as it is */
    video_setting_choose(VIDEO_SET_SCOPE_KIND, 2u); /* not in the list */
    video_setting_choose(VIDEO_SET_SCOPE_KIND, 0xFFFFFFFFu);
    EXPECT_EQ(video_settings_state.count, 0u);
    video_setting_choose(VIDEO_SET_SCOPE_KIND, 1u);
    EXPECT_EQ(video_settings_state.count, 1u);
    video_settings_use();
    EXPECT_EQ(video_settings_state.changes, changes + 1u);
}

/* With half of the levels a high first one stops the camera, so there is none to choose */
TEST_F(VideoSettings, TheTwoHighestLevelsNeedAGainOfFour)
{
    for (uint32_t gain : {0u, 1u, 2u}) {
        SetUp();
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, gain);
        const uint32_t levels = gain == VIDEO_GAIN_FOUR ? 7u : 5u;
        EXPECT_EQ(video_setting_values(VIDEO_SET_WAVEFORM_LEVEL), levels);
        video_setting_choose(VIDEO_SET_WAVEFORM_LEVEL, 6u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_LEVEL), gain == VIDEO_GAIN_FOUR ? 6u : 0u);
    }
    for (uint32_t level : {6u, 5u, 4u}) { /* a gain that does not have the level gets its highest one */
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
        video_setting_choose(VIDEO_SET_WAVEFORM_LEVEL, level);
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, 1u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_LEVEL), 4u);
        EXPECT_EQ(video_settings_state.menu[VIDEO_SET_WAVEFORM_LEVEL], 5u) << "it goes into the file so";
    }
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
    video_setting_choose(VIDEO_SET_WAVEFORM_LEVEL, 2u);
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, 0u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_LEVEL), 2u);
}

TEST_F(VideoSettings, TheWordForTheTools)
{
    EXPECT_EQ(choice(), VIDEO_CHOSEN | VIDEO_MARKERS | SCOPES_WAVEFORM);
    video_setting_choose(VIDEO_SET_MARKERS, 0u);
    const std::pair<uint32_t, uint32_t> types[] = {{VIDEO_TYPE_LINE, SCOPES_WAVEFORM}, {VIDEO_TYPE_SPOT, SCOPES_WAVEFORM},
                                                   {VIDEO_TYPE_RGB, SCOPES_PARADE}, {VIDEO_TYPE_YPBPR, SCOPES_PARADE}};
    for (const auto &[type, scope] : types) {
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, type);
        EXPECT_EQ(choice(), VIDEO_CHOSEN | scope) << type;
    }
    video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    EXPECT_EQ(choice(), VIDEO_CHOSEN | SCOPES_VECTORSCOPE);
    video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    EXPECT_EQ(choice(), VIDEO_CHOSEN); /* off on both displays */
    video_setting_choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
    EXPECT_EQ(choice(), VIDEO_CHOSEN | SCOPES_VECTORSCOPE);
    video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_ON); /* on both */
    EXPECT_EQ(choice(), VIDEO_CHOSEN | SCOPES_VECTORSCOPE);
}

/* A diagram begins anew at each change, so several of them in one tick are one */
TEST_F(VideoSettings, WhatChangesInOneTickBeginsTheDiagramAnewOnce)
{
    video_settings_use();
    const uint32_t changes = video_settings_state.changes;
    video_setting_choose(0u, 1u);
    video_setting_choose(VIDEO_SETTINGS - 1u, 1u);
    video_line_choose(0u);
    for (int again = 0; again < 3; ++again) {
        video_settings_use();
        EXPECT_EQ(video_settings_state.changes, changes + 1u);
    }
    video_settings_state.changes = ~0u;
    video_setting_choose(0u, 0u);
    video_settings_use();
    EXPECT_EQ(video_settings_state.changes, 0u);
}

/* A newer version can have written it. It comes back to the card as it was, also at the highest place of a word */
TEST_F(VideoSettings, AByteThatIsNotKnownStaysInTheFile)
{
    for (uint32_t s : {3u, 7u, 15u, VIDEO_SETTINGS - 1u}) {
        SetUp();
        const Words words = file(VIDEO_SETTINGS, {{s, 0xFFu}, {VIDEO_SET_SCOPE_KIND, 2u}});
        video_settings_from_file(words.data());
        EXPECT_EQ(video_setting_chosen(s), settings[s].start);
        EXPECT_EQ(saved(), words) << s;
    }
}

/* ---- the words of the file ---- */

TEST_F(VideoSettings, TheFileHasAByteForEachChoiceAndBringsItBack)
{
    std::map<uint32_t, uint32_t> bytes;
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s) {
        video_setting_choose(s, last_value(s));
        video_setting_choose(s, last_value(s));
        if (last_value(s) != settings[s].start) /* else that is no choice */
            bytes[s] = byte_in_file(s, last_value(s));
    }
    const Words words = saved();
    EXPECT_EQ(words, file(VIDEO_SETTINGS, bytes));
    SetUp();
    video_settings_from_file(words.data());
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
        EXPECT_EQ(video_setting_chosen(s), last_value(s)) << s;
    EXPECT_EQ(saved(), words);
}

TEST_F(VideoSettings, AnOlderFileLeavesTheNewSettingsWhereTheyStart)
{
    video_settings_from_file(file(VIDEO_SET_SCOPE_OPACITY, {{VIDEO_SET_SCOPE_KIND, 2u}, {VIDEO_SET_SCOPE_OPACITY, 3u}, {VIDEO_SET_VECTOR_TYPE, 2u}}).data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), 0u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_TYPE), 0u);
    video_settings_from_file(file(1000u, {{VIDEO_SET_VECTOR_TYPE, 2u}}).data()); /* a newer one has more */
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_TYPE), 1u);
}

/* The number of settings in a file of each length. Every setting has a value 1 */
TEST_F(VideoSettings, AFileOfEachLengthGivesTheSettingsThatItHas)
{
    std::map<uint32_t, uint32_t> ones;
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
        ones[s] = byte_in_file(s, 1u);
    constexpr uint32_t all = VIDEO_SETTINGS;
    for (uint32_t count : {0u, 1u, all - 1u, all, all + 1u, ~0u}) {
        SetUp();
        video_settings_from_file(file(count, ones).data());
        for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
            EXPECT_EQ(video_setting_chosen(s), s < count && settings[s].values > 1u ? 1u : settings[s].start) << s << " of " << count; /* one list has one value only */
    }
}

/* Such numbers of a setting come from nowhere in R Mod; they must not write beside the list */
TEST_F(VideoSettings, AValueAboveTheLastOneIsNotChosen)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s) {
        const uint32_t before = video_setting_chosen(s), count = video_settings_state.count;
        for (uint32_t value : {settings[s].values, settings[s].values + 1u, 255u, 256u, ~0u}) /* 256 and 0xFFFFFFFF + 1 are 0 in a byte */
            video_setting_choose(s, value);
        EXPECT_EQ(video_setting_chosen(s), before) << s;
        if (s != VIDEO_SET_WAVEFORM_SIDE && s != VIDEO_SET_VECTOR_SIDE) { /* with the quick row each choice of a side puts a moved diagram back */
            EXPECT_EQ(video_settings_state.count, count) << s;
        }
    }
}

TEST_F(VideoSettings, AValueThatTheListDoesNotHaveIsOnlyItselfLost)
{
    for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
        for (uint32_t byte : {settings[s].values + 1u, 255u}) {
            const uint32_t next = (s + 1u) % VIDEO_SETTINGS;
            std::map<uint32_t, uint32_t> bytes = {{s, byte}, {next, byte_in_file(next, 0u)}};
            video_settings_from_file(file(VIDEO_SETTINGS, bytes).data());
            EXPECT_EQ(video_setting_chosen(s), settings[s].start) << s;
            EXPECT_EQ(video_setting_chosen(next), 0u) << s;
        }
    video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_WAVEFORM_GAIN, 2u}, {VIDEO_SET_WAVEFORM_LEVEL, 7u}}).data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_LEVEL), 0u); /* with this gain it would stop the camera */
}

TEST_F(VideoSettings, WhatWasChosenSinceTheStartGoesBeforeTheFile)
{
    video_setting_choose(VIDEO_SET_SCOPE_KIND, 1u);
    video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 4u}}).data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), 3u);
}

/* ---- the choice of an image without the pages ---- */

TEST_F(VideoSettings, TheChoiceOfAnImageWithoutPagesGoesOverTheSettings)
{
    video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_SCOPE_OPACITY, 4u}}).data());
    for (uint32_t scope : {0u, SCOPES_VECTORSCOPE, SCOPES_PARADE, SCOPES_WAVEFORM})
        for (uint32_t markers : {0u, VIDEO_MARKERS}) {
            video_settings_from_choice(VIDEO_CHOSEN | scope | markers, 0u);
            EXPECT_EQ(choice(), VIDEO_CHOSEN | scope | markers);
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), 3u);
        }
}

TEST_F(VideoSettings, ItsWaveformAndItsParadeKeepTheKindOfThem)
{
    const struct { uint32_t type, scope, after; } cases[] = {
        {VIDEO_TYPE_SPOT, SCOPES_WAVEFORM, VIDEO_TYPE_SPOT},  {VIDEO_TYPE_YPBPR, SCOPES_PARADE, VIDEO_TYPE_YPBPR},
        {VIDEO_TYPE_SPOT, SCOPES_PARADE, VIDEO_TYPE_RGB},     {VIDEO_TYPE_YPBPR, SCOPES_WAVEFORM, VIDEO_TYPE_LINE},
        {VIDEO_TYPE_RGB, SCOPES_WAVEFORM, VIDEO_TYPE_LINE},   {VIDEO_TYPE_LINE, SCOPES_PARADE, VIDEO_TYPE_RGB},
        {VIDEO_TYPE_SPOT, SCOPES_VECTORSCOPE, VIDEO_TYPE_SPOT}, {VIDEO_TYPE_YPBPR, 0u, VIDEO_TYPE_YPBPR},
        {VIDEO_TYPE_LINE, SCOPES_WAVEFORM, VIDEO_TYPE_LINE},  {VIDEO_TYPE_RGB, SCOPES_PARADE, VIDEO_TYPE_RGB},
        {VIDEO_TYPE_ONE_LINE, SCOPES_WAVEFORM, VIDEO_TYPE_ONE_LINE}, {VIDEO_TYPE_ONE_LINE, SCOPES_PARADE, VIDEO_TYPE_RGB},
    };
    for (const auto &c : cases) {
        video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_WAVEFORM_TYPE, byte_in_file(VIDEO_SET_WAVEFORM_TYPE, c.type)}}).data());
        video_settings_from_choice(VIDEO_CHOSEN | c.scope, 0u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE), c.after) << c.type << " " << c.scope;
    }
}

/* ---- the line of Select Line ---- */

TEST_F(VideoSettings, TheLineIsTheMiddleUntilOneIsChosenAndIsKeptInTheFile)
{
    EXPECT_EQ(video_line(), VIDEO_LINE_MIDDLE);
    video_settings_use();
    EXPECT_EQ(video_settings_state.line_used, VIDEO_LINE_MIDDLE);
    video_line_choose(VIDEO_LINE_MIDDLE); /* the same one */
    EXPECT_EQ(video_settings_state.count, 0u);
    for (uint32_t part : {0u, 1u, 65535u}) {
        SetUp();
        video_line_choose(part);
        EXPECT_EQ(video_line(), part);
        EXPECT_EQ(video_settings_state.count, 1u);
        EXPECT_EQ(video_settings_state.line_used, 0u); /* it counts from the next tick on */
        const uint32_t changes = video_settings_state.changes;
        video_settings_use();
        EXPECT_EQ(video_settings_state.line_used, part);
        EXPECT_EQ(video_settings_state.changes, changes + 1u);
        const Words words = saved();
        EXPECT_EQ(words[VIDEO_WORD_LINE], VIDEO_LINE_CHOSEN | part);
        SetUp();
        video_settings_from_file(words.data());
        EXPECT_EQ(video_line(), part);
    }
}

TEST_F(VideoSettings, ALineOfAnOlderOrDamagedFileIsTheMiddleOrOneOfThePicture)
{
    Words words = file(VIDEO_SETTINGS, {});
    for (const auto &[word, part] : {std::pair<uint32_t, uint32_t>{0u, VIDEO_LINE_MIDDLE}, {0xFFFFu, VIDEO_LINE_MIDDLE}, {0xFFFFFFFFu, 65535u}, {0x7FF10005u, 5u}}) {
        words[VIDEO_WORD_LINE] = word;
        video_settings_from_file(words.data());
        EXPECT_EQ(video_line(), part) << word;
    }
    video_line_choose(777u); /* chosen since the start: the file does not count any more */
    video_settings_from_file(words.data());
    EXPECT_EQ(video_line(), 777u);
}

#ifdef R5_QUICK_ROW
/* ---- a diagram that a finger has moved ---- */

TEST_F(VideoSettings, APlaceIsKeptInTheFileForEachDiagram)
{
    const uint32_t waveform = VIDEO_PLACE(400u, 300u), vector = VIDEO_PLACE(1020u, 680u);
    EXPECT_EQ(VIDEO_PLACE_X(vector), 1020u);
    EXPECT_EQ(VIDEO_PLACE_Y(vector), 680u);
    video_place_choose(0u, waveform);
    video_place_choose(1u, vector);
    EXPECT_EQ(video_settings_state.count, 2u);
    EXPECT_EQ(video_place(0u), waveform);
    EXPECT_EQ(video_place(1u), vector);
    const Words words = saved();
    EXPECT_EQ(words[VIDEO_WORD_PLACES], waveform | vector << 16);
    SetUp();
    video_settings_from_file(words.data());
    EXPECT_EQ(video_place(0u), waveform);
    EXPECT_EQ(video_place(1u), vector);
}

TEST_F(VideoSettings, APlaceOfThisStartGoesBeforeTheFile)
{
    Words words = file(VIDEO_SETTINGS, {});
    words[VIDEO_WORD_PLACES] = 0x22221111u;
    video_place_choose(1u, 0u); /* also "not moved" */
    video_settings_from_file(words.data());
    EXPECT_EQ(video_place(0u), 0x1111u);
    EXPECT_EQ(video_place(1u), 0u);
    video_place_choose(0u, 0x1111u); /* the place of the file, but now it is chosen */
    EXPECT_EQ(video_settings_state.count, 2u);
    video_place_choose(0u, 0x1111u);
    EXPECT_EQ(video_settings_state.count, 2u);
}

TEST_F(VideoSettings, RightOrLeftTakesAMovedDiagramBackAlsoWhenItWasChosenBefore)
{
    for (uint32_t vector : {0u, 1u}) {
        const uint32_t side = vector ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE;
        for (uint32_t value : {0u, 1u, 1u}) {
            video_place_choose(0u, 0x1111u);
            video_place_choose(1u, 0x2222u);
            video_setting_choose(side, value);
            EXPECT_EQ(video_place(vector), 0u);
            EXPECT_NE(video_place(!vector), 0u);
            EXPECT_EQ(video_setting_chosen(side), value);
        }
    }
}

/* ---- the framing lines on one display, by a button ---- */

/* The bytes of the file: 0 never chosen, 1 both displays, 2 off, 3 rear screen, 4 viewfinder, 5 of another image */
TEST_F(VideoSettings, AButtonForOneDisplayLeavesTheOtherOneToTheFile)
{
    const uint32_t in_file[] = {3u, 3u, 0u, 1u, 2u, 3u};
    for (uint32_t display : {0u, 1u})
        for (uint32_t byte = 0u; byte < std::size(in_file); ++byte) {
            SCOPED_TRACE(::testing::Message() << display << " " << byte);
            const uint32_t bit = 1u << display;
            const Words words = file(VIDEO_SETTINGS, {{VIDEO_SET_MARKERS, byte}});
            SetUp();
            video_marks_switch(display); /* they are on at the start */
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), 3u ^ bit);
            EXPECT_EQ(video_settings_state.count, 1u);
            video_settings_from_file(words.data());
            const uint32_t want = in_file[byte] & ~bit;
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), want);
            const Words now = saved(); /* and the file gets a number that each image knows */
            EXPECT_EQ(now, file(VIDEO_SETTINGS, {{VIDEO_SET_MARKERS, std::array<uint32_t, 4>{2u, 3u, 4u, 1u}[want]}}));
            video_marks_switch(display);
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), want | bit);
            video_marks_switch(!display); /* now both are switched, and no file counts any more */
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), (want | bit) ^ (3u ^ bit));
            video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_MARKERS, 1u + byte % 4u}}).data());
            EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), (want | bit) ^ (3u ^ bit));
        }
}

/* The menu chooses for both displays at once */
TEST_F(VideoSettings, WhatTheMenuChoosesAfterTheButtonCountsForBothDisplays)
{
    video_marks_switch(0u);
    video_setting_choose(VIDEO_SET_MARKERS, 1u);
    video_settings_from_file(file(VIDEO_SETTINGS, {{VIDEO_SET_MARKERS, 4u}}).data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_MARKERS), 1u);
}

/* The highest place that a file can have. scopes_look.c keeps the diagram inside the picture with it */
TEST_F(VideoSettings, TheHighestPlaceOfAFile)
{
    Words words{VIDEO_SETTINGS};
    words[VIDEO_WORD_PLACES] = 0xFFFFFFFFu;
    video_settings_from_file(words.data());
    EXPECT_EQ(video_place(0u), 0xFFFFu);
    EXPECT_EQ(video_place(1u), 0xFFFFu);
    EXPECT_EQ(saved()[VIDEO_WORD_PLACES], 0xFFFFFFFFu);
    video_place_choose(0u, 0u); /* and of a choice, which goes before the next file */
    video_settings_from_file(words.data());
    EXPECT_EQ(saved()[VIDEO_WORD_PLACES], 0xFFFF0000u);
}

TEST_F(VideoSettings, ASideThatDoesNotExistMovesNothing)
{
    video_place_choose(0u, 0x1111u);
    video_place_choose(1u, 0x2222u);
    for (const uint32_t side : {VIDEO_SET_WAVEFORM_SIDE, VIDEO_SET_VECTOR_SIDE})
        for (const uint32_t value : {2u, 0xFFFFFFFFu})
            video_setting_choose(side, value);
    EXPECT_EQ(video_place(0u), 0x1111u);
    EXPECT_EQ(video_place(1u), 0x2222u);
    EXPECT_EQ(video_settings_state.count, 2u);
}
#endif

} // namespace
