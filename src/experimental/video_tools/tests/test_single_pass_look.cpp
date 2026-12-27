// SPDX-License-Identifier: GPL-2.0-or-later
//
// May we count now? Each word wrong in the first look, in the second, in both, for ever, and right again; what our own first count changes; and the
// words that must not decide.
// Real: single_pass_look.c.
// Mocks: none, a look is a copy of the words that the test writes.
// Limits: each fault of the table in the first look, the second one and both, each word changed between them; users of a unit around the fewest, and 255 and
// 256.
#include "support/single_pass_gtest.h"
#include <algorithm>
#include <set>
extern "C" {
#include "single_pass_canon.h"
#include "single_pass_look.h"
#include "single_pass_door.h"
}

namespace {
using U = uint32_t;
// Canon's functions as the description gives them, not from our headers
constexpr U Idle = 0xE07F3055, LiveEnd = 0xE0AAF3A7, WriterHandler = 0xE06F5FED, CounterHandler = 0xE0A3D057, CanonReceiver = 0xE0A2101B;
constexpr U CanonArgument = 0x30650, Ours = 0x00A3C5D7, OurArgument = PASS_RECEIVER_COUNTER_EMPTY, PictureEnd = 0x310DDF20;
constexpr pass_interrupt Nobody = {0, 0}, WriterOurs = {WriterHandler, 2}, CounterOurs = {CounterHandler, 2};
constexpr U Words = sizeof(pass_look) / 4;

pass_known known_first()
{
    pass_known k{};
    k.core = 1;
    k.counter_receiver = Ours;
    k.counter_argument = OurArgument;
    return k;
}
pass_known known_later()
{
    pass_known k = known_first();
    k.counted = 1;
    k.picture_end = PictureEnd;
    k.sign = 2;
    return k;
}
// What our own entry adds to the users of each unit
constexpr U OwnUsers[] = {0, 1, 1, 1, 1, 0, 1, 0, 1, 1};
void own_power_add(pass_look &l)
{
    l.own_power = 1;
    for (U unit = 0; unit < ENGINE_UNITS; unit++)
        l.users[unit] += OwnUsers[unit];
}
// Standby with one output, before any count of ours
pass_look calm(U pictures = 100)
{
    pass_look l{};
    l.live_view = {1, 3, pictures};
    l.view = {25, 0, 360};
    l.memory = {1, 1, 1, 1, 1, 1, 1, 1, 0x340022, 0, 0, 0, 0};
    l.reader = {0, 0, 0, 0, 0, 0x3A, 1, Nobody, 0};
    l.live_path = {0x0040F2C8, 2, 77, 1, 0, 2, 1, 1};
    l.outputs = {0x01801001, 0, 0, 0x76, 1, 0, 0, 0};
    l.live_reader_receiver = LiveEnd;
    const U users[] = {8, 1, 1, 2, 1, 0, 2, 2, 1, 1};
    std::copy(std::begin(users), std::end(users), l.users);
    l.registers.taken = 1;
    l.registers.port_control = l.registers.writer_control = 2;
    l.registers.live_selector = 7;
    return l;
}
// A clip in 4K 120P, with the numbers of a camera. The second zero word and the parts were not seen: any value
pass_look calm_two_outputs(U pictures = 100)
{
    pass_look l = calm(pictures);
    l.outputs = {0, 2, 5, 0x76, 0, 7, 9, 0};
    const U users[] = {8, 2, 2, 2, 2, 0, 2, 2, 1, 1};
    std::copy(std::begin(users), std::end(users), l.users);
    return l;
}
// What Canon's own waveform leaves behind in another movie mode
pass_look after_canon_waveform(pass_look l)
{
    l.counter.interrupt = CounterOurs;
    l.counter.receiver = CanonReceiver;
    l.counter.argument = CanonArgument;
    return l;
}
// What our own first count leaves behind
pass_look after_count(pass_look l)
{
    l.reader.end_receiver = l.reader.stop_receiver = Idle;
    l.reader.interrupt_argument = 0x56;
    l.writer.interrupt = WriterOurs;
    l.counter.interrupt = CounterOurs;
    l.counter.receiver = Ours;
    l.counter.argument = OurArgument;
    l.registers.reader_picture_end = PictureEnd;
    l.registers.reader_sign = 2;
    return l;
}
U &word(pass_look &l, U index) { return reinterpret_cast<U *>(&l)[index]; }
#define INDEX(field) U(offsetof(pass_look, field) / 4)

pass_why long_look(const pass_look &now, const pass_look &before, const pass_known &known, pass_misfit *misfit = nullptr)
{
    pass_misfit own{};
    return single_pass_look_why_not_free(&now, &before, &known, misfit ? misfit : &own);
}

struct Fault {
    U index, value;
    pass_why why;
};
std::vector<Fault> faults()
{
    std::vector<Fault> f = {
        {INDEX(power_off), 1, PASS_WHY_POWER_OFF}, {INDEX(live_view.movie), 0, PASS_WHY_NO_LIVE_VIEW}, {INDEX(live_view.movie), 2, PASS_WHY_NO_LIVE_VIEW},
        {INDEX(live_view.state), 2, PASS_WHY_NO_LIVE_VIEW}, {INDEX(live_view.state), 5, PASS_WHY_NO_LIVE_VIEW},
        {INDEX(view.drive_mode), 28, PASS_WHY_DRIVE_MODE}, {INDEX(view.drive_mode), 38, PASS_WHY_DRIVE_MODE},
        {INDEX(memory.configuration), 0, PASS_WHY_MEMORY}, {INDEX(memory.configuration_second), 3, PASS_WHY_MEMORY},
        {INDEX(memory.list_loaded), 0, PASS_WHY_MEMORY}, {INDEX(memory.right_reader), 0, PASS_WHY_MEMORY},
        {INDEX(memory.right_live_reader), 0, PASS_WHY_MEMORY}, {INDEX(memory.right_writer), 0, PASS_WHY_MEMORY},
        {INDEX(memory.right_copy_own), 0, PASS_WHY_MEMORY}, {INDEX(memory.right_copy_picture), 0, PASS_WHY_MEMORY},
        {INDEX(memory.semaphore), 0, PASS_WHY_SEMAPHORE}, {INDEX(memory.regions_in_use), 1, PASS_WHY_AREA}, {INDEX(memory.waiting), 1, PASS_WHY_AREA},
        {INDEX(memory.display), 2, PASS_WHY_HDMI}, {INDEX(memory.display), 3, PASS_WHY_HDMI}, {INDEX(memory.display_flags), 4, PASS_WHY_HDMI},
        {INDEX(reader.hold), 1, PASS_WHY_READER}, {INDEX(reader.end_receiver), Idle + 2, PASS_WHY_READER},
        {INDEX(reader.stop_receiver), Idle + 2, PASS_WHY_READER}, {INDEX(reader.end_argument), 1, PASS_WHY_READER},
        {INDEX(reader.stop_argument), 1, PASS_WHY_READER}, {INDEX(reader.partner), 0x3B, PASS_WHY_READER}, {INDEX(reader.partner_channels), 2, PASS_WHY_READER},
        {INDEX(reader.partner_channels), 0, PASS_WHY_READER}, {INDEX(reader.interrupt.handler), 0xE0999999, PASS_WHY_INTERRUPT},
        {INDEX(reader.interrupt.cores), 2, PASS_WHY_INTERRUPT}, {INDEX(reader.interrupt_argument), 0x53, PASS_WHY_INTERRUPT},
        {INDEX(live_path.entry), 0, PASS_WHY_LIVE_PATH}, {INDEX(live_path.entry_state), 3, PASS_WHY_LIVE_PATH},
        {INDEX(live_path.flags), 2, PASS_WHY_LIVE_PATH}, {INDEX(live_path.ending), 1, PASS_WHY_LIVE_PATH},
        {INDEX(live_path.sign_2), 1, PASS_WHY_LIVE_PATH}, {INDEX(live_path.sign_1), 0, PASS_WHY_LIVE_PATH},
        {INDEX(live_path.sign_1_again), 0, PASS_WHY_LIVE_PATH},
        {INDEX(outputs.units_in_use), 0x02000000, PASS_WHY_CANON_WAVEFORM}, {INDEX(outputs.units_in_use), 0x00200000, PASS_WHY_CANON_WAVEFORM},
        {INDEX(outputs.one), 0, PASS_WHY_OUTPUTS}, {INDEX(outputs.one), 2, PASS_WHY_OUTPUTS}, {INDEX(outputs.one_zero), 1, PASS_WHY_OUTPUTS},
        {INDEX(outputs.one_zero_second), 1, PASS_WHY_OUTPUTS},
        {INDEX(outputs.place), 0x77, PASS_WHY_OUTPUTS}, {INDEX(outputs.port_mode), 4, PASS_WHY_PORT},
        {INDEX(live_reader_receiver), Idle, PASS_WHY_LIVE_READER}, {INDEX(live_reader_receiver), 0, PASS_WHY_LIVE_READER},
        {INDEX(counter.receiver), 0x00900001, PASS_WHY_COUNTER_RECEIVER}, {INDEX(counter.argument), 0x00900001, PASS_WHY_COUNTER_RECEIVER},
        {INDEX(writer.colour_job[0]), 1, PASS_WHY_WRITER}, {INDEX(writer.colour_job[1]), 1, PASS_WHY_WRITER},
        {INDEX(registers.port_trigger), 1, PASS_WHY_PORT}, {INDEX(registers.reader_sign), 4, PASS_WHY_READER},
        {INDEX(registers.reader_sign), 0x80000002, PASS_WHY_READER},
        {INDEX(registers.taken), 0, PASS_WHY_UNPOWERED}, {INDEX(registers.reader_status), 1, PASS_WHY_READER},
        {INDEX(registers.reader_enable), 7, PASS_WHY_READER}, {INDEX(registers.port_selector), 0x17, PASS_WHY_PORT},
        {INDEX(registers.port_selector_beside), 1, PASS_WHY_PORT}, {INDEX(registers.port_control), 0, PASS_WHY_PORT},
        {INDEX(registers.live_selector), 0, PASS_WHY_PORT}, {INDEX(registers.writer_clock), 1, PASS_WHY_WRITER},
        {INDEX(registers.writer_control), 0, PASS_WHY_WRITER}, {INDEX(registers.writer_source), 0x1E, PASS_WHY_WRITER},
        {INDEX(registers.writer_events), 0x40, PASS_WHY_WRITER}, {INDEX(registers.cutter_source), 2, PASS_WHY_UNITS},
        {INDEX(registers.scaler_source), 0x24, PASS_WHY_UNITS}, {INDEX(registers.counter_source), 0x0D, PASS_WHY_UNITS},
        {INDEX(registers.counter_input_mode), 1, PASS_WHY_UNITS}
    };
    for (U at : {INDEX(writer.interrupt), INDEX(counter.interrupt)})
        f.push_back({at, 0xE0999999, PASS_WHY_INTERRUPT});          // a function that we do not know
    for (U at : {INDEX(writer.interrupt.cores), INDEX(counter.interrupt.cores)})
        for (U cores : {1u, 3u})                                    // the other core, both
            f.push_back({at, cores, PASS_WHY_INTERRUPT});
    for (U event = 0; event < 7; event++)
        f.push_back({INDEX(writer.receivers) + event, 0x00900001, PASS_WHY_WRITER});
    const pass_look good = calm();
    for (U unit = 0; unit < ENGINE_UNITS; unit++) {
        f.push_back({INDEX(users) + unit, 256, PASS_WHY_UNPOWERED});
        f.push_back({INDEX(users) + unit, 0xFFFFFFFF, PASS_WHY_UNPOWERED});
        if (good.users[unit])
            f.push_back({INDEX(users) + unit, good.users[unit] - 1, PASS_WHY_UNPOWERED});
    }
    return f;
}

TEST(PassLook, FreeInEveryCalmState)
{
    for (auto make : {calm, calm_two_outputs})
        for (U state : {3, 4}) {
            pass_look before = make(100), now = make(102);
            before.live_view.state = now.live_view.state = state;
            before.view.recording = now.view.recording = state == 4 ? 3 : 0;
            pass_misfit misfit = {1, 2, 3};
            EXPECT_EQ(long_look(now, before, known_first(), &misfit), PASS_FREE);
            EXPECT_TRUE(misfit.place == 0 && misfit.wanted == 0 && misfit.found == 0);
            EXPECT_EQ(long_look(after_count(now), after_count(before), known_later()), PASS_FREE);
        }
}

// when: 1 only before, 2 only now, 3 both. later: a count of ours was there already
void wrong_word_check(const Fault &fault, int when, bool later)
{
    pass_look before = calm(100), now = calm(103);
    if (later) {
        before = after_count(before);
        now = after_count(now);
    }
    if (when & 1)
        word(before, fault.index) = fault.value;
    if (when & 2)
        word(now, fault.index) = fault.value;
    pass_misfit misfit{};
    EXPECT_EQ(long_look(now, before, later ? known_later() : known_first(), &misfit), fault.why) << "word " << fault.index << " when " << when;
    const bool names_another = fault.why == PASS_WHY_OUTPUTS || fault.why == PASS_WHY_COUNTER_RECEIVER ||
                               (fault.why == PASS_WHY_INTERRUPT && fault.index > INDEX(live_path));     // one word stands for the group
    if (names_another)
        return;
    EXPECT_EQ(misfit.place, fault.index * 4) << fault.index;
    EXPECT_EQ(misfit.found, fault.value) << fault.index;
    EXPECT_NE(misfit.wanted, misfit.found) << fault.index;
}
TEST(PassLook, EachWordWrongInOneLookOrBoth)
{
    for (const Fault &fault : faults())
        for (int when : {1, 2, 3})
            for (bool later : {false, true})
                wrong_word_check(fault, when, later);
}

TEST(PassLook, WrongForEverAndThenRightAgain)
{
    for (const Fault &fault : faults()) {
        pass_look before = calm(0);
        for (U round = 1; round <= 60; round++) {
            pass_look now = calm(round * 3);
            if (round <= 50)
                word(now, fault.index) = fault.value;
            const pass_why why = long_look(now, before, known_first());
            if (round <= 51)                    // the 51st still has a wrong look before it
                EXPECT_EQ(why, fault.why) << fault.index << " round " << round;
            else
                EXPECT_EQ(why, PASS_FREE) << fault.index << " round " << round;
            before = now;
        }
    }
}

TEST(PassLook, EveryWordOfALookIsUsed)
{
    // Any word that is turned round in the second look gives a no. But not more pictures, and what says nothing with one output or while Canon's
    // receiver is not there
    const std::set<U> silent = {INDEX(live_view.pictures), INDEX(outputs.resize_mode), INDEX(outputs.parts), INDEX(counter.canon_waits), INDEX(own_power),
                                INDEX(own.receivers), INDEX(own.ends), INDEX(registers.cutter_clock), INDEX(registers.scaler_clock),
                                INDEX(registers.counter_clock), INDEX(registers.writer_address), INDEX(registers.scaler_last_column),
                                INDEX(registers.cutter_control), INDEX(registers.scaler_control), INDEX(registers.counter_control),
                                INDEX(registers.cutter_size), INDEX(registers.counter_factor)};      // ours
    for (U i = 0; i < Words; i++) {
        pass_look now = calm(102);
        word(now, i) = ~word(now, i);
        EXPECT_EQ(long_look(now, calm(100), known_first()) == PASS_FREE, silent.count(i) == 1) << "word " << i;
    }
}

TEST(PassLook, WhatMustNotDecide)
{
    for (U sign = 0; sign < 4; sign++) {        // playback leaves these behind; before our first count they say nothing
        pass_look before = calm(100), now = calm(102);
        before.registers.reader_sign = now.registers.reader_sign = sign;
        before.registers.reader_picture_end = now.registers.reader_picture_end = 0xABCD0000 + sign;
        before.outputs.resize_mode = now.outputs.resize_mode = sign;
        before.live_path.flags = now.live_path.flags = 0xFFFFFFFF;
        before.outputs.units_in_use = now.outputs.units_in_use = ~0x02200000u;
        before.registers.writer_events = now.registers.writer_events = 0xFFFFFF80;
        before.reader.interrupt_argument = now.reader.interrupt_argument = 0x56;       // stays behind after any use of the reader
        EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << sign;
    }
}

TEST(PassLook, OwnCountIsKnownAgain)
{
    const pass_look before = after_count(calm(100)), now = after_count(calm(102));
    pass_look other = now, other_before = before;
    other.registers.reader_picture_end = other_before.registers.reader_picture_end = PictureEnd + 32;
    EXPECT_EQ(long_look(other, other_before, known_later()), PASS_WHY_OWN_TRACE);
    pass_known forgotten = known_later();
    forgotten.counted = 0;
    EXPECT_EQ(long_look(other, other_before, forgotten), PASS_FREE) << "the way back: the long look as before a first count";
    for (U sign : {0, 1, 2, 3}) {
        other = now;
        other_before = before;
        other.registers.reader_sign = other_before.registers.reader_sign = sign;
        EXPECT_EQ(long_look(other, other_before, known_later()), sign == 0 || sign == 2 ? PASS_FREE : PASS_WHY_OWN_TRACE) << sign;
    }
}

pass_counter_state counter_state(const pass_look &l, const pass_known &k) { return single_pass_look_counter_state_find(&l, &k); }

TEST(PassLook, ReceiverOfTheCounter)
{
    const pass_known k = known_first();
    EXPECT_EQ(counter_state(calm(), k), PASS_COUNTER_OF_NOBODY);
    EXPECT_EQ(counter_state(after_canon_waveform(calm()), k), PASS_COUNTER_LEFT_BY_CANON);
    EXPECT_EQ(counter_state(after_count(calm()), k), PASS_COUNTER_OF_OURS);
    pass_look waits = after_canon_waveform(calm());
    waits.counter.canon_waits = 1;
    EXPECT_EQ(counter_state(waits, k), PASS_COUNTER_OF_OTHERS) << "Canon still waits for its emptying";
    for (auto make : {calm, calm_two_outputs}) {
        // a normal scope before our first count, and one between two counts of ours: never a no for ever
        EXPECT_EQ(long_look(after_canon_waveform(make(102)), after_canon_waveform(make(100)), k), PASS_FREE);
        pass_look now = after_count(make(102)), before = after_count(make(100));
        for (pass_look *l : {&now, &before}) {
            l->counter.receiver = CanonReceiver;
            l->counter.argument = CanonArgument;
        }
        EXPECT_EQ(long_look(now, before, known_later()), PASS_FREE);
    }
    struct { U receiver, argument; pass_interrupt interrupt; } strange[] = {
        {0, 0, CounterOurs}, {0, OurArgument, Nobody}, {Ours, 0, CounterOurs}, {Ours + 2, OurArgument, CounterOurs}, {Ours, CanonArgument, CounterOurs},
        {CanonReceiver, OurArgument, CounterOurs}, {CanonReceiver, 0, CounterOurs}, {Ours, OurArgument, Nobody}, {CanonReceiver, CanonArgument, Nobody}
    };
    for (const auto &s : strange) {
        pass_look now = calm(102), before = calm(100);
        for (pass_look *l : {&now, &before}) {
            l->counter.interrupt = s.interrupt;
            l->counter.receiver = s.receiver;
            l->counter.argument = s.argument;
        }
        EXPECT_EQ(long_look(now, before, k), PASS_WHY_COUNTER_RECEIVER) << std::hex << s.receiver << " " << s.argument;
    }
}

// The interrupt of the writer or of the counter given to these cores, and with its handler or none. The counter without an interrupt but with our receiver is a
// state that nobody makes
void owner_check(U core, U cores, bool handler, bool counter)
{
    pass_known k = known_later();
    k.core = core;
    const pass_interrupt interrupt = {handler ? (counter ? CounterHandler : WriterHandler) : 0, cores};
    pass_look now = after_count(calm(102)), before = after_count(calm(100));
    for (pass_look *l : {&now, &before}) {
        l->writer.interrupt.cores = l->counter.interrupt.cores = 1u << core;
        (counter ? l->counter.interrupt : l->writer.interrupt) = interrupt;
    }
    const bool nobody = !cores && !handler, ours = cores == 1u << core && handler;
    const pass_why want = ours || (nobody && !counter) ? PASS_FREE : nobody ? PASS_WHY_COUNTER_RECEIVER : PASS_WHY_INTERRUPT;
    EXPECT_EQ(long_look(now, before, k), want) << core << cores << handler << counter;
}
TEST(PassLook, OwnerAndHandlerOnlyTogether)
{
    for (U core : {0u, 1u})
        for (U cores : {0u, 1u, 2u, 3u})
            for (bool handler : {false, true})
                for (bool counter : {false, true})
                    owner_check(core, cores, handler, counter);
    pass_look now = calm(102), before = calm(100);              // playback has used the writer: Canon's own function stays there
    now.writer.interrupt = before.writer.interrupt = WriterOurs;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE);
}

