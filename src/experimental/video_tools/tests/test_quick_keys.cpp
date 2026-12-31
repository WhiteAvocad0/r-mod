/* SPDX-License-Identifier: GPL-2.0-or-later */
/* SET and the joystick as keys of the open row (quick_keys.c). The events go through the real hook (quick_touch.c, quick_hold.c), and what counts is
 * the sequence that Canon's own function gets, and what the worker makes of the rest.
 * Real: quick_keys.c, quick_hold.c, quick_touch.c.
 * Mocks: the row, the picture and the function of Canon's that gets the events; memory in support/canon_memory.h.
 * Limits: every code beside ours, a full list and one place less, numbers of the lists that go through 0, one tick after the release of SET, a release that
 * is lost. */
#include "support/canon_memory.h"

extern "C" {
#include "quick_row.h"
}

namespace {

enum : uint32_t { /* Canon's numbers */
    SET = 10, SET_FREE, MAGNIFY = 28, MAGNIFY_FREE,
    FREE = 118, UP, UP_RIGHT, UP_LEFT, RIGHT, LEFT, DOWN_RIGHT, DOWN_LEFT, DOWN, PRESSED,
    DIAL_RIGHT = 0x81C, DIAL_LEFT, /* events of a dialog: quick control dial 1, on the rear */
    TOP_RIGHT = 0x820, TOP_LEFT,   /* quick control dial 2 */
    MAIN_LEFT = 0x824, MAIN_RIGHT, /* the main dial, which counts the other way round */
};
enum { NEW, REPEAT, LONG_PRESS }; /* the third word of an event */
using List = std::vector<uint32_t>;
List canon;            /* the codes that Canon's function has got */
bool row_wants = true; /* the row is open in the viewfinder, and nothing is over it */

void event(uint32_t code, uint32_t kind = NEW)
{
    const uint32_t slot[4] = {0u, code, kind, 1u};
    if (!quick_touch_take(slot))
        canon.push_back(code);
}

} // namespace

extern "C" {
const struct quick_row_api quick_row_api = [] {
    struct quick_row_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.handle = [](const uint32_t *slot) {
        if (!quick_touch_take(slot))
            canon.push_back(slot[1]);
    };
    return api;
}();
uint32_t quick_row_wants_keys(void) { return row_wants; }
uint32_t live_dialog_picture(uint32_t) { return 1u; }
}

namespace {

class QuickKeys : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon.clear();
        row_wants = true;
        canon_memory().clear();
        quick_keys_state = {};
        quick_hold_state = {};
        quick_touch_state = {};
        quick_keys_begin();
    }
    /* The worker's look at the lists in one tick. Parts of a press that is not over are left out */
    static List tick(uint32_t upright = 0u)
    {
        List got;
        for (uint32_t key; (key = quick_keys_next(upright)) != QUICK_KEY_NONE;)
            if (key != QUICK_KEY_PART)
                got.push_back(key);
        return got;
    }
    /* So many ticks that the lists are empty */
    static List keys(uint32_t upright = 0u)
    {
        List got = tick(upright);
        while (quick_keys_state.keys.got != quick_keys_state.keys.put)
            for (const uint32_t key : tick(upright))
                got.push_back(key);
        return got;
    }
    static List to_canon() { return std::exchange(canon, {}); }
    /* The events of one push, each looked at once it comes. A direction that comes again is a repeat, as Canon says it */
    static List push(const List &codes, uint32_t upright = 0u)
    {
        List got;
        uint32_t last = 0u;
        for (const uint32_t code : codes) {
            event(code, code == last ? REPEAT : NEW);
            last = code;
            for (const uint32_t key : keys(upright))
                got.push_back(key);
        }
        EXPECT_EQ(to_canon(), List{});
        return got;
    }
    static void works_as_ever()
    {
        EXPECT_EQ(push({SET, SET_FREE}), List{QUICK_KEY_SET});
        EXPECT_EQ(push({PRESSED, FREE}), List{QUICK_KEY_SET});
        EXPECT_EQ(push({RIGHT, RIGHT, FREE}), List{QUICK_KEY_RIGHT});
        row_wants = false;
        for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}, List{UP, UP_LEFT, FREE}}) {
            for (const uint32_t code : press)
                event(code);
            EXPECT_EQ(to_canon(), press);
        }
        EXPECT_EQ(keys(), List{});
        row_wants = true;
    }
};

