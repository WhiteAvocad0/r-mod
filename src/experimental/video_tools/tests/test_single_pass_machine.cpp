// SPDX-License-Identifier: GPL-2.0-or-later
//
// The machine of one count: every state with every event, what is open in each of them, and that it always arrives at REST once the cause is gone.
// Real: single_pass_machine.c, it only calculates.
// Mocks: none.
// Limits: every state with every event, faults that come back several times, good looks that are not in a row.
#include "support/single_pass_gtest.h"
#include <deque>
#include <tuple>
extern "C" {
#include "single_pass_machine.h"
}

namespace {
using U = uint32_t;
using Step = pass_step;

auto key(const Step &s) { return std::make_tuple(s.open, U(s.state), U(s.broken_off), U(s.result), U(s.refused), U(s.doubt), s.power_off, s.looks, s.looks_wanted); }
bool operator==(const Step &a, const Step &b) { return key(a) == key(b); }
std::string text_of(const Step &s)
{
    return "state " + std::to_string(s.state) + " open " + std::to_string(s.open) + " broken off " + std::to_string(s.broken_off) + " result " +
           std::to_string(s.result) + " doubt " + std::to_string(s.doubt) + " looks " + std::to_string(s.looks) + "/" + std::to_string(s.looks_wanted);
}
Step after(Step s, std::initializer_list<pass_event> events)
{
    for (pass_event e : events)
        s = single_pass_machine_advance(s, e);
    return s;
}
constexpr U Held = PASS_OPEN_AREA | PASS_OPEN_POWER | PASS_OPEN_SEMAPHORE;

// Each state as the normal course reaches it, the four beside it by the nearest fault
Step in_state(pass_state state)
{
    static const std::vector<pass_event> way = {PASS_EVENT_ORDER, PASS_EVENT_GRANTED, PASS_EVENT_DONE, PASS_EVENT_POWERED, PASS_EVENT_LOCKED, PASS_EVENT_DONE,
        PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_UNLOCKED,
        PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE};
    if (state == PASS_STATE_GRANT_OWED)
        return after(in_state(PASS_STATE_AREA), {PASS_EVENT_LIMIT});
    if (state == PASS_STATE_STOP)
        return after(in_state(PASS_STATE_RUN), {PASS_EVENT_LIMIT});
    if (state == PASS_STATE_MEMORY)
        return after(in_state(PASS_STATE_STOP), {PASS_EVENT_SILENT});
    if (state == PASS_STATE_HELD)
        return after(in_state(PASS_STATE_CLOSE), {PASS_EVENT_NO});
    if (state == PASS_STATE_ONES)
        return after(in_state(PASS_STATE_STOP), {PASS_EVENT_UNANSWERED, PASS_EVENT_LIMIT, PASS_EVENT_UNLOCKED, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD,
            PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOCKED, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_UNLOCKED, PASS_EVENT_DONE});
    Step s{}, last{};
    for (size_t i = 0; i < way.size() && !(s.state == state && last.state != state) && state != PASS_STATE_REST; i++) {
        last = s;
        s = single_pass_machine_advance(s, way[i]);
        if (s.state == PASS_STATE_EMPTY || s.state == PASS_STATE_SET)       // each with the parts that are touched in it
            s = single_pass_machine_part_open(s, s.state == PASS_STATE_EMPTY ? PASS_OPEN_UNITS : PASS_OPEN_RECEIVERS);
    }
    return state == PASS_STATE_LOOK ? after(s, {PASS_EVENT_POWERED, PASS_EVENT_LOCKED}) : s;
}

// What a world without a fault answers
pass_event friendly(const Step &s)
{
    switch (s.state) {
    case PASS_STATE_REST:
    case PASS_STATE_AREA:
    case PASS_STATE_GRANT_OWED:
        return PASS_EVENT_GRANTED;
    case PASS_STATE_LOOK:
        return !(s.open & PASS_OPEN_POWER) ? PASS_EVENT_POWERED : !(s.open & PASS_OPEN_SEMAPHORE) ? PASS_EVENT_LOCKED : PASS_EVENT_DONE;
    case PASS_STATE_UNLOCK:
    case PASS_STATE_MEMORY:
        return s.open & PASS_OPEN_SEMAPHORE ? PASS_EVENT_UNLOCKED : PASS_EVENT_DONE;
    case PASS_STATE_STOP:
        if (!(s.open & (PASS_OPEN_SEMAPHORE | PASS_OPEN_SEMAPHORE_LOST)))
            return PASS_EVENT_LOCKED;
        return s.open & PASS_OPEN_SEMAPHORE ? PASS_EVENT_DONE : PASS_EVENT_NO;
    case PASS_STATE_HELD:
        if (s.open & PASS_OPEN_SEMAPHORE)
            return PASS_EVENT_UNLOCKED;
        return single_pass_machine_may_resume(&s) ? PASS_EVENT_LOCKED : PASS_EVENT_LOOK_GOOD;
    default:
        return PASS_EVENT_DONE;
    }
}
U events_to_rest(Step &s, U most)
{
    U n = 0;
    for (; s.state != PASS_STATE_REST && n < most; n++)
        s = single_pass_machine_advance(s, friendly(s));
    return n;
}

// Every step that any order of events can reach
const std::vector<Step> &reachable()
{
    static std::vector<Step> all;
    if (!all.empty())
        return all;
    std::set<decltype(key(Step{}))> seen;
    std::deque<Step> todo = {Step{}};
    seen.insert(key(Step{}));
    while (!todo.empty()) {
        const Step s = todo.front();
        todo.pop_front();
        all.push_back(s);
        std::vector<Step> next;
        next.reserve(PASS_EVENTS + 8);
        for (U e = 0; e < PASS_EVENTS; e++)
            next.push_back(single_pass_machine_advance(s, pass_event(e)));
        for (U part : {U(PASS_OPEN_READER), U(PASS_OPEN_WRITER | PASS_OPEN_RECEIVERS), U(PASS_OPEN_HARDWARE), U(PASS_OPEN_AREA | PASS_OPEN_POWER)})
{
            next.push_back(single_pass_machine_part_open(s, part));
            next.push_back(single_pass_machine_part_close(s, part));
        }
        for (const Step &n : next)
            if (seen.insert(key(n)).second)
                todo.push_back(n);
    }
    return all;
}

TEST(PassMachine, NormalCourse)
{
    const std::vector<std::pair<pass_state, U>> course = {{PASS_STATE_AREA, PASS_OPEN_QUESTION}, {PASS_STATE_PICTURE, PASS_OPEN_AREA},
        {PASS_STATE_LOOK, Held}, {PASS_STATE_EMPTY, Held | PASS_OPEN_UNITS}, {PASS_STATE_LOOK_AGAIN, Held | PASS_OPEN_UNITS},
        {PASS_STATE_SET, Held | PASS_OPEN_HARDWARE}, {PASS_STATE_RUN, Held | PASS_OPEN_HARDWARE}, {PASS_STATE_CLOSE, Held | PASS_OPEN_HARDWARE},
        {PASS_STATE_PROVE, Held | PASS_OPEN_HARDWARE}, {PASS_STATE_UNLOCK, Held}, {PASS_STATE_MAP, PASS_OPEN_AREA}, {PASS_STATE_RETURN, PASS_OPEN_AREA}};
    for (const auto &[state, open] : course) {
        const Step s = in_state(state);
        EXPECT_EQ(s.state, state);
        EXPECT_EQ(s.open, open) << state;
    }
    Step s = in_state(PASS_STATE_AREA);
    events_to_rest(s, 100);
    EXPECT_TRUE(s.state == PASS_STATE_REST && s.open == 0 && s.result == PASS_RESULT_GOOD && s.refused == PASS_REFUSED_NOT);
}

// Where an event leads from a state: named one by one, or by the groups below
pass_state wanted_after(pass_state state, pass_event event)
{
    using S = pass_state;
    using E = pass_event;
    static const std::map<std::pair<S, E>, S> moves = {
        {{PASS_STATE_REST, PASS_EVENT_ORDER}, PASS_STATE_AREA}, {{PASS_STATE_REST, PASS_EVENT_GRANTED}, PASS_STATE_RETURN},
        {{PASS_STATE_AREA, PASS_EVENT_GRANTED}, PASS_STATE_PICTURE}, {{PASS_STATE_AREA, PASS_EVENT_NO}, PASS_STATE_REST},
        {{PASS_STATE_AREA, PASS_EVENT_LIMIT}, PASS_STATE_GRANT_OWED}, {{PASS_STATE_AREA, PASS_EVENT_STOP_WANTED}, PASS_STATE_GRANT_OWED},
        {{PASS_STATE_AREA, PASS_EVENT_LIVE_VIEW_ENDS}, PASS_STATE_GRANT_OWED}, {{PASS_STATE_AREA, PASS_EVENT_POWER_OFF}, PASS_STATE_GRANT_OWED},
        {{PASS_STATE_PICTURE, PASS_EVENT_DONE}, PASS_STATE_LOOK}, {{PASS_STATE_PICTURE, PASS_EVENT_NO}, PASS_STATE_RETURN},
        {{PASS_STATE_PICTURE, PASS_EVENT_LIMIT}, PASS_STATE_RETURN}, {{PASS_STATE_PICTURE, PASS_EVENT_STOP_WANTED}, PASS_STATE_RETURN},
        {{PASS_STATE_PICTURE, PASS_EVENT_LIVE_VIEW_ENDS}, PASS_STATE_RETURN}, {{PASS_STATE_PICTURE, PASS_EVENT_POWER_OFF}, PASS_STATE_RETURN},
        {{PASS_STATE_LOOK, PASS_EVENT_DONE}, PASS_STATE_EMPTY}, {{PASS_STATE_LOOK, PASS_EVENT_NO}, PASS_STATE_UNLOCK},
        {{PASS_STATE_LOOK, PASS_EVENT_LIMIT}, PASS_STATE_UNLOCK}, {{PASS_STATE_LOOK, PASS_EVENT_STOP_WANTED}, PASS_STATE_UNLOCK},
        {{PASS_STATE_LOOK, PASS_EVENT_LIVE_VIEW_ENDS}, PASS_STATE_UNLOCK}, {{PASS_STATE_LOOK, PASS_EVENT_POWER_OFF}, PASS_STATE_UNLOCK},
        {{PASS_STATE_EMPTY, PASS_EVENT_DONE}, PASS_STATE_LOOK_AGAIN}, {{PASS_STATE_LOOK_AGAIN, PASS_EVENT_DONE}, PASS_STATE_SET},
        {{PASS_STATE_SET, PASS_EVENT_DONE}, PASS_STATE_RUN},
        {{PASS_STATE_RUN, PASS_EVENT_DONE}, PASS_STATE_CLOSE}, {{PASS_STATE_RUN, PASS_EVENT_LIMIT}, PASS_STATE_STOP},
        {{PASS_STATE_RUN, PASS_EVENT_TAKEN}, PASS_STATE_HELD},
        {{PASS_STATE_ONES, PASS_EVENT_DONE}, PASS_STATE_RETURN}, {{PASS_STATE_ONES, PASS_EVENT_AREA_WANTED}, PASS_STATE_RETURN},
        {{PASS_STATE_STOP, PASS_EVENT_SILENT}, PASS_STATE_MEMORY}, {{PASS_STATE_MEMORY, PASS_EVENT_DONE}, PASS_STATE_STOP},
        {{PASS_STATE_STOP, PASS_EVENT_DONE}, PASS_STATE_CLOSE}, {{PASS_STATE_CLOSE, PASS_EVENT_DONE}, PASS_STATE_PROVE},
        {{PASS_STATE_PROVE, PASS_EVENT_DONE}, PASS_STATE_UNLOCK},
        {{PASS_STATE_UNLOCK, PASS_EVENT_UNLOCK_FAILED}, PASS_STATE_RETURN},
        {{PASS_STATE_MAP, PASS_EVENT_DONE}, PASS_STATE_RETURN}, {{PASS_STATE_MAP, PASS_EVENT_NO}, PASS_STATE_RETURN},
        {{PASS_STATE_MAP, PASS_EVENT_LIMIT}, PASS_STATE_RETURN},
        {{PASS_STATE_RETURN, PASS_EVENT_DONE}, PASS_STATE_REST}, {{PASS_STATE_GRANT_OWED, PASS_EVENT_GRANTED}, PASS_STATE_RETURN},
        {{PASS_STATE_GRANT_OWED, PASS_EVENT_ANSWER_LOST}, PASS_STATE_REST}
    };
    static const std::set<S> up = {PASS_STATE_EMPTY, PASS_STATE_LOOK_AGAIN, PASS_STATE_SET}, down = {PASS_STATE_MEMORY, PASS_STATE_STOP, PASS_STATE_CLOSE, PASS_STATE_PROVE};
    static const std::set<E> refusals = {PASS_EVENT_NO, PASS_EVENT_LIMIT, PASS_EVENT_STOP_WANTED, PASS_EVENT_LIVE_VIEW_ENDS, PASS_EVENT_POWER_OFF};
    static const std::set<E> breaks = {PASS_EVENT_NO, PASS_EVENT_LIMIT, PASS_EVENT_TAKEN};
    if (state == PASS_STATE_MEMORY && refusals.count(event))
        return state;                     // it only reads, and goes on whatever it finds
    if ((up.count(state) && event == PASS_EVENT_TAKEN) || (down.count(state) && breaks.count(event)))
        return PASS_STATE_HELD;
    if (up.count(state) && refusals.count(event))
        return PASS_STATE_CLOSE;
    const auto move = moves.find({state, event});
    return move != moves.end() ? move->second : state;
}

TEST(PassMachine, EveryStateWithEveryEvent)
{
    const std::set<pass_event> noted = {PASS_EVENT_EXTRA_END, PASS_EVENT_POWER_OFF, PASS_EVENT_UNLOCKED, PASS_EVENT_LOCKED, PASS_EVENT_UNLOCK_FAILED,
        PASS_EVENT_UNANSWERED};
    for (U s = 0; s < PASS_STATES; s++)
        for (U e = 0; e < PASS_EVENTS; e++) {
            const auto state = pass_state(s);
            const auto event = pass_event(e);
            const pass_state want = wanted_after(state, event);
            const Step before = in_state(state), now = single_pass_machine_advance(before, event);
            EXPECT_EQ(before.state, state);
            EXPECT_EQ(now.state, want) << "state " << s << " event " << e;
            if (want == state && !noted.count(event)) {
                EXPECT_TRUE(now == before) << "an event that means nothing changes nothing: " << text_of(before) << " event " << e;
            }
            if (event == PASS_EVENT_UNANSWERED) {
                EXPECT_EQ(now.open, before.open | (state == PASS_STATE_STOP ? U(PASS_OPEN_PROOF) : 0)) << s;
            }
        }
}

// What must be open, and what must not, in the states with the hardware
void hardware_check(const Step &s)
{
    const U hardware = s.open & PASS_OPEN_HARDWARE, lost = s.open & PASS_OPEN_SEMAPHORE_LOST;
    const std::string what = text_of(s);
    if (hardware) {
        ASSERT_TRUE(s.open & PASS_OPEN_POWER) << "a part without power: " << what;
        ASSERT_TRUE(s.open & PASS_OPEN_AREA || !(s.open & PASS_OPEN_WRITER)) << "the writer without memory: " << what;
    }
    const std::set<pass_state> without = {PASS_STATE_HELD, PASS_STATE_MEMORY, PASS_STATE_STOP, PASS_STATE_RETURN, PASS_STATE_ONES};
    if (hardware && !without.count(s.state)) {
        ASSERT_TRUE(s.open & PASS_OPEN_SEMAPHORE) << "a stop asks for it itself when it comes back from the memory: " << what;
    }
    if (s.state == PASS_STATE_HELD) {
        ASSERT_TRUE(hardware || (s.broken_off == PASS_STATE_UNLOCK && !(s.open & PASS_OPEN_AREA))) << "the area stays only for a part: " << what;
        ASSERT_TRUE(s.broken_off == PASS_STATE_STOP || s.broken_off == PASS_STATE_CLOSE || s.broken_off == PASS_STATE_UNLOCK) << what;
    }
    if (lost) {
        const std::set<pass_state> may = {PASS_STATE_HELD, PASS_STATE_RETURN, PASS_STATE_ONES, PASS_STATE_MEMORY, PASS_STATE_STOP};
        ASSERT_TRUE(may.count(s.state) && !(s.open & PASS_OPEN_SEMAPHORE)) << "lost until it is taken anew: " << what;
    }
    if (single_pass_machine_may_resume(&s)) {
        ASSERT_TRUE(!s.power_off && !(s.open & PASS_OPEN_SEMAPHORE) && s.looks_wanted >= PASS_LOOKS_FIRST) << what;
    }
}
// The same for the states without it
void memory_check(const Step &s)
{
    const U proof = s.open & PASS_OPEN_PROOF;
    const std::string what = text_of(s);
    if (s.state == PASS_STATE_REST) {
        ASSERT_EQ(s.open, 0u) << what;
    }
    if (s.state == PASS_STATE_GRANT_OWED || s.state == PASS_STATE_AREA) {
        ASSERT_EQ(s.open, U(PASS_OPEN_QUESTION)) << what;
    }
    if (s.state == PASS_STATE_MAP || s.state == PASS_STATE_PICTURE) {
        ASSERT_EQ(s.open, U(PASS_OPEN_AREA)) << "nothing uses it any more: " << what;
    }
    if (s.state == PASS_STATE_RETURN) {
        ASSERT_EQ(s.open & (PASS_OPEN_AREA | PASS_OPEN_WRITER | PASS_OPEN_SEMAPHORE), U(PASS_OPEN_AREA)) << "nobody writes into it any more: " << what;
    }
    if (proof) {
        ASSERT_TRUE(s.open & PASS_OPEN_AREA) << "a proof of nothing: " << what;
    }
    if (s.state == PASS_STATE_ONES) {
        ASSERT_TRUE(proof && !(s.open & (PASS_OPEN_WRITER | PASS_OPEN_SEMAPHORE | PASS_OPEN_QUESTION))) << what;
    }
    if (s.state == PASS_STATE_MAP) {
        ASSERT_TRUE(s.result == PASS_RESULT_GOOD && s.doubt != PASS_DOUBT_BEFORE) << "an extra end that comes now is for the next count: " << what;
    }
}
// What may change with one event
void event_check(const Step &s, U e)
{
    const U hardware = s.open & PASS_OPEN_HARDWARE;
    const std::string what = text_of(s);
    const Step n = single_pass_machine_advance(s, pass_event(e));
    if (hardware && !(n.open & PASS_OPEN_HARDWARE)) {
        ASSERT_TRUE(s.state == PASS_STATE_PROVE && e == PASS_EVENT_DONE) << "only the proof closes: " << what << " event " << e;
    }
    if (s.open & PASS_OPEN_SEMAPHORE && !(n.open & PASS_OPEN_SEMAPHORE)) {
        ASSERT_TRUE(e == PASS_EVENT_UNLOCKED || e == PASS_EVENT_UNLOCK_FAILED) << what << " event " << e;
    }
    if (n.result == PASS_RESULT_GOOD && s.result != PASS_RESULT_GOOD) {
        ASSERT_TRUE(s.state == PASS_STATE_RUN && e == PASS_EVENT_DONE) << what << " event " << e;
    }
    if (s.open & PASS_OPEN_PROOF && n.state == PASS_STATE_RETURN && s.state != PASS_STATE_RETURN) {
        ASSERT_TRUE(s.state == PASS_STATE_ONES || e == PASS_EVENT_AREA_WANTED) << "no proof: " << what << " event " << e;
    }
    if (s.state != PASS_STATE_AREA && n.state == PASS_STATE_AREA) {
        ASSERT_TRUE(s.state == PASS_STATE_REST && !s.power_off) << "a new question only from REST: " << what;
    }
}

TEST(PassMachine, WhatIsOpenInEachStep)
{
    EXPECT_GT(reachable().size(), 1000u);
    for (const Step &s : reachable()) {
        ASSERT_LE(s.looks_wanted, PASS_LOOKS_MOST) << text_of(s);
        ASSERT_LE(s.looks, s.looks_wanted) << text_of(s);
        ASSERT_EQ(single_pass_machine_is_waiting(&s),
                  s.state == PASS_STATE_REST || s.state == PASS_STATE_GRANT_OWED || s.state == PASS_STATE_HELD || s.state == PASS_STATE_ONES);
        hardware_check(s);
        memory_check(s);
        for (U e = 0; e < PASS_EVENTS; e++)
            event_check(s, e);
        if (HasFatalFailure())
            return;                       // one is enough to read
    }
}

TEST(PassMachine, ArrivesAtRestFromEverywhereOnceTheCauseIsGone)
{
    U longest = 0;
    for (Step s : reachable()) {
        s = after(s, {PASS_EVENT_POWER_BACK});
        const U events = events_to_rest(s, 1000);
        ASSERT_TRUE(s.state == PASS_STATE_REST && s.open == 0) << text_of(s);
        longest = std::max(longest, events);
    }
    EXPECT_LE(longest, 2 * PASS_LOOKS_MOST + 16) << "events to REST: at most two holds, the second one for a lost semaphore";
}

TEST(PassMachine, AFaultThatComesBackSeveralTimes)
{
    for (pass_state broken : {PASS_STATE_STOP, PASS_STATE_CLOSE, PASS_STATE_PROVE})
        for (U faults = 1; faults <= 10; faults++) {
            Step s = in_state(broken);
            U wanted = 3;
            for (U n = 1; n <= faults; n++) {
                s = after(s, {n % 2 ? PASS_EVENT_NO : PASS_EVENT_LIMIT, PASS_EVENT_UNLOCKED});
                ASSERT_TRUE(s.state == PASS_STATE_HELD && s.result == PASS_RESULT_STUCK && !(s.open & PASS_OPEN_SEMAPHORE));
                EXPECT_EQ(s.looks_wanted, std::min(wanted, 192u)) << n;
                wanted *= 2;
                while (!single_pass_machine_may_resume(&s))
                    s = after(s, {PASS_EVENT_LOOK_GOOD});
                EXPECT_EQ(s.looks, s.looks_wanted);
                s = after(s, {PASS_EVENT_LOCKED});
                ASSERT_EQ(s.state, broken == PASS_STATE_PROVE ? PASS_STATE_CLOSE : broken) << "a proof that failed closes once more";
                while (s.state != broken)
                    s = after(s, {PASS_EVENT_DONE});
                EXPECT_TRUE(s.open & PASS_OPEN_SEMAPHORE);
            }
            events_to_rest(s, 20);
            EXPECT_TRUE(s.state == PASS_STATE_REST && s.result == PASS_RESULT_STUCK) << "the map of such a count is never used";
            s = after(s, {PASS_EVENT_ORDER});
            EXPECT_TRUE(s.looks_wanted == 0 && s.result == PASS_RESULT_NONE) << "the next count begins afresh";
        }
}

// The writer has told no end: the memory is asked in between, without the semaphore, and the stop goes on only when it is ours again
TEST(PassMachine, AStopThatAsksTheMemory)
{
    const Step asked = after(in_state(PASS_STATE_STOP), {PASS_EVENT_SILENT, PASS_EVENT_UNLOCKED});
    EXPECT_TRUE(asked.state == PASS_STATE_MEMORY && !(asked.open & PASS_OPEN_SEMAPHORE) && asked.open & PASS_OPEN_WRITER);
    EXPECT_FALSE(single_pass_machine_is_waiting(&asked)) << "the caller has no answer yet";
    const Step back = after(asked, {PASS_EVENT_DONE});
    EXPECT_EQ(back.state, PASS_STATE_STOP);
    Step s = after(back, {PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.broken_off == PASS_STATE_STOP) << "nothing is done without the semaphore";
    s = after(back, {PASS_EVENT_LOCKED, PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_CLOSE && s.open & PASS_OPEN_SEMAPHORE);
    events_to_rest(s, 20);
    EXPECT_TRUE(s.state == PASS_STATE_REST && s.result == PASS_RESULT_REFUSED && s.refused == PASS_REFUSED_CUT);
    s = after(in_state(PASS_STATE_MEMORY), {PASS_EVENT_UNLOCK_FAILED, PASS_EVENT_DONE, PASS_EVENT_NO});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.open & PASS_OPEN_SEMAPHORE_LOST && s.open & PASS_OPEN_AREA);
}

TEST(PassMachine, LooksCountOnlyInARow)
{
    Step s = after(in_state(PASS_STATE_HELD), {PASS_EVENT_LOOK_GOOD});
    EXPECT_EQ(s.looks, 0u) << "not before the semaphore is back";
    s = after(s, {PASS_EVENT_UNLOCKED, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_BAD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD});
    EXPECT_FALSE(single_pass_machine_may_resume(&s));
    const Step early = after(s, {PASS_EVENT_LOCKED});
    EXPECT_TRUE(early.state == PASS_STATE_HELD && early.open & PASS_OPEN_SEMAPHORE) << "a semaphore that came too early is noted and goes back";
    s = after(s, {PASS_EVENT_LOOK_GOOD});
    EXPECT_TRUE(single_pass_machine_may_resume(&s));
    for (U round = 0; round < 1000; round++)                    // wrong for ever: it waits, and nothing runs over
        s = after(s, {PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_BAD});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.looks == 0 && s.looks_wanted == 3);
    events_to_rest(s, 20);
    EXPECT_EQ(s.state, PASS_STATE_REST);
}

TEST(PassMachine, LookGivesBackOnlyWhatItTook)
{
    const Step begin = after(in_state(PASS_STATE_PICTURE), {PASS_EVENT_DONE});
    ASSERT_EQ(begin.state, PASS_STATE_LOOK);
    EXPECT_EQ(after(begin, {PASS_EVENT_NO}).state, PASS_STATE_RETURN);
    Step s = after(begin, {PASS_EVENT_POWERED, PASS_EVENT_NO});
    EXPECT_TRUE(s.state == PASS_STATE_UNLOCK && s.open == (PASS_OPEN_AREA | PASS_OPEN_POWER));
    EXPECT_EQ(after(s, {PASS_EVENT_UNLOCKED}).open, s.open) << "a semaphore that we do not have is not given back";
    EXPECT_EQ(after(s, {PASS_EVENT_DONE}).state, PASS_STATE_RETURN);
    s = after(begin, {PASS_EVENT_POWERED, PASS_EVENT_LOCKED, PASS_EVENT_NO, PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_UNLOCK && s.open & PASS_OPEN_POWER) << "the power not before the semaphore";
    for (auto one : {PASS_EVENT_POWERED, PASS_EVENT_LOCKED})
        EXPECT_NE(after(begin, {one, PASS_EVENT_DONE}).state, PASS_STATE_EMPTY) << "no unit without both";
}

TEST(PassMachine, WhyACountWasRefused)
{
    const struct { pass_state state; pass_event event; pass_refused why; } cases[] = {
        {PASS_STATE_AREA, PASS_EVENT_LIMIT, PASS_REFUSED_NOT_FREE}, {PASS_STATE_AREA, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE},
        {PASS_STATE_PICTURE, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE}, {PASS_STATE_PICTURE, PASS_EVENT_LIMIT, PASS_REFUSED_CUT},
        {PASS_STATE_LOOK, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE}, {PASS_STATE_EMPTY, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE},
        {PASS_STATE_EMPTY, PASS_EVENT_LIMIT, PASS_REFUSED_CUT}, {PASS_STATE_LOOK_AGAIN, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE},
        {PASS_STATE_SET, PASS_EVENT_NO, PASS_REFUSED_NOT_FREE}, {PASS_STATE_RUN, PASS_EVENT_LIMIT, PASS_REFUSED_CUT},
        {PASS_STATE_SET, PASS_EVENT_STOP_WANTED, PASS_REFUSED_STOPPED}, {PASS_STATE_LOOK, PASS_EVENT_LIVE_VIEW_ENDS, PASS_REFUSED_CUT},
        {PASS_STATE_EMPTY, PASS_EVENT_POWER_OFF, PASS_REFUSED_STOPPED}, {PASS_STATE_MAP, PASS_EVENT_LIMIT, PASS_REFUSED_UNREAD}
    };
    for (const auto &c : cases) {
        Step s = after(in_state(c.state), {c.event});
        events_to_rest(s, 50);
        EXPECT_TRUE(s.state == PASS_STATE_REST && s.result == PASS_RESULT_REFUSED && s.refused == c.why) << c.state << " event " << c.event;
    }
}

// Log rows hold these numbers
TEST(PassMachine, NumbersOfTheReasonsStay)
{
    const pass_refused in_order[] = {PASS_REFUSED_NOT, PASS_REFUSED_NOT_FREE, PASS_REFUSED_STOPPED, PASS_REFUSED_MOVED, PASS_REFUSED_CUT, PASS_REFUSED_DOUBT,
        PASS_REFUSED_UNREAD, PASS_REFUSED_NO_PICTURE, PASS_REFUSED_LINES, PASS_REFUSED_ADDRESS, PASS_REFUSED_COPY, PASS_REFUSED_PAINT, PASS_REFUSED_AREA};
    for (U number = 0; number < std::size(in_order); number++)
        EXPECT_EQ(U(in_order[number]), number);
}

// The step of the picture knows its reason better than the machine. It is the same way back, and in any other state it means nothing
TEST(PassMachine, WhyThePictureWasRefused)
{
    for (pass_refused why : {PASS_REFUSED_MOVED, PASS_REFUSED_NO_PICTURE, PASS_REFUSED_LINES, PASS_REFUSED_ADDRESS, PASS_REFUSED_COPY, PASS_REFUSED_PAINT, PASS_REFUSED_AREA})
        for (U state = 0; state < PASS_STATES; state++) {
            const Step before = in_state(pass_state(state));
            Step s = single_pass_machine_picture_refuse(before, why);
            if (state != PASS_STATE_PICTURE) {
                EXPECT_TRUE(s == before) << text_of(s);
                continue;
            }
            EXPECT_TRUE(s.state == PASS_STATE_RETURN && s.open == PASS_OPEN_AREA) << text_of(s);
            events_to_rest(s, 50);
            EXPECT_TRUE(s.state == PASS_STATE_REST && s.result == PASS_RESULT_REFUSED && s.refused == why && !s.open) << text_of(s);
        }
}

// Painted over is a fault, not read is none; the area goes back after both
TEST(PassMachine, AMapThatIsWorthNothing)
{
    Step s = after(in_state(PASS_STATE_MAP), {PASS_EVENT_NO});
    EXPECT_TRUE(s.result == PASS_RESULT_STUCK && s.refused == PASS_REFUSED_NOT && s.open == PASS_OPEN_AREA);
    s = after(in_state(PASS_STATE_MAP), {PASS_EVENT_LIMIT});
    EXPECT_TRUE(s.result == PASS_RESULT_REFUSED && s.open == PASS_OPEN_AREA);
}

TEST(PassMachine, ARunningCountMayFinish)
{
    for (pass_event e : {PASS_EVENT_STOP_WANTED, PASS_EVENT_LIVE_VIEW_ENDS, PASS_EVENT_POWER_OFF}) {
        Step s = after(in_state(PASS_STATE_RUN), {e});
        events_to_rest(s, 50);
        EXPECT_TRUE(s.state == PASS_STATE_REST && s.result == PASS_RESULT_GOOD);
    }
}

TEST(PassMachine, TakenPartsAreClosedOnlyOnProof)
{
    const std::map<pass_state, pass_state> goes_on = {{PASS_STATE_EMPTY, PASS_STATE_CLOSE}, {PASS_STATE_LOOK_AGAIN, PASS_STATE_CLOSE},
        {PASS_STATE_SET, PASS_STATE_CLOSE}, {PASS_STATE_RUN, PASS_STATE_STOP}, {PASS_STATE_MEMORY, PASS_STATE_STOP}, {PASS_STATE_STOP, PASS_STATE_STOP}, {PASS_STATE_CLOSE, PASS_STATE_CLOSE},
        {PASS_STATE_PROVE, PASS_STATE_CLOSE}};
    for (U n = 0; n < PASS_STATES; n++) {
        const Step before = in_state(pass_state(n)), s = after(before, {PASS_EVENT_TAKEN});
        const auto found = goes_on.find(pass_state(n));
        if (found == goes_on.end()) {
            EXPECT_TRUE(s == before) << "nothing of the hardware is open here: " << n;
            continue;
        }
        EXPECT_TRUE(s.state == PASS_STATE_HELD && s.result == PASS_RESULT_TAKEN && s.broken_off == found->second) << n;
        EXPECT_EQ(s.open, before.open) << "a changed word takes nothing off the list";
        const Step part = single_pass_machine_part_close(s, PASS_OPEN_READER | PASS_OPEN_AREA | PASS_OPEN_POWER | PASS_OPEN_SEMAPHORE);
        EXPECT_EQ(part.open, before.open & ~U(PASS_OPEN_READER)) << "only parts of the hardware can be proven closed";
        EXPECT_TRUE(single_pass_machine_part_close(before, PASS_OPEN_READER) == before) << "and only in HELD";
        EXPECT_TRUE(after(s, {PASS_EVENT_TAKEN}) == s);
        Step all = single_pass_machine_part_close(after(s, {PASS_EVENT_UNLOCKED}), PASS_OPEN_HARDWARE);
        EXPECT_EQ(all.state, PASS_STATE_UNLOCK) << "the last part is proven closed: power and area go back without a new close";
        events_to_rest(all, 10);
        EXPECT_TRUE(all.state == PASS_STATE_REST && all.result == PASS_RESULT_TAKEN);
    }
    Step s = after(in_state(PASS_STATE_HELD), {PASS_EVENT_UNLOCKED, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_TAKEN});
    EXPECT_EQ(s.looks, 0u) << "the good looks begin anew";
}

TEST(PassMachine, OnlyTouchedPartsAreOpen)
{
    Step s = after(in_state(PASS_STATE_LOOK), {PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_EMPTY && !(s.open & PASS_OPEN_HARDWARE));
    EXPECT_EQ(after(s, {PASS_EVENT_NO}).state, PASS_STATE_UNLOCK) << "nothing was touched, so nothing is written on the way back";
    EXPECT_TRUE(after(s, {PASS_EVENT_TAKEN}) == s) << "no part of ours";
    s = single_pass_machine_part_open(s, PASS_OPEN_CUTTER | PASS_OPEN_AREA | PASS_OPEN_SEMAPHORE_LOST);
    EXPECT_EQ(s.open, Held | PASS_OPEN_CUTTER) << "only parts of the hardware";
    EXPECT_EQ(after(s, {PASS_EVENT_NO}).state, PASS_STATE_CLOSE);
    for (U n = 0; n < PASS_STATES; n++) {
        const Step before = in_state(pass_state(n)), now = single_pass_machine_part_open(before, PASS_OPEN_HARDWARE);
        if (n != PASS_STATE_EMPTY && n != PASS_STATE_LOOK_AGAIN && n != PASS_STATE_SET) {
            EXPECT_TRUE(now == before) << n;
        }
    }
    s = after(in_state(PASS_STATE_LOOK), {PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE, PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_RUN && (s.open & PASS_OPEN_HARDWARE) == PASS_OPEN_HARDWARE) << "a count that runs has all of them, reported or not";
}

TEST(PassMachine, AGrantThatNobodyExpectsGoesBack)
{
    Step s = after(Step{}, {PASS_EVENT_GRANTED});
    EXPECT_TRUE(s.state == PASS_STATE_RETURN && s.open == PASS_OPEN_AREA);
    s = after(s, {PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open);
}

// Its return failed: there is no second one. It is taken anew after some good looks, again and again, and once that succeeds the close goes on
TEST(PassMachine, ALostSemaphoreIsTakenAnew)
{
    const Step proven = after(in_state(PASS_STATE_UNLOCK), {PASS_EVENT_UNLOCK_FAILED});
    EXPECT_TRUE(proven.state == PASS_STATE_RETURN && proven.open & PASS_OPEN_POWER) << "the area goes back, the power stays";
    const Step at_stop = after(in_state(PASS_STATE_MEMORY), {PASS_EVENT_UNLOCK_FAILED, PASS_EVENT_DONE, PASS_EVENT_NO});
    for (Step s : {after(proven, {PASS_EVENT_DONE}), after(in_state(PASS_STATE_HELD), {PASS_EVENT_UNLOCK_FAILED}), at_stop}) {
        EXPECT_TRUE(s.state == PASS_STATE_HELD && s.result == PASS_RESULT_STUCK && s.open & PASS_OPEN_POWER);
        EXPECT_EQ(!(s.open & PASS_OPEN_AREA), !(s.open & PASS_OPEN_HARDWARE));
        const pass_state broken_off = s.broken_off;
        for (U i = 0; i < 500; i++) {                           // wrong for ever
            s = after(s, {PASS_EVENT_UNLOCKED, PASS_EVENT_UNLOCK_FAILED, PASS_EVENT_ORDER, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD});
            ASSERT_TRUE(single_pass_machine_may_resume(&s) && s.open & PASS_OPEN_SEMAPHORE_LOST);
            s = after(s, {PASS_EVENT_LOOK_BAD});                // it could not be had
        }
        s = after(s, {PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOCKED});      // then right
        EXPECT_TRUE(s.state == broken_off && s.open & PASS_OPEN_SEMAPHORE && !(s.open & PASS_OPEN_SEMAPHORE_LOST));
        events_to_rest(s, 20);
        EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open && s.result == PASS_RESULT_STUCK);
    }
}

// The writer was asked in vain: from that moment on the area owes its proof, whatever comes next
TEST(PassMachine, AWriterThatDidNotAnswer)
{
    Step s = after(in_state(PASS_STATE_STOP), {PASS_EVENT_UNANSWERED});
    EXPECT_TRUE(s.state == PASS_STATE_STOP && s.open & PASS_OPEN_PROOF);
    for (pass_event next : {PASS_EVENT_LIMIT, PASS_EVENT_NO, PASS_EVENT_TAKEN}) {
        const Step held = after(s, {next});
        EXPECT_TRUE(held.state == PASS_STATE_HELD && held.broken_off == PASS_STATE_STOP && held.open & PASS_OPEN_PROOF) << next;
        const Step closed = single_pass_machine_part_close(after(held, {PASS_EVENT_UNLOCKED}), PASS_OPEN_HARDWARE);
        EXPECT_EQ(after(closed, {PASS_EVENT_DONE}).state, PASS_STATE_ONES) << "Canon's close is no proof either: " << next;
    }
    s = in_state(PASS_STATE_ONES);
    EXPECT_EQ(s.open, U(PASS_OPEN_AREA | PASS_OPEN_PROOF)) << "nothing else";
    for (U i = 0; i < 100; i++)
        s = after(s, {PASS_EVENT_NO, PASS_EVENT_LIMIT, PASS_EVENT_LOOK_GOOD, PASS_EVENT_ORDER, PASS_EVENT_POWER_OFF, PASS_EVENT_POWER_BACK});
    EXPECT_EQ(s.state, PASS_STATE_ONES) << "wrong for ever";
    s = after(s, {PASS_EVENT_DONE, PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open);
}

// A writer that owes no proof: the area goes back as soon as it is closed, whatever else is open. Not while the semaphore is ours
TEST(PassMachine, TheAreaDoesNotWaitForTheReader)
{
    const Step held = after(in_state(PASS_STATE_STOP), {PASS_EVENT_LIMIT});
    EXPECT_EQ(single_pass_machine_part_close(held, PASS_OPEN_WRITER).state, PASS_STATE_HELD) << "the semaphore first";
    const Step free = after(held, {PASS_EVENT_UNLOCKED});
    EXPECT_EQ(single_pass_machine_part_close(free, PASS_OPEN_HARDWARE & ~PASS_OPEN_WRITER).state, PASS_STATE_HELD) << "the writer is open";
    Step s = single_pass_machine_part_close(free, PASS_OPEN_WRITER);
    EXPECT_EQ(s.state, PASS_STATE_RETURN);
    s = after(s, {PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.open & PASS_OPEN_READER && !(s.open & PASS_OPEN_AREA) && s.result == PASS_RESULT_STUCK);
    EXPECT_TRUE(single_pass_machine_part_close(s, 0) == s) << "only once";
    events_to_rest(s, 20);
    EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open);
}

// With a proof that is owed: first that, or somebody waits for the area. The rest is held on with its good looks as they were wanted
TEST(PassMachine, TheAreaIsWanted)
{
    const Step held = after(in_state(PASS_STATE_STOP), {PASS_EVENT_UNANSWERED, PASS_EVENT_LIMIT, PASS_EVENT_UNLOCKED, PASS_EVENT_LOOK_GOOD});
    EXPECT_TRUE(after(held, {PASS_EVENT_AREA_WANTED}) == held) << "the writer is open";
    Step s = single_pass_machine_part_close(held, PASS_OPEN_WRITER);
    EXPECT_TRUE(s.state == PASS_STATE_ONES && s.open & PASS_OPEN_READER);
    EXPECT_TRUE(after(s, {PASS_EVENT_TAKEN}) == s) << "the proof goes on, no unit is written";
    EXPECT_EQ(after(s, {PASS_EVENT_DONE}).state, PASS_STATE_RETURN);
    s = after(s, {PASS_EVENT_AREA_WANTED});
    EXPECT_EQ(s.state, PASS_STATE_RETURN);
    s = after(s, {PASS_EVENT_DONE});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.broken_off == PASS_STATE_STOP && s.looks_wanted == PASS_LOOKS_FIRST);
    EXPECT_FALSE(s.open & (PASS_OPEN_AREA | PASS_OPEN_PROOF));
    EXPECT_TRUE(s.open & PASS_OPEN_READER && s.open & PASS_OPEN_POWER);
    EXPECT_TRUE(after(s, {PASS_EVENT_AREA_WANTED}) == s) << "it is not ours any more";
    const Step again = after(s, {PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOCKED, PASS_EVENT_UNANSWERED});
    EXPECT_FALSE(again.open & PASS_OPEN_PROOF) << "no area, no proof";
    events_to_rest(s, 20);
    EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open);
}

TEST(PassMachine, WhenTheCameraSwitchesOff)
{
    Step s = after(Step{}, {PASS_EVENT_POWER_OFF, PASS_EVENT_ORDER});
    EXPECT_EQ(s.state, PASS_STATE_REST) << "no new count";
    s = after(s, {PASS_EVENT_POWER_BACK, PASS_EVENT_ORDER});
    EXPECT_EQ(s.state, PASS_STATE_AREA) << "it stays on after all";
    s = after(in_state(PASS_STATE_HELD), {PASS_EVENT_UNLOCKED, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD, PASS_EVENT_LOOK_GOOD});
    EXPECT_TRUE(single_pass_machine_may_resume(&s));
    s = after(s, {PASS_EVENT_POWER_OFF});
    EXPECT_FALSE(single_pass_machine_may_resume(&s));
    for (U i = 0; i < 100; i++)
        s = after(s, {PASS_EVENT_LOOK_GOOD});
    EXPECT_TRUE(s.state == PASS_STATE_HELD && s.looks == 0) << "nothing goes on";
}

TEST(PassMachine, AQuestionThatCanonHasLostIsForgotten)
{
    EXPECT_EQ(after(in_state(PASS_STATE_AREA), {PASS_EVENT_ANSWER_LOST}).state, PASS_STATE_AREA) << "only after its limit";
    Step s = after(in_state(PASS_STATE_GRANT_OWED), {PASS_EVENT_ANSWER_LOST});
    EXPECT_TRUE(s.state == PASS_STATE_REST && !s.open);
    EXPECT_EQ(after(s, {PASS_EVENT_GRANTED}).state, PASS_STATE_RETURN) << "it comes after all";
    EXPECT_EQ(after(s, {PASS_EVENT_ORDER}).state, PASS_STATE_AREA);
}

TEST(PassMachine, LateGrantGoesBackBeforeANewQuestion)
{
    Step s = in_state(PASS_STATE_GRANT_OWED);
    for (U i = 0; i < 1000; i++)
        s = after(s, {PASS_EVENT_ORDER, PASS_EVENT_LIMIT, PASS_EVENT_NO});
    EXPECT_TRUE(s.state == PASS_STATE_GRANT_OWED && s.open == PASS_OPEN_QUESTION && s.result == PASS_RESULT_REFUSED);
    s = after(s, {PASS_EVENT_GRANTED});
    EXPECT_TRUE(s.state == PASS_STATE_RETURN && s.open == PASS_OPEN_AREA);
    EXPECT_EQ(after(s, {PASS_EVENT_DONE, PASS_EVENT_ORDER}).state, PASS_STATE_AREA);
}

// A whole count without a fault, from REST to REST
Step counted(Step s)
{
    s = after(s, {PASS_EVENT_ORDER});
    events_to_rest(s, 50);
    return s;
}

TEST(PassMachine, DoubtAfterAnEmptyingThatWasNotClean)
{
    // no end: this count is refused, the next is complete but not used, the one after it is good
    Step s = after(in_state(PASS_STATE_EMPTY), {PASS_EVENT_LIMIT});
    events_to_rest(s, 50);
    s = counted(s);
    EXPECT_TRUE(s.result == PASS_RESULT_REFUSED && s.refused == PASS_REFUSED_DOUBT);
    s = counted(s);
    EXPECT_EQ(s.result, PASS_RESULT_GOOD);
    // every other way out of the emptying: it may still run, so the same holds
    for (pass_event e : {PASS_EVENT_NO, PASS_EVENT_STOP_WANTED, PASS_EVENT_LIVE_VIEW_ENDS, PASS_EVENT_POWER_OFF, PASS_EVENT_TAKEN}) {
        s = after(in_state(PASS_STATE_EMPTY), {e, PASS_EVENT_POWER_BACK});
        events_to_rest(s, 50);
        s = counted(s);
        EXPECT_EQ(s.refused, PASS_REFUSED_DOUBT) << e;
        EXPECT_EQ(counted(s).result, PASS_RESULT_GOOD) << e;
    }
    // the late end shows up in the count after it: one more is not used
    s = after(in_state(PASS_STATE_EMPTY), {PASS_EVENT_LIMIT});
    events_to_rest(s, 50);
    s = after(s, {PASS_EVENT_ORDER, PASS_EVENT_GRANTED, PASS_EVENT_EXTRA_END});
    events_to_rest(s, 50);
    EXPECT_EQ(s.refused, PASS_REFUSED_DOUBT);
    s = counted(s);
    EXPECT_EQ(s.refused, PASS_REFUSED_DOUBT);
    EXPECT_EQ(counted(s).result, PASS_RESULT_GOOD);
    // between two counts: the next one is not used
    s = counted(after(Step{}, {PASS_EVENT_EXTRA_END}));
    EXPECT_EQ(s.refused, PASS_REFUSED_DOUBT);
    EXPECT_EQ(counted(s).result, PASS_RESULT_GOOD);
    // a refused count is no clean one: the doubt stays
    s = after(Step{}, {PASS_EVENT_EXTRA_END, PASS_EVENT_ORDER, PASS_EVENT_NO});
    EXPECT_EQ(s.state, PASS_STATE_REST);
    EXPECT_EQ(counted(s).refused, PASS_REFUSED_DOUBT);
}
} // namespace
