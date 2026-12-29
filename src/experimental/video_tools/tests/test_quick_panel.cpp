/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The settings as a panel over the live picture (video_panel.c), as a row of the quick row. All files of both are the real ones.
 * Real: video_panel.c, video_panel_go.c, video_panel_lines.c, quick_row.c, quick_row_items.c, quick_line.c, quick_hint.c, video_rows.c, video_settings.c,
 * video_line.c, video_marker_numbers.c.
 * Mocks: fingers, keys and Canon's window system (support/quick_row_camera.h).
 * Limits: two seconds for a reason, eight seconds without a key, a tap and SET while a clip begins or ends, lines that change below a finger. */
#include "support/quick_row_camera.h"

namespace {

constexpr uint32_t SECOND = 50u, RECORDING = 3u;

class Panel : public QuickRow {
protected:
    void SetUp() override { in_a_clip(); }
    static void in_a_clip(uint32_t display = REAR)
    {
        begin(1080u);
        camera.display = display;
        canon_memory()[CANON_RECORDING_STATE] = RECORDING;
        tick(2u);
    }
    /* The last button of the open row: with the diagrams of the processor it stands in the second line */
    static void tap_menu()
    {
        const uint32_t places = quick_row_places(row()), lower = std::min(places, QUICK_LINE_PLACES);
        ASSERT_EQ(quick_row_button(row(), places - 1u), QUICK_MENU);
        if (places == lower) {
            tap(places - 1u, places);
            return;
        }
        down(field(QUICK_AT_UPPER, x_of(places - lower - 1u, places - lower), QUICK_UPPER_TOP + 20u));
        tick(3u);
        up(true);
        tick(2u);
    }
    static void open_rear()
    {
        down(field(QUICK_AT_SYMBOL, QUICK_SYMBOL_LEFT + 9u, QUICK_SYMBOL_TOP + 9u));
        up(true);
        tick(2u);
        tap_menu();
        ASSERT_EQ(row(), QUICK_PANEL);
    }
    static void open_finder()
    {
        in_a_clip(FINDER);
        camera.button = true;
        tick(2u);
        key(QUICK_KEY_LEFT);
        key(QUICK_KEY_LEFT);
        key(QUICK_KEY_SET);
        ASSERT_EQ(row(), QUICK_PANEL);
    }
    /* A finger in the panel, from its upper left corner. The hook hands on only what is inside the box, so the test does the same */
    static uint32_t point(uint32_t x, uint32_t y)
    {
        const uint32_t box = quick_touch_state.box[QUICK_AT_PANEL];
        EXPECT_NE(box, 0u);
        EXPECT_LT(x, 4u * (box >> 16 & 255u));
        EXPECT_LT(y, 4u * (box >> 24));
        return field(QUICK_AT_PANEL, 4u * (box & 255u) + x, 4u * (box >> 8 & 255u) + y);
    }
    static void press(uint32_t contact)
    {
        down(contact);
        tick();
        up(true);
        tick(2u);
    }
    static void press_line(uint32_t n) { press(point(100u, VIDEO_PANEL_PITCH * (n + 1u) + 20u)); }
    static void press_back() { press(point(20u, 20u)); }
    static void press_x() { press(point(VIDEO_PANEL_WIDTH - 20u, 20u)); }
    /* The lines below the head */
    static Buttons lines()
    {
        Buttons all = camera.buttons;
        const auto x = std::find(all.begin(), all.end(), "");
        EXPECT_NE(x, all.end()) << "the X is the last one of the head";
        return x == all.end() ? Buttons{} : Buttons(x + 1, all.end());
    }
    static bool shows(const std::string &text) { return std::find(camera.buttons.begin(), camera.buttons.end(), text) != camera.buttons.end(); }
    static void is_gone()
    {
        EXPECT_EQ(row(), QUICK_CLOSED);
        EXPECT_EQ(quick_touch_state.box[QUICK_AT_PANEL], 0u) << "fingers are Canon's again";
        EXPECT_FALSE(shows("Assistance Functions"));
    }
};

TEST_F(Panel, menu_opens_it_only_in_a_clip)
{
    open_rear();
    EXPECT_EQ(camera.menus, 0u);
    EXPECT_EQ(camera.buttons.front(), "Assistance Functions");
    EXPECT_EQ(lines(), (Buttons{"WFM: LCD On", "WFM: VF On", "WFM Opacity Level Standard (60%)", "WFM Function Waveform Monitor", "Waveform Settings"}));
    EXPECT_EQ(quick_touch_state.box[QUICK_AT_SYMBOL], 0u) << "nothing is drawn there now";
    EXPECT_EQ(quick_touch_state.box[QUICK_AT_ROW], 0u);

    begin(1080u); /* without a clip: Canon's menu */
    tick(2u);
    down(field(QUICK_AT_SYMBOL, QUICK_SYMBOL_LEFT + 9u, QUICK_SYMBOL_TOP + 9u));
    up(true);
    tick(2u);
    tap_menu();
    EXPECT_EQ(camera.menus, 1u);
    is_gone();
}

/* The focus stands on Menu when the clip begins: the button stays there, bright, and only means the panel from now on */
TEST_F(Panel, set_on_menu_works_also_when_a_clip_has_begun_meanwhile)
{
    in_a_clip(FINDER);
    canon_memory()[CANON_RECORDING_STATE] = 0u;
    camera.button = true;
    tick(2u);
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_LEFT);
    const uint32_t focus = quick_row_state.focus;
    for (const uint32_t state : {1u, 2u, RECORDING}) {
        canon_memory()[CANON_RECORDING_STATE] = state;
        tick();
        EXPECT_EQ(quick_row_state.focus, focus);
        EXPECT_EQ(quick_row_button(quick_row_state.live.drawn[1], focus), QUICK_MENU) << state;
    }
    key(QUICK_KEY_SET);
    EXPECT_EQ(row(), QUICK_PANEL);
    EXPECT_EQ(camera.menus, 0u);
}

