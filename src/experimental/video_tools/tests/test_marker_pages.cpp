// SPDX-License-Identifier: GPL-2.0-or-later
// The pages of the framing lines in the menu, as the user goes through them (video_page.c, video_rows.c): lists, the page for a long list, the pages that all
// three user markers share, and the sentence of a grey row.
// Real: video_page.c, video_rows.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: Canon's menu, the table of dialogs and the descriptions of the pages (support/menu_screen.h).
// Limits: long lists with six values on a page, the last page of such a list, a page that Canon does not make, rows that are grey and the setting that ends
// it.
#include "support/menu_screen.h"

extern "C" {
#include "markers.h"
}

namespace {

using ::testing::ElementsAre;
using Names = std::vector<std::string>;

class MarkerPages : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        video_marker_state = {};
        ASSERT_EQ(video_page_host_open(), 0u);
        menu.top().event(0x825, 0, 0); // the main dial: the second tab
    }
    void go(std::initializer_list<const char *> rows)
    {
        for (const char *row : rows)
            menu.press(row);
    }
    static uint32_t chosen(uint32_t setting) { return video_setting_chosen(setting); }
    MenuScreen menu;
};

TEST_F(MarkerPages, open_one_above_the_other)
{
    go({"Markers"});
    EXPECT_EQ(menu.top().title, "Markers");
    EXPECT_THAT(menu.names(), ElementsAre("Show on", "Center Marker", "Horizontal Marker", "Vertical Marker", "Grid Marker", "Frames and Masks", "User Markers"));
    EXPECT_EQ(menu.value("Show on"), "LCD+VF");
    go({"Frames and Masks"});
    EXPECT_THAT(menu.names(), ElementsAre("Aspect Marker", "Marker Aspect Ratio", "Custom Ratio W", "Custom Ratio H", "Safe Area Marker", "Safe Area Basis",
                                          "Marker Safe Area %"));
    EXPECT_EQ(menu.value("Marker Aspect Ratio"), "2.39:1");
    EXPECT_EQ(menu.value("Marker Safe Area %"), "95% of Side");
    menu.back();
    go({"User Markers", "User Marker 3"});
    EXPECT_EQ(menu.top().title, "User Marker 3");
    EXPECT_THAT(menu.names(), ElementsAre("Color", "Size", "Position", "Reference Area", "Aspect Ratio", "Custom Ratio W", "Custom Ratio H"));
    EXPECT_EQ(menu.pages.size(), 4u);
}

TEST_F(MarkerPages, a_color_is_seen_on_the_page_before_too)
{
    go({"Markers", "Center Marker"});
    EXPECT_TRUE(menu.grey("Type"));
    menu.pick("Color", "Green");
    EXPECT_FALSE(menu.grey("Type"));
    menu.pick("Type", "Dot 2");
    menu.back();
    EXPECT_EQ(menu.value("Center Marker"), "Green");
    menu.pick("Horizontal Marker", "White");
    menu.pick("Show on", "VF");
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_CENTER), static_cast<uint32_t>(MARKERS_GREEN));
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_CENTER_TYPE), static_cast<uint32_t>(MARKERS_DOT_2));
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_HORIZONTAL), static_cast<uint32_t>(MARKERS_WHITE));
    EXPECT_EQ(chosen(VIDEO_SET_MARKERS), static_cast<uint32_t>(MARKERS_FINDER));
}

// ---- a long list ----

TEST_F(MarkerPages, a_long_list_opens_where_its_value_stands_and_goes_round)
{
    go({"Markers", "Frames and Masks", "Marker Aspect Ratio"});
    EXPECT_EQ(menu.top().title, "Marker Aspect Ratio");
    EXPECT_THAT(menu.names(), ElementsAre("1.75:1", "1.85:1", "1.90:1", "2.35:1", "2.39:1", "9:16", "More values"));
    EXPECT_EQ(menu.value("2.39:1"), "Selected");
    EXPECT_EQ(menu.value("9:16"), "");
    go({"More values"});
    EXPECT_THAT(menu.names(), ElementsAre("2.39:1", "9:16", "4:5", "2:1", "1:1", "Custom", "More values")) << "the last six";
    EXPECT_EQ(menu.value("2.39:1"), "Selected");
    go({"More values"});
    EXPECT_THAT(menu.names(), ElementsAre("4:3", "13:9", "14:9", "16:9", "1.375:1", "1.66:1", "More values"));
    go({"More values"});
    EXPECT_EQ(menu.names().front(), "1.75:1");
    EXPECT_EQ(menu.top().draws, 3u);
}