/* ---- what a key does ---- */

TEST_F(QuickKeys, in_a_row_left_and_right_count)
{
    for (const uint32_t code : {UP_LEFT, LEFT, DOWN_LEFT})
        EXPECT_EQ(push({code, code, FREE}), List{QUICK_KEY_LEFT}) << code;
    for (const uint32_t code : {UP_RIGHT, RIGHT, DOWN_RIGHT})
        EXPECT_EQ(push({code, code, FREE}), List{QUICK_KEY_RIGHT}) << code;
    for (const uint32_t code : {UP, DOWN})
        EXPECT_EQ(push({code, code, FREE}), List{}) << code;
    EXPECT_EQ(push({UP, UP_LEFT, LEFT, FREE}), List{QUICK_KEY_LEFT}) << "one push is one step";
}

TEST_F(QuickKeys, in_a_list_up_and_down_count)
{
    for (const uint32_t code : {UP_LEFT, LEFT, UP, UP_RIGHT})
        EXPECT_EQ(push({code, code, FREE}, 1u), List{QUICK_KEY_LEFT}) << code;
    for (const uint32_t code : {DOWN_LEFT, DOWN, RIGHT, DOWN_RIGHT})
        EXPECT_EQ(push({code, code, FREE}, 1u), List{QUICK_KEY_RIGHT}) << code;
    EXPECT_EQ(push({UP, UP_RIGHT, RIGHT, FREE}, 1u), List{QUICK_KEY_LEFT}) << "one push is one step";
}

TEST_F(QuickKeys, set_and_a_pressed_joystick_count_at_the_release)
{
    for (const uint32_t upright : {0u, 1u}) {
        EXPECT_EQ(push({PRESSED, UP, RIGHT, RIGHT}, upright), List{});
        EXPECT_EQ(push({FREE}, upright), List{QUICK_KEY_SET});
        EXPECT_EQ(push({SET}, upright), List{});
        EXPECT_EQ(quick_keys_set_down(), 1u);
        EXPECT_EQ(push({SET_FREE}, upright), List{QUICK_KEY_SET});
        EXPECT_EQ(quick_keys_set_down(), 0u);
    }
}

TEST_F(QuickKeys, dials_come_from_the_dialog)
{
    for (uint32_t code = 0x810u; code < 0x840u; ++code) {
        const bool main = code == MAIN_LEFT || code == MAIN_RIGHT, dial = (code >= 0x81Cu && code <= 0x821u) || main, right = (code & 1u) == main;
        EXPECT_EQ(quick_keys_dial(code), dial ? 1u : 0u) << code;
        EXPECT_EQ(keys(), dial ? List{right ? QUICK_KEY_RIGHT : QUICK_KEY_LEFT} : List{}) << code;
    }
    for (const uint32_t far : {0u, 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu})
        EXPECT_EQ(quick_keys_dial(far), 0u) << far;
    row_wants = false;
    EXPECT_EQ(quick_keys_dial(DIAL_LEFT), 0u);
    EXPECT_EQ(keys(), List{});
}

TEST_F(QuickKeys, every_other_code_is_canon_s)
{
    for (uint32_t code = 0u; code < 0xBFu; ++code) { /* then the touches begin */
        if (code == SET || code == SET_FREE || (code >= FREE && code <= PRESSED))
            continue;
        event(code);
        EXPECT_EQ(to_canon(), List{code});
    }
    EXPECT_EQ(keys(), List{});
}

/* ---- whose it is, is decided once ---- */

TEST_F(QuickKeys, a_press_of_ours_is_ours_until_it_is_let_go_whatever_comes_between)
{
    for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}, List{LEFT, FREE}}) {
        for (const uint32_t recording : {0u, 1u, 3u}) {
            event(press[0]);
            keys();
            row_wants = false; /* the row has closed, or a menu has opened; and no dialog of ours is there for long */
            canon_memory()[CANON_RECORDING_STATE] = recording;
            for (int i = 0; i < 1000; ++i)
                event(press[0] == SET ? SET : UP, REPEAT);
            event(press[1]);
            EXPECT_EQ(to_canon(), List{});
            SetUp();
            works_as_ever();
        }
    }
}

