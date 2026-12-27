/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The rows of R Mod's pages in Canon's menu (video_rows.c): their words, which tools they belong to, and why a row is grey. Built for images with and
 * without the key of false color, the framing lines and the quick row.
 * Real: video_rows.c, video_settings.c, no mocks; the words are compared with a second list (support/menu_rows.h). Limits: eight rows and eight values at
 * most, a word for each value and none more, each setting with each reason to be grey. */
#include <gtest/gtest.h>

#include "support/menu_rows.h"

extern "C" {
#include "scopes.h"
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;

namespace {

class VideoRows : public ::testing::Test {
protected:
    void SetUp() override
    {
        scopes_state = {};
        video_settings_state = {};
    }
    /* The setting whose value stands in this row */
    static uint32_t setting_of(const MenuRow &row)
    {
#ifdef R5_MARKERS
        return has_list(row) ? row.setting : video_row_shows(row.setting);
#else
        return row.setting;
#endif
    }
    static std::string grey(uint32_t setting)
    {
        const char *why = video_row_grey(setting);
        return why ? why : "";
    }
};

TEST_F(VideoRows, EveryRowHasItsWordsItsValuesAndItsSetting)
{
    ASSERT_EQ(menu_pages().size(), VIDEO_ROW_PAGES);
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        SCOPED_TRACE(page);
        const MenuRows &want = menu_pages()[page];
        const video_page_rows &is = video_pages[page];
        EXPECT_STREQ(is.title, page ? want.title.c_str() : ""); /* the first page has the name of the entry */
        ASSERT_EQ(is.count, want.rows.size());
        for (uint32_t n = 0u; n < is.count; ++n) {
            SCOPED_TRACE(want.rows[n].name);
            EXPECT_EQ(is.rows[n].name, want.rows[n].name);
            EXPECT_EQ(is.rows[n].setting, want.rows[n].setting);
            EXPECT_EQ(is.rows[n].values == nullptr, want.rows[n].values.empty());
            for (uint32_t v = 0u; v < want.rows[n].values.size(); ++v)
                EXPECT_EQ(is.rows[n].values[v], want.rows[n].values[v]);
        }
    }
}

TEST_F(VideoRows, AListHasAWordForEachValueOfItsSetting)
{
    for (const MenuRows &page : menu_pages())
        for (const MenuRow &row : page.rows)
            if (!row.values.empty()) {
                EXPECT_EQ(video_setting_most(setting_of(row)), row.values.size()) << row.name;
            }
}

/* More would run into the field MENU, because lists and pages do not scroll */
TEST_F(VideoRows, NoPageAndNoListIsLongerThanTheScreen)
{
    uint32_t plain = 0u;
    for (const video_page_rows &page : video_pages) {
        EXPECT_LE(page.count, VIDEO_ROWS_MOST);
        for (uint32_t n = 0u; n < page.count; ++n) {
            plain += page.rows[n].setting >= VIDEO_OPENS;
            if (page.rows[n].setting < VIDEO_OPENS) {
                EXPECT_LE(video_setting_most(page.rows[n].setting), VIDEO_ROWS_MOST);
            }
        }
    }
    EXPECT_LE(plain, VIDEO_PLAIN_ROWS); /* so many have room in the memory of the descriptions */
}

TEST_F(VideoRows, EachSettingHasOneRowAtMostAndEachPageOneWayToIt)
{
    std::map<uint32_t, uint32_t> seen;
    for (const video_page_rows &page : video_pages)
        for (uint32_t n = 0u; n < page.count; ++n)
            EXPECT_EQ(++seen[page.rows[n].setting], 1u) << page.rows[n].name;
    for (uint32_t page : {VIDEO_PAGE_WAVEFORM, VIDEO_PAGE_VECTOR, VIDEO_PAGE_TRACE})
        EXPECT_EQ(seen.count(VIDEO_OPENS + page), 1u) << page;
}

TEST_F(VideoRows, AtTheStartOnlyTheLevelIsGrey)
{
    for (uint32_t setting = 0u; setting < VIDEO_SET_FALSE_COLOR; ++setting) /* those behind it: test_false_color_page.cpp and test_marker_pages.cpp */
        if (setting != VIDEO_SET_COLOUR_KEY) {
            EXPECT_EQ(grey(setting), setting == VIDEO_SET_WAVEFORM_LEVEL ? "Set Gain to 2x or 4x to use this function." : "") << setting;
        }
}

/* Heat or a fault does not make the switches grey: Off is the way out of it */
TEST_F(VideoRows, TheSwitchesOfTheDiagramBelongToMovies)
{
    for (uint32_t hindered : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0xFFFFFFFFu}) {
        scopes_state.hindered = hindered;
        const std::string why = hindered == SCOPES_PHOTOS ? "Not available in photo mode." : "";
        EXPECT_EQ(grey(VIDEO_SET_SCOPE_REAR), why) << hindered;
        EXPECT_EQ(grey(VIDEO_SET_SCOPE_FINDER), why) << hindered;
        EXPECT_EQ(grey(VIDEO_SET_SCOPE_KIND), "") << hindered;
    }
}