TEST_F(MarkerPages, a_value_of_a_long_list_is_taken_and_its_page_goes)
{
    menu.steps.clear();
    go({"Markers", "Frames and Masks", "Aspect Marker", "More values", "Mask 50%"});
    EXPECT_EQ(menu.top().title, "Frames and Masks");
    EXPECT_THAT(menu.steps, ElementsAre("lock", "hold", "remove", "unlock", "resume"));
    menu.top().event(0x800, 0, 0); // Canon says that it is on top again
    EXPECT_EQ(menu.value("Aspect Marker"), "Mask 50%");
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_ASPECT), static_cast<uint32_t>(MARKERS_MASK_50));
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_SAFE), static_cast<uint32_t>(MARKERS_OFF));
    go({"Aspect Marker"});
    EXPECT_EQ(menu.value("Mask 50%"), "Selected");
    go({"Mask 50%"}); // the same once more
    EXPECT_EQ(menu.top().title, "Frames and Masks");
}

TEST_F(MarkerPages, menu_leaves_a_long_list_without_a_change)
{
    go({"Markers", "Frames and Masks", "Safe Area Marker", "More values"});
    menu.back();
    EXPECT_EQ(menu.value("Safe Area Marker"), "Off");
    EXPECT_EQ(video_settings_state.count, 0u);
}

TEST_F(MarkerPages, that_canon_does_not_make_leave_the_one_before)
{
    go({"Markers", "Frames and Masks"});
    menu.refuses = true;
    go({"Aspect Marker"});
    EXPECT_EQ(menu.top().title, "Frames and Masks");
    menu.refuses = false;
    go({"Aspect Marker", "Red"});
    EXPECT_EQ(chosen(VIDEO_SET_MARKER_ASPECT), static_cast<uint32_t>(MARKERS_RED));
}

// ---- user markers ----

TEST_F(MarkerPages, each_user_marker_has_its_own_choices)
{
    go({"Markers", "User Markers"});
    const char *const colours[] = {"Yellow", "Blue", "Red"};
    for (uint32_t user = 0; user < 3; ++user) {
        go({("User Marker " + std::to_string(user + 1)).c_str()});
        EXPECT_EQ(menu.value("Color"), "Off");
        menu.pick("Color", colours[user]);
        go({"Size"});
        menu.pick("Size Method", "Ref. Area & Ratio");
        menu.back();
        go({"Aspect Ratio", "More values", "Custom"});
        menu.top().event(0x800, 0, 0);
        go({"Custom Ratio H"});
        EXPECT_EQ(menu.typed.back(), std::make_pair(uint32_t{VIDEO_MARKER_USER_HIGH} + user * VIDEO_MARKER_OF_USER, std::string("Custom Ratio H")));
        menu.back();
    }
    for (uint32_t user = 0; user < 3; ++user) {
        EXPECT_EQ(menu.value("User Marker " + std::to_string(user + 1)), colours[user]);
        EXPECT_EQ(chosen(VIDEO_SET_USER_RATIO + user * VIDEO_SET_OF_USER), static_cast<uint32_t>(MARKERS_CUSTOM));
    }
}

TEST_F(MarkerPages, a_user_marker_counts_only_from_one_before_it)
{
    const Names areas = {"Whole Picture", "User Marker 1", "User Marker 2"};
    const Names places = {"Center Coordinates", "Upper-left Coordinates", "Center on Marker 1", "Center on Marker 2"};
    go({"Markers", "User Markers"});
    for (uint32_t user = 0; user < 3; ++user) {
        go({("User Marker " + std::to_string(user + 1)).c_str()});
        EXPECT_EQ(menu.list("Reference Area"), Names(areas.begin(), areas.begin() + user + 1));
        go({"Position"});
        EXPECT_EQ(menu.list("Position Method"), Names(places.begin(), places.begin() + user + 2));
        menu.back();
        menu.back();
    }
}

/* Canon reads behind its list when the value in use is not one of it, and this list has one value only. Whatever a file says, 0 is in use. */
TEST_F(MarkerPages, the_first_user_marker_always_takes_the_whole_picture)
{
    video_setting_choose(VIDEO_SET_USER_AREA, 1);
    EXPECT_EQ(video_settings_state.menu[VIDEO_SET_USER_AREA], 0u) << "the menu cannot choose another either";
    go({"Markers", "User Markers"});
    for (uint32_t byte = 0; byte < 256; ++byte) { // 0: a file from before the framing lines had rows
        SCOPED_TRACE(byte);
        std::vector<uint32_t> words(VIDEO_SETTINGS_WORDS);
        const auto put = [&](uint32_t setting, uint32_t value) {
            words[VIDEO_WORD_ROWS + (setting - VIDEO_SETTINGS_FIRST) / 4] |= value << 8 * ((setting - VIDEO_SETTINGS_FIRST) % 4);
        };
        words[0] = VIDEO_SETTINGS;
        put(VIDEO_SET_USER_SIZE, 1 + MARKERS_AREA_RATIO); // else the row is grey
        put(VIDEO_SET_USER_AREA, byte);
        video_settings_from_file(words.data());
        video_settings_use();
        EXPECT_EQ(chosen(VIDEO_SET_USER_AREA), 0u);
        EXPECT_EQ(video_setting_used(VIDEO_SET_USER_AREA), 0u);
        go({"User Marker 1"});
        EXPECT_FALSE(menu.grey("Reference Area"));
        EXPECT_EQ(menu.top().values[menu.item("Reference Area")], 0u);
        EXPECT_EQ(menu.list("Reference Area"), Names{"Whole Picture"});
        menu.back();
    }
}