TEST_F(QuickKeys, a_press_of_canon_s_is_canon_s_until_it_is_let_go)
{
    for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}, List{LEFT, FREE}}) {
        for (const uint32_t recording : {0u, 1u, 2u, 5u}) {
            row_wants = recording != 0u;
            canon_memory()[CANON_RECORDING_STATE] = recording;
            event(press[0]);
            row_wants = true;
            canon_memory()[CANON_RECORDING_STATE] = 0u;
            const uint32_t held = press[0] == SET ? SET : UP;
            event(held, REPEAT);
            event(held, LONG_PRESS);
            event(press[1]);
            EXPECT_EQ(to_canon(), (List{press[0], held, held, press[1]}));
            EXPECT_EQ(keys(), List{});
        }
    }
    event(LEFT, REPEAT); /* its beginning has never come */
    event(UP_LEFT);
    event(FREE);
    event(SET_FREE);
    EXPECT_EQ(to_canon(), (List{LEFT, UP_LEFT, FREE, SET_FREE}));
    works_as_ever();
}

TEST_F(QuickKeys, set_and_joystick_are_two_presses)
{
    event(SET);
    row_wants = false;
    event(LEFT);
    event(SET_FREE);
    event(FREE);
    EXPECT_EQ(to_canon(), (List{LEFT, FREE}));
}

/* ---- the row closes and opens again ---- */

TEST_F(QuickKeys, what_was_pressed_for_the_row_before_does_nothing_in_the_next_one)
{
    for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}, List{UP, LEFT, FREE}}) {
        for (const bool seen : {false, true}) {
            event(press[0]);
            if (seen)
                keys();
            quick_keys_begin();
            EXPECT_EQ(quick_keys_set_down(), 0u);
            for (size_t i = 1u; i < press.size(); ++i)
                event(press[i]);
            EXPECT_EQ(keys(), List{});
            EXPECT_EQ(to_canon(), List{});
            works_as_ever();
        }
    }
}

/* ---- events that are lost, and a list that is full ---- */

TEST_F(QuickKeys, a_release_that_is_lost)
{
    for (const uint32_t code : {SET, PRESSED}) { /* never repeated, so it is a new press */
        for (const bool ours : {false, true}) {
            row_wants = ours;
            event(code);
            row_wants = !ours;
            event(code);
            EXPECT_EQ(to_canon(), List{code}) << "the one of the two that is Canon's";
            event(code == SET ? SET_FREE : FREE);
            EXPECT_EQ(to_canon(), ours ? List{code == SET ? SET_FREE : FREE} : List{});
            keys();
            row_wants = true;
            works_as_ever();
        }
    }
    event(LEFT); /* a direction can be the same push still: one more push goes the way of this one, and both events of it */
    row_wants = false;
    event(RIGHT);
    event(FREE);
    EXPECT_EQ(to_canon(), List{});
    row_wants = true;
    keys();
    works_as_ever();
}

/* Canon loses keys when it empties its list, and the number of that word says how often it did */
TEST_F(QuickKeys, a_direction_after_canon_has_emptied_its_list_is_a_new_push)
{
    for (const uint32_t before : {0u, 0xFFFFFFFFu}) {
        canon_memory()[CANON_GUI_QUEUE] = before;
        event(PRESSED); /* its release is lost */
        canon_memory()[CANON_GUI_QUEUE] = before + 1u;
        EXPECT_EQ(push({LEFT, FREE}), List{QUICK_KEY_LEFT}) << "and no SET";
        canon_memory()[CANON_GUI_QUEUE] = before;
        event(LEFT);
        canon_memory()[CANON_GUI_QUEUE] = before + 1u;
        event(LEFT, REPEAT);
        EXPECT_EQ(to_canon(), List{}) << "a held one goes on";
        row_wants = false;
        event(RIGHT);
        event(FREE);
        EXPECT_EQ(to_canon(), (List{RIGHT, FREE}));
        event(LEFT); /* one of Canon's stays Canon's: it knows the beginning */
        row_wants = true;
        canon_memory()[CANON_GUI_QUEUE] = before + 2u;
        event(UP_LEFT);
        event(FREE);
        EXPECT_EQ(to_canon(), (List{LEFT, UP_LEFT, FREE}));
        keys();
    }
    works_as_ever();
}

