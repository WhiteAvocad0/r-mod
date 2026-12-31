/* SPDX-License-Identifier: GPL-2.0-or-later */
/* SET or Magnify as the button of the quick row (quick_hold.c), each test with both. The events go through the real hook (quick_touch.c), and what
 * counts is the sequence that Canon's own function gets, from its task or from the hook.
 * Real: quick_hold.c, quick_touch.c.
 * Mocks: the row, the picture and the function of Canon's that gets the events; memory in support/canon_memory.h.
 * Limits: 49 and 50 ticks, a number of presses that goes through 0, displays 0, 1 and 2, a release that is lost or comes without its press, a clip or a
 * screen of Canon's in the middle. */
#include "support/canon_memory.h"

extern "C" {
#include "quick_row.h"
}

namespace {

constexpr uint32_t SET = QUICK_CODE_SET, MAGNIFY = QUICK_CODE_MAGNIFY, SECOND = 50u, OTHER_KEY = 14u;
enum { NEW, REPEAT, LONG_PRESS }; /* the third word of an event */
uint32_t KEY, KEY_FREE; /* the chosen one */
using Events = std::vector<uint32_t>;
struct Camera {
    Events canon; /* the codes that Canon's function has got */
    uint32_t display = 0u;
    bool live_picture = true;
};
Camera camera;

/* What Canon's task does with one event: first the hook, which stands at the beginning of Canon's function */
void hand_out(const uint32_t *slot)
{
    if (!quick_touch_take(slot))
        camera.canon.push_back(slot[1]);
}

} // namespace

extern "C" {
const struct quick_row_api quick_row_api = [] {
    struct quick_row_api api = {};
    api.read = [](uint32_t address) { return address == CANON_GUI_DISPLAY ? camera.display : canon_memory().read(address); };
    api.post = [](uint32_t, uint32_t, uint32_t, uint32_t) { ADD_FAILURE() << "nothing goes through Canon's list"; };
    api.handle = [](const uint32_t *slot) {
        EXPECT_EQ(Events(slot, slot + 4), (Events{0u, KEY, 0u, 1u})) << "as Canon's own press";
        hand_out(slot);
    };
    return api;
}();
uint32_t quick_keys_take(const volatile uint32_t *) { return 0u; } /* the row is closed; test_quick_keys.cpp has it open */
uint32_t live_dialog_picture(uint32_t display) { return camera.live_picture && display == camera.display; }
}

