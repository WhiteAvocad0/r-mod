/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A tap on the diagram changes its size (quick_tap.c), from Canon's touch event to the setting. Everything in between is real: the hook (quick_touch.c), the
 * diagram that follows a finger (quick_drag.c), the row (quick_row.c) and the settings. scopes.c is a diagram that is drawn at once, or not while it
 * is "away".
 * Real: quick_tap.c, quick_touch.c, quick_hold.c, quick_drag.c, quick_row.c with its other files and the panel, scopes_plan.c, scopes_look.c,
 * video_settings.c.
 * Mocks: Canon's events, the menu, the keys, the dialogs and scopes.c.
 * Limits: 8 and 9 steps of a finger, a long press, a second tap before the new size is there, a diagram that is away for longer than 3 s, damaged settings. */
#include "support/canon_memory.h"

extern "C" {
#ifdef R5_CIE
#include "counted.h"
#endif
#include "quick_row.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

struct Camera {
    uint32_t display = 0u, page_open = 0u, hidden_page = 0u;
    bool live_picture = true, away = false;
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
uint32_t video_movie_lines(void) { return 1080u; }
uint32_t scopes_clean_page(void) { return camera.hidden_page; }
uint32_t video_page_busy(void) { return camera.page_open; }
void quick_menu_press(void) {}
void quick_menu_step(void) {}
uint32_t quick_keys_take(const volatile uint32_t *) { return 0u; }
uint32_t quick_keys_dial(uint32_t) { return 0u; }
void quick_keys_begin(void) {}
uint32_t quick_keys_set_down(void) { return 0u; }
uint32_t quick_keys_next(uint32_t) { return QUICK_KEY_NONE; }
uint32_t quick_button_long(void) { return 0u; }
#ifdef R5_CIE
struct counted_state counted_state;
void counted_measure_again(void) {}
uint32_t counted_measure_says(void) { return 0u; }
#endif
uint32_t live_dialog_picture(uint32_t display) { return camera.live_picture && display == camera.display; }
void live_dialog_apply(struct live_dialog *, const struct live_dialog_owner *, uint32_t) {}
void live_dialog_cancelled(struct live_dialog *, uint32_t) {}
uint32_t live_dialog_event(struct live_dialog *, const struct live_dialog_owner *, uint32_t, uint32_t, uint32_t) { return 0u; }
uint32_t live_dialog_write(uint32_t, const struct live_dialog_item *, uint32_t, uint32_t *, uint32_t) { return 1u; }
void live_dialog_step(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t on = owner->wanted(view);
    if (on && !(d->dialog && std::equal(view, view + LIVE_VIEW_WORDS, d->drawn)))
        ++d->made;
    d->dialog = on;
    std::copy(view, view + LIVE_VIEW_WORDS, d->drawn);
}
}

namespace {

enum { DOWN = 0xBF, UP = 0xC0, MOVED = 0xC1 };
constexpr uint32_t CANONS = 0u, OURS = 1u, TWICE = 1u, HOLD = 150u;
struct Point {
    uint32_t x, y;
};

class QuickTap : public ::testing::TestWithParam<uint32_t> {
protected:
    void SetUp() override { begin(0u); }
    static void begin(uint32_t kind, uint32_t tap = VIDEO_TAP_TWICE)
    {
        camera = {};
        canon_memory().clear();
        scopes_state = {};
        video_settings_state = {};
        quick_row_state = {};
        quick_touch_state = {};
        quick_drag_state = {};
        quick_tap_state = {};
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        video_setting_choose(VIDEO_SET_SCOPE_TAP, tap);
        tick(3u);
    }
    /* What scopes.c does with the settings, all at once */
    static void draw()
    {
        video_settings_use();
        uint32_t scope = video_choice_state.choice & VIDEO_SCOPE;
        if (const uint32_t kind = video_setting_chosen(VIDEO_SET_SCOPE_KIND); kind > VIDEO_KIND_VECTOR) /* counted.c has these: in one of the two windows */
            scope = in_window_of_vector() ? SCOPES_VECTORSCOPE : SCOPES_WAVEFORM;
        const uint32_t on = video_setting_is(VIDEO_SET_SCOPE_REAR + camera.display, VIDEO_ON);
        scopes_state.shown = scope && on && !camera.away && camera.live_picture;
        if (!scopes_state.shown)
            return;
        scopes_state.scope = scope;
        ASSERT_TRUE(scopes_plan_make(scope, 2048u, 1080u, &scopes_state.plan));
        scopes_look(&scopes_state.plan, scope, camera.display);
    }
    static void tick(uint32_t count = 1u)
    {
        while (count--) {
            draw();
            quick_row_step();
        }
    }
    /* One of Canon's events, as its GUI task hands it out */
    static uint32_t event(uint32_t code, Point at)
    {
        const uint32_t outer = 0x700000u, record = 0x710000u;
        CanonMemory &memory = canon_memory();
        memory[outer] = 0u;
        memory[outer + 4u] = record;
        memory[record] = code - DOWN;
        memory[record + 8u] = 1u;
        memory[record + 16u] = at.y << 16 | at.x;
        const uint32_t slot[4] = {0u, code, outer, 12u};
        return quick_touch_take(slot);
    }
    static uint32_t tap(Point from, Point to, uint32_t ticks = 3u)
    {
        const uint32_t down = event(DOWN, from);
        tick(ticks);
        event(MOVED, to);
        EXPECT_EQ(event(UP, to), down) << "half a touch";
        tick(3u);
        return down;
    }
    static uint32_t tap(Point at) { return tap(at, at); }
    static Point middle() /* of the part that is ours */
    {
        const uint32_t box = quick_tap_state.box;
        return {4u * (box & 255u) + 2u * (box >> 16 & 255u), 4u * (box >> 8 & 255u) + 2u * (box >> 24)};
    }
    /* Vectorscope and CIE Diagram, in the order of the menu: Waveform Monitor, Vectorscope, Histogram, CIE Diagram */
    static uint32_t in_window_of_vector() { return video_setting_chosen(VIDEO_SET_SCOPE_KIND) % 2u; }
    static uint32_t setting() { return in_window_of_vector() ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE; }
    static uint32_t size() { return video_setting_chosen(setting()); }
    static void size_is(uint32_t size)
    {
        video_setting_choose(setting(), size);
        tick(2u);
    }
    static void free_place()
    {
        quick_row_state.row = QUICK_FIRST;
        quick_row_state.free = 1u;
        tick(2u);
    }
};
#ifdef R5_CIE /* quick_tap_counted: with the diagrams of the processor */
INSTANTIATE_TEST_SUITE_P(EachDiagram, QuickTap, ::testing::Values(0u, VIDEO_KIND_VECTOR, VIDEO_KIND_HISTOGRAM, VIDEO_KIND_CIE));
#else
INSTANTIATE_TEST_SUITE_P(BothDiagrams, QuickTap, ::testing::Values(0u, VIDEO_KIND_VECTOR));
#endif

TEST_P(QuickTap, goes_to_twice_and_back)
{
    begin(GetParam());
    for (const uint32_t want : {TWICE, 0u, TWICE, 0u}) {
        EXPECT_EQ(tap(middle()), OURS);
        EXPECT_EQ(size(), want);
    }
}

TEST_P(QuickTap, goes_on_to_fullscreen_when_that_was_chosen_too)
{
    begin(GetParam(), VIDEO_TAP_FULLSCREEN);
    for (const uint32_t want : {TWICE, VIDEO_FULLSCREEN, 0u, TWICE}) {
        EXPECT_EQ(tap(middle()), OURS);
        EXPECT_EQ(size(), want);
    }
}

TEST_P(QuickTap, ends_a_fullscreen_of_the_menu_in_any_case)
{
    begin(GetParam());
    size_is(VIDEO_FULLSCREEN);
    EXPECT_EQ(tap(middle()), OURS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
}

TEST_F(QuickTap, is_off_until_it_is_chosen_and_then_every_finger_is_canons)
{
    const Point at = middle();
    begin(0u, VIDEO_TAP_OFF);
    EXPECT_EQ(tap(at), CANONS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
    video_settings_state = {};
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_TAP), static_cast<uint32_t>(VIDEO_TAP_OFF)) << "the start value";
}

/* Quick Control, record button, focus mode, magnifier, AF method, exposure mode, exposure and ISO */
TEST_P(QuickTap, never_takes_a_button_of_canons)
{
    const Point fields[] = {{674, 30}, {600, 100}, {600, 140}, {600, 200}, {600, 260}, {674, 390}, {530, 30}, {50, 380}, {50, 40}, {300, 440}, {600, 440}};
    for (const uint32_t size : {VIDEO_NORMAL, TWICE, VIDEO_FULLSCREEN}) {
        begin(GetParam());
        size_is(size);
        for (const Point at : fields)
            EXPECT_EQ(tap(at), CANONS) << size << ": " << at.x << ", " << at.y;
        EXPECT_EQ(QuickTap::size(), size);
    }
}

TEST_P(QuickTap, on_a_free_diagram_a_finger_either_moves_it_or_taps)
{
    begin(GetParam());
    free_place();
    const uint32_t vector = in_window_of_vector();
    for (const uint32_t way : {0u, 4u, 8u, 9u, 12u, 20u, 28u, 60u}) {
        SCOPED_TRACE(way);
        video_place_choose(vector, 0u);
        size_is(VIDEO_NORMAL);
        const Point at = middle();
        tap(at, {at.x - way, at.y});
        const bool moved = video_place(vector) != 0u;
        EXPECT_EQ(moved, way > 8u);
        EXPECT_EQ(size(), moved ? VIDEO_NORMAL : TWICE);
    }
}

/* It is drawn anew after a tap. A second finger there must not move Canon's AF point */
TEST_P(QuickTap, a_free_diagram_that_is_away_for_a_moment_keeps_its_fingers)
{
    begin(GetParam());
    free_place();
    const Point at = middle();
    EXPECT_EQ(tap(at), OURS);
    camera.away = true;
    tick(5u);
    EXPECT_EQ(tap(at), OURS);
    camera.away = false;
    tick(3u);
    EXPECT_EQ(size(), TWICE) << "nobody saw what it was tapped on";
}

TEST_F(QuickTap, one_that_went_away_and_came_back_has_moved_the_diagram)
{
    free_place();
    const Point at = middle();
    event(DOWN, at);
    tick(2u);
    event(MOVED, {at.x - 20u, at.y});
    tick(2u);
    event(MOVED, at);
    event(UP, at);
    tick(5u);
    EXPECT_NE(video_place(0u), 0u);
    EXPECT_EQ(size(), VIDEO_NORMAL);
}

TEST_F(QuickTap, so_fast_that_the_worker_sees_it_only_afterwards)
{
    for (const bool is_free : {false, true}) {
        begin(0u);
        if (is_free)
            free_place();
        tap(middle(), middle(), 0u);
        EXPECT_EQ(size(), TWICE);
    }
    begin(0u);
    free_place();
    const Point at = middle();
    tap(at, {at.x - 20u, at.y}, 0u);
    EXPECT_EQ(size(), VIDEO_NORMAL);
    EXPECT_NE(video_place(0u), 0u);
}

TEST_F(QuickTap, a_long_press_is_none)
{
    EXPECT_EQ(tap(middle(), middle(), 60u), OURS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
}

/* While the larger one is made there is no diagram, and Canon must not get the second tap of a quick finger */
TEST_F(QuickTap, a_second_one_before_the_new_size_is_there_does_nothing_and_is_not_canons)
{
    const Point at = middle();
    camera.away = true;
    EXPECT_EQ(tap(at), OURS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
    camera.away = false;
    tick();
    EXPECT_EQ(tap(at), OURS);
    EXPECT_EQ(size(), TWICE);
}

/* The menu or the quick row has chosen something that is not on the screen yet: the tap was meant for the diagram that the user saw. Neither size changes, and
 * nothing of the press is Canon's */
TEST_P(QuickTap, does_nothing_while_the_last_choice_is_not_on_the_screen)
{
    for (uint32_t kind = 0u; kind < VIDEO_KINDS; ++kind) {
        begin(GetParam());
        const uint32_t shown = setting();
        EXPECT_EQ(event(DOWN, middle()), OURS);
        tick();
        EXPECT_EQ(event(UP, middle()), OURS);
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        const bool other = setting() != shown;
        quick_row_step(); /* without draw(): the diagram is still the old one */
        EXPECT_EQ(video_setting_chosen(shown), other ? VIDEO_NORMAL : TWICE) << kind;
        if (other) {
            EXPECT_EQ(size(), VIDEO_NORMAL) << kind;
        }
    }
    begin(GetParam());
    event(DOWN, middle());
    tick();
    event(UP, middle());
    video_setting_choose(setting(), VIDEO_FULLSCREEN); /* the size itself */
    quick_row_step();
    EXPECT_EQ(size(), VIDEO_FULLSCREEN);
}

TEST_F(QuickTap, a_diagram_that_does_not_come_back_gives_its_place_to_canon_until_it_does)
{
    const Point at = middle();
    camera.away = true;
    tick(HOLD);
    EXPECT_EQ(tap(at, at, 0u), OURS);
    tick();
    EXPECT_EQ(tap(at), CANONS);
    tick(100000u);
    EXPECT_EQ(tap(at), CANONS);
    camera.away = false;
    tick(2u);
    EXPECT_EQ(tap(at), OURS);
    EXPECT_EQ(size(), TWICE);
}

TEST_F(QuickTap, only_over_the_live_picture_on_the_rear_screen)
{
    const Point at = middle();
    const std::vector<std::function<void()>> others = {
        [] { camera.live_picture = false; }, [] { camera.display = 1u; }, [] { camera.hidden_page = 1u; }, [] { scopes_state.hindered = SCOPES_PHOTOS; },
        [] { video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF); },
    };
    for (const auto &other : others) {
        begin(0u);
        other();
        tick(2u);
        EXPECT_EQ(tap(at), CANONS);
        EXPECT_EQ(size(), VIDEO_NORMAL);
    }
}

TEST_F(QuickTap, not_while_a_page_of_the_menu_is_open)
{
    camera.page_open = 1u;
    tap(middle());
    EXPECT_EQ(size(), VIDEO_NORMAL);
    EXPECT_EQ(video_settings_state.moving, 0u);
}

TEST_F(QuickTap, the_vectorscope_at_four_times_has_one_size)
{
    begin(VIDEO_KIND_VECTOR, VIDEO_TAP_FULLSCREEN);
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR);
    tick(2u);
    EXPECT_EQ(tap(middle()), OURS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_VECTOR_GAIN), VIDEO_GAIN_FOUR);
}

TEST_F(QuickTap, a_button_of_the_row_goes_before_the_diagram)
{
    size_is(TWICE);
    quick_row_state.row = QUICK_FIRST;
    tick(3u);
    EXPECT_EQ(tap({QUICK_RIGHT - 30u - QUICK_WIDTH, QUICK_TOP + 20u}), OURS); /* the empty place or a button, but never the diagram */
    EXPECT_NE(size(), VIDEO_NORMAL);
}

/* The panel stands at the side without the diagram, so the diagram can be touched beside it */
TEST_P(QuickTap, beside_the_open_panel_every_finger_is_canons)
{
    begin(GetParam());
    const Point at = middle();
    canon_memory()[CANON_RECORDING_STATE] = 3u;
    quick_row_state.row = QUICK_PANEL;
    tick(3u);
    EXPECT_EQ(tap(at), CANONS);
    EXPECT_EQ(size(), VIDEO_NORMAL);
    quick_row_state.row = QUICK_CLOSED;
    tick(3u);
    EXPECT_EQ(tap(at), OURS);
    EXPECT_EQ(size(), TWICE);
}

/* ---- the file ---- */

using Words = std::array<uint32_t, VIDEO_SETTINGS_WORDS>;
constexpr uint32_t TAP_WORD = 15u, TAP_SHIFT = 8u; /* where the choice stands (test_settings_in_file.cpp has all of them) */
Words written()
{
    volatile uint32_t words[VIDEO_SETTINGS_WORDS];
    Words copy;
    video_settings_to_file(words);
    std::copy(words, words + VIDEO_SETTINGS_WORDS, copy.begin());
    return copy;
}

TEST_F(QuickTap, the_choice_comes_back_from_the_file_and_no_older_word_has_moved)
{
    EXPECT_EQ(VIDEO_WORD_PLACES, 6u);
    EXPECT_EQ(VIDEO_WORD_LINE, 7u);
    const Words words = written();
    EXPECT_EQ(words[TAP_WORD] >> TAP_SHIFT & 255u, VIDEO_TAP_TWICE + 1u);
    video_settings_state = {};
    video_settings_from_file(words.data());
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_TAP), static_cast<uint32_t>(VIDEO_TAP_TWICE));
}

TEST_F(QuickTap, an_older_or_damaged_file_gives_the_start_value)
{
    for (const uint32_t byte : {0u, 4u, 0x55u, 0xFFu}) {
        video_settings_state = {};
        Words words = {VIDEO_SETTINGS};
        words[TAP_WORD] = byte << TAP_SHIFT;
        video_settings_from_file(words.data());
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_TAP), static_cast<uint32_t>(VIDEO_TAP_OFF)) << byte;
    }
}

TEST_F(QuickTap, choosing_what_a_tap_does_lets_the_diagram_go_on)
{
    const uint32_t before = video_settings_state.changes;
    video_setting_choose(VIDEO_SET_SCOPE_TAP, VIDEO_TAP_FULLSCREEN);
    tick(2u);
    EXPECT_EQ(video_settings_state.changes, before);
    size_is(TWICE);
    EXPECT_NE(video_settings_state.changes, before);
}
} // namespace