TEST(PassLook, ReceiversAndArgumentsOfTheReader)
{
    for (U argument : {0u, 0x56u, 0x55u, 1u}) {
        pass_look now = calm(102), before = calm(100);
        now.reader.interrupt_argument = before.reader.interrupt_argument = argument;
        EXPECT_EQ(long_look(now, before, known_first()), argument == 0 || argument == 0x56 ? PASS_FREE : PASS_WHY_INTERRUPT) << argument;
    }
    for (U end : {0u, Idle})
        for (U stop : {0u, Idle}) {
            pass_look now = calm(102), before = calm(100);
            now.reader.end_receiver = before.reader.end_receiver = end;
            now.reader.stop_receiver = before.reader.stop_receiver = stop;
            EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE);
        }
    // Canon has closed the reader before it answered our stop: no service takes our receiver out, so it must not lock us out for ever
    pass_look now = calm(102), before = calm(100);
    now.reader.stop_receiver = before.reader.stop_receiver = Ours;
    now.reader.stop_argument = before.reader.stop_argument = PASS_RECEIVER_READER_ANSWER;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_READER) << "somebody's";
    now.own.receivers = before.own.receivers = 1u << PASS_RECEIVER_READER_ANSWER;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << "ours";
}

TEST(PassLook, OwnPowerIsNoChange)
{
    for (auto make : {calm, calm_two_outputs})
        for (int before_in : {0, 1})
            for (int now_in : {0, 1}) {
                pass_look now = make(102), before = make(100);
                if (before_in)
                    own_power_add(before);
                if (now_in)
                    own_power_add(now);
                EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << before_in << now_in;
            }
}

