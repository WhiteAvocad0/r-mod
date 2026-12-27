/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The buttons of the processor's diagrams (counted.h) in the quick row, with the real files for the row, its buttons and the settings: where they stand on
 * each display, what a press does, and which button is bright. Canon's window system is a fake that takes each picture of the row at once.
 * Real: quick_row.c, quick_row_items.c, quick_line.c, quick_hint.c, the panel, video_settings.c, video_rows.c, video_line.c, video_marker_numbers.c.
 * Mocks: fingers, keys and Canon's window system.
 * Limits: both displays, the fullest row, a press while a page of the menu is open. */
#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

extern "C" {
#include "live_dialog.h"
#include "quick_row.h"
#include "scopes.h"
#include "video_line.h"
#include "video_menu.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_settings.h"
}

namespace {

using Words = std::vector<std::string>;
struct Button {
    uint32_t x, y, look;
    bool marked;
};
struct World {
    uint32_t display, contact, number, busy;
    bool held; /* the depth-of-field button, for a second */
    int again; /* how often the CIE diagram was to be measured again */
    std::vector<uint32_t> keys;
    std::vector<live_dialog_item> items;
} world;

uint32_t read_word(uint32_t address)
{
    return address == CANON_GUI_DISPLAY ? world.display : 0u;
}

} // namespace

extern "C" {
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
struct quick_touch_state quick_touch_state;
extern const struct quick_row_api quick_row_api = {read_word, [] { return 1u; }, [](uint32_t, uint32_t, uint32_t) {}, [](uint32_t, uint32_t, uint32_t, uint32_t) {}, [](const uint32_t *) {}};

uint32_t live_dialog_picture(uint32_t display) { return display == world.display; }
uint32_t scopes_clean_page(void) { return 0u; }
uint32_t video_movie_lines(void) { return 1080u; }
void counted_measure_again(void) { ++world.again; }
uint32_t video_page_busy(void) { return world.busy; }
uint32_t live_dialog_write(uint32_t, const struct live_dialog_item *item, uint32_t count, uint32_t *, uint32_t room)
{
    uint32_t bytes = LIVE_DIALOG_HEAD_BYTES;
    for (uint32_t i = 0u; i < count; ++i)
        bytes += item[i].kind == LIVE_ITEM_WORD ? LIVE_WORD_BYTES : item[i].kind == LIVE_ITEM_BUTTON ? LIVE_BUTTON_BYTES
               : item[i].kind == LIVE_ITEM_PICTURE ? LIVE_PICTURE_BYTES : LIVE_FIELD_BYTES;
    EXPECT_LE(count, QUICK_ITEMS);
    EXPECT_LE(bytes, room);
    world.items.assign(item, item + count);
    return bytes;
}
void live_dialog_step(struct live_dialog *live, const struct live_dialog_owner *owner)
{
    uint32_t view[LIVE_VIEW_WORDS];
    live->dialog = owner->wanted(view);
    if (!live->dialog) {
        world.items.clear();
        return;
    }
    if (live->made && view[0] == live->drawn[0] && view[1] == live->drawn[1] && view[2] == live->drawn[2])
        return;
    EXPECT_NE(owner->write(view), 0u);
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i)
        live->drawn[i] = view[i];
    live->made = live->made + 1u;
}
void live_dialog_apply(struct live_dialog *, const struct live_dialog_owner *, uint32_t) {}
void live_dialog_cancelled(struct live_dialog *, uint32_t) {}
uint32_t live_dialog_event(struct live_dialog *, const struct live_dialog_owner *, uint32_t, uint32_t, uint32_t) { return 1u; }
uint32_t quick_touch_tap(void)
{
    const uint32_t contact = world.contact;
    world.contact = 0u;
    return contact;
}
uint32_t quick_drag_box(void) { return 0u; }
void quick_drag_step(uint32_t) {}
uint32_t quick_keys_take(const volatile uint32_t *) { return 0u; }
uint32_t quick_keys_dial(uint32_t) { return 0u; }
uint32_t quick_hold_step(uint32_t) { return 0u; }
uint32_t quick_tap_box(uint32_t) { return 0u; }
void quick_tap(uint32_t) {}
void quick_keys_begin(void) {}
uint32_t quick_keys_set_down(void) { return 0u; }
uint32_t quick_keys_next(uint32_t)
{
    if (world.keys.empty())
        return QUICK_KEY_NONE;
    const uint32_t key = world.keys.front();
    world.keys.erase(world.keys.begin());
    return key;
}
uint32_t quick_button_long(void)
{
    const bool held = world.held;
    world.held = false;
    return held;
}
void quick_menu_press(void) {}
void quick_menu_step(void) {}
}

