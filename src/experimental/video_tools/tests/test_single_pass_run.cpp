// SPDX-License-Identifier: GPL-2.0-or-later
//
// Whole counts against the invented camera: good ones, and trouble at every step: an answer that never comes, comes late or comes twice, a word that is
// wrong for ever or wrong and then right again, Canon taking a part. Each time: no rule of the camera is broken, everything is given back in the end,
// and the next count is good again, without switching off.
// Real: single_pass_run.c, single_pass_machine.c, single_pass_look.c, single_pass_area.c, single_pass_fetch.c, single_pass_plan.c,
// single_pass_units_driver.c.
// Mocks: the door to the camera, with an invented unit that knows its rules (support/single_pass_invented_unit.h).
// Limits: each answer never, late and twice; times on both sides of the limits of the waits; Canon takes a part at calls spread over the whole count; the
// camera switches off at each call.
#include "support/single_pass_whole_count.h"
extern "C" {
#include "single_pass_units.h"
#include "single_pass_canon.h"
#include "single_pass.h"
}

namespace {
using namespace invented;
constexpr U Foreign = 0xE0111111;

TEST(PassRun, GoodCountsOfEveryKind)
{
    std::map<std::pair<U, U>, std::set<std::vector<uint8_t>>> maps;      // by reading of the picture
    for (U kind = 0; kind < PASS_KINDS; kind++)
        for (U wide : {0u, 1u})
            for (U copies : {1u, 2u, 4u}) {
                Course run;
                pass_words words{};
                run.order.count.kind = uint8_t(kind);
                run.order.count.columns_256 = uint8_t(wide);
                run.order.count.copies = uint16_t(copies);
                if (!single_pass_plan_fill(&run.order.count, 0, 0, &words))
                    continue;
                if (copies == 2) {        // 8K, 4K at 100 and 120
                    run.camera.calm.outputs = {0x10, 2, 5, LIVE_OUTPUT_PLACE_VALUE, 0, 9, 9, 3};
                    run.camera.calm.live_view.state = LIVE_VIEW_CLIP;
                }
                run.good_again();
                const U map_place = 640 * 720 * copies + 2 * PASS_BORDER_BYTES;
                const std::vector<uint8_t> written(run.camera.area.begin() + map_place, run.camera.area.begin() + map_place + PASS_MAP_BYTES);
                EXPECT_TRUE(run.map == written);
                EXPECT_TRUE(maps[std::make_pair(wide, copies)].insert(run.map).second) << kind << ": the map of another kind";
                EXPECT_EQ(run.pieces, PASS_MAP_BYTES / sizeof run.buffer);
                EXPECT_TRUE(run.answer.open == 0 && run.answer.why == PASS_FREE && run.answer.held_us > ReaderEnd && run.answer.held_us < 2000) << run.answer.held_us;
                for (U round = 0; round < 3; round++)
                    EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << "no new check is needed";
                EXPECT_TRUE(run.camera.faults.empty()) << run.text();
            }
}

// Whole counts with a window. good_again() ends with the look whether Canon's words of the counter are back
TEST(PassRun, AHalfAndAQuarterOfTheLevels)
{
    for (U kind : {PASS_BRIGHTNESS, PASS_RGB, PASS_YPBPR})
        for (U wide : {0u, 1u})
            for (U levels : {512u, 256u}) {
                Course run;
                run.order.count.kind = uint8_t(kind);
                run.order.count.columns_256 = uint8_t(wide);
                run.good_again();
                const std::vector<uint8_t> all = run.map;
                run.order.count.levels = uint16_t(levels);
                run.order.count.first_level = single_pass_plan_first_level_calculate(kind, levels, 30);
                run.good_again();
                if (kind == PASS_BRIGHTNESS) {          // of the other two the invented camera knows only a pattern
                    EXPECT_FALSE(run.map == all) << levels;
                }
                run.order.count.levels = PASS_LEVELS_ALL;
                run.order.count.first_level = 0;
                run.good_again(&all);
            }
}

// The answer says which condition the camera did not meet, and which picture it was about: that goes into a log
TEST(PassRun, WhyAPictureWasRefused)
{
    const struct { std::function<void(Camera &)> happens; pass_refused why; } cases[] = {
        {[](Camera &c) { c.picture_whole = false; }, PASS_REFUSED_NO_PICTURE}, {[](Camera &c) { c.picture.resize(640 * 2 * 338); }, PASS_REFUSED_LINES},
        {[](Camera &c) { c.picture_moved = 8; }, PASS_REFUSED_ADDRESS}, {[](Camera &c) { c.at_copy = [&c] { c.picture_frame += 2; }; }, PASS_REFUSED_MOVED}
    };
    for (const auto &k : cases) {
        Course run;
        run.good_again(&usual().map);
        const pass_picture_copy good = run.answer.picture;
        EXPECT_TRUE(good.address_low == 0x132A6B70 && good.address_high == 1 && good.lines_before == 360 && good.lines_after == 360);
        EXPECT_TRUE(good.frame_before == FirstFrame && good.frame_after == FirstFrame && good.copy.step == PASS_FETCH_GOOD);
        k.happens(run.camera);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_TRUE(run.answer.refused == k.why && !run.answer.open) << run.text();
        EXPECT_EQ(run.answer.picture.address_low, 0x132A6B70 + run.camera.picture_moved);
        EXPECT_EQ(run.answer.picture.lines_before, k.why == PASS_REFUSED_LINES ? 338u : 360u);
        EXPECT_EQ(run.answer.picture.frame_after, k.why == PASS_REFUSED_MOVED ? FirstFrame + 4 : 0) << "it went on during both copies";
        EXPECT_EQ(run.answer.picture.tries, k.why == PASS_REFUSED_MOVED ? 2u : 1u);
        EXPECT_FALSE(run.camera.power) << "no unit was touched";
        run.camera.at_copy = {};
        run.order.count.kind = PASS_KINDS;
        run.once();
        EXPECT_TRUE(run.answer.why == PASS_WHY_ORDER && !run.answer.picture.address_low) << "nothing of the count before";
    }
}

// Canon goes on during one copy: this very count takes the next picture and is good, and it takes no longer than the second copy
TEST(PassRun, ThePictureGoesOnOnceDuringItsCopy)
{
    Course run;
    run.good_again(&usual().map);
    run.camera.at_copy = [&] {
        run.camera.at_copy = {};
        run.camera.picture_frame++;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
    EXPECT_TRUE(run.map == usual().map && run.camera.faults.empty()) << run.text();
    EXPECT_TRUE(run.answer.picture.tries == 2 && run.answer.picture.frame_before == FirstFrame + 1 && run.answer.picture.frame_after == FirstFrame + 1);
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD);
    EXPECT_EQ(run.answer.picture.tries, 1u) << "counted anew in each count";
}

// A clip in 4K 120P begins between the check and the count, and while the picture flows: Canon lets one user of unit 6 out and in. The count goes on
TEST(PassRun, UsersComeAndGoWithTwoOutputs)
{
    for (U before : {2u, 3u}) {
        Course run;
        const U users[] = {8, 2, 2, 2, 2, 0, 2, 2, 1, 1};
        std::copy(std::begin(users), std::end(users), run.camera.calm.users);
        run.camera.calm.outputs = {0, 2, 5, LIVE_OUTPUT_PLACE_VALUE, 0, 7, 9, 0};
        run.camera.calm.users[6] = before;
        run.good_again(&usual().map);
        run.camera.calm.users[6] = 5 - before;
        EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << "without a new check: " << run.text();
        run.camera.at_start = [&] { run.camera.calm.users[6] = before; };
        EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
        EXPECT_TRUE(run.map == usual().map && run.camera.faults.empty()) << run.text();
    }
}

TEST(PassRun, AnyBufferThatFits)
{
    for (U bytes : {U(PASS_BORDER_BYTES), 672u, 4096u}) {
        Course run;
        run.order.buffer_bytes = bytes;
        run.good_again(&usual().map);
        EXPECT_EQ(run.pieces, (PASS_MAP_BYTES + bytes - 1) / bytes);
    }
}

TEST(PassRun, TheWordThatSaysOpen)
{
    Course run;
    EXPECT_FALSE(Course::is_told());
    EXPECT_EQ(Course::check(), PASS_FREE);
    EXPECT_FALSE(Course::is_told()) << "looks open nothing";
    const U before = run.camera.calls, all = usual().calls;
    U closed = 0;
    for (U call = 2; call <= all; call++)       // the first call asks for the semaphore that wakes us
        run.camera.at_call[before + call] = [&] { closed += !Course::is_told(); };
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD);
    EXPECT_GE(run.camera.calls, before + all);
    EXPECT_EQ(closed, 0u);
    EXPECT_FALSE(Course::is_told());
    EXPECT_FALSE(single_pass_may_replace_receiver(Foreign)) << "only ours";
}

// The check does not wait: it says "not yet" until its second look is due, and begins anew when the first one is too old
TEST(PassRun, TheTwoLooksOfTheCheckLieApart)
{
    Course run;
    pass_misfit misfit{};
    EXPECT_EQ(Course::check(), PASS_FREE);
    constexpr U Look = 4;                 // the words in memory, our user of the power in, the registers, the user out
    const auto looks = [&] { const U calls = run.camera.calls; const pass_why why = single_pass_check(&misfit); return std::make_pair(why, run.camera.calls - calls); };
    using Said = std::pair<pass_why, U>;
    EXPECT_EQ(looks(), Said(PASS_WHY_NOT_CHECKED, Look));
    EXPECT_EQ(looks(), Said(PASS_WHY_NOT_CHECKED, 0)) << "too early, no look";
    run.camera.time_pass(99000);
    EXPECT_EQ(looks(), Said(PASS_WHY_NOT_CHECKED, 0));
    run.camera.time_pass(1000);
    EXPECT_EQ(looks(), Said(PASS_FREE, Look));
    EXPECT_EQ(looks(), Said(PASS_WHY_NOT_CHECKED, Look)) << "the next check";
    run.camera.time_pass(2 * Second);
    EXPECT_EQ(looks(), Said(PASS_WHY_NOT_CHECKED, Look)) << "too old: a first look once more";
    run.camera.time_pass(100000);
    EXPECT_EQ(looks(), Said(PASS_FREE, Look));
    run.good_again(&usual().map);
}

TEST(PassRun, OrdersThatCannotBegin)
{
    Course run;
    pass_misfit misfit{};
    EXPECT_EQ(Course::check(), PASS_FREE);
    EXPECT_EQ(Course::check_once(&misfit), PASS_FREE);
    run.camera.calm.memory.configuration = 3;
    EXPECT_EQ(Course::check_once(&misfit), PASS_WHY_MEMORY);
    EXPECT_EQ(misfit.found, 3u);
    EXPECT_EQ(Course::check(), PASS_WHY_MEMORY);
    const auto refused = [&](pass_why why) {
        const U calls = run.camera.calls;
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_TRUE(run.answer.refused == PASS_REFUSED_NOT_FREE && run.answer.why == why && !run.answer.open) << run.text();
        EXPECT_LE(run.camera.calls, calls + 1) << "nothing is touched";
        EXPECT_FALSE(Course::is_open());
    };
    refused(PASS_WHY_NOT_CHECKED);
    run.camera.calm.memory.configuration = 1;
    refused(PASS_WHY_NOT_CHECKED);
    EXPECT_EQ(Course::check(), PASS_FREE);
    const single_pass_order good = run.order;
    run.order.count.lines = 0;
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.order.count.levels = PASS_LEVELS_QUARTER;
    run.order.count.first_level = 151;    // the unit halves the brightness: only even ones
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.order.buffer = nullptr;
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.order.take = nullptr;
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.order.buffer++;
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.order.buffer_bytes = PASS_BORDER_BYTES - 32;
    refused(PASS_WHY_ORDER);
    run.order.buffer_bytes = PASS_BORDER_BYTES + 4;
    refused(PASS_WHY_ORDER);
    run.order = good;
    run.camera.wake_refused = true;
    refused(PASS_WHY_NO_WAKE);
    run.camera.wake_refused = false;
    run.camera.calm.power_off = 1;
    EXPECT_EQ(Course::check_once(&misfit), PASS_WHY_POWER_OFF);
    refused(PASS_WHY_POWER_OFF);
    run.camera.calm.power_off = 0;
    EXPECT_EQ(Course::check_once(&misfit), PASS_FREE);
    run.good_again(&usual().map);
}

// --- Answers that never come, come late, or come twice ---

struct Late {
    const char *name;
    U Camera::*time;
    std::vector<U> times;
    bool no_ends;                         // the two ends never come, so a stop is asked for
};
const std::vector<Late> &late_answers()
{
    static const std::vector<Late> cases = {
        {"grant", &Camera::grant_after, {1, 199000, 200000, 201500, 3 * Second, Never}, false},
        {"emptied", &Camera::empty_end, {1, 1990, 2000, 2010, 2200, 9000, 400000, Never}, false},
        {"reader", &Camera::reader_end, {1, 9000, 9900, 10000, 11000, Second, Never}, false},
        {"writer", &Camera::writer_end, {1, 9000, 9900, 10000, 11000, Second, Never}, false},
        {"reader stops", &Camera::reader_answer, {1, 990, 1000, 1100, 5000, Second, Never}, true},
        {"writer stops", &Camera::writer_answer, {1, 14, 15, 16, 1000, 5000, Second, Never}, true},
        {"event waits", &Camera::writer_event_waits, {1, 900, 9000, 9500, Second, Never}, false}
    };
    return cases;
}

void late_result_check(const Course &run, const Late &late, U time, bool twice, const std::string &where)
{
    const pass_result result = run.answer.result;
    EXPECT_EQ(result == PASS_RESULT_GOOD, run.map == usual().map) << where;
    if (late.no_ends) {
        EXPECT_TRUE(result == PASS_RESULT_REFUSED ? run.answer.refused == PASS_REFUSED_CUT : result == PASS_RESULT_STUCK) << where;
    }
    if (time == 1) {
        EXPECT_EQ(result, late.no_ends || twice ? PASS_RESULT_REFUSED : PASS_RESULT_GOOD) << where;     // a second end of an emptying is a doubt
    }
}

// An answer that is owed is awaited for ever, and nothing else begins. Then it comes after all
void owed_check(Course &run, const Late &late, const std::string &where)
{
    Camera &c = run.camera;
    EXPECT_FALSE(Course::rest(400)) << where;
    EXPECT_TRUE(Course::is_open());
    single_pass_answer other{};
    single_pass_order wide = run.order;          // numbers that are not those of the open count: they must not replace them, it closes by its own
    wide.count.columns_256 = 1;
    wide.count.kind = PASS_VECTORSCOPE;
    pass_misfit misfit{};
    const U calls = c.calls;
    single_pass_once(&wide, &other);
    EXPECT_TRUE(other.why == PASS_WHY_NOT_CLOSED && other.open) << where;
    EXPECT_EQ(Course::check_once(&misfit), PASS_WHY_NOT_CLOSED) << where;
    EXPECT_EQ(Course::check(), PASS_WHY_NOT_CLOSED);
    EXPECT_EQ(c.calls, calls) << where << ": no look and no touch while a count is open";
    if (late.no_ends)
        c.event_add(5, PASS_RECEIVER_READER_ANSWER);
    c.*late.time = 1;
}

