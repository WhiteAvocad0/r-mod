// SPDX-License-Identifier: GPL-2.0-or-later
// Six pages of the menu one above the other, the last one that for a number (video_page.c, video_number_page.c): Canon refuses one at any depth, takes them
// away in any order or without a word, and the entry opens anew. Each time the page below still works, or all is as before the menu.
// Real: video_page.c, video_number_page.c, video_rows.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: Canon's menu, the table of dialogs and the descriptions of the pages (support/menu_screen.h).
// Limits: each depth from the first page to the sixth, and pages that go from either end or without a word.
#define MENU_SCREEN_WITH_NUMBER_PAGE
#include "support/menu_screen.h"

extern "C" {
#include "video_number_canon.h"

const struct video_number_api video_number_api = [] {
    struct video_number_api api = {};
    api.finger = [](uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *) { return 0u; };
    api.arrow = [](uint32_t, uint32_t, uint32_t *) { return 0u; };
    api.frames = [](uint32_t page, uint32_t (*)[4], uint32_t) { MENU.see(page); };
    api.focus = [](uint32_t page, uint32_t) { MENU.see(page); };
    api.touch_is_on = [] { return 1u; };
    api.only_touch = [](uint32_t dialog, const struct video_number_pair *, uint32_t) { MENU.see(dialog); };
    api.look = [](uint32_t dialog, uint32_t, uint32_t) { MENU.see(dialog); };
    api.move = [](uint32_t dialog, uint32_t, uint32_t, uint32_t) { MENU.see(dialog); };
    return api;
}();
}

namespace {

constexpr uint32_t kOnTop = 0x800, kUp = 0x80E, kNextTab = 0x820; // Canon's events
constexpr uint32_t kUsed = 101, kGoesOn = 102, kNotOurs = 100;    // and our answers
constexpr uint32_t kCanonsColours = 0x44;
const char *const kWay[] = {"Markers", "User Markers", "User Marker 2", "Size", "Width"}; // the rows from the second tab to the sixth page
constexpr size_t kPages = 6;
constexpr uint32_t kWidth = VIDEO_MARKER_WIDTH + VIDEO_MARKER_OF_USER; // of user marker 2

class PageLife : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        video_marker_state = {};
        open();
    }
    void open() // the entry of the menu, then the second tab
    {
        canon_memory()[CANON_MENU_COLOURS] = kCanonsColours;
        ASSERT_EQ(video_page_host_open(), 0u);
        ASSERT_EQ(menu.top().event(kNextTab, 0, 0), kUsed);
        ASSERT_EQ(menu.pages.size(), 1u);
    }
    void go_all_the_way()
    {
        for (const char *row : kWay)
            menu.press(row);
        ASSERT_EQ(menu.pages.size(), kPages);
        ASSERT_EQ(counted(), kPages);
    }
    static size_t counted() // the pages that we take for open
    {
        return std::count_if(std::begin(video_page_state.page), std::end(video_page_state.page), [](uint32_t page) { return page != 0; });
    }
    void all_as_before_the_menu() const
    {
        EXPECT_EQ(counted(), 0u);
        EXPECT_TRUE(menu.pages.empty());
        EXPECT_EQ(video_page_state.list_open, 0u);
        EXPECT_EQ(video_page_state.colour_ours, 0u);
        EXPECT_EQ(canon_memory()[CANON_MENU_COLOURS], kCanonsColours);
        EXPECT_EQ(video_page_busy(), 0u);
    }
    MenuScreen menu;
};

TEST_F(PageLife, a_page_that_canon_refuses_leaves_the_one_below_at_each_depth)
{
    size_t depth = 1;
    for (const char *row : kWay) {
        SCOPED_TRACE(row);
        for (const uint32_t answer : {0u, 0x25u, 0x7000u}) { // none, an odd one, and a number without a dialog
            menu.refuses = true;
            menu.refusal = answer;
            const std::string title = menu.top().title;
            menu.press(row);
            EXPECT_EQ(menu.pages.size(), depth);
            EXPECT_EQ(counted(), depth);
            EXPECT_EQ(menu.top().title, title);
            EXPECT_EQ(menu.top().event(kOnTop, 0, 0), kGoesOn) << "the page below still works";
            menu.refuses = false;
        }
        menu.press(row);
        ++depth;
        ASSERT_EQ(menu.pages.size(), depth);
        EXPECT_EQ(counted(), depth);
    }
    EXPECT_EQ(depth, kPages);
}

