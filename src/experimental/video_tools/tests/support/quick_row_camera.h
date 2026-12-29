/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The quick row on a camera, for one test program: quick_row.c, quick_row_items.c and the settings are the real ones. Canon's window system is a
 * dialog that is drawn at once, or not while it is "late"; the test gives fingers and keys to the worker. */
#ifndef R5_QUICK_ROW_CAMERA_H
#define R5_QUICK_ROW_CAMERA_H
#include "canon_memory.h"

#include <deque>
#include <string>

extern "C" {
#ifdef R5_CIE
#include "counted.h"
#endif
#include "quick_row.h"
#include "scopes.h"
#include "video_line.h"
#include "video_menu.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_panel.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
struct quick_touch_state quick_touch_state;
}

namespace {

constexpr uint32_t REAR = 0u, FINDER = 1u;
struct Camera {
    uint32_t lines = 1080u, lines_then = 0u /* not 0: another movie size after the next question */, display = REAR, tapped = 0u, set_held = 0u, hold_code = 0u, page_open = 0u, contacts = 0u, menus = 0u;
    bool live_picture = true, late = false, button = false, set_long = false, solid = false;
    std::deque<uint32_t> keys;
    std::vector<std::string> buttons;
};
Camera camera;

} // namespace

extern "C" {
const struct quick_row_api quick_row_api = [] {
    struct quick_row_api api = {};
    api.read = [](uint32_t address) { return address == CANON_GUI_DISPLAY ? camera.display : canon_memory().read(address); };
    api.active = [] { return 1u; };
    api.log = [](uint32_t, uint32_t, uint32_t) {};
    return api;
}();
uint32_t video_movie_lines(void)
{
    const uint32_t lines = camera.lines;
    camera.lines = camera.lines_then ? camera.lines_then : lines;
    return lines;
}
#ifdef R5_CIE
struct counted_state counted_state;
void counted_measure_again(void) {}
uint32_t counted_measure_says(void) { return 0u; }
#endif
uint32_t scopes_clean_page(void) { return 0u; }
uint32_t video_page_busy(void) { return camera.page_open; }
uint32_t quick_drag_box(void) { return 0u; }
void quick_drag_step(uint32_t) {}
uint32_t quick_tap_box(uint32_t) { return 0u; }
void quick_tap(uint32_t) {}
uint32_t quick_hold_step(uint32_t code)
{
    camera.hold_code = code;
    const bool held = code && camera.set_long;
    camera.set_long = false;
    return held;
}
void quick_menu_press(void) { ++camera.menus; }
void quick_menu_step(void) {}
uint32_t quick_touch_tap(void) { const uint32_t tap = camera.tapped; camera.tapped = 0u; return tap; }
uint32_t quick_keys_take(const volatile uint32_t *) { return 0u; }
uint32_t quick_keys_dial(uint32_t) { return 0u; }
void quick_keys_begin(void) {}
uint32_t quick_keys_set_down(void) { return camera.set_held; }
uint32_t quick_keys_next(uint32_t)
{
    if (camera.keys.empty())
        return QUICK_KEY_NONE;
    const uint32_t key = camera.keys.front();
    camera.keys.pop_front();
    return key;
}
uint32_t quick_button_long(void) { const bool pressed = camera.button; camera.button = false; return pressed; }
uint32_t live_dialog_picture(uint32_t display) { return camera.live_picture && display == camera.display; }
void live_dialog_apply(struct live_dialog *, const struct live_dialog_owner *, uint32_t) {}
void live_dialog_cancelled(struct live_dialog *, uint32_t) {}
uint32_t live_dialog_event(struct live_dialog *, const struct live_dialog_owner *, uint32_t, uint32_t, uint32_t) { return 0u; }
uint32_t live_dialog_write(uint32_t, const struct live_dialog_item *items, uint32_t count, uint32_t *, uint32_t)
{
    camera.buttons.clear();
    camera.solid = false;
    for (uint32_t i = 0u; i < count; ++i) {
        if (items[i].kind == LIVE_ITEM_BUTTON)
            camera.buttons.emplace_back();
        if (items[i].kind == LIVE_ITEM_GROUND)
            camera.solid = true;
        if (items[i].kind == LIVE_ITEM_TEXT) {
            if (camera.buttons.empty()) /* the hint */
                camera.buttons.emplace_back();
            camera.buttons.back() += (camera.buttons.back().empty() ? "" : " ") + std::string(items[i].text);
        }
        if (items[i].kind == LIVE_ITEM_WORD) {
            EXPECT_LT(strnlen(items[i].word, sizeof items[i].word), sizeof items[i].word) << "the word has its end";
            camera.buttons.back() += (camera.buttons.back().empty() ? "" : " ") + std::string(items[i].word);
        }
    }
    return 1u;
}
void live_dialog_step(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t on = owner->wanted(view);
    if (camera.late || (on && d->dialog && std::equal(view, view + LIVE_VIEW_WORDS, d->drawn)))
        return;
    d->dialog = on;
    if (on) {
        std::copy(view, view + LIVE_VIEW_WORDS, d->drawn);
        owner->write(view);
        ++d->made;
    } else {
        camera.buttons.clear();
    }
}
}

namespace {

using Buttons = std::vector<std::string>;

class QuickRow : public ::testing::Test {
protected:
    void SetUp() override { begin(1080u); }
    static void begin(uint32_t lines)
    {
        camera = {};
        camera.lines = lines;
        canon_memory().clear();
        scopes_state = {};
        video_settings_state = {};
        quick_row_state = {};
        quick_touch_state = {};
        quick_line_state = {};
        quick_hint_state = {};
        video_panel_state = {};
        video_setting_choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_ONE_LINE);
    }
    static void tick(uint32_t count = 1u)
    {
        while (count--)
            quick_row_step();
    }
    static uint32_t line() { return video_line_number(video_line(), camera.lines); }
    static uint32_t row() { return quick_row_state.row; }
    static void line_is(uint32_t number) { video_line_choose(video_line_part(number, camera.lines)); }

    /* ---- the rear screen ---- */
    static uint32_t field(uint32_t area, uint32_t x, uint32_t y) { return (area + 1u) << 29 | ++camera.contacts << 19 | y << 10 | x; }
    static void down(uint32_t contact)
    {
        quick_touch_state.contact = contact;
        quick_touch_state.point = QUICK_FINGER_DOWN | (contact & 0x1FFFFFFFu);
    }
    static void up(bool tap)
    {
        quick_touch_state.point &= ~QUICK_FINGER_DOWN;
        camera.tapped = tap ? quick_touch_state.contact : 0u;
    }
    static uint32_t x_of(uint32_t place, uint32_t places) { return QUICK_RIGHT - (places - place) * QUICK_WIDTH + 30u; }
    static void tap(uint32_t place, uint32_t places)
    {
        down(field(QUICK_AT_ROW, x_of(place, places), QUICK_TOP + 20u));
        tick(3u);
        up(true);
        tick(2u);
    }
    /* ---- the viewfinder ---- */
    static void key(uint32_t which)
    {
        camera.keys.push_back(which);
        tick(2u);
    }
};

} // namespace
#endif