void late_check(const Late &late, U time, bool twice)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    Camera &c = run.camera;
    c.events_twice = c.grant_twice = twice;
    std::vector<U> usual_times(late_answers().size());
    for (size_t k = 0; k < usual_times.size(); k++)
        usual_times[k] = c.*late_answers()[k].time;
    if (late.no_ends)
        c.reader_end = c.writer_end = Never;
    c.*late.time = time;
    run.once();
    const std::string where = std::string(late.name) + " " + std::to_string(time) + (twice ? " twice " : " ") + run.text();
    late_result_check(run, late, time, twice, where);
    if (time == Never && (late.time == &Camera::grant_after || late.time == &Camera::reader_answer))
        owed_check(run, late, where);
    EXPECT_TRUE(Course::rest(600)) << where;
    EXPECT_TRUE(c.faults.empty()) << where << " then " << run.text();
    for (size_t k = 0; k < usual_times.size(); k++)
        c.*late_answers()[k].time = usual_times[k];
    c.time_pass(Second);                  // what is still on its way comes now
    c.events_twice = c.grant_twice = false;
    EXPECT_TRUE(Course::rest(1));
    run.good_again(&usual().map);
}

TEST(PassRun, EachAnswerLateNeverAndTwice)
{
    for (const Late &late : late_answers())
        for (U time : late.times)
            for (bool twice : {false, true})
                late_check(late, time, twice);
}

// Canon has lost the question: nobody waits for the memory, nobody has it, and no answer comes. Then a new one is asked, but not before three seconds and
// not while it still stands in Canon's list
TEST(PassRun, ALostQuestionForTheMemoryIsAskedAnew)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.grant_after = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    c.time_pass(10 * Second);
    EXPECT_FALSE(Course::rest(3)) << "it still waits";
    c.question_out = false;               // gone without an answer
    c.calm.memory.regions_in_use = 1;
    EXPECT_FALSE(Course::rest(3)) << "it may be ours, and its answer on the way";
    c.calm.memory.regions_in_use = 0;
    EXPECT_TRUE(Course::rest(1));
    EXPECT_TRUE(c.faults.empty()) << run.text();
    c.grant_after = GrantAfter;
    run.good_again(&usual().map);
    // the same early: the answer may still come
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.grant_after = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    c.question_out = false;
    EXPECT_FALSE(Course::rest(3));
    c.time_pass(3 * Second);
    EXPECT_TRUE(Course::rest(1));
    // and after all: it goes back at once
    c.area_ours = true;
    c.grants.push_back({uint64_t(3) << 32 | AreaLow, AreaBytes, AreaHandle, c.question});
    EXPECT_TRUE(Course::rest(2));
    EXPECT_FALSE(c.area_ours);
    c.grant_after = GrantAfter;
    run.good_again(&usual().map);
}

// The memory came late, or the count took its time, and the camera is in another mode by now: a copy without its rights would stop the camera
TEST(PassRun, NoCopyWithoutItsRights)
{
    for (bool map : {false, true}) {
        SCOPED_TRACE(map);
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        U copies = 0;
        const auto lose = [&] { c.calm.memory.right_copy_own = 0; };
        if (map)
            c.at_unlock = lose;
        else
            c.at_call[c.calls + 2] = lose;                  // while the memory is awaited
        c.read_how = [&](U) { ++copies; return Read::Good; };
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.refused, map ? PASS_REFUSED_UNREAD : PASS_REFUSED_NOT_FREE);
        EXPECT_EQ(run.answer.why, PASS_WHY_MEMORY);
        EXPECT_EQ(copies, 0u);
        EXPECT_TRUE(Course::rest(1)) << "the memory goes back without a copy";
        c.at_unlock = {};
        c.calm.memory.right_copy_own = 1;
        run.good_again(&usual().map);
    }
}

// --- An order that is taken back while the last two looks before the start are made ---

// No picture has gone through the units, the answer names the wish to stop and no fault, and without a new check the next count is good
void taken_back_check(Course &run)
{
    EXPECT_TRUE(run.answer.result == PASS_RESULT_REFUSED && run.answer.refused == PASS_REFUSED_STOPPED && run.answer.why == PASS_FREE) << run.text();
    EXPECT_FALSE(run.camera.reader_used);
    EXPECT_EQ(run.answer.open, 0u);
    EXPECT_FALSE(Course::is_open());
    run.camera.rest_check();
    EXPECT_TRUE(run.camera.faults.empty()) << run.text();
    run.camera.at_first_look = run.camera.at_second_look = {};
    stop_wish = 0;
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
    EXPECT_TRUE(run.map == usual().map);
    run.good_again(&usual().map);
}

TEST(PassRun, AStopDuringTheLastLooks)
{
    for (std::function<void()> Camera::*look : {&Camera::at_first_look, &Camera::at_second_look})
        for (bool only_for_a_moment : {false, true}) {
            Course run;
            Camera &c = run.camera;
            EXPECT_EQ(Course::check(), PASS_FREE);
            c.*look = [&] {
                stop_wish = 1;
                if (only_for_a_moment)
                    c.at_call[c.calls + 1] = [] { stop_wish = 0; };  // the door is used again only after the start was refused
            };
            run.once();
            EXPECT_EQ(stop_wish, only_for_a_moment ? 0u : 1u);
            taken_back_check(run);
        }
}

// --- Trouble at every step ---

struct Trouble {
    const char *name;
    std::function<void(Camera &)> begin, end;
    bool canon_takes;                     // a part, not only a word of its own
    std::function<bool(Camera &)> visible;
};
void unit_closed_by_canon(Camera &c, U clock, U control, U source)
{
    c.registers[clock] = c.registers[source] = 0;
    c.registers[control] = UNIT_CONTROL_CLOSED;
}
void writer_closed_by_canon(Camera &c)
{
    unit_closed_by_canon(c, WRITER_CLOCK, WRITER_CONTROL, WRITER_SOURCE);
    c.calm.writer.receivers[1] = 0;
    c.writer_runs = false;
}
std::vector<Trouble> troubles()
{
    std::vector<Trouble> t = {
        {"live view ends", [](Camera &c) { c.calm.live_view.state = 2; }, [](Camera &c) { c.calm.live_view.state = 3; }, false, {}},
        {"other memory configuration", [](Camera &c) { c.calm.memory.configuration = 3; }, [](Camera &c) { c.calm.memory.configuration = 1; }, false, {}},
        {"live path goes", [](Camera &c) { c.calm.live_path.entry_state = 3; }, [](Camera &c) { c.calm.live_path.entry_state = 2; }, false, {}},
        {"another live view", [](Camera &c) { c.calm.live_path.number++; }, [](Camera &) {}, false, {}},
        {"live reader", [](Camera &c) { c.calm.live_reader_receiver = 0; }, [](Camera &c) { c.calm.live_reader_receiver = READER_LIVE_END_FUNCTION; }, false, {}},
        {"Canon's waveform", [](Camera &c) { c.calm.outputs.units_in_use = 0x02000000; }, [](Camera &c) { c.calm.outputs.units_in_use = 0; }, false, {}},
        {"live port", [](Camera &c) { c.registers[LIVE_PORT_SELECTOR] = 0; }, [](Camera &c) { c.registers[LIVE_PORT_SELECTOR] = LIVE_PORT_SELECTOR_LIVE_VIEW; }, false, {}},
        {"somebody waits for the area", [](Camera &c) { c.calm.memory.waiting = 1; }, [](Camera &c) { c.calm.memory.waiting = 0; }, false, {}},
        {"power off", [](Camera &c) { c.calm.power_off = 1; }, [](Camera &c) { c.calm.power_off = 0; }, false, {}},
        {"a wish to stop", [](Camera &) { stop_wish = 1; }, [](Camera &) { stop_wish = 0; }, false, {}},
        {"new picture", [](Camera &c) { c.picture_frame++; }, [](Camera &) {}, false, {}},
        {"no picture", [](Camera &c) { c.picture_frame = 0; }, [](Camera &c) { c.picture_frame = 9; }, false, {}},
        {"area refused", [](Camera &c) { c.area_refused = true; }, [](Camera &c) { c.area_refused = false; }, false, {}},
        {"copy refused", [](Camera &c) { c.copy_refused = true; }, [](Camera &c) { c.copy_refused = false; }, false, {}},
        {"semaphore not to be had", [](Camera &c) { c.lock_refused = true; }, [](Camera &c) { c.lock_refused = false; }, false, {}},
        {"start refused", [](Camera &c) { c.start_refused = true; }, [](Camera &c) { c.start_refused = false; }, false, {}},
        {"reader held", [](Camera &c) { c.calm.reader.hold = 1; }, [](Camera &c) { c.calm.reader.hold = 0; }, false, {}},
        {"reader's interrupt of the other core", [](Camera &c) { c.calm.reader.interrupt.cores = 1; }, [](Camera &c) { c.calm.reader.interrupt.cores = 0; }, false, {}},
        {"an event of the writer", [](Camera &c) { c.registers[WRITER_EVENTS] = 2; }, [](Camera &c) { c.registers[WRITER_EVENTS] = 0; }, false, {}},
        {"an old end of the counter", [](Camera &c) { if (c.receiver[PASS_RECEIVER_COUNTER_EMPTY]) c.event_deliver(PASS_RECEIVER_COUNTER_EMPTY); }, [](Camera &) {}, false, {}},
        {"an old end of the reader", [](Camera &c) { c.count[PASS_RECEIVER_READER_END] += !c.reader_runs; }, [](Camera &) {}, false, {}},
        {"an old end of the writer", [](Camera &c) { c.count[PASS_RECEIVER_WRITER_END] += !c.writer_runs; }, [](Camera &) {}, false, {}},
        {"both ends lost", [](Camera &c) { c.reader_end = c.writer_end = Never; }, [](Camera &) {}, false, {}},
        {"Canon's receiver at the counter", [](Camera &c) {
             c.receiver[PASS_RECEIVER_COUNTER_EMPTY] = false;
             c.calm.counter = {{COUNTER_HANDLER, 2}, COUNTER_RECEIVER_CANONS, COUNTER_RECEIVER_CANONS_ARGUMENT, 0};
         }, [](Camera &) {}, false, {}},
        {"only we keep a unit on", [](Camera &c) { c.calm.users[1] = 0; }, [](Camera &c) { c.calm.users[1] = 1; }, false, {}},
        {"live view's users go", [](Camera &c) { c.calm.users[0] = 7; }, [](Camera &c) { c.calm.users[0] = 8; }, false, {}},
        {"a unit of live view alone without power", [](Camera &c) { c.calm.users[0] = 0; }, [](Camera &c) { c.calm.users[0] = 8; }, false, {}},
        {"a unit without power", [](Camera &c) { c.calm.users[1] = U(0) - 1; }, [](Camera &c) { c.calm.users[1] = 1; }, true,
         [](Camera &c) { return c.calm.users[1] == U(0) - 1; }},          // ours is taken out too
        {"another partner of the reader", [](Camera &c) { c.calm.reader.partner = 0x3B; }, [](Camera &c) { c.calm.reader.partner = READER_PARTNER_VALUE; }, false, {}},
        {"two channels with one partner", [](Camera &c) { c.calm.reader.partner_channels = 2; }, [](Camera &c) { c.calm.reader.partner_channels = 1; }, false, {}},
        {"a colour job", [](Camera &c) { c.calm.writer.colour_job[0] = 1; }, [](Camera &c) { c.calm.writer.colour_job[0] = 0; }, false, {}},
        {"writer's interrupt of the other core", [](Camera &c) { c.calm.writer.interrupt.cores = 1; }, [](Camera &c) { c.calm.writer.interrupt.cores = 0; }, false, {}},
        {"counter's interrupt of the other core", [](Camera &c) { c.calm.counter.interrupt.cores = 1; }, [](Camera &c) { c.calm.counter.interrupt.cores = 0; }, false, {}},
        {"port taken", [](Camera &c) { c.registers[PORT_SELECTOR] = 5; }, [](Camera &c) {
             c.registers[PORT_SELECTOR] = 0;
             c.registers[PORT_UNIT_CONTROL] = UNIT_CONTROL_CLOSED;
         }, true, [](Camera &c) { return c.value(PORT_SELECTOR) == 5; }},
        {"writer's address", [](Camera &c) { c.registers[WRITER_ADDRESS] = 0x20000000; }, writer_closed_by_canon, true,
         [](Camera &c) { return c.value(WRITER_ADDRESS) == 0x20000000 && c.value(WRITER_CLOCK) && c.value(COUNTER_TYPE) == 0 && c.value(WRITER_SOURCE); }},
        {"writer's receiver", [](Camera &c) { c.receiver[PASS_RECEIVER_WRITER_END] = false; c.calm.writer.receivers[1] = Foreign; }, writer_closed_by_canon, true,
         [](Camera &c) { return c.calm.writer.receivers[1] == Foreign; }},
        {"reader's receiver", [](Camera &c) { c.receiver[PASS_RECEIVER_READER_END] = false; c.calm.reader.end_receiver = Foreign; },
         [](Camera &c) { c.calm.reader.end_receiver = 0; c.reader_runs = c.reader_open = false; }, true,
         [](Camera &c) { return c.calm.reader.end_receiver == Foreign; }}
    };
    const struct { const char *name; U clock, control, source; } units[] = {
        {"cutter", CUTTER_CLOCK, CUTTER_CONTROL, CUTTER_SOURCE}, {"scaler", SCALER_CLOCK, SCALER_CONTROL, SCALER_SOURCE},
        {"counter", COUNTER_CLOCK, COUNTER_CONTROL, COUNTER_SOURCE}, {"writer", WRITER_CLOCK, WRITER_CONTROL, WRITER_SOURCE}
    };
    for (const auto &u : units) {
        t.push_back({u.name, [u](Camera &c) { c.registers[u.source] = 3; c.registers[u.clock] = 1; },
                     [u](Camera &c) { unit_closed_by_canon(c, u.clock, u.control, u.source); c.writer_runs = c.writer_runs && u.clock != WRITER_CLOCK; }, true,
                     [u](Camera &c) { return c.value(u.source) == 3; }});
    }
    return t;
}

// Puts back exactly the words that the trouble has changed, when nobody has written over them: Canon has only looked in
struct Undo {
    std::map<U, U> words;                 // as they were
    pass_look calm{};
    std::array<bool, PASS_RECEIVERS> receiver{};

    void begin(Camera &c, const Trouble &trouble)
    {
        const std::map<U, U> before = c.registers;
        calm = c.calm;
        receiver = c.receiver;
        trouble.begin(c);
        c.written.clear();
        for (const auto &[address, value] : c.registers) {
            const auto old = before.find(address);
            if (old == before.end() || old->second != value)
                words[address] = old == before.end() ? 0 : old->second;
        }
        for (U i = 0; i < PASS_RECEIVERS; i++)
            receiver[i] = receiver[i] && !c.receiver[i];      // only those that the trouble has taken out
    }
    void end(Camera &c)
    {
        for (const auto &[address, old] : words)
            if (!c.written.count(address))
                c.registers[address] = old;
        const pass_look now = c.calm;
        c.calm = calm;
        c.calm.outputs = now.outputs;
        for (U i = 0; i < PASS_RECEIVERS; i++)
            c.receiver[i] = c.receiver[i] || (receiver[i] && now.writer.receivers[1] + now.reader.end_receiver);
    }
};