namespace {

class Row : public ::testing::Test {
protected:
    Row()
    {
        world = World();
        quick_row_state = {};
        quick_touch_state = {};
        scopes_state = {};
        video_settings_state = {};
        tick();
    }
    static void tick(int count = 2)
    {
        while (count--)
            quick_row_step();
    }
    /* Each button with its words, the two lines as one */
    static std::map<std::string, Button> buttons(Words *order = nullptr)
    {
        std::map<std::string, Button> found;
        std::string name;
        Button at{};
        const auto put = [&] {
            if (!name.empty()) {
                EXPECT_EQ(found.count(name), 0u) << name;
                found[name] = at;
                if (order)
                    order->push_back(name);
            }
            name.clear();
        };
        for (const live_dialog_item &item : world.items) {
            if (item.kind == LIVE_ITEM_BUTTON) {
                put();
                at = {uint32_t(item.x), uint32_t(item.y), item.colour, false};
            } else if (item.kind == LIVE_ITEM_WORD) {
                if (!name.empty() && name.back() == '-')
                    name.pop_back();
                name += item.word;
            } else if (item.kind == LIVE_ITEM_FIELD) {
                at.marked = true; /* the bar below a button of the viewfinder */
            }
        }
        put();
        return found;
    }
    static Words names()
    {
        Words order;
        buttons(&order);
        return order;
    }
    static std::set<std::string> bright()
    {
        std::set<std::string> found;
        for (const auto &button : buttons())
            if (button.second.look == LIVE_BUTTON_CHOSEN)
                found.insert(button.first);
        return found;
    }
    static std::set<std::string> marked()
    {
        std::set<std::string> found;
        for (const auto &button : buttons())
            if (button.second.marked)
                found.insert(button.first);
        return found;
    }
    static void touch(uint32_t area, uint32_t x, uint32_t y)
    {
        world.contact = (area + 1u) << 29 | ++world.number << 19 | y << 10 | x;
        tick();
    }
    static void open_rear() { touch(QUICK_AT_SYMBOL, 500u, 440u); }
    static void press(const std::string &name)
    {
        const auto all = buttons();
        ASSERT_EQ(all.count(name), 1u) << name;
        const Button at = all.at(name);
        touch(at.y == QUICK_TOP ? QUICK_AT_ROW : QUICK_AT_UPPER, at.x + 30u, at.y + 20u);
    }
    static void open_finder()
    {
        video_setting_choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
        world.display = 1u;
        world.held = true;
        tick();
    }
    static void key(uint32_t which)
    {
        world.keys.push_back(which);
        tick();
    }
    static uint32_t kind() { return video_setting_chosen(VIDEO_SET_SCOPE_KIND); }
};
using Set = std::set<std::string>;

TEST_F(Row, OnTheRearScreenTheyStandBesideTheOtherDiagrams)
{
    open_rear();
    EXPECT_EQ(names(), (Words{"WFMOff", "Waveform", "Vectorscope", "Histogram", "CIE", "Marks", "PlaceLocked", "< Left", "SizeNormal", "Menu"}));
    std::set<std::pair<uint32_t, uint32_t>> places;
    for (const auto &button : buttons()) {
        EXPECT_TRUE(places.insert({button.second.x, button.second.y}).second) << button.first;
        EXPECT_GE(button.second.x, QUICK_RIGHT - QUICK_LINE_PLACES * QUICK_WIDTH);
    }
}

TEST_F(Row, APressChoosesItAndOnlyItsButtonIsBright)
{
    video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    open_rear();
    EXPECT_EQ(bright(), (Set{"WFMOff", "Marks"}));
    press("Histogram"); /* also switches the diagram on */
    EXPECT_EQ(kind(), VIDEO_KIND_HISTOGRAM);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_REAR), VIDEO_ON);
    EXPECT_EQ(bright(), (Set{"Histogram", "Marks"}));
    press("Histogram"); /* once more: it has no row of its own */
    EXPECT_EQ(bright(), (Set{"Histogram", "Marks"}));
    press("WFMOff");
    EXPECT_EQ(bright(), (Set{"WFMOff", "Marks"}));
    EXPECT_EQ(kind(), VIDEO_KIND_HISTOGRAM); /* stays chosen */
}