namespace {

class QuickHold : public ::testing::TestWithParam<uint32_t> {
protected:
    void SetUp() override
    {
        KEY = GetParam();
        KEY_FREE = KEY + 1u;
        camera = {};
        canon_memory().clear();
        *pending() = {};
        quick_touch_state = {};
        quick_hold_state = {};
        tick(30u);
    }
    void TearDown() override { canon_memory().before_read = {}; }
    static uint32_t other() { return KEY == SET ? MAGNIFY : SET; }
    static void event(uint32_t code, uint32_t kind = NEW)
    {
        const uint32_t slot[4] = {0u, code, kind, 1u};
        hand_out(slot);
    }
    /* The worker. Returns how often the key was held for a second */
    static uint32_t tick(uint32_t count = 1u, uint32_t code = KEY)
    {
        uint32_t held = 0u;
        while (count--) {
            ++quick_touch_state.ticks;
            held += quick_hold_step(code);
        }
        return held;
    }
    static Events canon() { return std::exchange(camera.canon, {}); }
    static void works_as_ever()
    {
        canon();
        tick(3u);
        event(KEY);
        EXPECT_EQ(tick(5u), 0u);
        event(KEY_FREE);
        EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
        event(KEY);
        EXPECT_EQ(tick(SECOND), 1u);
        event(KEY_FREE);
        EXPECT_EQ(canon(), Events{});
    }
    static std::pair<uint32_t, std::function<void()>> *pending()
    {
        static std::pair<uint32_t, std::function<void()>> one;
        return &one;
    }
    /* The other task runs when this word is read, once */
    static void at_the_look_at(uint32_t word, std::function<void()> happens)
    {
        *pending() = {word, std::move(happens)};
        canon_memory().before_read = [](uint32_t address) {
            if (pending()->second && address == pending()->first)
                std::exchange(pending()->second, {})();
        };
    }
};

/* ---- how long it was held ---- */

TEST_P(QuickHold, one_tick_less_than_a_second_is_short_and_a_second_is_long)
{
    for (const uint32_t first : {30u, 0xFFFFFFFFu - 60u, 0xFFFFFFFFu - 49u, 0xFFFFFFFFu - 48u, 0xFFFFFFFFu - 10u, 0xFFFFFFFFu, 0u}) { /* the counter goes around */
        for (const uint32_t ticks : {0u, 1u, SECOND - 1u, SECOND, SECOND + 1u, 1000u}) {
            SCOPED_TRACE(testing::Message() << first << " + " << ticks);
            quick_touch_state.ticks = first;
            event(KEY);
            const uint32_t held = tick(ticks);
            EXPECT_EQ(canon(), Events{}) << "nothing before it is let go";
            event(KEY_FREE);
            EXPECT_EQ(held, ticks >= SECOND ? 1u : 0u);
            EXPECT_EQ(canon(), ticks >= SECOND ? Events{} : (Events{KEY, KEY_FREE}));
            EXPECT_EQ(tick(200u), 0u);
            EXPECT_EQ(canon(), Events{});
        }
    }
}

TEST_P(QuickHold, the_number_of_the_presses_goes_around)
{
    quick_hold_state.press = 0xFFFFFFFAu;
    for (int i = 0; i < 6; ++i)
        works_as_ever();
}

TEST_P(QuickHold, quick_taps_one_after_the_other_all_reach_canon_in_their_order)
{
    for (int i = 0; i < 3; ++i) { /* all between two ticks of the worker */
        event(KEY);
        event(KEY_FREE);
    }
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE, KEY, KEY_FREE, KEY, KEY_FREE}));
    EXPECT_EQ(tick(200u), 0u);
    event(KEY);
    tick();
    event(KEY_FREE);
    event(KEY); /* the second one is held */
    EXPECT_EQ(tick(SECOND), 1u);
    event(KEY_FREE);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
}

/* ---- both tasks at the same moment: one of them decides ---- */

TEST_P(QuickHold, let_go_in_the_tick_in_which_it_becomes_long)
{
    event(KEY);
    tick(SECOND - 1u);
    ++quick_touch_state.ticks; /* a second is over, and the worker has not looked yet */
    event(KEY_FREE);
    EXPECT_EQ(quick_hold_step(KEY), 0u);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));

    event(KEY); /* the worker is in the middle of its look, and the hook is faster */
    tick(SECOND - 1u);
    at_the_look_at(CANON_RECORDING_STATE, [] { event(KEY_FREE); });
    EXPECT_EQ(tick(), 0u);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));

    event(KEY); /* and the other way around */
    tick(SECOND - 1u);
    uint32_t held = 0u;
    at_the_look_at(CANON_RECORDING_STATE, [&held] { held = tick(); });
    event(KEY_FREE);
    EXPECT_EQ(held, 1u);
    EXPECT_EQ(canon(), Events{});
    works_as_ever();
}

TEST_P(QuickHold, a_new_press_while_the_worker_looks_at_the_last_one)
{
    event(KEY);
    tick(SECOND - 1u);
    at_the_look_at(CANON_RECORDING_STATE, [] { /* the release of the last one was lost */
        event(KEY);
    });
    EXPECT_EQ(tick(), 0u);
    EXPECT_EQ(tick(SECOND - 1u), 0u);
    EXPECT_EQ(tick(), 1u) << "a second of its own";
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
}

/* ---- events that come late or not at all ---- */

TEST_P(QuickHold, events_that_waited_in_canon_s_list_count_when_they_come)
{
    tick(3u * SECOND); /* Canon's task was busy, and both come at once */
    event(KEY);
    event(KEY_FREE);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
    event(KEY);
    EXPECT_EQ(tick(3u * SECOND), 1u); /* the release waits, so it is long */
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
}