void trouble_run(const Trouble &trouble, U at, bool goes_back, std::map<pass_result, U> &results, std::set<std::string> &held)
{
    Course run;
    Undo undo;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    bool begun = false;
    c.visible = trouble.visible ? std::function<bool()>([&] { return trouble.visible(c); }) : std::function<bool()>();
    const auto begin = [&] {
        begun = true;
        undo.begin(c, trouble);
        c.taken = trouble.canon_takes;
    };
    c.at_call[c.calls + at] = begin;
    const pass_result result = run.once();
    if (run.answer.refused == PASS_REFUSED_DOUBT)     // an old end while the emptying still runs: nobody can tell that at the start, and its count is thrown away
        c.faults.erase(std::remove(c.faults.begin(), c.faults.end(), Fault::StartBeforeEmptied), c.faults.end());
    if (result == PASS_RESULT_REFUSED && run.answer.why == PASS_WHY_UNITS && trouble.canon_takes) {
        // It was Canon's before we had it: only the others were ours, and those are written to, to close them. Canon's stays as it is
        c.faults.erase(std::remove(c.faults.begin(), c.faults.end(), Fault::WriteAfterTaken), c.faults.end());
        ASSERT_TRUE(trouble.visible) << trouble.name << ": without its check a write to Canon's part would pass here";
        EXPECT_TRUE(trouble.visible(c)) << trouble.name << " at " << at;
        for (const auto &[address, before] : undo.words)
            EXPECT_FALSE(c.written.count(address)) << trouble.name << " at " << at << ": " << std::hex << address;
    }
    results[result]++;
    const std::string where = std::string(trouble.name) + " at " + std::to_string(at) + " " + run.text();
    EXPECT_NE(result, PASS_RESULT_NONE);
    EXPECT_EQ(result == PASS_RESULT_GOOD, run.map == usual().map) << where;
    EXPECT_EQ(run.answer.open != 0, Course::is_open()) << where;
    EXPECT_TRUE(Course::is_open() ? result == PASS_RESULT_STUCK || result == PASS_RESULT_TAKEN : result != PASS_RESULT_TAKEN) << where;
    c.held = Course::is_open();
    if (c.held)
        held.insert(trouble.name);
    for (U i = 0; i < 40; i++) {          // wrong for a long time
        single_pass_all_is_closed();
        single_pass_door_sleep(Tick);
    }
    EXPECT_TRUE(c.faults.empty()) << where << " then " << run.text();
    c.at_call.clear();
    if (!begun)
        begin();
    if (goes_back)
        undo.end(c);
    else
        trouble.end(c);
    c.taken = false;
    c.canon_closed = trouble.canon_takes && !goes_back;
    EXPECT_TRUE(Course::rest(1500)) << where;
    c.held = false;
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    EXPECT_TRUE(c.faults.empty()) << where << " after its end " << run.text();
    SCOPED_TRACE(where + (goes_back ? " goes back" : " closed by Canon"));
    run.good_again(&usual().map);
}

TEST(PassRun, TroubleAtEveryStep)
{
    const U steps = 45;
    std::set<std::string> held;
    std::map<pass_result, U> results;
    const std::vector<Trouble> all = troubles();
    for (size_t kind = 0; kind < all.size(); kind++)
        for (U step = 0; step < steps; step++) {
            const U at = 2 + step * usual().calls / steps + U(kind) % (usual().calls / steps);
            for (bool goes_back : {false, true})
                if (!goes_back || all[kind].canon_takes)
                    trouble_run(all[kind], at, goes_back, results, held);
            if (::testing::Test::HasFailure())
                return;                   // one is enough to read
        }
    EXPECT_GT(results[PASS_RESULT_GOOD], 0u);
    EXPECT_GT(results[PASS_RESULT_REFUSED], 0u);
    EXPECT_GT(results[PASS_RESULT_STUCK], 0u);
    EXPECT_GT(results[PASS_RESULT_TAKEN], 0u);
    EXPECT_GT(held.size(), 6u);
}

// Something happens as soon as the camera is in a certain state
void when(Camera &c, const std::function<bool()> &state, const std::function<void()> &happens)
{
    for (U call = 1; call < 600; call++)
        c.at_call[c.calls + call] = [&c, state, happens] {
            if (!state())
                return;
            happens();
            c.at_call.clear();
        };
}

// Our user of the power switches the units on. So it goes in only when the words in memory say that live view is open, once for each look of the check, and out
// again. A register without it is a fault of the invented camera, a second time in or out too
TEST(PassRun, TheCheckTakesThePowerOnlyInLiveView)
{
    const std::vector<std::function<void(Camera &)>> closed = {
        [](Camera &c) { std::fill(std::begin(c.calm.users), std::end(c.calm.users), 0u); c.calm.live_view.movie = 0; },         // playback: only ours would be there
        [](Camera &c) { c.calm.live_view.state = 1; },                       // a menu
        [](Camera &c) { c.calm.power_off = 1; },
        [](Camera &c) { c.calm.users[3] = 0; }
    };
    for (const auto &close : closed) {
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        const U users = c.power_users;
        EXPECT_GE(users, 2u);
        const pass_look open = c.calm;
        close(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        for (U round = 0; round < 5; round++)
            EXPECT_NE(Course::check(), PASS_FREE);
        EXPECT_TRUE(c.power_users == users && !c.power && c.written.empty()) << run.text();
        EXPECT_TRUE(c.faults.empty()) << run.text();
        c.calm = open;
        run.good_again(&usual().map);
        EXPECT_FALSE(c.power);
    }
}

// Canon does not take our user: no count, nothing is touched, and it is asked again. For ever, then it goes in
TEST(PassRun, OurUserOfThePowerIsRefused)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.power_refused = true;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_TRUE(run.answer.refused == PASS_REFUSED_NOT_FREE && run.answer.why == PASS_WHY_UNPOWERED && !run.answer.open) << run.text();
    for (U round = 0; round < 10; round++) {
        EXPECT_EQ(Course::check(), PASS_WHY_UNPOWERED);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    }
    EXPECT_TRUE(c.written.empty() && !c.power && !c.locked && !c.area_ours && c.faults.empty()) << run.text();
    c.power_refused = false;
    run.good_again(&usual().map);
}

// The camera begins to switch off at each step of a count. The count is finished or stopped as usual, for our user keeps the units on; then all is closed and
// our user is out, although the camera never says that it stays on after all
TEST(PassRun, TheCameraSwitchesOffAtEachStepOfACount)
{
    std::map<pass_result, U> results;
    for (U call = 1; call <= usual().calls && !HasFailure(); call++) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(call);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.at_call[c.calls + call] = [&c] { c.calm.power_off = 1; };
        results[run.once()]++;
        EXPECT_TRUE(Course::rest(100)) << run.text();
        EXPECT_FALSE(Course::is_open() || c.power || c.area_ours || c.locked || c.reader_open) << run.text();
        c.rest_check();
        EXPECT_TRUE(c.faults.empty()) << run.text();
        EXPECT_NE(Course::check(), PASS_FREE);
        EXPECT_FALSE(c.power);
        if (call % 16)
            continue;
        c.calm.power_off = 0;
        run.good_again(&usual().map);
    }
    EXPECT_GT(results[PASS_RESULT_REFUSED], 20u);
}

// Canon has just taken a part that we were about to claim, and somebody waits for the memory. That part never was ours, so the borrowed memory goes back at once,
// however long the other one keeps it, and nothing is written to it
TEST(PassRun, ARefusedClaimHoldsNothing)
{
    const struct { const char *name; U clock, source; } parts[] = {
        {"cutter", CUTTER_CLOCK, CUTTER_SOURCE}, {"scaler", SCALER_CLOCK, SCALER_SOURCE}, {"counter", COUNTER_CLOCK, COUNTER_SOURCE},
        {"writer", WRITER_CLOCK, WRITER_SOURCE}, {"port", 0, PORT_SELECTOR}
    };                                    // the reader is opened by Canon's services, which do not say no
    for (const auto &part : parts) {
        U refused = 0;
        for (U call = 1; call <= usual().calls && !HasFailure(); call++) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::string(part.name) + " at " + std::to_string(call));
            EXPECT_EQ(Course::check(), PASS_FREE);
            bool before = false;          // it was at rest when Canon took it, so it is not ours
            c.at_call[c.calls + call] = [&] {
                // Between the question and the claim the interrupts are off and Canon cannot come
                before = !c.quiet && !c.interrupts_off && !c.value(part.source) && !(part.clock && c.value(part.clock));
                if (!before)
                    return;
                if (part.clock)
                    c.registers[part.clock] = 1;
                c.registers[part.source] = 5;
                c.calm.memory.waiting = 1;
            };
            const pass_result result = run.once();
            if (before && result == PASS_RESULT_REFUSED && run.answer.why == PASS_WHY_UNITS) {      // else a look has seen it, or it was too late: other tests
                refused++;
                EXPECT_FALSE(Course::is_open() || c.area_ours || c.power || c.locked) << run.text();
                EXPECT_TRUE(c.value(part.source) == 5 && (!part.clock || c.value(part.clock))) << "it stays as it is";
                for (Fault f : c.faults)
                    EXPECT_TRUE(f == Fault::PowerOutTooEarly && part.clock) << "but for Canon's own clock: " << run.text();
            }
            if (before) {
                if (part.clock)
                    c.registers[part.clock] = 0;
                c.registers[part.source] = 0;
            }
            c.calm.memory.waiting = 0;
            c.canon_closed = Course::is_open();
            EXPECT_TRUE(Course::rest(1500)) << run.text();
        }
        EXPECT_GE(refused, 1u) << part.name;
    }
}

// A stop's answer that comes late, from an earlier picture: Canon's handler would reset the channel that is ready now. It shows in the reader's status at each
// step after the reader was made ready: no start. For ever, then it is gone
TEST(PassRun, AnOldAnswerOfTheReaderBeforeTheStart)
{
    for (U status : {1u, 4u}) {
        U refused = 0;
        for (U step = 0; !HasFailure(); step++) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::to_string(status) + " at step " + std::to_string(step));
            EXPECT_EQ(Course::check(), PASS_FREE);
            U left = step;
            bool started = false, there = false;
            c.at_start = [&] { started = true; };
            when(c, [&] { return started || (c.reader_open && !left--); }, [&] {
                there = !started;
                if (there)
                    c.registers[READER_STATUS] = status;
            });
            const pass_result result = run.once();
            if (!there)
                break;                    // the steps are through
            EXPECT_FALSE(started);
            EXPECT_NE(result, PASS_RESULT_GOOD) << run.text();
            EXPECT_TRUE(c.faults.empty()) << run.text();
            refused++;
            for (U round = 0; round < 5; round++)
                EXPECT_NE(Course::check(), PASS_FREE) << "for ever";
            c.at_start = {};
            c.registers[READER_STATUS] = 0;
            EXPECT_TRUE(Course::rest(200)) << run.text();
            run.good_again(&usual().map);
        }
        EXPECT_GT(refused, 10u);
    }
}

TEST(PassRun, ReceiverOfTheCounterIsGoneBeforeTheEmptying)
{
    for (bool end : {false, true}) {      // or an old end comes just before it
        Course run;
        Camera &c = run.camera;
        run.good_again();
        when(c, [&] { return c.reader_open && !c.value(COUNTER_HOLD) == end; }, [&] {
            if (end)
                c.event_deliver(PASS_RECEIVER_COUNTER_EMPTY);
            else
                c.receiver[PASS_RECEIVER_COUNTER_EMPTY] = false;
        });
        EXPECT_EQ(run.once(), end ? PASS_RESULT_REFUSED : PASS_RESULT_TAKEN) << run.text();
        EXPECT_EQ(run.answer.why, PASS_WHY_COUNTER_RECEIVER);
        EXPECT_TRUE(Course::rest(100));
        run.good_again(&usual().map);
    }
}

// Canon switches everything off and takes all receivers out but that of the counter
void all_closed_by_canon(Camera &c)
{
    for (U source : {CUTTER_SOURCE, SCALER_SOURCE, COUNTER_SOURCE, WRITER_SOURCE, PORT_SELECTOR})
        c.registers[source] = 0;
    for (U clock : {CUTTER_CLOCK, SCALER_CLOCK, COUNTER_CLOCK, WRITER_CLOCK})
        c.registers[clock] = 0;
    for (U control : {CUTTER_CONTROL, SCALER_CONTROL, COUNTER_CONTROL, WRITER_CONTROL, PORT_UNIT_CONTROL})
        c.registers[control] = UNIT_CONTROL_CLOSED;
    for (pass_receiver r : {PASS_RECEIVER_WRITER_END, PASS_RECEIVER_WRITER_ANSWER, PASS_RECEIVER_READER_END})
        c.receiver[r] = false;            // no service takes that of the reader's stop out
    c.reader_open = c.reader_runs = c.writer_runs = c.stopping = false;
    c.canon_closed = true;
}

// It went in, and is lost before the emptying starts: nothing is emptied. The close does not wait for it for ever
TEST(PassRun, ReceiverOfTheCounterIsLostAfterItWentIn)
{
    for (bool canons : {false, true}) {   // the place is empty, or holds what Canon's own waveform leaves behind
        Course run;
        Camera &c = run.camera;
        run.good_again();
        c.registers[COUNTER_EMPTY] = 0;
        when(c, [&] { return c.reader_open && !c.value(COUNTER_HOLD); }, [&] {
            c.receiver[PASS_RECEIVER_COUNTER_EMPTY] = false;
            if (canons)
                c.calm.counter = {{COUNTER_HANDLER, 2}, COUNTER_RECEIVER_CANONS, COUNTER_RECEIVER_CANONS_ARGUMENT, 1};
        });
        EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
        EXPECT_EQ(run.answer.why, PASS_WHY_UNITS);
        EXPECT_EQ(c.value(COUNTER_EMPTY), 0u) << "no emptying";
        if (canons) {
            EXPECT_FALSE(Course::rest(100)) << "Canon waits for its own emptying";
            c.calm.counter.canon_waits = 0;
            c.calm.outputs.units_in_use = 0x02000000;
            EXPECT_FALSE(Course::rest(100)) << "Canon's waveform is open";
            c.calm.outputs.units_in_use = 0;
        }
        EXPECT_TRUE(Course::rest(100));
        run.good_again(&usual().map);
    }
}

// Its source is gone, its clock is on: what it has begun may still come into our memory
TEST(PassRun, TheWriterIsNotClosedWhileItsClockRuns)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = Never;
    c.at_start = [&] {
        all_closed_by_canon(c);
        c.registers[WRITER_CLOCK] = 1;
        c.writer_runs = c.taken = true;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN);
    EXPECT_FALSE(Course::rest(300));
    EXPECT_TRUE(c.area_ours && c.power) << "the memory stays";
    c.registers[WRITER_CLOCK] = 0;
    c.writer_runs = false;
    EXPECT_TRUE(Course::rest(1));
    c.taken = false;
    c.at_start = {};
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

// Photo mode or playback begins while a part is held: our own power keeps the clocks, so the close goes through without movie live view
TEST(PassRun, HeldPartIsClosedWithoutLiveView)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.reader_answer = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK);
    const pass_look live_view = c.calm;
    for (U &users : c.calm.users)
        users = 0;
    c.calm.live_view.movie = 0;
    c.calm.live_reader_receiver = 0;
    c.event_add(1, PASS_RECEIVER_READER_ANSWER);
    EXPECT_TRUE(Course::rest(100)) << "one user of each unit is ours: 0 1 1 1 1 0 1 0 1 1";
    EXPECT_FALSE(c.area_ours || c.power);
    EXPECT_NE(Course::check(), PASS_FREE) << "a new count needs live view";
    std::copy(std::begin(live_view.users), std::end(live_view.users), c.calm.users);
    c.calm.live_view.movie = 1;
    c.calm.live_reader_receiver = live_view.live_reader_receiver;
    c.reader_end = ReaderEnd;
    run.good_again(&usual().map);
}

