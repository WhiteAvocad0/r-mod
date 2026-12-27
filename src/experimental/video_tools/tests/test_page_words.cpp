/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Do all names and values on the pages of the menu fit into their places (video_rows.c, video_page_form.c)?
 *
 * Canon's code draws the words in the camera, so their widths are estimated here: the widths of the letters of a common font without serifs, and one
 * width that was measured on the camera. On the pages the letters are one step smaller than usual, 34 points instead of 40.
 * Real: video_page_form.c with the columns, video_rows.c with the words, video_settings.c, video_line.c. Limits: the longest name and the longest value of
 * each page, in columns that end where the next one begins. */
#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <string>

extern "C" {
#include "live_dialog.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
extern const struct live_dialog_api live_dialog_api = {};
}

namespace {

/* In thousandths of the size of the font, from the space on */
const int letters[] = {
    278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
    1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
    333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500,
};
double thousandths(const std::string &words)
{
    double sum = 0;
    for (const char letter : words) {
        EXPECT_TRUE(letter >= ' ' && letter <= 'z') << words;
        sum += letters[letter - ' '];
    }
    return sum;
}
/* On the camera these words are 363 wide in the usual size */
double usual(const std::string &words) { return thousandths(words) * 363. / thousandths("Linked to OSD Opacity"); }
double smaller(const std::string &words) { return usual(words) * 34. / 40.; }

constexpr double LETTER = 17.;     /* one more letter, as wide as an n */
constexpr double ROW_SPACE = 60.;  /* left and right of a name in a row of Canon's, at most: of the first tab, 332 wide, only the last letter was cut */
constexpr double RIGHT_EDGE = 720. - 38.; /* the values end here */
constexpr double TITLE_LINE = 620.;
const std::string first_name = "Assistance Functions";

TEST(PageWords, TheMeasureExplainsWhatWasSeen)
{
    EXPECT_GT(ROW_SPACE + smaller(first_name), 332.) << "the first tab was too narrow";
    EXPECT_LT(ROW_SPACE + smaller("Extended Settings"), 332.) << "the second one was not";
}

TEST(PageWords, BothNamesFitTheirTabsWithRoomForALetter)
{
    const std::string names[VIDEO_TABS] = {first_name, video_pages[VIDEO_PAGE_EXTENDED].title};
    for (uint32_t n = 0u; n < VIDEO_TABS; ++n) {
        const struct video_page_tab tab = video_page_tab(n);
        EXPECT_LE(VIDEO_TAB_SPACE + smaller(names[n]) + LETTER, tab.width) << names[n];
        EXPECT_LE(VIDEO_TAB_SPACE + usual(names[n]), tab.width) << names[n] << ", if Canon did not take the smaller letters";
        EXPECT_LE(ROW_SPACE + smaller(names[n]), tab.width) << names[n] << ", if Canon did not take the space at its sides";
    }
}

TEST(PageWords, TheTabsStandSideBySideInTheTitleLine)
{
    const struct video_page_tab one = video_page_tab(0u), two = video_page_tab(1u);
    EXPECT_EQ(one.left, 26u);
    EXPECT_EQ(two.left, one.left + one.width + 4u);
    EXPECT_EQ(two.left + two.width, 694u);
}

TEST(PageWords, EachTitleNameAndValueFits)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const struct video_page_columns columns = video_page_columns(page);
        EXPECT_LE(usual(video_pages[page].title) + LETTER, TITLE_LINE) << video_pages[page].title;
        for (uint32_t n = 0u; n < video_pages[page].count; ++n) {
            const struct video_row &row = video_pages[page].rows[n];
            /* The rows that open a page have no value, so their names could go on */
            EXPECT_LE(ROW_SPACE + smaller(row.name) + (row.values ? LETTER : 0.), columns.value) << row.name;
            const uint32_t setting = row.setting < VIDEO_OPENS ? row.setting : video_row_shows(row.setting);
            EXPECT_EQ(row.values != nullptr, setting != VIDEO_NOTHING) << row.name;
            for (uint32_t value = 0u; row.values && value < video_setting_most(setting); ++value) {
                EXPECT_LE(columns.value + smaller(row.values[value]) + LETTER, RIGHT_EDGE) << row.name << ": " << row.values[value];
                EXPECT_LE(smaller(row.values[value]) + LETTER, columns.list_width) << row.name << ", open: " << row.values[value];
            }
        }
    }
}

/* On the page of a long list its values are the names of the rows, with a word beside the one in use */
TEST(PageWords, TheValuesOfALongListFitItsPage)
{
    uint32_t lists = 0u;
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page)
        for (uint32_t n = 0u; n < video_pages[page].count; ++n) {
            const struct video_row &row = video_pages[page].rows[n];
            if (row.setting < VIDEO_OPENS) {
                EXPECT_LE(video_setting_most(row.setting), 8u) << row.name << ": the lists of this camera do not scroll";
            }
            if (VIDEO_KIND(row.setting) != VIDEO_LONG)
                continue;
            ++lists;
            EXPECT_LE(usual(row.name) + LETTER, TITLE_LINE);
            EXPECT_GT(video_setting_most(row.setting - VIDEO_LONG), static_cast<uint32_t>(VIDEO_CHOICES));
            for (uint32_t value = 0u; value < video_setting_most(row.setting - VIDEO_LONG); ++value)
                EXPECT_LE(ROW_SPACE + smaller(row.values[value]) + LETTER, video_page_columns(VIDEO_PAGE_CHOICES).value) << row.values[value];
        }
    EXPECT_EQ(lists, 5u);
    EXPECT_LE(video_page_columns(VIDEO_PAGE_CHOICES).value + smaller("Selected") + LETTER, RIGHT_EDGE);
}

/* An open list ends above Canon's field "MENU", and so does each page */
TEST(PageWords, NoRowAndNoListReachesTheFieldMenu)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        uint32_t most = video_pages[page].count;
        for (uint32_t n = 0u; n < video_pages[page].count; ++n)
            if (video_pages[page].rows[n].setting < VIDEO_OPENS)
                most = std::max(most, video_setting_most(video_pages[page].rows[n].setting));
        EXPECT_LE(92u + most * video_row_height(page), 401u) << page;
    }
}

} // namespace