TEST_F(Panel, a_finger_changes_a_setting_and_the_line_shows_it)
{
    open_rear();
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
    EXPECT_EQ(lines().at(1), "WFM: VF Off");
    press_line(2u); /* six values: a list */
    EXPECT_EQ(lines().at(1), "100%");
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), 1u);
    EXPECT_EQ(lines().at(2), "WFM Opacity Level 100%");
    press_line(4u);
    EXPECT_EQ(camera.buttons.at(1), "Waveform Settings");
    press_back();
    EXPECT_EQ(camera.buttons.front(), "Assistance Functions");
}

TEST_F(Panel, all_ways_out_give_keys_and_fingers_back)
{
    const std::vector<std::pair<const char *, std::function<void()>>> ways = {
        {"the X", [] { press_x(); }},
        {"the button of the row", [] { camera.button = true; tick(3u); }},
        {"eight seconds without a finger", [] { tick(395u); EXPECT_EQ(row(), QUICK_PANEL); tick(8u); }},
        {"a screen of Canon's", [] { camera.live_picture = false; tick(30u); }},
        {"photo mode", [] { scopes_state.hindered = SCOPES_PHOTOS; tick(30u); }},
        {"the other display", [] { camera.display = FINDER; tick(30u); }},
    };
    for (const auto &[name, way] : ways) {
        SCOPED_TRACE(name);
        in_a_clip();
        open_rear();
        way();
        is_gone();
        camera.display = REAR; /* what was wrong is right again: it does not come back by itself */
        camera.live_picture = true;
        scopes_state.hindered = 0u;
        tick(500u);
        is_gone();
        EXPECT_NE(quick_touch_state.box[QUICK_AT_SYMBOL], 0u);
        open_rear(); /* and opens again */
    }
}

TEST_F(Panel, while_the_live_picture_is_away_no_finger_is_ours_and_a_short_time_does_not_close_it)
{
    open_rear();
    camera.live_picture = false;
    tick(2u);
    EXPECT_EQ(quick_touch_state.box[QUICK_AT_PANEL], 0u);
    tick(20u);
    camera.live_picture = true;
    tick(2u);
    EXPECT_EQ(row(), QUICK_PANEL);
    EXPECT_NE(quick_touch_state.box[QUICK_AT_PANEL], 0u);
}

TEST_F(Panel, the_end_of_the_clip_leaves_it_until_nobody_uses_it)
{
    open_rear();
    canon_memory()[CANON_RECORDING_STATE] = 0u;
    tick(2u);
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
    tick(410u);
    is_gone();
}

TEST_F(Panel, while_a_clip_begins_or_ends_a_finger_changes_nothing)
{
    open_rear();
    for (const uint32_t state : {1u, 2u, 5u}) {
        canon_memory()[CANON_RECORDING_STATE] = state;
        press_line(1u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_ON) << state;
    }
    canon_memory()[CANON_RECORDING_STATE] = RECORDING;
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
}