// An old event of the writer is served while the receiver of its answer goes in: it is no answer
TEST(PassRun, AnOldEventIsNoAnswerOfTheWriter)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = c.writer_answer = Never;
    c.at_receiver_enter = [&](pass_receiver which) { c.count[PASS_RECEIVER_WRITER_ANSWER] += which == PASS_RECEIVER_WRITER_ANSWER; };
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << "not closed at once";
    EXPECT_TRUE(run.answer.open & PASS_OPEN_WRITER);
    EXPECT_TRUE(Course::rest(200));
    c.at_receiver_enter = {};
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

TEST(PassRun, TheLongestTimesCanBeRead)
{
    Course run;
    run.camera.longest = {17, 5, 31, 11, 6, 19, 7};
    single_pass_longest longest{};
    single_pass_longest_read(&longest);
    EXPECT_EQ(longest.last_look_us, 17u);
    EXPECT_EQ(longest.receivers_out_us, 5u);
    EXPECT_EQ(longest.look_before_us, 31u);
    EXPECT_EQ(longest.look_read_us, 11u);
    EXPECT_EQ(longest.look_start_us, 6u);
    EXPECT_EQ(longest.writer_ask_us, 19u);
    EXPECT_EQ(longest.claim_us, 7u);
}

// The copy of a later piece is refused: the pieces so far do not count, and the result says so
TEST(PassRun, PiecesCountOnlyWhenTheResultIsGood)
{
    Course run;
    Camera &c = run.camera;
    run.good_again();
    when(c, [&] { return run.pieces == 3; }, [&] { c.copy_refused = true; });
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_TRUE(run.answer.refused == PASS_REFUSED_UNREAD && !run.answer.open) << run.text();
    EXPECT_TRUE(run.answer.spoiled.how == PASS_SPOIL_UNREAD && run.answer.spoiled.part == PASS_PART_MAP);
    EXPECT_EQ(run.answer.spoiled.place, 3 * sizeof run.buffer);
    EXPECT_EQ(run.pieces, 3u);
    c.copy_refused = false;
    EXPECT_TRUE(Course::rest(1));
    run.good_again(&usual().map);
}

// Lines of the very picture that was counted, for a spot that the processor counts by itself
TEST(PassRun, LinesOfTheCountedPicture)
{
    const struct { U height, copies; pass_lines lines; } cases[] = {
        {360, 1, {144, 72}}, {360, 1, {0, 1}}, {360, 1, {359, 1}}, {360, 1, {0, 360}}, {338, 1, {135, 68}}, {338, 1, {0, 338}}, {360, 4, {144, 72}}
    };
    for (const auto &order : cases)
        for (U bytes : {U(PASS_BORDER_BYTES), 672u, 4096u}) {
            Course run;
            Camera &c = run.camera;
            c.picture.resize(size_t(order.height) * PASS_PICTURE_LINE_BYTES);
            run.order.count.lines = uint16_t(order.height);
            run.order.count.copies = uint16_t(order.copies);
            run.order.buffer_bytes = bytes;
            run.good_again();
            EXPECT_TRUE(run.lines.empty());
            const U held = run.answer.held_us;
            const std::vector<uint8_t> map = run.map, picture = c.picture;
            run.order.lines = order.lines;
            U power_out = 0;
            c.at_start = [&] { std::fill(c.picture.begin(), c.picture.end(), uint8_t(9)); c.picture_frame++; };     // Canon goes on meanwhile
            c.read_how = [&](U) { power_out += c.power || c.locked; return Read::Good; };
            EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
            EXPECT_EQ(power_out, 0u) << "read when nothing is held any more";
            EXPECT_EQ(run.answer.held_us, held) << "the units are not held longer";
            EXPECT_TRUE(run.map == map);
            const auto from = picture.begin() + order.lines.first * PASS_PICTURE_LINE_BYTES;
            EXPECT_TRUE(run.lines == std::vector<uint8_t>(from, from + order.lines.number * PASS_PICTURE_LINE_BYTES)) << order.lines.first;
            EXPECT_TRUE(c.faults.empty()) << run.text();
        }
}

TEST(PassRun, LinesThatAreNotInThePicture)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    const auto refused = [&](U height, pass_lines lines, pass_take_fn *take) {
        run.order.count.lines = uint16_t(height);
        run.order.lines = lines;
        run.order.take_lines = take;
        const U calls = run.camera.calls;
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_TRUE(run.answer.why == PASS_WHY_ORDER && run.camera.calls == calls) << "before anything is touched";
    };
    refused(360, {0, 361}, Course::take_lines);
    refused(360, {360, 1}, Course::take_lines);
    refused(360, {65535, 1}, Course::take_lines);
    refused(360, {1, 65535}, Course::take_lines);
    refused(338, {300, 39}, Course::take_lines);
    refused(360, {0, 1}, nullptr);
    run.order.lines = {400, 0};           // none are wanted: where they would begin does not matter, and nobody has to take them
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
    run.order.take_lines = Course::take_lines;
    run.good_again(&usual().map);
}

// The copies of a count that bring something back: three borders, the map, four lines of the picture. This one is missed or refused so often
constexpr U MapPieces = PASS_MAP_BYTES / 4096, AllPieces = 3 + MapPieces + 2;
void unread_check(Course &run, Read bad, U piece, const std::string &where)
{
    const pass_spoiled &spoiled = run.answer.spoiled;
    const bool border = piece <= 3, lines = piece > 3 + MapPieces;
    const U part = border ? piece - 1 : U(lines ? PASS_PART_LINES : PASS_PART_MAP), first_of_part = border ? piece : lines ? 4 + MapPieces : 4;
    EXPECT_TRUE(run.answer.refused == PASS_REFUSED_UNREAD && spoiled.how == PASS_SPOIL_UNREAD) << where;
    EXPECT_TRUE(U(spoiled.part) == part && spoiled.place == (piece - first_of_part) * 4096) << where;
    EXPECT_EQ(run.pieces, border ? 0 : std::min(piece - 4, MapPieces)) << where;
    const int bytes = int(border ? PASS_BORDER_BYTES : piece == AllPieces ? 4 * PASS_PICTURE_LINE_BYTES - 4096 : 4096);
    EXPECT_EQ(spoiled.step, bad == Read::Refused ? PASS_FETCH_COPY : PASS_FETCH_MISSED) << where;
    EXPECT_EQ(spoiled.answer, bad == Read::Refused ? -5 : bad == Read::Missed ? 0 : bytes - 32) << where;
    EXPECT_TRUE(run.answer.held_us > ReaderEnd && run.answer.held_us < 2000) << "the count itself was complete: " << run.answer.held_us;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(run.answer.why, PASS_WHY_NOT_CHECKED);
}
void bad_piece_check(Read bad, U piece, U times)
{
    Course run;
    Camera &c = run.camera;
    run.order.lines = {10, 4};
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.read_how = [&](U read) { return read >= piece && read - piece < times ? bad : Read::Good; };
    run.once();
    const std::string where = "piece " + std::to_string(piece) + " times " + std::to_string(times) + " " + run.text();
    EXPECT_EQ(run.answer.result, times < 3 ? PASS_RESULT_GOOD : PASS_RESULT_REFUSED) << where;
    EXPECT_TRUE(run.answer.open == 0 && !Course::is_open()) << where;
    if (times < 3) {
        EXPECT_TRUE(run.map == usual().map && run.answer.spoiled.how == PASS_SPOIL_NOT) << where;
        EXPECT_EQ(run.lines.size(), 4 * PASS_PICTURE_LINE_BYTES);
        EXPECT_TRUE(std::equal(run.lines.begin(), run.lines.end(), c.picture.begin() + 10 * PASS_PICTURE_LINE_BYTES)) << where;
    } else {
        unread_check(run, bad, piece, where);
    }
    c.read_how = {};
    run.good_again(&usual().map);
}

TEST(PassRun, APieceThatDoesNotArrive)
{
    for (Read bad : {Read::Refused, Read::LastBytesMissed})
        for (U piece : {1u, 2u, 3u, 4u, 5u, 14u, AllPieces - 2, AllPieces - 1, AllPieces})
            for (U times : {1u, 2u, 3u, Never})
                bad_piece_check(bad, piece, times);
}

// The last quarter of each line of these two kinds is copied but never written by the unit: whatever stands there says nothing about the copy
TEST(PassRun, OldContentBesideAMapOfThreeColours)
{
    for (U kind : {PASS_RGB, PASS_YPBPR}) {
        Course run;
        run.order.count.kind = uint8_t(kind);
        std::fill(run.camera.area.begin(), run.camera.area.end(), uint8_t(0xFF));
        EXPECT_EQ(Course::check(), PASS_FREE);
        EXPECT_EQ(run.once(), PASS_RESULT_GOOD);
        EXPECT_EQ(run.camera.reads, 3 + PASS_MAP_BYTES / 4096) << "each piece once";
        EXPECT_EQ(run.map[639], 0xFF);
        run.good_again();
    }
}

// Our task runs on the other core: nothing is touched, at the begin of a count and while a part is held
TEST(PassRun, TheTaskIsOnTheOtherCore)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    for (U round = 0; round < 3; round++) {
        c.core = 0;
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_TRUE(run.answer.refused == PASS_REFUSED_NOT_FREE && run.answer.why == PASS_WHY_OTHER_CORE && !run.answer.open) << run.text();
        const U users = c.power_users;
        EXPECT_EQ(Course::check(), PASS_WHY_OTHER_CORE);
        EXPECT_TRUE(c.written.empty() && !c.reader_used && c.power_users == users && !c.power);
        c.core = 1;
        EXPECT_EQ(Course::check(), PASS_FREE);
    }
    c.reader_end = c.writer_end = c.reader_answer = c.writer_answer = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << "the next visit has looked again";
    const U open = run.answer.open;
    c.core = 0;
    c.event_add(5, PASS_RECEIVER_READER_ANSWER);
    c.event_add(5, PASS_RECEIVER_WRITER_ANSWER);
    EXPECT_FALSE(Course::rest(100));
    EXPECT_TRUE(c.power && c.area_ours && open);
    EXPECT_TRUE(c.faults.empty()) << run.text();
    c.core = 1;
    EXPECT_TRUE(Course::rest(100));
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    c.reader_answer = 50;
    c.writer_answer = WriterAnswer;
    run.good_again(&usual().map);
}

TEST(PassRun, SomebodyElseHasReadAPicture)
{
    Course run;
    run.good_again();
    run.camera.registers[READER_PICTURE_END] += 0x1000;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(run.answer.why, PASS_WHY_OWN_TRACE);
    run.good_again(&usual().map);
}

TEST(PassRun, MemoryRefused)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    run.camera.area_refused = true;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_TRUE(run.answer.why == PASS_WHY_AREA && !run.answer.open);
    run.camera.area_refused = false;
    run.good_again(&usual().map);
}

TEST(PassRun, CanonClosesEverythingDuringACount)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = Never;
    c.at_start = [&] {
        all_closed_by_canon(c);
        c.taken = true;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN);
    EXPECT_EQ(run.answer.open, U(PASS_OPEN_HARDWARE | PASS_OPEN_AREA | PASS_OPEN_POWER));
    EXPECT_TRUE(Course::rest(1)) << "one look proves it, and not one write is needed";
    c.taken = false;
    c.at_start = {};
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

TEST(PassRun, CanonClosesEverythingThatIsHeld)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = c.reader_answer = c.writer_answer = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK);
    EXPECT_FALSE(single_pass_all_is_closed());
    c.lock_refused = true;                // the close cannot go on without the semaphore
    EXPECT_FALSE(Course::rest(100));
    all_closed_by_canon(c);
    EXPECT_TRUE(Course::rest(100)) << "all is seen closed, so nothing of ours is written any more";
    c.lock_refused = false;
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    EXPECT_EQ(c.value(WRITER_STOP), 0u) << "Canon finds no question of ours";
    run.good_again(&usual().map);
}

TEST(PassRun, BorderPaintedOver)
{
    const size_t map = 640 * 720 + 2 * PASS_BORDER_BYTES, places[] = {0, PASS_BORDER_BYTES - 1, map - PASS_BORDER_BYTES, map - 1, map + PASS_MAP_BYTES, map + PASS_MAP_BYTES + 639};
    for (size_t place : places) {
        Course run;
        EXPECT_EQ(Course::check(), PASS_FREE);
        run.camera.at_start = [&] { run.camera.area[place] ^= 1; };
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << place;
        EXPECT_EQ(run.pieces, 0u);
        EXPECT_TRUE(run.answer.spoiled.how == PASS_SPOIL_PAINTED && run.answer.spoiled.place == place % PASS_BORDER_BYTES / 4 * 4) << place;
        EXPECT_NE(run.answer.spoiled.wanted, run.answer.spoiled.found);
        EXPECT_EQ(run.answer.open, 0u) << "it is a fault, but nothing is held";
        EXPECT_TRUE(Course::rest(1)) << "the hardware is closed, so the memory goes back";
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_EQ(run.answer.why, PASS_WHY_NOT_CHECKED);
        run.camera.at_start = {};
        run.good_again(&usual().map);
    }
}

// The limit is reached, both answer: the close goes through in the same visit, although the receiver of the reader's stop is gone by then
TEST(PassRun, AStopWithBothAnswersIsClosedAtOnce)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    run.camera.reader_end = run.camera.writer_end = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT);
    EXPECT_EQ(run.answer.open, 0u) << run.text();
    EXPECT_FALSE(run.camera.receiver[PASS_RECEIVER_READER_ANSWER]);
    EXPECT_FALSE(Course::is_open());
    run.camera.reader_end = ReaderEnd;
    run.camera.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

// Who is asked to stop, seen from outside
struct Asked {
    Camera &c;
    U writer = 0, reader_before;
    explicit Asked(Camera &camera) : c(camera), reader_before(camera.count[PASS_RECEIVER_READER_ANSWER])
    {
        c.at_receiver_enter = [this](pass_receiver which) { writer += which == PASS_RECEIVER_WRITER_ANSWER; };
    }
    ~Asked() { c.at_receiver_enter = {}; }
    U reader() const { return c.count[PASS_RECEIVER_READER_ANSWER] - reader_before; }
};

// The limit is reached because one end is missing. The other part has finished long ago: it is not asked (the invented reader would never answer), and
// it is closed as after a good count
TEST(PassRun, APartThatHasFinishedIsNotAskedToStop)
{
    for (bool reader_missing : {true, false}) {
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        (reader_missing ? c.reader_end : c.writer_end) = Never;
        {
            const Asked asked(c);
            EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
            EXPECT_EQ(asked.reader(), reader_missing ? 1u : 0u);
            EXPECT_EQ(asked.writer, reader_missing ? 0u : 1u);
        }
        EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT);
        EXPECT_EQ(run.answer.open, 0u) << "closed at once";
        EXPECT_EQ(c.own_finishes, reader_missing ? 0u : 1u);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        c.reader_end = ReaderEnd;
        c.writer_end = WriterEnd;
        run.good_again(&usual().map);
    }
}