TEST_F(QuickKeys, with_a_full_list_a_new_press_is_canon_s_and_a_release_has_its_place)
{
    for (const List &press : {List{SET, SET_FREE, PRESSED, FREE}, List{PRESSED, FREE, SET, SET_FREE}}) {
        for (uint32_t used = 0u; used <= QUICK_LIST; ++used) {
            SetUp();
            while (quick_keys_state.keys.put < used)
                quick_keys_state.keys.events[quick_keys_state.keys.put++] = SET_FREE; /* of older presses */
            event(press[0]);
            event(press[2]);
            EXPECT_EQ(to_canon(), used <= 4u ? List{} : used == 5u ? List{press[2]} : (List{press[0], press[2]})) << used;
            const uint32_t before = quick_keys_state.keys.put;
            event(press[1]);
            event(press[3]);
            EXPECT_EQ(to_canon(), used <= 4u ? List{} : used == 5u ? List{press[3]} : (List{press[1], press[3]})) << used;
            EXPECT_EQ(quick_keys_state.keys.put - before, used <= 4u ? 2u : used == 5u ? 1u : 0u);
            keys();
            works_as_ever();
        }
    }
}

TEST_F(QuickKeys, a_held_joystick_never_takes_the_place_of_a_release)
{
    event(PRESSED);
    for (int i = 0; i < 20; ++i)
        event(RIGHT, i ? REPEAT : NEW);
    event(FREE);
    EXPECT_EQ(to_canon(), List{});
    EXPECT_EQ(keys(), List{QUICK_KEY_SET});
    EXPECT_EQ(push({LEFT, FREE, RIGHT, FREE}), (List{QUICK_KEY_LEFT, QUICK_KEY_RIGHT}));
}

TEST_F(QuickKeys, the_dials_have_a_list_of_their_own)
{
    for (uint32_t i = 0u; i < QUICK_LIST; ++i)
        EXPECT_EQ(quick_keys_dial(DIAL_RIGHT), 1u);
    EXPECT_EQ(quick_keys_dial(DIAL_RIGHT), 0u);
    event(SET);
    event(SET_FREE);
    EXPECT_EQ(to_canon(), List{});
    List want(QUICK_LIST, QUICK_KEY_RIGHT);
    want.push_back(QUICK_KEY_SET);
    EXPECT_EQ(keys(), want);
}

TEST_F(QuickKeys, the_worker_keeps_the_order_of_dials_and_keys)
{
    for (const uint32_t first : {0u, 0xFFFCu, 0xFFFFFFFCu}) {
        quick_keys_state.keys.put = quick_keys_state.keys.got = first;
        quick_keys_dial(DIAL_RIGHT);
        event(SET);
        event(SET_FREE);
        quick_keys_dial(DIAL_LEFT);
        event(LEFT);
        quick_keys_dial(DIAL_RIGHT);
        event(FREE);
        EXPECT_EQ(keys(), (List{QUICK_KEY_RIGHT, QUICK_KEY_SET, QUICK_KEY_LEFT, QUICK_KEY_LEFT, QUICK_KEY_RIGHT})) << first;
    }
}

/* Two or three dials are turned at once: each step keeps the direction of its own dial, and the order stays */
TEST_F(QuickKeys, steps_of_all_dials_in_one_tick_keep_their_directions)
{
    const std::pair<uint32_t, uint32_t> steps[] = {{DIAL_RIGHT, QUICK_KEY_RIGHT}, {DIAL_LEFT, QUICK_KEY_LEFT}, {TOP_RIGHT, QUICK_KEY_RIGHT},
                                                   {TOP_LEFT, QUICK_KEY_LEFT},    {MAIN_RIGHT, QUICK_KEY_RIGHT}, {MAIN_LEFT, QUICK_KEY_LEFT}};
    for (const auto &[a, first] : steps)
        for (const auto &[b, second] : steps)
            for (const auto &[c, third] : steps) {
                quick_keys_dial(a);
                quick_keys_dial(b);
                quick_keys_dial(c);
                EXPECT_EQ(tick(), (List{first, second, third})) << std::hex << a << " " << b << " " << c;
            }
    quick_keys_dial(MAIN_RIGHT);
    event(SET);
    event(SET_FREE);
    quick_keys_dial(MAIN_LEFT);
    quick_keys_dial(TOP_RIGHT);
    EXPECT_EQ(keys(), (List{QUICK_KEY_RIGHT, QUICK_KEY_SET, QUICK_KEY_LEFT, QUICK_KEY_RIGHT}));
}