// Canon lets users in and out while the way is whole: as a clip in 4K 120P began, unit 6 fell from 3 to 2. Each unit up and down, down to what is needed
TEST(PassLook, UsersMayComeAndGo)
{
    const pass_look least = calm();
    for (auto make : {calm, calm_two_outputs})
        for (int ours : {0, 1})
            for (U unit = 0; unit < ENGINE_UNITS; unit++)
                for (U more : {1u, 2u}) {
                    pass_look few = make(100), many = make(102);
                    few.users[unit] = least.users[unit];
                    many.users[unit] = least.users[unit] + more;
                    if (ours)
                        own_power_add(few), own_power_add(many);
                    EXPECT_EQ(long_look(many, few, known_first()), PASS_FREE) << "up, unit " << unit;
                    std::swap(few.live_view.pictures, many.live_view.pictures);
                    EXPECT_EQ(long_look(few, many, known_first()), PASS_FREE) << "down, unit " << unit;
                    pass_misfit misfit{};
                    EXPECT_EQ(single_pass_look_why_path_lost(&few, &many, &misfit), PASS_FREE) << "while a count is open, unit " << unit;
                }
}

// Fewer than live view needs, or with ours in fewer than both together: a unit may lose its clock under us
TEST(PassLook, TooFewUsers)
{
    for (auto make : {calm, calm_two_outputs})
        for (int ours : {0, 1})
            for (U unit = 0; unit < ENGINE_UNITS; unit++) {
                const U needed = calm().users[unit] + OwnUsers[unit] * U(ours);
                pass_look now = make(102), before = make(100);
                if (ours)
                    own_power_add(now), own_power_add(before);
                pass_misfit misfit{};
                now.users[unit] = 256;
                EXPECT_EQ(long_look(now, before, known_first(), &misfit), PASS_WHY_UNPOWERED) << "no count any more, unit " << unit;
                now.users[unit] = needed;
                EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << unit;
                if (!needed)
                    continue;
                now.users[unit] = needed - 1;
                EXPECT_EQ(long_look(now, before, known_first(), &misfit), PASS_WHY_UNPOWERED) << unit;
                EXPECT_TRUE(misfit.place == (INDEX(users) + unit) * 4 && misfit.wanted == needed && misfit.found == needed - 1) << unit;
                EXPECT_EQ(single_pass_look_why_path_lost(&now, &before, &misfit), PASS_WHY_UNPOWERED) << unit;
            }
}