TEST_P(QuickHold, a_press_in_the_list_when_a_menu_opens_is_for_the_menu_and_a_release_is_not)
{
    camera.live_picture = false; /* the worker does not know it yet */
    event(KEY);
    event(KEY_FREE);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
    camera.live_picture = true;
    event(KEY);
    camera.live_picture = false;
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
}

TEST_P(QuickHold, a_release_that_is_lost_leaves_nothing_behind)
{
    for (const uint32_t ticks : {5u, 100000u}) {
        event(KEY);
        EXPECT_EQ(tick(ticks), ticks > SECOND ? 1u : 0u);
        works_as_ever();
    }
    camera.live_picture = false; /* one of Canon's */
    event(KEY);
    camera.live_picture = true;
    EXPECT_EQ(canon(), Events{KEY});
    works_as_ever();
}

TEST_P(QuickHold, a_release_without_its_press_is_canon_s)
{
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{KEY_FREE});
    works_as_ever();
}

/* ---- whose it is, is decided once ---- */

TEST_P(QuickHold, other_keys_and_other_classes_are_canon_s_at_once)
{
    for (const uint32_t code : {0u, 1u, SET - 2u, SET - 1u, SET + 2u, MAGNIFY - 1u, MAGNIFY + 2u, OTHER_KEY, OTHER_KEY + 1u, 0xFFFFFFFFu}) {
        event(code);
        EXPECT_EQ(canon(), Events{code});
    }
    const uint32_t slot[4] = {1u, KEY, 0u, 1u};
    EXPECT_EQ(quick_touch_take(slot), 0u);
}

TEST_P(QuickHold, the_key_that_is_not_chosen_is_canon_s_at_once)
{
    event(KEY);
    event(other());
    event(other() + 1u);
    EXPECT_EQ(canon(), (Events{other(), other() + 1u}));
    EXPECT_EQ(tick(SECOND), 1u) << "and it does not end the hold";
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
}

TEST_P(QuickHold, a_press_over_a_screen_of_canon_s_stays_canon_s)
{
    const std::vector<std::function<void()>> others = {
        [] { camera.live_picture = false; }, [] { camera.display = 2u; }, [] { canon_memory()[CANON_RECORDING_STATE] = 1u; },
        [] { canon_memory()[CANON_RECORDING_STATE] = 2u; }, [] { canon_memory()[CANON_RECORDING_STATE] = 5u; },
        [] { canon_memory()[CANON_GUI_QUEUE] = 1u; }, /* Canon empties its list */
    };
    for (const auto &change : others) {
        SetUp();
        change();
        event(KEY);
        EXPECT_EQ(canon(), Events{KEY});
        camera = {}; /* the live picture is back while it is still down */
        canon_memory().clear();
        for (int i = 0; i < 100; ++i) {
            EXPECT_EQ(tick(), 0u);
            event(KEY, i & 1 ? REPEAT : LONG_PRESS); /* Canon does not do that with these two today */
        }
        EXPECT_EQ(canon(), Events(100u, KEY));
        event(KEY_FREE);
        EXPECT_EQ(canon(), Events{KEY_FREE});
        works_as_ever();
    }
}

/* Canon's number of the display: 0 rear screen, 1 viewfinder, higher ones on a cable. And the kind of an event is in its two lowest bits */
TEST_P(QuickHold, the_displays_and_the_kinds_of_a_press_that_can_be_ours)
{
    for (const uint32_t display : {0u, 1u, 2u, 0xFFFFFFFFu}) {
        SCOPED_TRACE(display);
        SetUp();
        camera.display = display;
        event(KEY);
        EXPECT_EQ(canon(), display <= 1u ? Events{} : Events{KEY});
        EXPECT_EQ(tick(SECOND), display <= 1u ? 1u : 0u);
        event(KEY_FREE);
        EXPECT_EQ(canon(), display <= 1u ? Events{} : Events{KEY_FREE});
    }
    for (const uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u, 0xFFFFFFFCu, 0xFFFFFFFFu}) {
        SCOPED_TRACE(kind);
        SetUp();
        const bool is_new = kind % 4u == 0u;
        event(KEY, kind);
        EXPECT_EQ(canon(), is_new ? Events{} : Events{KEY});
        event(KEY_FREE, kind); /* a release is one, whatever its kind */
        EXPECT_EQ(canon(), is_new ? (Events{KEY, KEY_FREE}) : Events{KEY_FREE}) << "both or none";
    }
}