TEST_F(Row, FromItToTheWaveformAndThenToItsRow)
{
    open_rear();
    press("Histogram");
    press("Waveform");
    EXPECT_EQ(kind(), 0u);
    EXPECT_EQ(bright(), (Set{"Waveform", "Marks"}));
    press("Waveform");
    EXPECT_EQ(names(), (Words{"Back", "Line", "Line+Spot", "SelectLine", "RGB", "YPbPr", "Gain1x", "Menu"})); /* it is not here too */
    press("RGB");
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE), uint32_t{VIDEO_TYPE_RGB});
    press("Back");
    press("Vectorscope");
    press("Vectorscope");
    press("Spot");
    EXPECT_EQ(kind(), VIDEO_KIND_VECTOR);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_TYPE), VIDEO_VECTOR_SPOT);
}

/* It has the window of the waveform, so size and side are those of the waveform */
TEST_F(Row, SizeAndSideAreThoseOfTheWaveform)
{
    open_rear();
    press("Histogram");
    press("SizeNormal");
    press("< Left");
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_SIZE), 1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_SIDE), 1u);
    press("Size2x");
    EXPECT_EQ(buttons().count("PlaceLocked"), 0u); /* Fullscreen has one place */
    EXPECT_EQ(kind(), VIDEO_KIND_HISTOGRAM);
}

/* A page of the menu that opens at this moment wins, and then nothing of the press counts */
TEST_F(Row, WhileAPageIsOpenNothingIsChosen)
{
    video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    open_rear();
    world.busy = 1u;
    press("Histogram");
    EXPECT_EQ(kind(), 0u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_REAR), VIDEO_OFF);
    EXPECT_EQ(video_settings_state.moving, 0u);
    world.busy = 0u;
    press("Histogram");
    EXPECT_EQ(kind(), VIDEO_KIND_HISTOGRAM);
}

/* The CIE diagram is one measurement. A press while it is there asks for the next one, and changes no setting */
TEST_F(Row, APressOnCieMeasuresAgainWhenItIsThere)
{
    open_rear();
    press("CIE");
    EXPECT_EQ(kind(), VIDEO_KIND_CIE);
    EXPECT_EQ(bright(), (Set{"CIE", "Marks"}));
    EXPECT_EQ(world.again, 0);
    press("CIE");
    press("CIE");
    EXPECT_EQ(world.again, 2);
    press("WFMOff");
    press("CIE"); /* back on: counted.c measures anyway */
    EXPECT_EQ(world.again, 2);
    press("Histogram");
    press("CIE");
    EXPECT_EQ(world.again, 2);
    EXPECT_EQ(bright(), (Set{"CIE", "Marks"}));
    press("Vectorscope"); /* the vectorscope itself, not its row */
    EXPECT_EQ(kind(), VIDEO_KIND_VECTOR);
    EXPECT_EQ(bright(), (Set{"Vectorscope", "Marks"}));
}