TEST(PassLook, UsersAreACountOnlyUpTo255)
{
    for (U unit = 0; unit < ENGINE_UNITS; unit++)
        for (U users : {255u, 256u}) {
            pass_look now = calm(102), before = calm(100);
            now.users[unit] = before.users[unit] = users;
            EXPECT_EQ(long_look(now, before, known_first()), users == 255 ? PASS_FREE : PASS_WHY_UNPOWERED);
            EXPECT_EQ(single_pass_look_may_read_registers(&now), 0) << "without our own user never";
        }
    const std::set<U> ours = {1, 2, 3, 4, 6, 8, 9};      // the list of our own user
    pass_look now = calm();
    for (U unit = 0; unit < 10; unit++)
        for (U users : {0u, 1u, 255u, 256u}) {
            now = calm();
            now.own_power = 1;
            for (U &other : now.users)
                other = 1;
            now.users[unit] = users;
            EXPECT_EQ(single_pass_look_may_read_registers(&now), !ours.count(unit) || (users > 0 && users < 256)) << unit << " " << users;
        }
    now.power_off = 1;
    now.users[9] = 1;
    EXPECT_EQ(single_pass_look_may_read_registers(&now), 1) << "what is open is still closed";
}

// Playback, as seen on a camera: no user of live view is left, and one of each unit is ours
TEST(PassLook, OurOwnUserAloneIsEnough)
{
    constexpr U Playback[] = {0, 1, 1, 1, 1, 0, 1, 0, 1, 1};
    pass_look now = calm();
    now.own_power = 1;
    std::copy(std::begin(Playback), std::end(Playback), now.users);
    EXPECT_EQ(single_pass_look_may_read_registers(&now), 1);
    now.own_power = 0;
    EXPECT_EQ(single_pass_look_may_read_registers(&now), 0);
}