TEST_F(MarkerPages, a_place_shows_the_numbers_of_its_method)
{
    video_marker_choose(VIDEO_MARKER_X + VIDEO_MARKER_OF_USER, -120);
    video_marker_choose(VIDEO_MARKER_LEFT + VIDEO_MARKER_OF_USER, 640);
    go({"Markers", "User Markers", "User Marker 2", "Position"});
    EXPECT_EQ(menu.value("Horizontal"), "-120");
    go({"Horizontal", "Vertical"});
    menu.pick("Position Method", "Upper-left Coordinates");
    EXPECT_EQ(menu.value("Horizontal"), "640");
    go({"Horizontal", "Vertical"});
    menu.pick("Position Method", "Center on Marker 1");
    EXPECT_EQ(menu.value("Horizontal"), "---");
    EXPECT_TRUE(menu.grey("Horizontal") && menu.grey("Vertical"));
    std::vector<uint32_t> numbers;
    for (const auto &[number, title] : menu.typed)
        numbers.push_back(number - VIDEO_MARKER_OF_USER);
    EXPECT_THAT(numbers, ElementsAre(VIDEO_MARKER_X, VIDEO_MARKER_Y, VIDEO_MARKER_LEFT, VIDEO_MARKER_TOP));
}

TEST_F(MarkerPages, a_ratio_has_its_point)
{
    video_marker_choose(VIDEO_MARKER_WIDE, 276);
    go({"Markers", "Frames and Masks", "Marker Aspect Ratio", "More values", "Custom"});
    menu.top().event(0x800, 0, 0);
    EXPECT_EQ(menu.value("Custom Ratio W"), "2.76");
    EXPECT_EQ(menu.value("Custom Ratio H"), "1.00");
}

// ---- grey rows ----

/* The sentence of each grey row names a row and a value that wakes it. Here it is done, and the row has an effect */
TEST_F(MarkerPages, a_grey_row_says_what_wakes_it)
{
    const struct { std::initializer_list<const char *> way; const char *row, *page, *wakes, *value; } rows[] = {
        {{"Markers", "Center Marker"}, "Type", "", "Color", "Yellow"},
        {{"Markers", "Frames and Masks"}, "Custom Ratio W", "", "Marker Aspect Ratio", "Custom"},
        {{"Markers", "Frames and Masks"}, "Custom Ratio H", "", "Marker Aspect Ratio", "Custom"},
        {{"Markers", "User Markers", "User Marker 2"}, "Reference Area", "Size", "Size Method", "Ref. Area & Magn."},
        {{"Markers", "User Markers", "User Marker 2"}, "Aspect Ratio", "Size", "Size Method", "Ref. Area & Ratio"},
        {{"Markers", "User Markers", "User Marker 2"}, "Custom Ratio W", "Size", "Size Method", "Ref. Area & Ratio"},
        {{"Markers", "User Markers", "User Marker 2", "Size"}, "Magnification (%)", "", "Size Method", "Ref. Area & Magn."},
    };
    for (const auto &of : rows) {
        SCOPED_TRACE(of.row);
        while (menu.pages.size() > 1)
            menu.back();
        video_settings_state = {};
        go(of.way);
        ASSERT_TRUE(menu.grey(of.row));
        menu.why.clear();
        go({of.row});
        EXPECT_EQ(menu.why.rfind(std::string("Set ") + of.wakes + " to ", 0), 0u) << menu.why;
        if (std::string(of.row) != "Reference Area") { // two values wake that one
            EXPECT_NE(menu.why.find(of.value), std::string::npos) << menu.why;
        }
        if (*of.page)
            go({of.page});
        if (std::string(of.wakes) == "Marker Aspect Ratio") {
            go({"Marker Aspect Ratio", "More values", of.value});
            menu.top().event(0x800, 0, 0);
        } else {
            menu.pick(of.wakes, of.value);
        }
        if (*of.page)
            menu.back();
        if (std::string(of.row) == "Custom Ratio W" && *of.page) { // this one needs a second step, and says so
            go({of.row});
            EXPECT_EQ(menu.why, "Set Aspect Ratio to Custom to use this function.");
            go({"Aspect Ratio", "More values", "Custom"});
            menu.top().event(0x800, 0, 0);
        }
        EXPECT_FALSE(menu.grey(of.row));
    }
}

TEST_F(MarkerPages, sizes_in_pixels_sleep_while_an_area_counts)
{
    go({"Markers", "User Markers", "User Marker 1", "Size"});
    EXPECT_FALSE(menu.grey("Width") || menu.grey("Height"));
    menu.pick("Size Method", "Ref. Area & Magn.");
    EXPECT_TRUE(menu.grey("Width") && menu.grey("Height"));
    go({"Height"});
    EXPECT_EQ(menu.why, "Set Size Method to Pixel to use this function.");
    EXPECT_TRUE(menu.typed.empty());
}
} // namespace