TEST_F(Panel, while_a_page_of_the_menu_is_open_a_finger_changes_nothing)
{
    open_rear();
    camera.page_open = 1u;
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_ON);
    camera.page_open = 0u;
    press_line(1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
}

TEST_F(Panel, a_finger_from_before_other_lines_came_presses_none_of_them)
{
    open_rear();
    down(point(100u, VIDEO_PANEL_PITCH * 2u));
    tick();
    video_panel_state.way.page = VIDEO_PAGE_WAVEFORM; /* it changes below the finger */
    tick(3u);
    const uint32_t count = video_settings_state.count;
    up(true);
    tick(3u);
    EXPECT_EQ(video_settings_state.count, count);
}

TEST_F(Panel, another_value_in_the_same_line_leaves_the_finger_its_line)
{
    open_rear();
    down(point(100u, VIDEO_PANEL_PITCH * 2u + 20u));
    tick();
    video_setting_choose(VIDEO_SET_MARKERS, VIDEO_OFF);
    tick(3u);
    up(true);
    tick(3u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
}

TEST_F(Panel, a_grey_row_says_for_two_seconds_why)
{
    open_rear();
    press_line(4u);
    press(point(VIDEO_PANEL_WIDTH - 66u, 20u)); /* Dn: the last five of eight */
    press_line(2u);                             /* Y Position, at Gain 1x */
    EXPECT_TRUE(shows("Set Gain to 2x or 4x to use this function."));
    tick(2u * SECOND - 10u);
    EXPECT_TRUE(shows("Set Gain to 2x or 4x to use this function."));
    tick(12u);
    EXPECT_TRUE(shows("Y Position 0%"));
}

TEST_F(Panel, select_line_opens_the_row_that_moves_it)
{
    open_finder();
    for (int i = 0; i < 4; ++i)
        key(QUICK_KEY_RIGHT);
    key(QUICK_KEY_SET); /* Waveform Settings */
    for (int i = 0; i < 6; ++i)
        key(QUICK_KEY_RIGHT);
    key(QUICK_KEY_SET);
    EXPECT_EQ(row(), QUICK_LINE_NUMBER);
    key(QUICK_KEY_SET);
    EXPECT_EQ(line(), 539u);
}

TEST_F(Panel, reset_position_puts_both_diagrams_back)
{
    video_place_choose(0u, VIDEO_PLACE(200u, 200u));
    video_place_choose(1u, VIDEO_PLACE(600u, 200u));
    open_rear();
    press(point(VIDEO_PANEL_WIDTH - 60u, 20u)); /* the lower lines */
    const Buttons now = lines();
    press_line(std::find(now.begin(), now.end(), "Extended Settings") - now.begin());
    press(point(VIDEO_PANEL_WIDTH - 60u, 20u));
    const Buttons extended = lines();
    const auto reset = std::find(extended.begin(), extended.end(), "Reset Position");
    ASSERT_NE(reset, extended.end());
    press_line(reset - extended.begin());
    EXPECT_EQ(video_place(0u) | video_place(1u), 0u);
    EXPECT_FALSE(shows("Reset Position"));
}

TEST_F(Panel, it_opens_beside_the_diagram_and_stays_there)
{
    for (const uint32_t left : {0u, 1u}) {
        in_a_clip();
        video_setting_choose(VIDEO_SET_WAVEFORM_SIDE, left);
        open_rear();
        const uint32_t box = quick_touch_state.box[QUICK_AT_PANEL];
        EXPECT_EQ(4u * (box & 255u), left ? VIDEO_PANEL_RIGHT : VIDEO_PANEL_LEFT);
        EXPECT_FALSE(camera.solid);
        video_setting_choose(VIDEO_SET_WAVEFORM_SIDE, !left);
        tick(2u);
        EXPECT_EQ(quick_touch_state.box[QUICK_AT_PANEL], box);
        EXPECT_TRUE(camera.solid) << "the diagram is under it now";
    }
    in_a_clip(); /* moved by a finger into the left half */
    video_place_choose(0u, VIDEO_PLACE(200u, 200u));
    open_rear();
    EXPECT_EQ(4u * (quick_touch_state.box[QUICK_AT_PANEL] & 255u), VIDEO_PANEL_RIGHT);
    EXPECT_TRUE(camera.solid);
    in_a_clip(); /* no diagram */
    video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, VIDEO_FULLSCREEN);
    open_rear();
    EXPECT_FALSE(camera.solid);
}