TEST(PassLook, OneOutputOrTwo)
{
    pass_look before = calm_two_outputs(100), now = calm_two_outputs(102);
    now.outputs.parts++;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_CHANGED);
    EXPECT_EQ(long_look(calm(102), before, known_first()), PASS_WHY_CHANGED) << "from two to one";
    EXPECT_EQ(long_look(calm_two_outputs(102), calm(100), known_first()), PASS_WHY_CHANGED) << "from one to two";
    for (U resize : {0, 1, 3, 4}) {
        now = before = calm_two_outputs();
        now.outputs.resize_mode = before.outputs.resize_mode = resize;
        EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_OUTPUTS) << resize;
    }
    now = before = calm_two_outputs();
    now.outputs.place = before.outputs.place = 0;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_OUTPUTS) << "the same place as with one output";
    now = calm_two_outputs(102);
    before = calm_two_outputs(100);
    now.outputs.one_zero_second = 5;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << "this word says nothing with two outputs";
    now = calm_two_outputs(102);
    now.outputs.one_zero++;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_CHANGED) << "any value, but it has to stay";
    now = before = calm_two_outputs();
    now.outputs.parts = before.outputs.parts = 0;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_OUTPUTS);
}

TEST(PassLook, ModeOfThePort)
{
    for (U mode = 0; mode < 6; mode++)
        for (int two : {0, 1}) {
            pass_look now = two ? calm_two_outputs(102) : calm(102), before = two ? calm_two_outputs(100) : calm(100);
            now.outputs.port_mode = before.outputs.port_mode = mode;
            const bool good = mode == 0 || mode == 3 || (mode < 3 && !two);
            EXPECT_EQ(long_look(now, before, known_first()), good ? PASS_FREE : PASS_WHY_PORT) << mode << " outputs " << two + 1;
        }
}