// Both ends come after the limit and before the stop: nobody is asked, nothing is cut, but the count stays cut
TEST(PassRun, BothEndsBetweenTheLimitAndTheStop)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = Never;
    U started = 0;
    c.at_start = [&] {
        started = c.now;
        when(c, [&] { return c.now - started >= 10000; }, [&] {
            c.event_deliver(PASS_RECEIVER_READER_END);
            c.event_deliver(PASS_RECEIVER_WRITER_END);
        });
    };
    {
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
    }
    EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT);
    EXPECT_EQ(run.answer.open, 0u);
    EXPECT_EQ(c.own_finishes, 1u);
    EXPECT_EQ(run.pieces, 0u);
    c.at_start = {};
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

// The reader's end comes after the supply was cut, directly before its question
TEST(PassRun, TheReaderEndsWhileTheSupplyIsCut)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = Never;
    c.at_start = [&] { when(c, [&] { return !c.value(PORT_SELECTOR); }, [&] { c.event_deliver(PASS_RECEIVER_READER_END); }); };
    {
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(asked.reader(), 0u);
        EXPECT_EQ(asked.writer, 1u);
    }
    EXPECT_EQ(run.answer.open, 0u);
    EXPECT_EQ(c.own_finishes, 1u);
    c.at_start = {};
    c.reader_end = ReaderEnd;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

// --- An end of the reader that nobody told us about: somebody else's receiver stood in its place just then ---

void reader_place_take(Camera &c)
{
    c.receiver[PASS_RECEIVER_READER_END] = false;
    c.calm.reader.end_receiver = Foreign;
}
void reader_place_return(Camera &c)
{
    c.calm.reader.end_receiver = 0;
    c.receiver[PASS_RECEIVER_READER_END] = true;
}
// After any count that was refused: first a new check, then counts are good
void clean_count_check(Course &run)
{
    run.camera.at_start = {};
    EXPECT_FALSE(Course::is_open());
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(run.answer.why, PASS_WHY_NOT_CHECKED);
    run.good_again(&usual().map);
}
// It stands there from the start on, and a look sees it. The end of the reader has gone to it when this comes back
void reader_place_held(Course &run)
{
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.visible = [&c] { return c.calm.reader.end_receiver == Foreign; };
    c.at_start = [&c] {
        reader_place_take(c);
        c.taken = true;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
    EXPECT_TRUE(c.reader_finished && !c.count[PASS_RECEIVER_READER_END]) << "the end went to somebody else";
    c.held = true;
    c.written.clear();
}
void still_held_check(const Camera &c)
{
    EXPECT_TRUE(c.written.empty()) << "no write to any unit";
    EXPECT_TRUE(c.area_ours && c.power && c.reader_open && Course::is_open());
    EXPECT_TRUE(c.faults.empty());
}

TEST(PassRun, SomebodyElseStaysAtTheReader)
{
    Course run;
    Camera &c = run.camera;
    reader_place_held(run);
    EXPECT_FALSE(Course::rest(500));
    still_held_check(c);
    c.calm.reader.end_receiver = 0;       // Canon closes the reader
    c.reader_open = c.taken = false;
    c.canon_closed = true;
    EXPECT_TRUE(Course::rest(PASS_LOOKS_FIRST + 1));
    EXPECT_EQ(c.own_finishes, 0u) << "the reader is no longer ours";
    c.held = false;
    clean_count_check(run);
}

TEST(PassRun, TheReadersEndWentToSomebodyElse)
{
    Course run;
    Camera &c = run.camera;
    reader_place_held(run);
    EXPECT_FALSE(Course::rest(40));
    still_held_check(c);
    reader_place_return(c);
    c.taken = false;
    const Asked asked(c);
    EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1)) << "first some good looks";
    still_held_check(c);
    EXPECT_TRUE(Course::rest(1)) << "nobody waits for an answer";
    EXPECT_EQ(asked.reader() + asked.writer, 0u);
    EXPECT_EQ(c.own_finishes, 1u) << "as after a good count";
    c.held = false;
    clean_count_check(run);
}

// The same, but it is gone again before the next look: this count is refused at its time limit, and everything is given back at once
TEST(PassRun, TheReadersEndIsLostAndNoLookSawWhy)
{
    for (U copies : {1u, 4u}) {
        Course run;
        Camera &c = run.camera;
        run.order.count.copies = uint16_t(copies);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.at_start = [&c] {
            reader_place_take(c);
            when(c, [&c] { return c.reader_finished && !c.reader_runs; }, [&c] { reader_place_return(c); });
        };
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT) << "never good: one end was not told";
        EXPECT_EQ(run.answer.open, 0u);
        EXPECT_EQ(run.pieces, 0u);
        EXPECT_EQ(c.count[PASS_RECEIVER_READER_END], 0u);
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
        EXPECT_EQ(c.own_finishes, 1u);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        run.order.count.copies = 1;
        clean_count_check(run);
    }
}

// The reader reads its last line only when the time of the count is over, or after the supply was cut. Its interrupt does not come by itself
void all_read_late(Camera &c, bool after_cut, const std::function<void()> &happens)
{
    c.reader_end = Never;
    c.at_start = [&c, after_cut, happens] {
        const U begun = c.now;
        when(c, [&c, begun, after_cut] { return after_cut ? !c.value(PORT_SELECTOR) : c.now - begun >= 10000; }, [&c, happens] {
            c.reader_read(c.words.reader.last_line + 1);
            happens();
        });
    };
}

// The reader has read all, and the interrupt of its end is still on its way when the count is stopped: the invented reader takes a close before it as a fault
TEST(PassRun, TheInterruptOfTheReadersEndIsWaitedFor)
{
    for (bool after_cut : {false, true})
        for (U late : {1u, 40u, 900u}) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::to_string(late) + (after_cut ? " us, all read after the supply was cut" : " us, all read before"));
            EXPECT_EQ(Course::check(), PASS_FREE);
            U all_read_at = 0;
            all_read_late(c, after_cut, [&c, &all_read_at, late] {
                all_read_at = c.now;
                c.event_add(late, PASS_RECEIVER_READER_END);
            });
            const Asked asked(c);
            EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
            EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT);
            EXPECT_EQ(run.answer.open, 0u);
            EXPECT_EQ(c.count[PASS_RECEIVER_READER_END], 1u) << "the end was told";
            EXPECT_NE(all_read_at, 0u);
            EXPECT_EQ(asked.reader() + asked.writer, 0u);
            EXPECT_EQ(c.own_finishes, 1u);
            EXPECT_TRUE(c.faults.empty()) << run.text();
            c.reader_end = ReaderEnd;
            clean_count_check(run);
        }
}

// Canon takes a part while we wait for that interrupt: nothing is written after it, whoever gets the end
TEST(PassRun, CanonTakesAPartDuringTheWait)
{
    std::vector<Trouble> takes = troubles();
    takes.erase(std::remove_if(takes.begin(), takes.end(), [](const Trouble &t) { return !t.canon_takes; }), takes.end());
    for (const Trouble &trouble : takes)
        for (U variant = 0; variant < 4; variant++) {
            const bool after_cut = variant & 1, writer_runs = variant & 2;          // a writer that still runs would have to be asked to stop
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::string(trouble.name) + (after_cut ? ", supply cut" : "") + (writer_runs ? ", writer runs" : ""));
            EXPECT_EQ(Course::check(), PASS_FREE);
            c.writer_end = writer_runs ? Never : WriterEnd;
            bool begun = false;
            all_read_late(c, after_cut, [&] {
                c.event_add(300, PASS_RECEIVER_READER_END);
                c.at_time_read = [&, all_read_at = c.now] {
                    if (begun || c.now - all_read_at < 100)
                        return;
                    begun = c.taken = true;
                    trouble.begin(c);
                    c.written.clear();
                };
            });
            EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
            EXPECT_TRUE(begun);
            c.held = true;
            EXPECT_FALSE(Course::rest(40));
            EXPECT_TRUE(c.written.empty() && !c.own_finishes) << "no write, no close";
            EXPECT_TRUE(c.area_ours && c.power && c.faults.empty()) << run.text();
            c.at_time_read = {};
            trouble.end(c);
            c.taken = false;
            c.canon_closed = true;
            EXPECT_TRUE(Course::rest(500));
            c.held = false;
            c.reader_end = ReaderEnd;
            c.writer_end = WriterEnd;
            clean_count_check(run);
        }
}

// Canon's handler is late, or it never comes. After 1 ms the stop goes on without the reader: nobody is asked, all else is closed, the area goes back
TEST(PassRun, AnEndThatIsNotServedHoldsTheReaderAlone)
{
    for (bool ever : {true, false}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(ever ? "after 25 ms" : "never");
        EXPECT_EQ(Course::check(), PASS_FREE);
        all_read_late(c, false, [&] {
            if (ever)
                c.event_add(25000, PASS_RECEIVER_READER_END);
        });
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
        EXPECT_EQ(c.value(READER_STATUS), 1u) << "not served yet";
        EXPECT_FALSE(Course::rest(1));
        EXPECT_TRUE(!c.area_ours && c.reader_open && c.power && !c.locked) << "nobody waits for it, and it is back";
        if (!ever) {
            EXPECT_FALSE(Course::rest(1000));
            EXPECT_EQ(c.value(READER_STATUS), 1u);
            EXPECT_TRUE(c.reader_open && c.power);
            c.event_deliver(PASS_RECEIVER_READER_END);
        }
        EXPECT_TRUE(Course::rest(ever ? 3 * PASS_LOOKS_FIRST + 2 : PASS_LOOKS_MOST + 1));
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
        EXPECT_EQ(c.own_finishes, 1u);
        EXPECT_EQ(run.pieces, 0u);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        c.reader_end = ReaderEnd;
        clean_count_check(run);
    }
}

// The end that waited is served while the stop waits for the answer of a writer: all is closed in the same visit
TEST(PassRun, AnEndThatIsServedDuringTheStop)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    all_read_late(c, false, [&c] { c.event_add(1500, PASS_RECEIVER_READER_END); });
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
    EXPECT_EQ(run.answer.open, 0u);
    EXPECT_EQ(c.count[PASS_RECEIVER_READER_END], 1u);
    EXPECT_EQ(c.own_finishes, 1u);
    EXPECT_TRUE(c.faults.empty()) << run.text();
    c.reader_end = ReaderEnd;
    clean_count_check(run);
}

// Any other value of the word, also one directly beside the end: the reader may still be at work, so it is asked, once
TEST(PassRun, AReaderThatHasNotReadAllIsAsked)
{
    for (U place : {0u, 1u, 180u, 359u, 361u}) {              // lines, 0: the word is still as the preparing left it
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.reader_end = Never;
        c.at_start = [&c, place] {
            if (place)
                c.reader_read(place);
        };
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.open, 0u);
        EXPECT_EQ(asked.reader(), 1u) << place;
        EXPECT_EQ(asked.writer, 0u);
        EXPECT_EQ(c.own_finishes, 0u);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        c.reader_end = ReaderEnd;
        clean_count_check(run);
    }
}

constexpr U ProofTicks = 4;               // filling, two ticks more, and the look whether all ones still stand

// The writer does not answer, the request is taken back, and then its own end comes all the same: the good looks begin anew
TEST(PassRun, ALateEndOfTheWriterCountsAfterSomeTicks)
{
    for (U ticks : {0u, 1u, U(PASS_LOOKS_FIRST) - 1}) {       // so many good looks before it comes
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.writer_end = c.writer_answer = Never;
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
        EXPECT_FALSE(Course::rest(ticks));
        c.event_deliver(PASS_RECEIVER_WRITER_END);
        EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST)) << ticks;
        EXPECT_TRUE(c.area_ours && c.power);
        EXPECT_TRUE(Course::rest(1 + ProofTicks)) << ticks;
        EXPECT_EQ(asked.writer, 1u);
        EXPECT_EQ(asked.reader(), 0u);
        c.writer_end = WriterEnd;
        c.writer_answer = WriterAnswer;
        c.at_receiver_enter = {};
        run.good_again(&usual().map);
    }
}

// --- An end of the writer that nobody told us about: only the map in the memory shows it ---

constexpr U MapPlace = 2 * PASS_BORDER_BYTES + 360 * PASS_PICTURE_LINE_BYTES, LastWord = PASS_MAP_BYTES - 4;

void map_word_put(Camera &c, U place, U value) { std::memcpy(&c.area[size_t(MapPlace) + place], &value, 4); }
void writer_place_take(Camera &c)
{
    c.receiver[PASS_RECEIVER_WRITER_END] = false;
    c.calm.writer.receivers[1] = Foreign;
}
void writer_place_return(Camera &c)
{
    c.calm.writer.receivers[1] = 0;
    c.receiver[PASS_RECEIVER_WRITER_END] = true;
}
// The end goes to somebody else, who is gone again before the next look
void writer_end_lost(Camera &c, const std::function<void()> &then = [] {})
{
    c.reads = 0;
    c.at_start = [&c, then] {
        writer_place_take(c);
        when(c, [&c] { return !c.writer_runs; }, [&c, then] {
            writer_place_return(c);
            then();
        });
    };
}
// He stays, and a look sees him
void writer_place_held(Course &run)
{
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.visible = [&c] { return c.calm.writer.receivers[1] == Foreign; };
    c.at_start = [&c] {
        writer_place_take(c);
        c.taken = true;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
    EXPECT_TRUE(!c.writer_runs && !c.count[PASS_RECEIVER_WRITER_END]) << "the end went to somebody else";
    c.held = true;
    c.written.clear();
    c.reads = 0;
}

TEST(PassRun, TheWritersEndIsLostAndNoLookSawWhy)
{
    for (pass_kind kind : {PASS_BRIGHTNESS, PASS_RGB, PASS_YPBPR, PASS_VECTORSCOPE}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(U(kind));
        run.order.count.kind = uint8_t(kind);
        EXPECT_EQ(Course::check(), PASS_FREE);
        writer_end_lost(c);
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.refused, PASS_REFUSED_CUT) << "never good: one end was not told";
        EXPECT_EQ(run.answer.open, 0u);
        EXPECT_EQ(run.pieces, 0u) << "the map is thrown away";
        EXPECT_EQ(c.reads, 128u);
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
        EXPECT_EQ(c.own_finishes, 1u);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        run.order.count.kind = PASS_BRIGHTNESS;
        clean_count_check(run);
    }
}

// Behind byte 480 of a line two kinds never write: whatever stands there says nothing. Before it a word that is left counts
TEST(PassRun, WhichWordsOfTheMapCount)
{
    const struct { pass_kind kind; U place; bool left; } cases[] = {{PASS_BRIGHTNESS, 480, true}, {PASS_RGB, 480, false}, {PASS_YPBPR, LastWord, false},
        {PASS_RGB, 476, true}, {PASS_YPBPR, 127 * 640, true}};
    for (const auto &k : cases) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(std::to_string(k.kind) + " at " + std::to_string(k.place));
        run.order.count.kind = uint8_t(k.kind);
        EXPECT_EQ(Course::check(), PASS_FREE);
        writer_end_lost(c, [&] { map_word_put(c, k.place, 0xFFFFFFFF); });
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(asked.writer, k.left ? 1u : 0u);
        EXPECT_EQ(run.answer.open, 0u);
        run.order.count.kind = PASS_BRIGHTNESS;
        clean_count_check(run);
    }
}