TEST_F(Panel, the_vectorscope_counts_when_it_is_the_one)
{
    for (uint32_t kind = 0u; kind < VIDEO_KINDS; ++kind) {
        SCOPED_TRACE(kind);
        const bool vector = kind == 1u || kind == 3u; /* Vectorscope and CIE Diagram, in the order of the menu: Waveform Monitor, Vectorscope, Histogram, CIE Diagram */
        in_a_clip();
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        video_setting_choose(VIDEO_SET_VECTOR_SIDE, 1u);
        tick(2u);
        open_rear();
        EXPECT_EQ(4u * (quick_touch_state.box[QUICK_AT_PANEL] & 255u), vector ? VIDEO_PANEL_RIGHT : VIDEO_PANEL_LEFT);
        video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
        tick(2u);
        EXPECT_EQ(camera.solid, vector != 0u);
    }
}

/* While a clip runs the settings file is not read, so that can happen when the clip has ended below the open panel */
TEST_F(Panel, it_shows_what_the_settings_file_says_when_that_is_read_below_it)
{
    volatile uint32_t words[VIDEO_SETTINGS_WORDS];
    uint32_t file[VIDEO_SETTINGS_WORDS];
    video_setting_choose(VIDEO_SET_SCOPE_OPACITY, 1u);
    video_setting_choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
    video_settings_to_file(words);
    std::copy(words, words + VIDEO_SETTINGS_WORDS, file);
    in_a_clip();
    open_rear();
    const uint32_t chosen = video_settings_state.count;
    EXPECT_EQ(lines().at(2), "WFM Opacity Level Standard (60%)");
    video_settings_from_file(file);
    tick(2u);
    EXPECT_EQ(lines().at(2), "WFM Opacity Level 100%");
    EXPECT_EQ(lines().at(0), "WFM: LCD On");
    video_settings_from_choice(0u, SCOPES_WAVEFORM); /* of an image without the pages: it has changed only the diagram, to none */
    tick(2u);
    EXPECT_EQ(lines().at(0), "WFM: LCD Off");
    EXPECT_EQ(video_settings_state.count, chosen) << "the user has chosen nothing, so nothing is written";
}

TEST_F(Panel, in_the_viewfinder_keys_choose_and_no_finger_is_ours)
{
    open_finder();
    EXPECT_TRUE(camera.solid);
    EXPECT_EQ(quick_touch_state.box[QUICK_AT_PANEL], 0u);
    key(QUICK_KEY_RIGHT);
    key(QUICK_KEY_SET);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_LEFT); /* the head: on the first page the X */
    key(QUICK_KEY_SET);
    is_gone();
}

/* The hook keeps the release from Canon (quick_keys.c), so the panel need not wait for it */
TEST_F(Panel, it_closes_at_once_also_with_a_key_that_is_held)
{
    open_finder();
    camera.set_held = 1u;
    camera.button = true;
    camera.keys.push_back(QUICK_KEY_SET); /* it chooses nothing any more */
    tick();
    is_gone();
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_REAR), VIDEO_ON);

    open_finder(); /* with a screen of Canon's over it: half a second */
    camera.set_held = 1u;
    camera.live_picture = false;
    tick(24u);
    EXPECT_EQ(row(), QUICK_PANEL);
    tick();
    is_gone();
    EXPECT_EQ(quick_row_state.live.dialog, 0u);
}

TEST_F(Panel, set_that_went_down_in_the_clip_chooses_nothing_while_the_clip_ends)
{
    open_finder();
    key(QUICK_KEY_RIGHT);
    canon_memory()[CANON_RECORDING_STATE] = 5u;
    key(QUICK_KEY_SET);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_ON);
    canon_memory()[CANON_RECORDING_STATE] = 0u;
    key(QUICK_KEY_SET);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_FINDER), VIDEO_OFF);
}

TEST_F(Panel, eight_seconds_without_a_key)
{
    open_finder();
    tick(390u);
    key(QUICK_KEY_RIGHT);
    tick(390u);
    EXPECT_EQ(row(), QUICK_PANEL);
    tick(12u);
    is_gone();
}
} // namespace