TEST(PassLook, WhatHasToStayTheSame)
{
    for (U index : {INDEX(memory.semaphore), INDEX(live_path.entry), INDEX(live_path.number), INDEX(view.drive_mode), INDEX(view.recording), INDEX(view.lines),
                    INDEX(registers.reader_picture_end)}) {
        pass_look now = calm(102);
        word(now, index)++;
        pass_misfit misfit{};
        EXPECT_EQ(long_look(now, calm(100), known_first(), &misfit), PASS_WHY_CHANGED) << index;
        EXPECT_TRUE(misfit.place == index * 4 && misfit.found == misfit.wanted + 1);
        EXPECT_EQ(long_look(calm(104), calm(102), known_first()), PASS_FREE);
        pass_look before = calm(102);
        before = now;
        now.live_view.pictures += 2;
        EXPECT_EQ(long_look(now, before, known_first()), PASS_FREE) << "a new value that stays is as good as the old one";
    }
}

TEST(PassLook, TwoNewPictures)
{
    for (U start : {100u, 0xFFFFFFFFu, 0xFFFFFFFEu})
        for (U more = 0; more < 5; more++)
            EXPECT_EQ(long_look(calm(start + more), calm(start), known_first()), more >= 2 ? PASS_FREE : PASS_WHY_NO_NEW_PICTURE) << start << " + " << more;
}