TEST_F(VideoRows, TheLevelWaitsForAGain)
{
    for (const auto &[gain, why] : {std::pair<uint32_t, const char *>{1u, ""}, {2u, ""}, {0u, "Set Gain to 2x or 4x to use this function."}}) {
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, gain);
        EXPECT_EQ(grey(VIDEO_SET_WAVEFORM_LEVEL), why) << gain;
    }
}

TEST_F(VideoRows, TheLineOfThePictureWaitsForItsType)
{
    for (uint32_t type = VIDEO_TYPE_YPBPR + 1u; type--;) {
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, type);
        EXPECT_EQ(grey(VIDEO_NUMBER), type == VIDEO_TYPE_ONE_LINE ? "" : "Set Type to Select Line to use this function.") << type;
    }
}

TEST_F(VideoRows, ADiagramAsLargeAsThePictureHasNoSide)
{
    using Pair = std::pair<uint32_t, uint32_t>;
    const Pair waveform{VIDEO_SET_WAVEFORM_SIZE, VIDEO_SET_WAVEFORM_SIDE}, vector{VIDEO_SET_VECTOR_SIZE, VIDEO_SET_VECTOR_SIDE};
    for (const auto &[own, other] : {std::pair<Pair, Pair>{waveform, vector}, {vector, waveform}})
        for (uint32_t size : {1u, 2u, 0u}) {
            video_setting_choose(own.first, size);
            EXPECT_EQ(grey(own.second), size == VIDEO_FULLSCREEN ? "Set Size to Normal or 2x to use this function." : "") << size;
            EXPECT_EQ(grey(other.second), "") << size;
        }
}

TEST_F(VideoRows, TheLinesOfTheZebraBelongToTheWaveform)
{
    for (uint32_t kind : {VIDEO_KIND_VECTOR, 0u}) {
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        EXPECT_EQ(grey(VIDEO_SET_WAVEFORM_LINES), kind ? "Set WFM Function to Waveform Monitor to use this function." : "") << kind;
    }
}

/* The display would have to enlarge its cells eight times. The waveform has no such limit */
TEST_F(VideoRows, TheVectorscopeWithTheHighestGainHasOneSize)
{
    for (uint32_t gain : {1u, VIDEO_GAIN_FOUR, 0u}) {
        video_setting_choose(VIDEO_SET_VECTOR_GAIN, gain);
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, gain);
        EXPECT_EQ(grey(VIDEO_SET_VECTOR_SIZE), gain == VIDEO_GAIN_FOUR ? "Set Gain to 1x or 2x to use this function." : "") << gain;
        EXPECT_EQ(grey(VIDEO_SET_WAVEFORM_SIZE), "") << gain;
    }
}

} // namespace