TEST_P(QuickHold, a_press_of_ours_stays_ours_whatever_opens)
{
    event(KEY);
    tick(10u);
    camera.live_picture = false;
    EXPECT_EQ(tick(2u * SECOND, 0u), 0u);
    event(KEY, REPEAT);
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
    event(KEY); /* in the menu */
    event(KEY_FREE);
    EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
    camera.live_picture = true;
    works_as_ever();

    event(KEY); /* a menu that has come and gone meanwhile, and the worker has seen it */
    tick(3u);
    tick(3u, 0u);
    EXPECT_EQ(tick(2u * SECOND), 0u);
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
    works_as_ever();
}

TEST_P(QuickHold, repeats_of_a_press_of_ours_are_part_of_it)
{
    event(KEY);
    uint32_t held = 0u;
    for (uint32_t i = 0u; i < 40u; ++i) {
        held += tick(7u);
        event(KEY, REPEAT);
    }
    EXPECT_EQ(held, 1u);
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
}

/* ---- what has to stand at the release too ---- */

TEST_P(QuickHold, a_clip_that_begins_or_ends_meanwhile_ends_the_hold)
{
    for (const auto &[before, after] : {std::make_pair(0u, 1u), {0u, 3u}, {3u, 2u}, {3u, 5u}, {3u, 0u}}) {
        for (const uint32_t ticks : {0u, 1u, 2u * SECOND}) {
            SCOPED_TRACE(testing::Message() << before << " to " << after << ", " << ticks);
            SetUp();
            canon_memory()[CANON_RECORDING_STATE] = before;
            event(KEY);
            tick(5u);
            canon_memory()[CANON_RECORDING_STATE] = after;
            EXPECT_EQ(tick(ticks), 0u);
            event(KEY_FREE);
            EXPECT_EQ(canon(), Events{});
        }
    }
    SetUp();
    canon_memory()[CANON_RECORDING_STATE] = 3u;
    works_as_ever();
}

/* While Canon empties its list it drops every key, so it would get only one of the two */
TEST_P(QuickHold, while_canon_empties_its_list_it_gets_neither)
{
    const uint32_t asked = CANON_GUI_QUEUE, done = CANON_GUI_QUEUE + 8u;
    event(KEY);
    canon_memory()[asked] = 1u;
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{});
    canon_memory()[done] = 1u; /* right again */
    works_as_ever();

    canon_memory()[asked] = 2u; /* for ever: the key is Canon's, as without us */
    for (int i = 0; i < 5; ++i) {
        event(KEY);
        EXPECT_EQ(tick(200u), 0u);
        event(KEY_FREE);
        EXPECT_EQ(canon(), (Events{KEY, KEY_FREE}));
    }
}

/* The menu can be used with a finger while a key is down */
TEST_P(QuickHold, another_button_chosen_while_it_is_held_ends_the_hold)
{
    event(KEY);
    tick(5u);
    EXPECT_EQ(tick(2u * SECOND, other()), 0u);
    event(other()); /* both are down now, and both are ours */
    tick(5u, other());
    event(KEY_FREE);
    EXPECT_EQ(tick(SECOND, other()), 1u) << "the release of the old one is not that of the new one";
    event(other() + 1u);
    EXPECT_EQ(canon(), Events{});
    works_as_ever();

    tick(3u, 0u); /* no key is the button: the depth-of-field button is */
    event(KEY);
    EXPECT_EQ(canon(), Events{KEY});
    tick(2u); /* chosen while it is held: its release belongs to Canon */
    event(KEY_FREE);
    EXPECT_EQ(canon(), Events{KEY_FREE});
    works_as_ever();
}

INSTANTIATE_TEST_SUITE_P(Keys, QuickHold, ::testing::Values(SET, MAGNIFY));
} // namespace