TEST(PassLook, RegistersThatWereNotReadAreNotJudged)
{
    pass_look now = calm(102), before = calm(100);
    now.users[1] = before.users[1] = 0;
    now.registers = before.registers = {};
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_UNPOWERED);
    now.power_off = before.power_off = 1;
    EXPECT_EQ(long_look(now, before, known_first()), PASS_WHY_POWER_OFF) << "first of all";
}

// --- While parts of ours are open ---

pass_look with_ours_open(pass_look l)
{
    own_power_add(l);
    l.reader.end_receiver = l.writer.receivers[1] = Ours + 0x100;
    l.registers.port_selector = 0x17;
    l.registers.port_control = l.registers.writer_control = 0;
    l.registers.writer_clock = l.registers.cutter_clock = l.registers.scaler_clock = l.registers.counter_clock = 1;
    l.registers.writer_source = 0x1E;
    l.registers.cutter_source = 2;
    l.registers.scaler_source = 0x24;
    l.registers.counter_source = 0x0D;
    l.registers.reader_picture_end = 0x12345678;
    return l;
}

TEST(PassLook, OnlyCanonsOwnWordsEndACount)
{
    const std::set<pass_why> of_canon = {PASS_WHY_POWER_OFF, PASS_WHY_NO_LIVE_VIEW, PASS_WHY_DRIVE_MODE, PASS_WHY_MEMORY, PASS_WHY_SEMAPHORE, PASS_WHY_AREA,
                                         PASS_WHY_HDMI, PASS_WHY_LIVE_PATH, PASS_WHY_CANON_WAVEFORM, PASS_WHY_OUTPUTS, PASS_WHY_LIVE_READER, PASS_WHY_UNPOWERED};
    pass_misfit misfit{};
    for (auto make : {calm, calm_two_outputs}) {
        const pass_look now = with_ours_open(make(100)), before = make(100);
        EXPECT_EQ(single_pass_look_why_path_lost(&now, &before, &misfit), PASS_FREE);
    }
    for (const Fault &fault : faults()) {
        if (fault.index == INDEX(registers.taken))
            continue;                     // follows from the users, a look never says it alone
        pass_look now = with_ours_open(calm());
        const pass_look before = calm();
        word(now, fault.index) = fault.value;
        const bool port = fault.index == INDEX(registers.live_selector) || fault.index == INDEX(outputs.port_mode);
        // The others are words of a part that is ours now: somebody else asks for them
        EXPECT_EQ(single_pass_look_why_path_lost(&now, &before, &misfit), port || of_canon.count(fault.why) ? fault.why : PASS_FREE) << fault.index;
    }
    pass_look other = with_ours_open(calm());
    other.live_path.number++;
    const pass_look before = calm();
    EXPECT_EQ(single_pass_look_why_path_lost(&other, &before, &misfit), PASS_WHY_CHANGED) << "another live view";
}

TEST(PassLook, NothingMayMoveBeforeTheStart)
{
    const pass_look wanted = with_ours_open(calm(100));
    for (U i = 0; i < Words; i++) {
        pass_look now = wanted;
        word(now, i) ^= 1;
        pass_misfit misfit{};
        const bool picture = i == INDEX(live_view.pictures);
        EXPECT_EQ(single_pass_look_why_moved(&now, &wanted, &misfit), picture ? PASS_FREE : PASS_WHY_CHANGED) << i;
        EXPECT_EQ(misfit.place, picture ? 0 : i * 4) << i;
    }
}

constexpr U OfReader = 1u << PASS_RECEIVER_READER_END | 1u << PASS_RECEIVER_READER_ANSWER;
TEST(PassLook, WhatStandsAfterAClose)
{
    const pass_known known = known_later();
    pass_misfit misfit{};
    const pass_look good = after_count(calm());
    EXPECT_EQ(single_pass_look_why_not_closed(&good, &known, OfReader, &misfit), PASS_FREE);
    for (U index : {INDEX(reader.hold), INDEX(registers.reader_status), INDEX(registers.reader_enable), INDEX(registers.port_selector),
                    INDEX(registers.port_control), INDEX(registers.writer_events), INDEX(registers.writer_control), INDEX(registers.writer_source),
                    INDEX(registers.cutter_source), INDEX(registers.scaler_source), INDEX(registers.counter_source), INDEX(registers.writer_clock),
                    INDEX(registers.cutter_clock), INDEX(registers.scaler_clock), INDEX(registers.counter_clock), INDEX(writer.receivers[0]),
                    INDEX(writer.receivers[1]), INDEX(writer.receivers[6]), INDEX(counter.receiver)}) {
        pass_look look = good;
        word(look, index) ^= 1;
        EXPECT_EQ(single_pass_look_why_not_closed(&look, &known, OfReader, &misfit), PASS_WHY_NOT_CLOSED) << index;
        EXPECT_EQ(misfit.place, index * 4);
    }
    pass_look look = good;
    look.registers = {};
    EXPECT_EQ(single_pass_look_why_not_closed(&look, &known, OfReader, &misfit), PASS_WHY_UNPOWERED);
    look = after_canon_waveform(good);
    EXPECT_EQ(single_pass_look_why_not_closed(&look, &known, OfReader, &misfit), PASS_FREE) << "Canon has its receiver at the counter again";
    for (U which = 0; which < PASS_RECEIVERS; which++) {
        look = good;
        look.own.receivers |= 1u << which;
        const bool of_reader = OfReader >> which & 1;
        EXPECT_EQ(single_pass_look_why_not_closed(&look, &known, OfReader, &misfit), of_reader ? PASS_WHY_NOT_CLOSED : PASS_FREE) << which;
        EXPECT_EQ(single_pass_look_why_not_closed(&look, &known, 0, &misfit), PASS_FREE);
    }
}