/* And it has the window of the vectorscope */
TEST_F(Row, SideAndSizeOfCieAreThoseOfTheVectorscope)
{
    open_rear();
    press("CIE");
    press("< Left");
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIDE), 1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_SIDE), 0u);
    press("SizeNormal");
    press("Size2x");
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_SIZE), VIDEO_FULLSCREEN);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_SIZE), VIDEO_NORMAL);
    EXPECT_EQ(buttons().count("PlaceLocked"), 0u);
}

/* One line of seven places: the first row is as without them, and they stand in the row of the vectorscope */
TEST_F(Row, InTheViewfinderTheyStandInTheRowOfTheVectorscope)
{
    open_finder();
    const Words first = {"WFMOff", "Waveform", "Vectorscope", "Marks", "< Left", "SizeNormal", "Menu"};
    EXPECT_EQ(names(), first);
    key(QUICK_KEY_SET);
    EXPECT_EQ(names(), (Words{"Back", "Line", "Line+Spot", "SelectLine", "RGB", "YPbPr", "Gain1x"}));
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_SET);
    key(QUICK_KEY_RIGHT);
    key(QUICK_KEY_SET); /* the vectorscope, and once more: its row */
    EXPECT_EQ(marked(), (Set{"Vectorscope", "Marks"}));
    key(QUICK_KEY_SET);
    EXPECT_EQ(names(), (Words{"Back", "Normal", "Spot", "Lines", "Histogram", "CIE", "Gain1x"}));
    EXPECT_EQ(marked(), (Set{"Normal", "Lines"}));
    uint32_t steps = 3u;
    for (const uint32_t which : {VIDEO_KIND_HISTOGRAM, VIDEO_KIND_CIE}) {
        const std::string name = which == VIDEO_KIND_CIE ? "CIE" : "Histogram";
        while (steps--)
            key(QUICK_KEY_RIGHT);
        steps = 1u;
        EXPECT_EQ(bright(), (Set{name}));
        key(QUICK_KEY_SET);
        EXPECT_EQ(kind(), which);
        EXPECT_EQ(marked(), (Set{name, "Lines"}));
        while (bright() != Set{"Back"})
            key(QUICK_KEY_LEFT);
        key(QUICK_KEY_SET);
        EXPECT_EQ(marked(), (Set{"Vectorscope", "Marks"})); /* the button that leads to it, */
        EXPECT_EQ(bright(), (Set{"Vectorscope"}));
        key(QUICK_KEY_SET);
        EXPECT_EQ(bright(), (Set{name})); /* and there the focus begins at it */
    }
    key(QUICK_KEY_SET);
    EXPECT_EQ(world.again, 1);
    EXPECT_EQ(names(), (Words{"Back", "Normal", "Spot", "Lines", "Histogram", "CIE"})); /* it has no gain */
    key(QUICK_KEY_RIGHT); /* behind the last place comes the first one */
    EXPECT_EQ(bright(), (Set{"Back"}));
    key(QUICK_KEY_RIGHT);
    key(QUICK_KEY_SET); /* a type of the vectorscope takes its place */
    EXPECT_EQ(kind(), VIDEO_KIND_VECTOR);
    EXPECT_EQ(marked(), (Set{"Normal", "Lines"}));
}

/* The row for the number of the line is the same on both displays, and the diagrams of the processor are not in it */
TEST_F(Row, InTheViewfinderSelectLineHasItsOwnRow)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_ONE_LINE);
    open_finder();
    key(QUICK_KEY_SET);
    ASSERT_EQ(quick_row_state.row, uint32_t{QUICK_WAVEFORM});
    key(QUICK_KEY_SET);
    ASSERT_EQ(quick_row_state.row, uint32_t{QUICK_LINE_NUMBER});
    EXPECT_EQ(names(), (Words{"Back", "Up10", "Up1", "Line540", "Down1", "Down10"}));
    key(QUICK_KEY_SET);
    EXPECT_EQ(names(), (Words{"Back", "Up10", "Up1", "Line539", "Down1", "Down10"}));
}

} // namespace