/* The dialog puts the step into its list just after the worker has looked there, and then the hook puts SET into the other one */
TEST_F(QuickKeys, a_step_of_a_dial_that_the_worker_sees_after_set_is_done_first)
{
    for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}}) {
        ASSERT_EQ(quick_keys_dial(DIAL_RIGHT), 1u);
        --quick_keys_state.dials.put; /* not seen yet */
        event(press[0]);
        event(press[1]);
        EXPECT_EQ(tick(), List{});
        ++quick_keys_state.dials.put;
        EXPECT_EQ(tick(), (List{QUICK_KEY_RIGHT, QUICK_KEY_SET}));
        EXPECT_EQ(tick(), List{});
    }
}

TEST_F(QuickKeys, set_counts_one_tick_after_its_release_and_a_direction_at_once)
{
    for (const List &press : {List{SET, SET_FREE}, List{PRESSED, FREE}}) {
        for (int i = 0; i < 2; ++i) { /* two quick taps */
            event(press[0]);
            event(press[1]);
        }
        EXPECT_EQ(tick(), List{});
        quick_keys_dial(DIAL_LEFT); /* really after both */
        EXPECT_EQ(tick(), List{QUICK_KEY_SET});
        EXPECT_EQ(tick(), (List{QUICK_KEY_SET, QUICK_KEY_LEFT}));
        event(press[0]);
        event(press[1]);
        EXPECT_EQ(tick(), List{});
        quick_keys_begin(); /* the row has closed and opened again in between */
        event(press[0]);
        event(press[1]);
        EXPECT_EQ(tick(), List{});
        EXPECT_EQ(tick(), List{QUICK_KEY_SET});
    }
    event(LEFT);
    EXPECT_EQ(tick(), List{QUICK_KEY_LEFT});
    event(FREE);
    EXPECT_EQ(tick(), List{});
    EXPECT_EQ(quick_keys_state.keys.got, quick_keys_state.keys.put) << "nothing waits";
}

TEST_F(QuickKeys, the_numbers_of_the_lists_go_around)
{
    quick_keys_state.keys.put = quick_keys_state.keys.got = quick_keys_state.dials.put = quick_keys_state.dials.got = 0xFFFFFFFCu;
    for (int i = 0; i < 4; ++i) {
        works_as_ever();
        EXPECT_EQ(quick_keys_dial(DIAL_LEFT), 1u);
        EXPECT_EQ(keys(), List{QUICK_KEY_LEFT});
    }
}

/* ---- the same key opens the row (quick_hold.c) ---- */

TEST_F(QuickKeys, set_as_the_button_of_the_row_is_a_key_of_the_row_when_it_is_short)
{
    quick_hold_step(SET);
    event(SET);
    EXPECT_EQ(keys(), List{}) << "it is not known yet";
    event(SET_FREE);
    EXPECT_EQ(keys(), List{QUICK_KEY_SET});
    EXPECT_EQ(to_canon(), List{});
    row_wants = false; /* the row is closed */
    event(SET);
    event(SET_FREE);
    EXPECT_EQ(to_canon(), (List{SET, SET_FREE}));
    row_wants = true;
    event(SET);
    quick_touch_state.ticks += 50u;
    EXPECT_EQ(quick_hold_step(SET), 1u);
    event(SET_FREE);
    EXPECT_EQ(keys(), List{});
    EXPECT_EQ(to_canon(), List{});
}

TEST_F(QuickKeys, magnify_as_the_button_of_the_row_is_no_key_of_the_row)
{
    quick_hold_step(MAGNIFY);
    event(MAGNIFY);
    event(MAGNIFY_FREE);
    EXPECT_EQ(to_canon(), (List{MAGNIFY, MAGNIFY_FREE}));
    works_as_ever();
}
} // namespace