// The writer has told no end and a word of the map is left, so it is asked, and it does not answer. at_work: it has not finished and writes on, until
// its clock is off
void writer_asks_in_vain(Course &run, bool at_work = false)
{
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.writer_answer = Never;
    if (at_work)
        c.writer_end = Never;
    else
        writer_end_lost(c, [&c] { map_word_put(c, LastWord, 0xFFFFFFFF); });
}
void asked_in_vain_end(Course &run)
{
    Camera &c = run.camera;
    c.at_writer_ask = {};
    c.at_writer_asked = {};
    c.at_receiver_enter = {};
    c.at_unlock = {};
    c.read_how = {};
    c.held = false;
    c.writer_end = WriterEnd;
    c.writer_answer = WriterAnswer;
    EXPECT_TRUE(c.faults.empty()) << run.text();
    clean_count_check(run);
}
// It is held after the question, all is closed after the good looks, and now only the area is left
void proof_begins(Course &run)
{
    Camera &c = run.camera;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
    EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST));
    EXPECT_TRUE(c.area_ours && !c.power && !c.locked && !c.value(WRITER_CLOCK)) << run.text();
    c.written.clear();
    c.reads = 0;
}

// Wrong for ever: no answer comes. No request stands when Canon gets its semaphore, our receiver stays in, some good looks follow, then all is closed, and
// the area goes back when it has shown that nobody writes there. An answer that comes in between is served by that receiver
TEST(PassRun, AWriterThatIsAskedInVain)
{
    for (bool at_work : {false, true})
        for (U answer_after : {0u, 1u, 2u}) {                   // ticks after the request was taken back, 0: never
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(answer_after);
            writer_asks_in_vain(run, at_work);
            c.at_unlock = [&] { EXPECT_EQ(c.value(WRITER_STOP), 0u); };
            EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
            EXPECT_TRUE(run.answer.open & PASS_OPEN_PROOF);
            EXPECT_EQ(c.value(WRITER_RESET), UNIT_PULSE);
            EXPECT_TRUE(c.receiver[PASS_RECEIVER_WRITER_ANSWER] && c.value(WRITER_CLOCK) && c.writer_runs == at_work);
            const U reads = c.reads;
            c.held = true;
            c.written.clear();
            if (answer_after)
                c.event_add(answer_after * Tick * 1000 - Tick * 500, PASS_RECEIVER_WRITER_ANSWER);
            EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1)) << "good looks first";
            still_held_check(c);
            EXPECT_FALSE(Course::rest(ProofTicks)) << "then the proof";
            EXPECT_TRUE(c.area_ours && !c.power);
            EXPECT_TRUE(Course::rest(1)) << "no restart";
            EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_ANSWER], answer_after ? 1u : 0u);
            EXPECT_EQ(c.reads, reads + 128) << "the whole place of the map";
            EXPECT_EQ(run.pieces, 0u);
            single_pass_longest longest{};
            single_pass_longest_read(&longest);
            EXPECT_TRUE(longest.writer_ask_us >= 15 && longest.writer_ask_us <= 20) << longest.writer_ask_us;
            asked_in_vain_end(run);
        }
}

// Somebody writes there although the clock of the writer is off: the area stays, for ever if it has to be. Nothing else is held for it. Then right again
TEST(PassRun, TheAreaThatIsStillWrittenInto)
{
    for (U place : {0u, 640u * 70u + 332u, LastWord}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(place);
        writer_asks_in_vain(run, true);
        proof_begins(run);
        for (U tick = 0; tick < 300; tick++) {
            map_word_put(c, place, tick);
            ASSERT_FALSE(single_pass_all_is_closed()) << tick;
            single_pass_door_sleep(Tick);
        }
        EXPECT_TRUE(c.area_ours && !c.power && c.written.empty());
        single_pass_answer other{};
        single_pass_once(&run.order, &other);
        EXPECT_TRUE(other.result == PASS_RESULT_STUCK && other.why == PASS_WHY_NOT_CLOSED && other.open == (PASS_OPEN_AREA | PASS_OPEN_PROOF));
        EXPECT_TRUE(Course::rest(2 * ProofTicks));
        asked_in_vain_end(run);
    }
}

// The proof itself meets trouble, for ever and then not any more: a copy that is refused, one that does not arrive, a camera that switches off between two
TEST(PassRun, TheProofThatCannotBeMade)
{
    enum class What { Fill, Refused, Missed, LastBytesMissed, PowerOff };
    for (What what : {What::Fill, What::Refused, What::Missed, What::LastBytesMissed, What::PowerOff}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(int(what));
        writer_asks_in_vain(run);
        proof_begins(run);
        c.copy_refused = what == What::Fill;
        c.read_how = [&c, what](U read) {
            if (what == What::PowerOff && read % 60 == 0)
                c.calm.power_off = 1;
            const std::map<What, Read> how = {{What::Refused, Read::Refused}, {What::Missed, Read::Missed}, {What::LastBytesMissed, Read::LastBytesMissed}};
            return read % 60 == 0 && how.count(what) ? how.at(what) : Read::Good;
        };
        EXPECT_FALSE(Course::rest(300)) << "wrong for ever";
        EXPECT_TRUE(c.area_ours && c.written.empty());
        c.read_how = {};
        c.copy_refused = false;
        if (what == What::PowerOff) {
            c.reads = 0;
            EXPECT_FALSE(Course::rest(100));
            EXPECT_EQ(c.reads, 0u) << "no copy while it switches off";
            c.calm.power_off = 0;
        }
        EXPECT_TRUE(Course::rest(2 * ProofTicks + 1));
        asked_in_vain_end(run);
    }
}

// A caller of Canon's waits 5 s for the area and then stops the camera. The clock of the writer is off, so the area goes back at once
TEST(PassRun, SomebodyWaitsForTheAreaThatOwesItsProof)
{
    for (bool from_the_start : {false, true}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(from_the_start);
        writer_asks_in_vain(run, true);
        if (from_the_start) {
            c.at_writer_asked = [&c](pass_question) { c.calm.memory.waiting = 1; };
            EXPECT_EQ(run.once(), PASS_RESULT_STUCK);
            EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST)) << "never while the writer is open";
        } else {
            proof_begins(run);
            c.calm.memory.waiting = 1;
        }
        EXPECT_TRUE(c.area_ours && !c.power);
        EXPECT_TRUE(Course::rest(1));
        EXPECT_EQ(c.reads, from_the_start ? c.reads : 0u);
        c.calm.memory.waiting = 0;
        asked_in_vain_end(run);
    }
}

// An event of the writer comes after the question: the good looks begin anew. One that nobody serves gets its tick, then it holds nothing up any more
TEST(PassRun, AnEventWaitsAfterTheQuestion)
{
    for (U event : {2u, 0x20u, 0x40u})
        for (bool served : {true, false})
            for (U waiting : {0u, 1u}) {                        // somebody waits for the area
                Course run;
                Camera &c = run.camera;
                SCOPED_TRACE(std::to_string(event) + (served ? " served" : " for ever") + (waiting ? ", waited for" : ""));
                writer_asks_in_vain(run);
                EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
                c.held = true;
                c.written.clear();
                EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1));
                c.registers[WRITER_EVENTS] = event;
                c.calm.memory.waiting = waiting;
                EXPECT_FALSE(Course::rest(1));
                if (served)
                    c.registers[WRITER_EVENTS] = 0;
                EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1)) << "all of them once more";
                still_held_check(c);
                EXPECT_TRUE(Course::rest(waiting ? 2 : 1 + ProofTicks));
                EXPECT_EQ(c.value(WRITER_EVENTS), 0u);
                c.calm.memory.waiting = 0;
                asked_in_vain_end(run);
            }
}

// What comes between the last whole look and the question: Canon opens the writer. No question then, not one write to it. When it is over, the next stop asks
TEST(PassRun, TheWriterIsNotAsked)
{
    const struct { const char *name; std::function<void(Camera &)> begins, ends; pass_result result; } cases[] = {
        {"receiver", [](Camera &c) { c.calm.writer.receivers[3] = Foreign; }, [](Camera &c) { c.calm.writer.receivers[3] = 0; }, PASS_RESULT_TAKEN},
        {"source", [](Camera &c) { c.registers[WRITER_SOURCE] = 5; }, [](Camera &c) { c.registers[WRITER_SOURCE] = 0; }, PASS_RESULT_TAKEN}
    };
    for (const auto &k : cases)
        for (bool answers : {true, false}) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(k.name);
            writer_asks_in_vain(run, true);
            c.writer_answer = answers ? WriterAnswer : Never;
            c.at_writer_ask = [&] {
                k.begins(c);
                c.taken = k.result == PASS_RESULT_TAKEN;
                c.written.clear();
            };
            EXPECT_EQ(run.once(), k.result) << run.text();
            EXPECT_TRUE(c.written.empty()) << "no question";
            c.at_writer_ask = {};
            c.held = true;
            EXPECT_FALSE(Course::rest(300)) << "wrong for ever";
            still_held_check(c);
            k.ends(c);
            c.taken = c.held = false;
            EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1 + PASS_LOOKS_MOST + ProofTicks));
            EXPECT_TRUE(c.written.count(WRITER_STOP)) << "asked after all";
            asked_in_vain_end(run);
        }
}

// Canon opens the writer for itself directly after the question: it finds no request of ours, whether the writer has answered or not
TEST(PassRun, CanonOpensTheWriterAfterTheQuestion)
{
    for (bool answers : {true, false}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(answers);
        writer_asks_in_vain(run, true);
        c.writer_answer = answers ? WriterAnswer : Never;
        c.at_writer_asked = [&](pass_question question) {
            EXPECT_EQ(question, answers ? PASS_QUESTION_ANSWERED : PASS_QUESTION_TAKEN_BACK);
            EXPECT_EQ(c.value(WRITER_STOP), 0u);
            EXPECT_EQ(c.value(WRITER_EVENTS), 0u);
            all_closed_by_canon(c);
            c.registers[WRITER_CLOCK] = 1;
            c.registers[WRITER_SOURCE] = 5;
            c.calm.writer.receivers[1] = Foreign;
            c.taken = true;
            c.written.clear();
        };
        EXPECT_EQ(run.once(), answers ? PASS_RESULT_TAKEN : PASS_RESULT_STUCK) << run.text();
        c.held = true;
        EXPECT_FALSE(Course::rest(300));
        EXPECT_TRUE(c.written.empty() && c.area_ours) << "the writer is Canon's now, and the area is still ours";
        c.registers[WRITER_CLOCK] = c.registers[WRITER_SOURCE] = 0;
        c.calm.writer.receivers[1] = 0;
        c.taken = false;
        EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
        asked_in_vain_end(run);
    }
}

// Reader and writer are both silent, and before the limit of the reader is over Canon takes a part and closes everything. The area owes its proof all the
// same, for nobody has seen that the writer has stopped
TEST(PassRun, CanonTakesAPartAfterTheQuestion)
{
    const struct { const char *name; std::function<void(Camera &)> takes, ends; } cases[] = {
        {"receiver", [](Camera &c) { c.calm.writer.receivers[3] = Foreign; }, [](Camera &c) { c.calm.writer.receivers[3] = 0; }},
        {"source", [](Camera &c) { c.registers[WRITER_SOURCE] = 5; }, [](Camera &) {}},
        {"cutter", [](Camera &c) { c.registers[CUTTER_SOURCE] = 5; }, [](Camera &) {}},
        {"all closed", [](Camera &c) { all_closed_by_canon(c); }, [](Camera &) {}}
    };
    for (const auto &k : cases)
        for (U later : {0u, 1u, 500u, 990u}) {                  // us after the question
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::string(k.name) + " after " + std::to_string(later));
            writer_asks_in_vain(run, true);
            c.reader_end = c.reader_answer = Never;
            U asked_at = 0;
            const auto take = [&] {
                k.takes(c);
                c.taken = true;
                c.written.clear();
            };
            c.at_writer_asked = [&](pass_question question) {
                EXPECT_EQ(question, PASS_QUESTION_TAKEN_BACK);
                asked_at = c.now;
                if (!later)
                    take();
            };
            c.at_time_read = [&] {
                if (asked_at && !c.taken && c.now - asked_at >= later)
                    take();
            };
            EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
            EXPECT_TRUE(run.answer.open & PASS_OPEN_PROOF && run.answer.open & PASS_OPEN_AREA) << run.text();
            c.at_time_read = {};
            EXPECT_TRUE(c.written.empty());
            k.ends(c);
            all_closed_by_canon(c);
            c.taken = false;
            EXPECT_FALSE(Course::rest(ProofTicks)) << "the proof comes first";
            EXPECT_TRUE(c.area_ours && !c.power) << run.text();
            EXPECT_TRUE(Course::rest(2));
            c.reader_end = ReaderEnd;
            c.reader_answer = 50;
            asked_in_vain_end(run);
        }
}

// --- The writer answers, and Canon's handler serves that late: until then the request stands in the unit ---

// Within the limit the handler gets its time. Later, or never: the answer is ended in the same visit and the request taken back, nothing is held, and nothing
// is left for a handler that comes after all
TEST(PassRun, TheAnswerOfTheWriterIsServedLate)
{
    for (U late : {1u, 300u, 900u, 1500u, 2 * Tick * 1000 + 500, Never})
        for (U waiting : {0u, 1u}) {                            // somebody waits for the area
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::to_string(late) + (waiting ? ", waited for" : ""));
            writer_asks_in_vain(run, true);
            c.writer_answer = WriterAnswer;
            c.handler_late = late;
            c.at_writer_asked = [&c, waiting](pass_question question) {
                EXPECT_EQ(question, PASS_QUESTION_ANSWERED);
                EXPECT_EQ(c.value(WRITER_STOP), 1u) << "until the handler comes";
                c.calm.memory.waiting = waiting;
            };
            U returns = 0;
            c.at_unlock = [&] {
                EXPECT_TRUE(!c.value(WRITER_STOP) && !c.value(WRITER_EVENTS));
                returns++;
            };
            EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
            EXPECT_EQ(run.answer.open, 0u) << "it has answered, so no proof is owed";
            EXPECT_GE(returns, 1u);
            const U served = late < 1000;
            EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_ANSWER], served);
            c.waiting_serve();
            c.time_pass(3 * Tick * 1000);
            EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_ANSWER], served) << "a handler that comes now finds nothing";
            c.calm.memory.waiting = 0;
            c.handler_late = 0;
            asked_in_vain_end(run);
        }
}

// Somebody has taken the event out of the unit, or the request too, but our receiver was not called: ended after the limit all the same
TEST(PassRun, TheAnswerOfTheWriterWentToSomebodyElse)
{
    for (U left : {0u, 1u}) {                                   // the request
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(left);
        writer_asks_in_vain(run, true);
        c.writer_answer = WriterAnswer;
        c.handler_late = Never;
        c.at_writer_asked = [&c, left](pass_question) {
            c.waiting.clear();
            c.registers[WRITER_EVENTS] = 0;
            c.registers[WRITER_STOP] = left;
        };
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.open, 0u);
        c.handler_late = 0;
        asked_in_vain_end(run);
    }
}