TEST_F(PageLife, the_sixth_page_changes_its_own_number_with_ok_only)
{
    go_all_the_way();
    EXPECT_EQ(menu.top().event(kUp, 0, 0), kUsed);
    EXPECT_EQ(menu.top().event(NUMBER_CANCEL, 0, 0), kUsed);
    EXPECT_EQ(menu.pages.size(), kPages - 1);
    EXPECT_EQ(video_marker_chosen(kWidth), 100);
    menu.press("Width");
    EXPECT_EQ(menu.top().event(kUp, 0, 0), kUsed);
    EXPECT_EQ(menu.top().event(kOnTop, 0, 0), kNotOurs) << "a dialog of the camera was above it";
    EXPECT_EQ(menu.top().event(NUMBER_OK, 0, 0), kUsed);
    menu.top().event(kOnTop, 0, 0);
    EXPECT_EQ(menu.value("Width"), "1100");
    EXPECT_EQ(video_marker_chosen(VIDEO_MARKER_WIDTH), 100) << "that of user marker 1";
    while (!menu.pages.empty())
        menu.back();
    all_as_before_the_menu();
}

TEST_F(PageLife, canon_takes_all_pages_away_from_either_end)
{
    for (const bool upper_first : {true, false}) {
        SCOPED_TRACE(upper_first ? "the uppermost first" : "the lowest first");
        go_all_the_way();
        auto pages = menu.pages;
        if (upper_first)
            std::reverse(pages.begin(), pages.end());
        for (const auto &page : pages) {
            menu.pages.erase(std::find_if(menu.pages.begin(), menu.pages.end(), [&](const auto &other) { return other.id == page.id; }));
            page.end();
        }
        all_as_before_the_menu();
        for (const auto &page : pages)
            EXPECT_EQ(page.event(VIDEO_FIRST_ITEM, 0, 0), kNotOurs) << "an event that comes late";
        all_as_before_the_menu();
        open();
    }
}

TEST_F(PageLife, the_menu_goes_while_a_list_is_open)
{
    menu.press("Markers");
    menu.top().opens();
    const auto closes = menu.top().closes;
    while (!menu.pages.empty())
        menu.gone();
    all_as_before_the_menu();
    closes(1); // late
    all_as_before_the_menu();
}

TEST_F(PageLife, the_page_of_a_long_list_stays_as_it_is_below_a_dialog_of_the_camera)
{
    for (const char *row : {"Markers", "Frames and Masks", "Marker Aspect Ratio", "More values"})
        menu.press(row);
    const auto names = menu.names();
    EXPECT_EQ(menu.top().event(kOnTop, 0, 0), kGoesOn);
    EXPECT_EQ(menu.names(), names);
    while (!menu.pages.empty())
        menu.gone();
    all_as_before_the_menu();
}

TEST_F(PageLife, the_entry_opens_anew_over_six_pages)
{
    go_all_the_way();
    menu.steps.clear();
    ASSERT_EQ(video_page_host_open(), 0u);
    EXPECT_EQ(menu.pages.size(), 1u);
    EXPECT_EQ(counted(), 1u);
    EXPECT_EQ(std::count(menu.steps.begin(), menu.steps.end(), "remove"), static_cast<long>(kPages));
    menu.back();
    all_as_before_the_menu();
}

TEST_F(PageLife, the_entry_opens_anew_after_six_pages_went_without_a_word)
{
    go_all_the_way();
    menu.pages.clear();
    open();
    EXPECT_EQ(counted(), 1u);
    menu.back();
    EXPECT_EQ(counted(), 0u);
}
} // namespace