TEST(PassLook, WhenCanonsServicesMayPutReceiversIn)
{
    const pass_known known = known_later();
    pass_misfit misfit{};
    const auto why = [&](const pass_look &look) { return single_pass_look_why_services_refused(&look, &known, &misfit); };
    const pass_look nobodys = calm(), used = after_count(calm());
    EXPECT_EQ(why(nobodys), PASS_FREE);
    EXPECT_EQ(why(used), PASS_FREE);
    const struct { U index, value; pass_why want; } wrong[] = {
        {INDEX(writer.colour_job[0]), 1, PASS_WHY_WRITER}, {INDEX(writer.colour_job[1]), 1, PASS_WHY_WRITER}, {INDEX(reader.partner), 0x3B, PASS_WHY_READER},
        {INDEX(reader.partner_channels), 2, PASS_WHY_READER}, {INDEX(reader.partner_channels), 0, PASS_WHY_READER},
        {INDEX(reader.interrupt.cores), 1, PASS_WHY_INTERRUPT}, {INDEX(reader.interrupt.cores), 3, PASS_WHY_INTERRUPT},
        {INDEX(reader.interrupt.cores), 2, PASS_FREE}, {INDEX(writer.interrupt.cores), 1, PASS_WHY_INTERRUPT}, {INDEX(counter.interrupt.cores), 1, PASS_WHY_INTERRUPT}
    };
    for (const auto &w : wrong) {
        pass_look look = used;
        word(look, w.index) = w.value;
        EXPECT_EQ(why(look), w.want) << w.index;
        EXPECT_TRUE(w.want == PASS_FREE || misfit.wanted != misfit.found);
    }
}

TEST(PassLook, TheCloseGoesOnWithoutOurReceiverAtTheCounter)
{
    const pass_known known = known_later();
    const auto harmless = [&](const pass_look &look) { return single_pass_look_is_counter_harmless(&look, &known) != 0; };
    EXPECT_TRUE(harmless(calm())) << "nobody's";
    EXPECT_FALSE(harmless(after_count(calm()))) << "ours is in";
    pass_look look = after_canon_waveform(calm());
    EXPECT_TRUE(harmless(look));
    look.outputs.units_in_use = 0x00200000;
    EXPECT_FALSE(harmless(look)) << "Canon's waveform is open";
    look.outputs.units_in_use = 0;
    look.counter.canon_waits = 1;
    EXPECT_FALSE(harmless(look));
}

TEST(PassLook, OurOwnPowerKeepsTheRegisters)
{
    pass_look look = with_ours_open(calm());
    look.power_off = 1;
    EXPECT_EQ(single_pass_look_may_read_registers(&look), 1) << "a count that has begun is closed";
}

TEST(PassLook, TheRecordOfThePicture)
{
    EXPECT_EQ(offsetof(live_picture_record, frame), 4u);
    EXPECT_EQ(offsetof(live_picture_record, address_low), 0x10u);
    EXPECT_EQ(offsetof(live_picture_record, address_high), 0x14u);
    EXPECT_EQ(offsetof(live_picture_record, width), 0x18u);
    EXPECT_EQ(offsetof(live_picture_record, width_again), 0x1Cu);
    EXPECT_EQ(offsetof(live_picture_record, lines), 0x20u);
}

// Whether the copy engine may work while parts of ours are open: its rights alone decide, whatever live view does meanwhile
TEST(PassLook, WhenTheMemoryMayBeCopied)
{
    const std::set<U> decide = {INDEX(power_off), INDEX(memory.configuration), INDEX(memory.configuration_second), INDEX(memory.list_loaded),
        INDEX(memory.right_reader), INDEX(memory.right_live_reader), INDEX(memory.right_writer), INDEX(memory.right_copy_own), INDEX(memory.right_copy_picture)};
    for (U index = 0; index < Words; index++) {
        pass_look look = after_count(calm());
        own_power_add(look);
        EXPECT_TRUE(single_pass_look_may_copy(&look));
        word(look, index) ^= 1;
        EXPECT_EQ(single_pass_look_may_copy(&look) == 0, decide.count(index) == 1) << index;
    }
}
} // namespace