// The way is lost before the answer is ended: at the look, or only directly before the piece. No write then. When the way is ours again the answer is
// ended, with an own end of the writer in between too; when Canon has closed everything there is nothing to do
TEST(PassRun, TheWayIsLostWhileTheAnswerWaits)
{
    for (bool in_the_piece : {false, true})
        for (bool canon_closes : {false, true})
            for (bool end_comes : {false, true}) {
                Course run;
                Camera &c = run.camera;
                SCOPED_TRACE(std::to_string(in_the_piece) + std::to_string(canon_closes) + std::to_string(end_comes));
                writer_asks_in_vain(run, true);
                c.writer_answer = WriterAnswer;
                c.handler_late = Never;
                const auto take = [&c] {
                    c.calm.writer.receivers[3] = Foreign;
                    c.taken = true;
                    c.written.clear();
                };
                if (in_the_piece)
                    c.at_events_end = take;
                else
                    c.at_writer_asked = [&take](pass_question) { take(); };
                EXPECT_EQ(run.once(), in_the_piece ? PASS_RESULT_STUCK : PASS_RESULT_TAKEN) << run.text();
                c.at_events_end = {};
                c.at_writer_asked = {};
                c.held = true;
                if (end_comes)
                    c.event_deliver(PASS_RECEIVER_WRITER_END);
                EXPECT_FALSE(Course::rest(300)) << "as long as it is lost";
                still_held_check(c);
                EXPECT_EQ(c.value(WRITER_STOP), 1u);
                c.calm.writer.receivers[3] = 0;
                if (canon_closes) {
                    all_closed_by_canon(c);
                    c.registers[WRITER_EVENTS] = c.registers[WRITER_STOP] = 0;
                }
                c.taken = false;
                EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
                EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_ANSWER], 0u);
                EXPECT_EQ(c.value(WRITER_STOP), 0u);
                c.handler_late = 0;
                asked_in_vain_end(run);
            }
}

// The camera begins to switch off after the question: the answer is ended all the same, for the semaphore goes back
TEST(PassRun, TheCameraSwitchesOffWhileTheAnswerWaits)
{
    Course run;
    Camera &c = run.camera;
    writer_asks_in_vain(run, true);
    c.writer_answer = WriterAnswer;
    c.handler_late = Never;
    c.at_writer_asked = [&c](pass_question) { c.calm.power_off = 1; };
    EXPECT_NE(run.once(), PASS_RESULT_GOOD) << run.text();
    EXPECT_TRUE(!c.value(WRITER_STOP) && !c.value(WRITER_EVENTS) && !c.locked);
    c.at_writer_asked = {};
    c.handler_late = 0;
    c.calm.power_off = 0;
    (void)Course::rest(3 * PASS_LOOKS_MOST);
    c.writer_end = WriterEnd;
    EXPECT_FALSE(Course::is_open());
    EXPECT_EQ(Course::check(), PASS_FREE) << "a look hears that it stays on";
    run.good_again(&usual().map);
    EXPECT_TRUE(c.faults.empty()) << run.text();
}

// The reader is silent as well: the answer is ended at the limit, everything but the reader is closed in the same visit
TEST(PassRun, TheReaderIsSilentAndTheAnswerOfTheWriterWaits)
{
    for (U waiting : {0u, 1u}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(waiting);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.reader_end = c.writer_end = c.reader_answer = Never;
        c.handler_late = Never;
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
        EXPECT_TRUE(!c.value(WRITER_CLOCK) && !c.value(WRITER_STOP) && c.reader_open && c.area_ours);
        EXPECT_FALSE(run.answer.open & PASS_OPEN_PROOF);
        c.calm.memory.waiting = waiting;
        EXPECT_FALSE(Course::rest(1)) << "the reader alone is held";
        EXPECT_FALSE(c.area_ours);
        EXPECT_FALSE(Course::rest(100));
        c.calm.memory.waiting = 0;
        c.event_add(5, PASS_RECEIVER_READER_ANSWER);
        EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
        c.handler_late = 0;
        c.reader_end = ReaderEnd;
        c.reader_answer = 50;
        c.writer_end = WriterEnd;
        run.good_again(&usual().map);
    }
}

// --- The end of the writer waits, and nobody ever serves it ---

// All of it is over in the same visit, with and without somebody who waits, and also when the handler of the answer never comes either. The map is whole, so
// the writer has finished; when the memory cannot be read it is asked
TEST(PassRun, TheEndOfTheWriterIsNeverServed)
{
    for (bool readable : {true, false})
        for (U waiting : {0u, 1u})
            for (bool reader_ends : {true, false}) {
                Course run;
                Camera &c = run.camera;
                SCOPED_TRACE(std::to_string(readable) + std::to_string(waiting) + std::to_string(reader_ends));
                EXPECT_EQ(Course::check(), PASS_FREE);
                c.writer_event_waits = c.handler_late = Never;
                c.reader_end = reader_ends ? ReaderEnd : Never;
                c.at_start = [&c, waiting, readable] {
                    c.calm.memory.waiting = waiting;
                    if (!readable)
                        c.read_how = [](U) { return Read::Refused; };
                };
                const Asked asked(c);
                EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
                EXPECT_EQ(run.answer.open, 0u) << run.text();
                EXPECT_EQ(asked.writer, readable && reader_ends ? 0u : 1u);
                EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_END] + c.count[PASS_RECEIVER_WRITER_ANSWER], 0u);
                EXPECT_TRUE(!c.value(WRITER_EVENTS) && !c.value(WRITER_STOP));
                c.waiting_serve();
                c.writer_event_waits = c.handler_late = 0;
                c.calm.memory.waiting = 0;
                c.reader_end = ReaderEnd;
                asked_in_vain_end(run);
            }
}

// Canon takes the writer while its old event is waited for: nothing is written, nobody is asked
TEST(PassRun, CanonTakesTheWriterWhileAnOldEventWaits)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.writer_event_waits = Never;
    c.reader_end = Never;
    U cut_at = 0;
    c.at_time_read = [&] {
        if (!cut_at && c.reader_used && !c.value(WRITER_SOURCE))
            cut_at = c.now;
        if (cut_at && !c.taken && c.now - cut_at > 500) {
            c.calm.writer.receivers[3] = Foreign;
            c.taken = true;
            c.written.clear();
        }
    };
    const Asked asked(c);
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
    EXPECT_TRUE(c.taken && c.written.empty());
    EXPECT_EQ(asked.writer, 0u);
    c.at_time_read = {};
    c.calm.writer.receivers[3] = 0;
    c.taken = false;
    EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
    c.writer_event_waits = 0;
    c.reader_end = ReaderEnd;
    asked_in_vain_end(run);
}

// --- A reader that never answers: it only reads ---

// For ever: everything else is closed, and there is no new count
void only_reader_held_check(Course &run)
{
    Camera &c = run.camera;
    EXPECT_FALSE(c.area_ours) << "back, and nobody has waited for it";
    EXPECT_FALSE(Course::rest(300)) << "wrong for ever";
    for (U clock : {CUTTER_CLOCK, SCALER_CLOCK, COUNTER_CLOCK, WRITER_CLOCK})
        EXPECT_EQ(c.value(clock), 0u);
    EXPECT_TRUE(c.reader_open && !c.locked);
    single_pass_answer other{};
    single_pass_once(&run.order, &other);
    EXPECT_TRUE(other.result == PASS_RESULT_STUCK && other.why == PASS_WHY_NOT_CLOSED) << "no new count";
    EXPECT_EQ(other.open, U(PASS_OPEN_READER | PASS_OPEN_RECEIVERS | PASS_OPEN_POWER));
    EXPECT_TRUE(c.faults.empty()) << run.text();
}

// It never answers, or nobody serves its end. With a writer that has finished, that answers, or that does not: everything else is closed, and the area goes
// back by itself, after its proof when it owes one. Only the reader is held on, and a new count waits for it
TEST(PassRun, TheAreaDoesNotWaitForTheReader)
{
    enum class Writer { Finished, Answers, Silent };
    for (bool end_waits : {false, true})
        for (Writer writer : {Writer::Finished, Writer::Answers, Writer::Silent}) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::string(end_waits ? "end not served, writer " : "no answer, writer ") + std::to_string(int(writer)));
            EXPECT_EQ(Course::check(), PASS_FREE);
            c.reader_end = c.reader_answer = Never;
            if (end_waits)
                all_read_late(c, false, [] {});
            c.writer_end = writer == Writer::Finished ? WriterEnd : Never;
            c.writer_answer = writer == Writer::Silent ? Never : WriterAnswer;
            EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
            EXPECT_EQ((run.answer.open & PASS_OPEN_PROOF) != 0, writer == Writer::Silent);
            if (writer == Writer::Silent) {
                EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST + ProofTicks));
                EXPECT_TRUE(c.area_ours) << "first the proof";
                EXPECT_FALSE(Course::rest(2));
            } else {
                EXPECT_FALSE(Course::rest(1));
            }
            only_reader_held_check(run);
            c.event_deliver(end_waits ? PASS_RECEIVER_READER_END : PASS_RECEIVER_READER_ANSWER);            // then right
            EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
            c.at_start = {};
            c.reader_end = ReaderEnd;
            c.reader_answer = 50;
            c.writer_end = WriterEnd;
            c.writer_answer = WriterAnswer;
            run.good_again(&usual().map);
        }
}

// The channel is held on, the area is back. Canon opens the channel for itself: nothing is written, and when Canon has closed it the next count is good
TEST(PassRun, CanonOpensTheChannelOfAHeldReader)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.reader_answer = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
    EXPECT_FALSE(Course::rest(2));
    EXPECT_FALSE(c.area_ours);
    reader_place_take(c);
    c.receiver[PASS_RECEIVER_READER_ANSWER] = c.reader_runs = c.reader_open = false;
    c.calm.reader.stop_receiver = 0;
    c.taken = true;
    c.written.clear();
    EXPECT_FALSE(Course::rest(300));
    EXPECT_TRUE(c.written.empty() && c.power) << "it is Canon's";
    c.calm.reader.end_receiver = 0;
    c.registers[READER_ENABLE] = c.registers[READER_STATUS] = 0;
    all_closed_by_canon(c);
    EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
    c.taken = false;
    c.reader_end = ReaderEnd;
    c.reader_answer = 50;
    clean_count_check(run);
}

// Canon closes all of it while the answer of the reader is still waited for: nothing more is written at the limit, and one look proves the close
TEST(PassRun, CanonClosesWhileTheReaderIsSilent)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = c.reader_answer = Never;
    c.at_writer_asked = [&c](pass_question) {
        all_closed_by_canon(c);
        c.taken = true;
        c.written.clear();
    };
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
    EXPECT_TRUE(c.written.empty());
    EXPECT_TRUE(Course::rest(1));
    c.taken = false;
    c.at_writer_asked = {};
    c.reader_end = ReaderEnd;
    c.reader_answer = 50;
    c.writer_end = WriterEnd;
    run.good_again(&usual().map);
}

// Somebody waits from the question on: the area is there long before the 5 s of that caller are over
TEST(PassRun, SomebodyWaitsWhileTheReaderIsSilent)
{
    for (bool writer_answers : {true, false}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(writer_answers);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.reader_end = c.writer_end = c.reader_answer = Never;
        c.writer_answer = writer_answers ? WriterAnswer : Never;
        c.at_writer_asked = [&c](pass_question) { c.calm.memory.waiting = 1; };
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
        U ticks = 0;
        for (; c.area_ours && ticks < 500; ticks++)
            Course::rest(1);
        EXPECT_LE(ticks, 10u);
        EXPECT_TRUE(c.reader_open && c.power && c.faults.empty()) << run.text();
        c.calm.memory.waiting = 0;
        c.at_writer_asked = {};
        c.event_add(5, PASS_RECEIVER_READER_ANSWER);
        EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
        c.reader_end = ReaderEnd;
        c.reader_answer = 50;
        c.writer_end = WriterEnd;
        c.writer_answer = WriterAnswer;
        run.good_again(&usual().map);
    }
}

// Wrong, then right again: somebody else's receiver stands there, and the last word comes only while we wait. Then all closes without a restart
TEST(PassRun, TheWritersEndWentToSomebodyElse)
{
    for (bool word_late : {false, true}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(word_late);
        writer_place_held(run);
        if (word_late)
            map_word_put(c, LastWord, 0xFFFFFFFF);
        EXPECT_FALSE(Course::rest(500));
        still_held_check(c);
        EXPECT_EQ(c.reads, 0u) << "no copy as long as the way is not ours";
        map_word_put(c, LastWord, 0);
        writer_place_return(c);
        c.taken = false;
        const Asked asked(c);
        EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1)) << "first some good looks";
        still_held_check(c);
        EXPECT_TRUE(Course::rest(1)) << "nobody waits for an answer";
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
        EXPECT_EQ(run.pieces, 0u);
        c.held = false;
        clean_count_check(run);
    }
}

// Three times refused or not arrived: as good as a word that is left, so the writer is asked. Once or twice is no reason
TEST(PassRun, APieceOfTheMapThatCannotBeRead)
{
    for (Read bad : {Read::Refused, Read::Missed})
        for (U times : {2u, 3u}) {
            Course run;
            Camera &c = run.camera;
            EXPECT_EQ(Course::check(), PASS_FREE);
            writer_end_lost(c);
            c.read_how = [&](U read) { return read > 9 && read <= 9 + times ? bad : Read::Good; };
            const Asked asked(c);
            EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
            EXPECT_EQ(asked.writer, times < 3 ? 0u : 1u);
            EXPECT_EQ(run.answer.open, 0u);
            c.read_how = {};
            clean_count_check(run);
        }
}

// The copy engine has no right to the memory now, for example in photo mode. The writer is asked without a look at the map, and with its answer all goes
// back at once. Without one the units are closed too; the area waits for the rights to prove itself, or goes to whoever waits for it
TEST(PassRun, NoRightToCopyIsNoReasonToKeepTheMemory)
{
    for (auto word : {&decltype(pass_look::memory)::configuration, &decltype(pass_look::memory)::right_copy_own})
        for (int ends : {0, 1, 2}) {                            // it answers, the rights come back, somebody waits
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(ends);
            const bool answers = !ends;
            const U good = c.calm.memory.*word;
            EXPECT_EQ(Course::check(), PASS_FREE);
            c.writer_answer = answers ? WriterAnswer : Never;
            writer_end_lost(c);
            c.at_unlock = [&] { c.calm.memory.*word = !good; };
            U asked = 0;
            c.at_receiver_enter = [&](pass_receiver which) { asked += which == PASS_RECEIVER_WRITER_ANSWER; };
            EXPECT_EQ(run.once(), answers ? PASS_RESULT_REFUSED : PASS_RESULT_STUCK) << run.text();
            EXPECT_EQ(run.answer.open == 0, answers);
            EXPECT_EQ(Course::rest(300), answers);
            EXPECT_TRUE(c.area_ours == !answers && !c.power);
            EXPECT_EQ(asked, 1u);
            EXPECT_EQ(c.reads, 0u) << "no copy";
            c.at_unlock = {};
            if (ends == 2) {
                c.calm.memory.waiting = 1;
                EXPECT_TRUE(Course::rest(1));
                c.calm.memory.waiting = 0;
            }
            c.calm.memory.*word = good;
            EXPECT_TRUE(Course::rest(ProofTicks));
            asked_in_vain_end(run);
        }
}

// The camera switches off before the map is read: no copy, and no question to the writer. When it stays on after all, it is asked
TEST(PassRun, TheCameraSwitchesOffBeforeTheMapIsRead)
{
    for (bool answers : {true, false}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(answers);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.writer_answer = answers ? WriterAnswer : Never;
        writer_end_lost(c);
        c.at_unlock = [&] { c.calm.power_off = 1; };
        // The writer is asked as in every count, for our user keeps its power. Without its answer only a proof frees the memory, and that needs the engine
        EXPECT_EQ(run.once(), answers ? PASS_RESULT_REFUSED : PASS_RESULT_STUCK) << run.text();
        c.at_unlock = {};
        EXPECT_EQ(c.reads, 0u);
        EXPECT_TRUE(c.written.count(WRITER_STOP));
        EXPECT_EQ(Course::rest(300), answers);
        EXPECT_NE(Course::check(), PASS_FREE) << "no new count while it switches off";
        c.calm.power_off = 0;
        EXPECT_TRUE(Course::rest(3 * PASS_LOOKS_MOST));
        EXPECT_EQ(Course::check(), PASS_FREE) << "a look hears that it stays on";
        c.at_start = {};
        c.writer_answer = WriterAnswer;
        run.good_again(&usual().map);
        EXPECT_TRUE(c.faults.empty()) << run.text();
    }
}

// While the map is read Canon has its semaphore and may take a part: a new look decides, nothing is written before it
TEST(PassRun, CanonTakesAPartWhileTheMapIsRead)
{
    std::vector<Trouble> takes = troubles();
    takes.erase(std::remove_if(takes.begin(), takes.end(), [](const Trouble &t) { return !t.canon_takes; }), takes.end());
    for (const Trouble &trouble : takes) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(trouble.name);
        EXPECT_EQ(Course::check(), PASS_FREE);
        writer_end_lost(c);
        c.read_how = [&](U read) {
            EXPECT_FALSE(c.locked) << "Canon needs it";
            if (read == 100) {
                c.taken = true;
                trouble.begin(c);
                c.written.clear();
            }
            return Read::Good;
        };
        EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
        c.held = true;
        EXPECT_FALSE(Course::rest(40));
        EXPECT_TRUE(c.written.empty() && !c.own_finishes) << "no write, no close";
        EXPECT_TRUE(c.area_ours && c.power && c.faults.empty()) << run.text();
        c.read_how = {};
        trouble.end(c);
        c.taken = false;
        c.canon_closed = true;
        EXPECT_TRUE(Course::rest(500));
        c.held = false;
        clean_count_check(run);
    }
}

// An event of the writer waits for Canon's handler when the map has been read: it gets its time, and then it is ended. The writer has finished, nobody is asked
TEST(PassRun, TheMapIsWholeAndAnEventWaits)
{
    for (bool served : {true, false}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(served);
        EXPECT_EQ(Course::check(), PASS_FREE);
        writer_end_lost(c);
        c.read_how = [&](U read) {
            if (read == 128) {
                c.registers[WRITER_EVENTS] = 2;
                if (served)
                    c.events.push_back({c.now + 700, 101});     // the handler
            }
            return Read::Good;
        };
        const Asked asked(c);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << run.text();
        EXPECT_EQ(run.answer.open, 0u);
        EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_END], U(served));
        EXPECT_EQ(asked.reader() + asked.writer, 0u);
        c.read_how = {};
        clean_count_check(run);
    }
}

// The semaphore is not to be had when the stop comes back from the memory: held, and then the whole way once more
TEST(PassRun, TheSemaphoreIsGoneAfterTheMemory)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    writer_end_lost(c);
    c.read_how = [&](U) { c.lock_refused = true; return Read::Good; };
    const Asked asked(c);
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
    EXPECT_EQ(run.answer.why, PASS_WHY_SEMAPHORE);
    c.held = true;
    c.written.clear();
    EXPECT_FALSE(Course::rest(300));
    still_held_check(c);
    c.read_how = {};
    c.lock_refused = false;
    EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
    EXPECT_EQ(asked.reader() + asked.writer, 0u);
    c.held = false;
    clean_count_check(run);
}

// The call is over: the buffer of the order is the caller's again, and the map is read all the same
TEST(PassRun, TheMapIsReadIntoABufferOfOurOwn)
{
    Course run;
    Camera &c = run.camera;
    writer_place_held(run);
    writer_place_return(c);
    c.taken = false;
    run.buffer.fill(0x5A5A5A5A);
    EXPECT_TRUE(Course::rest(PASS_LOOKS_FIRST));
    EXPECT_EQ(c.reads, 128u);
    EXPECT_EQ(std::count(run.buffer.begin(), run.buffer.end(), 0x5A5A5A5Au), long(run.buffer.size()));
    c.held = false;
    clean_count_check(run);
}

// --- Somebody takes the source of a unit away and leaves its clock on for ever ---

const struct Bare { const char *name; U clock, control, source, number; } bare_units[] = {
    {"cutter", CUTTER_CLOCK, CUTTER_CONTROL, CUTTER_SOURCE, CUTTER_SIZE},
    {"scaler", SCALER_CLOCK, SCALER_CONTROL, SCALER_SOURCE, SCALER_LAST_COLUMN},
    {"counter", COUNTER_CLOCK, COUNTER_CONTROL, COUNTER_SOURCE, COUNTER_TO_RGB + 8},
    {"writer", WRITER_CLOCK, WRITER_CONTROL, WRITER_SOURCE, WRITER_ADDRESS}
};

// Nobody else would ever switch it off, so we do: after the good looks, and a writer without its end is asked to stop first, once
TEST(PassRun, AUnitWithoutItsSourceIsClosedByUs)
{
    for (const Bare &unit : bare_units)
        for (bool ends : {true, false}) {
            Course run;
            Camera &c = run.camera;
            SCOPED_TRACE(std::string(unit.name) + (ends ? " with its end" : " without"));
            EXPECT_EQ(Course::check(), PASS_FREE);
            if (!ends)
                c.reader_end = c.writer_end = Never;
            c.at_start = [&] { c.registers[unit.source] = 0; };
            {
                const Asked asked(c);
                EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
                EXPECT_EQ(run.pieces, 0u) << "a map without a link is worth nothing";
                EXPECT_FALSE(Course::rest(PASS_LOOKS_FIRST - 1)) << "first some good looks";
                EXPECT_EQ(asked.writer, 0u);
                EXPECT_NE(c.value(unit.clock), 0u);
                EXPECT_TRUE(Course::rest(2));
                EXPECT_EQ(asked.reader(), ends ? 0u : 1u);
                EXPECT_EQ(asked.writer, ends ? 0u : 1u);
            }
            EXPECT_EQ(c.value(unit.clock), 0u);
            c.at_start = {};
            c.reader_end = ReaderEnd;
            c.writer_end = WriterEnd;
            run.good_again(&usual().map);
        }
}

// Neither its answer nor its end: it is asked once, the request is taken back at the limit, and after some good looks all is closed
TEST(PassRun, AWriterWithoutItsSourceThatNeverAnswers)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.writer_end = c.writer_answer = Never;
    c.at_start = [&] { c.registers[WRITER_SOURCE] = 0; };
    const Asked asked(c);
    EXPECT_EQ(run.once(), PASS_RESULT_TAKEN);
    EXPECT_TRUE(c.area_ours && c.power && c.value(WRITER_CLOCK));
    EXPECT_TRUE(Course::rest(400));
    EXPECT_EQ(asked.writer, 1u);
    EXPECT_EQ(c.value(WRITER_STOP), 0u);
    c.at_start = {};
    c.at_receiver_enter = {};
    c.writer_end = WriterEnd;
    c.writer_answer = WriterAnswer;
    run.good_again(&usual().map);
}

// The same, but another word of the unit has changed too: somebody else has it open. No write, until he has closed it
TEST(PassRun, AUnitWithoutItsSourceThatSomebodyElseHas)
{
    for (const Bare &unit : bare_units) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(unit.name);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.at_start = [&] {
            c.registers[unit.source] = 0;
            c.registers[unit.number] ^= 0x01000000;
            c.taken = true;
        };
        EXPECT_EQ(run.once(), PASS_RESULT_TAKEN);
        c.written.clear();
        EXPECT_FALSE(Course::rest(300));
        EXPECT_TRUE(c.written.empty());
        EXPECT_TRUE(c.faults.empty()) << run.text();
        unit_closed_by_canon(c, unit.clock, unit.control, unit.source);
        c.taken = false;
        c.canon_closed = true;
        EXPECT_TRUE(Course::rest(100));
        c.at_start = {};
        run.good_again(&usual().map);
    }
}

// Between the links and the start a missing source is no matter of closing: nothing is started
TEST(PassRun, NoStartWithoutALink)
{
    for (const Bare &unit : bare_units) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(unit.name);
        EXPECT_EQ(Course::check(), PASS_FREE);
        when(c, [&] { return c.receiver[PASS_RECEIVER_READER_END] && c.reader_clean; }, [&] { c.registers[unit.source] = 0; });
        EXPECT_EQ(run.once(), PASS_RESULT_TAKEN) << run.text();
        EXPECT_FALSE(c.reader_used);
        EXPECT_TRUE(Course::rest(PASS_LOOKS_FIRST + 1));
        run.good_again(&usual().map);
    }
}

// An event of the writer around the moment in which its receivers go out: before the look it is served, after it it is acknowledged
TEST(PassRun, AnEventOfTheWriterAtTheLastMoment)
{
    for (bool before : {true, false}) {
        Course run;
        Camera &c = run.camera;
        EXPECT_EQ(Course::check(), PASS_FREE);
        U moments = 0;
        const auto event = [&] {
            c.registers[WRITER_EVENTS] = 2;
            c.events.push_back({c.now + 20, 101});            // the interrupt itself
        };
        c.at_last_moment = [&] {
            if (!moments++ && !before)
                event();
        };
        if (before)                       // as soon as both ends are there
            c.at_time_read = [&] {
                if (c.count[PASS_RECEIVER_READER_END] && c.count[PASS_RECEIVER_WRITER_END]) {
                    c.at_time_read = {};
                    event();
                }
            };
        EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
        EXPECT_EQ(moments, 1u);
        EXPECT_EQ(c.count[PASS_RECEIVER_WRITER_END], before ? 2u : 1u);
        c.time_pass(100);
        EXPECT_TRUE(c.faults.empty()) << run.text();
        c.at_last_moment = {};
        run.good_again(&usual().map);
    }
}

TEST(PassRun, PartnerOfTheReaderIsWrongAtAStop)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    run.camera.reader_end = Never;
    run.camera.at_start = [&] { run.camera.calm.reader.partner = 0x3B; };
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK);
    EXPECT_FALSE(Course::rest(300));
    run.camera.calm.reader.partner = READER_PARTNER_VALUE;
    EXPECT_TRUE(Course::rest(1000));
    run.camera.at_start = {};
    run.camera.reader_end = ReaderEnd;
    run.good_again(&usual().map);
}

TEST(PassRun, SwitchingOffWhileAPartIsHeld)
{
    Course run;
    EXPECT_EQ(Course::check(), PASS_FREE);
    run.camera.reader_end = run.camera.reader_answer = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK);
    run.camera.held = true;
    run.camera.calm.power_off = 1;
    EXPECT_FALSE(Course::rest(500)) << "no look, no register";
    EXPECT_TRUE(run.camera.faults.empty()) << run.text();
    run.camera.event_add(1, PASS_RECEIVER_READER_ANSWER);
    EXPECT_FALSE(Course::rest(100));
    run.camera.calm.power_off = 0;        // it does not after all
    EXPECT_TRUE(Course::rest(100));
    run.camera.held = false;
    run.camera.reader_end = ReaderEnd;
    run.good_again(&usual().map);
}

// Canon reports a fault for its return: nobody knows who has it. It is not given back twice. It is taken anew: that never works, then it does
TEST(PassRun, ASemaphoreWhoseReturnFails)
{
    enum { AtTheEnd, AtAHold, BeforeTheMemoryIsRead };
    for (int when_lost : {AtTheEnd, AtAHold, BeforeTheMemoryIsRead}) {
        Course run;
        Camera &c = run.camera;
        SCOPED_TRACE(when_lost);
        EXPECT_EQ(Course::check(), PASS_FREE);
        c.unlock_fails = true;
        c.at_unlock = [&c] { c.lock_refused = true; };
        if (when_lost == AtAHold)
            c.reader_end = c.reader_answer = Never;
        if (when_lost == BeforeTheMemoryIsRead)
            writer_end_lost(c);
        EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
        EXPECT_TRUE(run.answer.open & PASS_OPEN_SEMAPHORE_LOST);
        if (when_lost == AtAHold)
            c.event_add(1, PASS_RECEIVER_READER_ANSWER);
        c.written.clear();
        EXPECT_FALSE(Course::rest(300)) << "wrong for ever";
        EXPECT_TRUE(c.power && !c.locked && c.written.empty() && Course::is_open());
        EXPECT_EQ(c.area_ours, when_lost == BeforeTheMemoryIsRead) << "only the writer needs it";
        c.lock_refused = false;
        c.at_unlock = {};
        EXPECT_FALSE(Course::rest(500)) << "it is ours again, and its return fails once more";
        c.unlock_fails = false;                                 // then right
        EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
        c.reader_end = ReaderEnd;
        c.reader_answer = 50;
        c.at_start = {};
        run.good_again(&usual().map);
    }
}
// The reader has answered a stop in an earlier count. That old answer says nothing about a reader of this one whose end nobody serves
TEST(PassRun, AnOldAnswerOfTheReaderIsNoAnswer)
{
    Course run;
    Camera &c = run.camera;
    EXPECT_EQ(Course::check(), PASS_FREE);
    c.reader_end = c.writer_end = Never;
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_GT(c.count[PASS_RECEIVER_READER_ANSWER], 0u);
    EXPECT_TRUE(Course::rest(10));
    c.writer_end = WriterEnd;
    EXPECT_EQ(Course::check(), PASS_FREE);
    all_read_late(c, false, [] {});
    EXPECT_EQ(run.once(), PASS_RESULT_STUCK) << run.text();
    EXPECT_TRUE(c.reader_open) << "its end still waits for Canon's handler";
    c.event_deliver(PASS_RECEIVER_READER_END);
    EXPECT_TRUE(Course::rest(PASS_LOOKS_MOST + 1));
    EXPECT_TRUE(c.faults.empty()) << run.text();
    c.at_start = {};
    c.reader_end = ReaderEnd;
    run.good_again(&usual().map);
}

// Canon opens a unit between the look and our claim: nothing of ours is written into it
TEST(PassRun, AUnitThatCanonHasJustOpenedIsNotWritten)
{
    const std::pair<U, U> parts[] = {{CUTTER_SOURCE, PASS_OPEN_CUTTER}, {SCALER_SOURCE, PASS_OPEN_SCALER}, {COUNTER_SOURCE, PASS_OPEN_COUNTER},
                                     {WRITER_SOURCE, PASS_OPEN_WRITER}, {PORT_SELECTOR, PASS_OPEN_PORT}};
    for (const auto &[source, part] : parts) {
        SCOPED_TRACE(::testing::Message() << std::hex << source);
        pass_units units{};
        Course run;
        Camera &c = run.camera;
        c.registers[source] = 9;
        c.written.clear();
        c.power = true;
        EXPECT_FALSE(single_pass_units_part_open(&units, part));
        EXPECT_TRUE(c.written.empty());
        EXPECT_FALSE(c.quiet) << "the interrupts are on again";
    }
}
} // namespace
