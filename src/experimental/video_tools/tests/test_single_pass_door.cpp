// SPDX-License-Identifier: GPL-2.0-or-later
//
// The door in the camera: does each function call the service of Canon's that the description names, with these arguments and in this order? What it does
// when Canon says no. The numbers stand here once more, from the description.
// Real: single_pass_door_driver.c, single_pass_read_driver.c, and all files of a count behind them.
// Mocks: Canon's functions, the registers and the copy engine (support/single_pass_door_host.h, support/single_pass_memory.h).
// Limits: each step of a copy refused, all three tries, windows 1 to 5 of the engine and the numbers beside them, an answer that does not come within 15 us,
// each word of both looks that moves.
#include "support/single_pass_gtest.h"
extern "C" {
#include "single_pass_canon.h"
#include "single_pass_area.h"
#include "single_pass_fetch.h"
#include "single_pass_door.h"
#include "support/single_pass_door_host.h"
#include "support/single_pass_memory.h"
#include "single_pass.h"
}

namespace {
using U = uint32_t;
constexpr U Channel = 0x56, Writer = 0xD000202, Counter = 0xB000000, OwnerPlace = 0xFF558, EventPlace = 0xD27306DC, Wake = 0xA7003A, Handle = 0x4D1B2C;

using Call = std::pair<std::string, std::vector<uint64_t>>;          // name and arguments
// What was called since the last question, with as many arguments as the wanted list has
void expect_calls(const std::vector<Call> &wanted)
{
    std::vector<Call> made;
    for (unsigned i = 0; i < door_calls_made; i++) {
        size_t count = i < wanted.size() ? wanted[i].second.size() : 0;
        made.push_back({door_calls[i].name, {door_calls[i].arguments, door_calls[i].arguments + count}});
    }
    EXPECT_EQ(made, wanted);
    door_calls_made = 0;
}

struct Door : testing::Test {
    void SetUp() override
    {
        fake_ram_reset();
        door_host_reset();
        fake_ram_set(0x4F50, 0x340022);
        fake_ram_set(OwnerPlace, 0);
        fake_ram_set(0xFDF58 + 8 * 3, 0);
        fake_ram_set(0x1537E8, 0x3A);
        fake_ram_set(0x3A814, 0);
        fake_ram_set(0x3A818, 0);
        fake_ram_set(EventPlace, 0);
        for (U event = 0; event < 7; event++)
            fake_ram_set(0x2FC18 + 4 * event, 0);
        for (U unit = 0; unit < 10; unit++)
            fake_ram_set(0x182D20 + 4 * unit, 1);
        for (const auto &[address, value] : Rights)
            fake_ram_set(address, value);
    }
    // Where Canon says that the copy engine may use the memory, as seen on a camera
    const std::vector<std::pair<U, U>> Rights = {{0x45A4, 0}, {0x4F48, 1}, {0x4F4C, 1}, {0x13850, 0x5D3E0001}, {0x13C7C, 0x100}, {0x13C78, 0x10000},
                                                 {0x13B70, 0x100}, {0x13BC0, 1}, {0x138E0, 0x10000}};
    void TearDown() override
    {
        fake_ram_on_read = nullptr;
        EXPECT_EQ(door_camera_stops, 0u) << "a use that can stop the camera";
    }
};

TEST_F(Door, RegistersAreReadAndWrittenAtTheirPlace)
{
    fake_ram_set(0xD2730064, 5);
    EXPECT_EQ(single_pass_door_register_read(0xD2730064), 5u);
    single_pass_door_register_write(0xD2730064, 6);
    EXPECT_EQ(*fake_ram_word(0xD2730064), 6u);
}

TEST_F(Door, PowerOffAndTheClock)
{
    fake_ram_set(0x45A4, 0);
    EXPECT_FALSE(single_pass_door_is_power_off());
    fake_ram_set(0x45A4, 1);
    EXPECT_TRUE(single_pass_door_is_power_off());
    fake_ram_set(0xC021000C, 10);                                   // counts down
    const U before = single_pass_door_time_read();
    fake_ram_set(0xC021000C, 0xFFFFFFFB);
    EXPECT_EQ(single_pass_door_time_read() - before, 15u);
}

TEST_F(Door, AGrantComesOnceWithTheNumberOfItsQuestion)
{
    pass_grant grant{};
    EXPECT_EQ(single_pass_door_area_ask(41), 1);
    expect_calls({{"RequestArea", {0x1C, 1, 41}}});
    EXPECT_FALSE(single_pass_door_area_grant_receive(&grant)) << "no answer yet";
    for (U round = 0; round < 9; round++) {                         // more often than there are places
        door_granted(door_granted_argument + round, Handle + round);
        ASSERT_TRUE(single_pass_door_area_grant_receive(&grant));
        EXPECT_EQ(grant.question, 41 + round);
        EXPECT_EQ(grant.handle, Handle + round);
        EXPECT_EQ(grant.address, 0x300000000u + 96 * (Handle + round));
        EXPECT_EQ(grant.bytes, 2 * (Handle + round));
        EXPECT_FALSE(single_pass_door_area_grant_receive(&grant)) << "only once";
    }
    single_pass_door_area_return(&grant);
    expect_calls({{"ReturnArea", {Handle + 8, 1}}});
}

TEST_F(Door, OurReceiverAtTheCounterIsKnownAgain)
{
    single_pass_door_counter_receiver_enter(1);
    EXPECT_TRUE(single_pass_door_is_own_receiver(*fake_ram_word(0x3A814)));
    EXPECT_FALSE(single_pass_door_is_own_receiver(0));
    EXPECT_FALSE(single_pass_door_is_own_receiver(0xE0A2101B)) << "Canon's";
    EXPECT_TRUE(single_pass_may_replace_receiver(*fake_ram_word(0x3A814))) << "no count is open";
    EXPECT_EQ(single_pass_receiver_look(0x3A814), 0xE0A2101Bu) << "as good as Canon's";
    *fake_ram_word(0x3A814) = 0x1234;
    EXPECT_EQ(single_pass_receiver_look(0x3A814), 0x1234u) << "of others";
}

TEST_F(Door, CopiesWithTheEngine)
{
    EXPECT_EQ(single_pass_door_memory_copy(0x3310DDF20, 0x1132A6B70, 460800).step, PASS_FETCH_GOOD);
    expect_calls({{"Copy", {0x310DDF20, 3, 0x132A6B70, 1, 460800, 1, 2}}});
    door_answers.copy = -6;
    const pass_fetched refused = single_pass_door_memory_copy(0x3310DDF20, 0x1132A6B70, 32);
    EXPECT_TRUE(refused.step == PASS_FETCH_COPY && refused.answer == -6);
}

// The engine of these tests takes what the description says and nothing else, so that no test is good with a copy that a camera refuses
TEST_F(Door, WhatTheEngineTakes)
{
    const struct { uint64_t target, source; U bytes; bool good; } copies[] = {
        {0x3310DDF20, 0x1132A6B70, 64, true}, {0x3310DDF20, 0x1132A6B80, 32, true}, {0x3310DDF30, 0x1132A6B70, 64, false}, {0x3310DDF20, 0x1132A6B78, 64, false},
        {0x3310DDF20, 0x1132A6B70, 48, false}, {0x3310DDF20, 0x1132A6B70, 0, false}, {0x3310DDF20, 0x3310DDF00, 64, false}, {0x3310DDF20, 0x3310DDF50, 64, false},
        {0x3310DDF20, 0x3310DDF60, 64, true}, {0x3310DDF20, 0x3310DDEE0, 64, true}, {0x3310DDF20, 0x1310DDF20, 64, true}
    };
    for (const auto &c : copies)
        EXPECT_EQ(single_pass_door_memory_copy(c.target, c.source, c.bytes).step, c.good ? PASS_FETCH_GOOD : PASS_FETCH_COPY)
            << std::hex << c.target << " from " << c.source << " bytes " << c.bytes;
}

// Into the area with direction 0. Back in two steps: what stands in the buffer to the memory (0), then the copy itself (1)
TEST_F(Door, ABufferHasTheDirectionOfItsCopy)
{
    alignas(32) U buffer[8] = {};
    const U address = U(uintptr_t(buffer));
    EXPECT_EQ(single_pass_door_memory_write(0x322222220, buffer, 32).step, PASS_FETCH_GOOD);
    expect_calls({{"Map", {address, 32, 0, 1}}, {"Copy", {0x22222220, 3, PORT_BUS_LOW, 5, 32, 1, 2}}, {"Unmap", {address, 32, 0, 1}}});
    EXPECT_EQ(single_pass_door_memory_read(buffer, 0x322222220, 32).step, PASS_FETCH_GOOD);
    expect_calls({{"Map", {address, 32, 0, 1}}, {"Unmap", {address, 32, 0, 1}}, {"Map", {address, 32, 1, 1}},
        {"Copy", {PORT_BUS_LOW, 5, 0x22222220, 3, 32, 1, 2}}, {"Unmap", {address, 32, 1, 1}}});
}

TEST_F(Door, AWriteThatIsRefused)
{
    alignas(32) U buffer[8] = {};
    const auto refused = [&](pass_fetch_step step, int answer, const std::vector<Call> &calls) {
        const pass_fetched written = single_pass_door_memory_write(0x322222220, buffer, 32);
        EXPECT_TRUE(written.step == step && written.answer == answer) << written.step << " " << written.answer;
        expect_calls(calls);
        door_answers.map[0] = door_answers.copy = door_answers.unmap[0] = 0;
    };
    door_answers.map[0] = 3;
    refused(PASS_FETCH_MARKS_BEGIN, 3, {{"Map", {}}});
    door_answers.copy = -2;
    refused(PASS_FETCH_COPY, -2, {{"Map", {}}, {"Copy", {}}, {"Unmap", {}}});
    door_answers.unmap[0] = 3;
    refused(PASS_FETCH_MARKS_END, 3, {{"Map", {}}, {"Copy", {}}, {"Unmap", {}}});
    door_answers.copy = -2, door_answers.unmap[0] = 3;
    refused(PASS_FETCH_COPY, -2, {{"Map", {}}, {"Copy", {}}, {"Unmap", {}}});
}

// Each step of a read says no once: the answer names it and holds what it said, and nothing behind it is done but the end of a buffer that was begun
TEST_F(Door, AReadSaysWhichStepWasRefused)
{
    const std::vector<Call> all = {{"Map", {}}, {"Unmap", {}}, {"Map", {}}, {"Copy", {}}, {"Unmap", {}}};
    const struct { int *place; int says; pass_fetch_step step; size_t calls; } cases[] = {
        {&door_answers.map[0], 3, PASS_FETCH_MARKS_BEGIN, 1}, {&door_answers.unmap[0], 3, PASS_FETCH_MARKS_END, 2},
        {&door_answers.map[1], -7, PASS_FETCH_BUFFER_BEGIN, 3}, {&door_answers.copy, -2, PASS_FETCH_COPY, 5}, {&door_answers.unmap[1], 3, PASS_FETCH_BUFFER_END, 5}
    };
    alignas(32) U buffer[8] = {};
    for (const auto &k : cases) {
        *k.place = k.says;
        const pass_fetched fetched = single_pass_door_memory_read(buffer, 0x322222220, 32);
        EXPECT_EQ(fetched.step, k.step);
        EXPECT_EQ(fetched.answer, k.says) << k.step;
        expect_calls({all.begin(), all.begin() + long(k.calls)});
        *k.place = 0;
    }
    door_answers.copy = -2, door_answers.unmap[1] = 3;
    EXPECT_EQ(single_pass_door_memory_read(buffer, 0x322222220, 32).step, PASS_FETCH_COPY) << "the first one that said no";
}

// The upper half of an address that is none of the engine's windows, 1 to 5, would stop the camera: no such copy is asked for
TEST_F(Door, NoCopyWithAnAddressInNoWindow)
{
    alignas(32) U buffer[8] = {};
    for (uint64_t window = 0; window < 8; window++) {
        const bool good = window >= 1 && window <= 5;
        for (bool target : {true, false}) {
            const uint64_t strange = window << 32 | 0x310DDF20, usual = 0x1132A6B80;
            const pass_fetched copied = single_pass_door_memory_copy(target ? strange : usual, target ? usual : strange, 32);
            EXPECT_EQ(copied.step, good ? PASS_FETCH_GOOD : PASS_FETCH_WINDOW);
            EXPECT_EQ(copied.answer, good ? 0 : int(window));
        }
        EXPECT_EQ(door_calls_made, good ? 2u : 0u) << window;
        door_calls_made = 0;
        door_answers.bus_window = U(window);
        const pass_fetched fetched = single_pass_door_memory_read(buffer, 0x322222220, 32);
        EXPECT_EQ(fetched.step, good ? PASS_FETCH_GOOD : PASS_FETCH_WINDOW);
        EXPECT_EQ(fetched.answer, good ? 0 : int(window));
        EXPECT_EQ(door_calls_made, good ? 5u : 4u) << "begun and ended in any case: " << window;
        door_calls_made = 0;
    }
}

TEST_F(Door, TheCoreIsAskedOfTheProcessor)
{
    for (U core : {1u, 0u}) {
        door_answers.core = core;
        EXPECT_EQ(single_pass_door_core_find(), core);
    }
}

TEST_F(Door, TheSemaphoreIsNeverWaitedForWithoutALimit)
{
    EXPECT_TRUE(single_pass_door_configuration_lock());
    ASSERT_EQ(door_calls_made, 1u);
    EXPECT_EQ(door_calls[0].arguments[0], 0x340022u);
    EXPECT_GT(door_calls[0].arguments[1], 0u);
    EXPECT_TRUE(single_pass_door_configuration_unlock());
    door_answers.take = door_answers.give = 9;
    EXPECT_FALSE(single_pass_door_configuration_lock());
    door_calls_made = 0;
    EXPECT_FALSE(single_pass_door_configuration_unlock()) << "none is ours";
    expect_calls({});
    door_answers.take = 0;
    EXPECT_TRUE(single_pass_door_configuration_lock());
    door_answers.give = 0;
    EXPECT_TRUE(single_pass_door_configuration_unlock());
    door_calls_made = 0;
    fake_ram_set(0x4F50, 0);
    EXPECT_FALSE(single_pass_door_configuration_lock());
    expect_calls({});
}

TEST_F(Door, TheSemaphoreThatWasTakenGoesBack)
{
    EXPECT_TRUE(single_pass_door_configuration_lock());
    fake_ram_set(0x4F50, 0x350022);                                 // Canon has made another one meanwhile
    EXPECT_TRUE(single_pass_door_configuration_unlock());
    expect_calls({{"Take", {0x340022}}, {"Give", {0x340022}}});
}

// Its return reports a fault: it is that one which is taken anew, until it can be had, and then it goes back. After that Canon's word counts again
TEST_F(Door, TheSemaphoreThatWasLostIsTakenAnew)
{
    EXPECT_TRUE(single_pass_door_configuration_lock());
    door_answers.give = 9;
    EXPECT_FALSE(single_pass_door_configuration_unlock());
    door_calls_made = 0;
    door_answers.take = 9;
    for (U word : {0x350022u, 0u}) {
        fake_ram_set(0x4F50, word);
        EXPECT_FALSE(single_pass_door_configuration_lock());
        expect_calls({{"Take", {0x340022}}});
    }
    door_answers.take = door_answers.give = 0;
    EXPECT_TRUE(single_pass_door_configuration_lock());
    EXPECT_TRUE(single_pass_door_configuration_unlock());
    expect_calls({{"Take", {0x340022}}, {"Give", {0x340022}}});
    fake_ram_set(0x4F50, 0x350022);
    EXPECT_TRUE(single_pass_door_configuration_lock());
    EXPECT_TRUE(single_pass_door_configuration_unlock());
    expect_calls({{"Take", {0x350022}}, {"Give", {0x350022}}});
}

// A start for which somebody still waits. No word has moved: started
bool starts(const pass_look &wanted)
{
    const pass_start start = single_pass_door_start_if_still_good(&wanted, [] { return 0; });
    EXPECT_NE(start, PASS_START_STOP_WANTED);
    return start == PASS_START_DONE;
}

constexpr U Clock = 0xC021000C;            // counts down, in us
// How long the parts of a start take: the first look, the pause before the interrupts go off, reading, comparing and the start. By the reads of the clock
std::vector<U> parts;
size_t clock_reads;
U clock_now;
// How long the clock has gone on at its next read
void parts_set(const std::vector<U> &next)
{
    parts = next;
    clock_reads = 0;
    fake_ram_on_read = [](uint32_t address) {
        if (address == Clock)
            fake_ram_set(Clock, clock_now -= clock_reads < parts.size() ? parts[clock_reads] : 0), clock_reads++;
    };
}
using Times = std::array<U, 4>;           // the whole look with the interrupts off, the look before, reading, comparing and the start
Times times_read()
{
    return {single_pass_door_longest_read(PASS_PIECE_LAST_LOOK), single_pass_door_longest_read(PASS_PIECE_LOOK_BEFORE),
            single_pass_door_longest_read(PASS_PIECE_LOOK_READ), single_pass_door_longest_read(PASS_PIECE_LOOK_START)};
}

// Each part keeps its own longest time. The pause between the two looks, here 500, belongs to none of them
TEST_F(Door, TheLongestTimeOfEachPartIsKept)
{
    pass_look wanted{};
    single_pass_door_look_read(&wanted);
    const struct { U before, read, start; Times longest; } cases[] = {
        {40, 7, 5, {12, 40, 7, 5}}, {30, 6, 4, {12, 40, 7, 5}}, {41, 3, 6, {12, 41, 7, 6}}, {2, 9000, 1, {9001, 41, 9000, 6}}
    };
    for (const auto &s : cases) {
        parts_set({1000, s.before, 500, s.read, s.start});
        EXPECT_TRUE(starts(wanted));
        EXPECT_EQ(clock_reads, 5u);
        EXPECT_EQ(times_read(), s.longest);
    }
    fake_ram_set(0x45A4, 1);                                        // has moved: only the first look is made, and its time counts too
    parts_set({1000, 60, 70, 80, 90});
    EXPECT_FALSE(starts(wanted));
    EXPECT_EQ(times_read(), (Times{9001, 60, 9000, 6}));
}

TEST_F(Door, TheLongestTimeOfTheWritersReceiversIsKept)
{
    for (U us : {8u, 4u, 9u}) {
        parts_set({1000, us});
        EXPECT_TRUE(single_pass_door_writer_receivers_remove());
        EXPECT_EQ(single_pass_door_longest_read(PASS_PIECE_RECEIVERS_OUT), std::max(us, 8u));
    }
}

TEST_F(Door, PowerWithCanonsListForTheMoviePath)
{
    EXPECT_TRUE(single_pass_door_power_user_set(1));
    single_pass_door_power_user_set(0);
    expect_calls({{"PowerOn", {0xE172EA38}}, {"PowerOff", {0xE172EA38}}});
}

// Canon's function answers nothing. A unit of our list that has no user after it says that ours is not in: nothing may use a register then
TEST_F(Door, OurUserOfThePowerIsRefused)
{
    for (U unit = 0; unit < 10; unit++) {
        const bool ours = unit != 0 && unit != 5 && unit != 7;
        fake_ram_set(0x182D20 + 4 * unit, 0);
        door_calls_made = 0;
        EXPECT_EQ(single_pass_door_power_user_set(1), !ours) << unit;
        if (ours)
            expect_calls({{"PowerOn", {0xE172EA38}}, {"PowerOff", {0xE172EA38}}});           // out again of the units that had taken it
        pass_look look{};
        single_pass_door_memory_look_read(&look);
        EXPECT_EQ(look.own_power, U(!ours));
        if (!ours)
            single_pass_door_power_user_set(0);
        fake_ram_set(0x182D20 + 4 * unit, 1);
    }
}

// Each copy asks for the right of the engine itself, directly before the order. Each word is wrong for ever, then right again
TEST_F(Door, NoCopyWithoutTheRightOfTheEngine)
{
    alignas(32) U buffer[8] = {};
    for (const auto &[address, value] : Rights) {
        fake_ram_set(address, address == 0x45A4 ? 1 : 0);
        for (U round = 0; round < 3; round++) {
            door_calls_made = 0;
            EXPECT_EQ(single_pass_door_memory_copy(0x3310DDF20, 0x1132A6B70, 64).step, PASS_FETCH_RIGHT) << std::hex << address;
            expect_calls({});
            EXPECT_EQ(single_pass_door_memory_read(buffer, 0x322222220, 32).step, PASS_FETCH_RIGHT);
            expect_calls({{"Map", {}}, {"Unmap", {}}, {"Map", {}}, {"Unmap", {}}});
            EXPECT_EQ(single_pass_door_memory_write(0x322222220, buffer, 32).step, PASS_FETCH_RIGHT);
            expect_calls({{"Map", {}}, {"Unmap", {}}});
        }
        fake_ram_set(address, value);
        EXPECT_EQ(single_pass_door_memory_copy(0x3310DDF20, 0x1132A6B70, 64).step, PASS_FETCH_GOOD);
    }
}

// While an event was awaited somebody else has put a receiver in: none goes out, for the handler may be at work for them
TEST_F(Door, TheWritersReceiversStayBesideOneOfSomebodyElse)
{
    for (U event = 0; event < 7; event++) {
        fake_ram_set(0x2FC18 + 4 * event, 0xE0111111);
        for (U round = 0; round < 3; round++)
            EXPECT_FALSE(single_pass_door_writer_receivers_remove()) << event;
        expect_calls({});
        EXPECT_EQ(door_interrupts_off, 0u);
        fake_ram_set(0x2FC18 + 4 * event, 0);
        EXPECT_TRUE(single_pass_door_writer_receivers_remove());
        door_calls_made = 0;
    }
}

TEST_F(Door, TheReaderIsOpenedInTheOrderOfTheDescription)
{
    pass_words words{};
    words.reader = {0x23456780, 1280, 719, 0};
    single_pass_door_reader_open(&words);
    expect_calls({{"Prepare", {Channel}}, {"Address", {Channel, 0, 0x23456780, 3}}, {"Size", {Channel, 5, 640}}, {"Mode", {Channel, 0}},
                  {"Format", {Channel, 5, 0}}, {"Reset", {Channel}}});
    for (U i = 0; i < 12; i++)
        EXPECT_EQ(door_reader_sizes[i], i == 2 ? 640u : i == 6 ? 720u : 0u) << i;
    words.reader.colours = 1;             // the neutral of the panel's picture: Canon's service takes 1, only the register shows 2
    single_pass_door_reader_open(&words);
    EXPECT_EQ(door_calls[4].arguments[2], 1u);
    door_calls_made = 0;
    single_pass_door_reader_reset();
    single_pass_door_reader_end_finish();
    single_pass_door_reader_close();
    expect_calls({{"Reset", {Channel}}, {"Finish", {Channel}}, {"Clear", {Channel}}});
}

TEST_F(Door, TheReaderIsAskedToStopOnlyWithItsRightPartner)
{
    EXPECT_TRUE(single_pass_door_reader_stop());
    expect_calls({{"Stop", {Channel, 1, PASS_RECEIVER_READER_ANSWER}}});
    fake_ram_set(0x1537E8, 0x3B);
    EXPECT_FALSE(single_pass_door_reader_stop());
    expect_calls({});
}

TEST_F(Door, EachWayToStopTheCameraIsSeen)
{
    for (unsigned way = 0; way < 7; way++) {
        door_host_misuse(way);
        EXPECT_EQ(door_camera_stops, 1u) << way;
        door_host_reset();
    }
}

TEST_F(Door, ReceiversOfWriterAndReader)
{
    single_pass_door_receiver_enter(PASS_RECEIVER_WRITER_END);
    single_pass_door_receiver_enter(PASS_RECEIVER_WRITER_ANSWER);
    single_pass_door_receiver_enter(PASS_RECEIVER_READER_END);
    expect_calls({{"WriterReceiverIn", {Writer, 2, 1, PASS_RECEIVER_WRITER_END}}, {"WriterReceiverIn", {Writer, 0x40, 1, PASS_RECEIVER_WRITER_ANSWER}},
                  {"ReaderReceiverIn", {Channel, 1, PASS_RECEIVER_READER_END}}});
}

// The look at the waiting events and both removals are one piece with the interrupts off
TEST_F(Door, TheWritersReceiversGoOutInOnePiece)
{
    static unsigned looks, looks_with_interrupts_off;
    looks = looks_with_interrupts_off = 0;
    fake_ram_on_read = [](uint32_t address) {
        looks += address == EventPlace;
        looks_with_interrupts_off += address == EventPlace && door_interrupts_off;
    };
    for (unsigned mode : {0x13u, 0x93u}) {                          // bit 7: they were off before
        door_interrupts_before = mode;
        EXPECT_TRUE(single_pass_door_writer_receivers_remove());
        expect_calls({{"WriterReceiverOut", {Writer, 2}}, {"WriterReceiverOut", {Writer, 0x40}}});
        EXPECT_EQ(door_interrupts_off, mode >> 7) << "as before";
    }
    door_interrupts_before = 0x13;
    for (U bit = 0; bit < 7; bit++) {
        fake_ram_set(EventPlace, 1u << bit);
        EXPECT_FALSE(single_pass_door_writer_receivers_remove()) << bit;
        EXPECT_EQ(door_interrupts_off, 0u) << "on again, so that the event is served";
        expect_calls({});
    }
    fake_ram_set(EventPlace, 0xFFFFFF80);                           // no events of the writer
    EXPECT_TRUE(single_pass_door_writer_receivers_remove());
    EXPECT_EQ(looks, looks_with_interrupts_off);
    EXPECT_EQ(looks, 10u);
}

// The writer as our stop leaves it. Its answer comes when its events were read for the n-th time after the question; each read of the clock takes 1 us
struct Question : Door {
    static constexpr U Map = 0x3312E4A0, Stop = 0xD2738CA4, Reset = 0xD2730194, WriterClock = 0xD2730074, Source = 0xD27303F8, Start = 0xD2738C3C,
                       Places = 0x2FC18, Pulse = 0x80000000;
    static inline U answers_at, polls, resets, off_too_early;
    U answer_us = 77;

    void SetUp() override
    {
        Door::SetUp();
        answers_at = polls = resets = off_too_early = 0;
        for (U zero : {0x45A4u, Source, Stop, Reset})
            fake_ram_set(zero, 0);
        fake_ram_set(WriterClock, 1);
        fake_ram_set(Start, Map);
        for (U event = 0; event < 7; event++)
            fake_ram_set(Places + 4 * event, event == 1 || event == 6 ? door_host_own_receiver() : 0);
        fake_ram_on_read = [](uint32_t address) {
            off_too_early += !door_interrupts_off;
            resets += address == Reset;
            if (address == Clock)
                fake_ram_set(Clock, --clock_now);
            if (address == EventPlace && ++polls == answers_at)
                fake_ram_set(EventPlace, 0x40);
        };
    }
    pass_question ask() { return single_pass_door_writer_ask(Map, &answer_us); }
    static U word(U address)
    {
        fake_ram_on_read = nullptr;
        return *fake_ram_word(address);
    }
};

// The answer stands there: the request is left to Canon's handler, which runs as soon as the interrupts are on
TEST_F(Question, AnswerInTime)
{
    answers_at = 4;                       // the first read is the last look
    EXPECT_EQ(ask(), PASS_QUESTION_ANSWERED);
    EXPECT_EQ(answer_us, 3u);
    EXPECT_EQ(resets, 0u);
    EXPECT_EQ(off_too_early, 0u) << "one piece with the interrupts off";
    EXPECT_EQ(door_interrupts_off, 0u);
    EXPECT_EQ(word(Stop), 1u);
    expect_calls({});
}

// A count that runs when the camera begins to switch off is stopped as every other: our user keeps the power of the writer
TEST_F(Question, AskedWhileTheCameraSwitchesOff)
{
    fake_ram_set(0x45A4, 1);
    answers_at = 4;
    EXPECT_EQ(ask(), PASS_QUESTION_ANSWERED);
    EXPECT_EQ(word(Stop), 1u);
}

// None comes: 15 times 0, the request away, the pulse. All of it below 20 us, and the longest time says so
TEST_F(Question, NoAnswer)
{
    for (unsigned mode : {0x13u, 0x93u}) {                          // bit 7: they were off before
        SetUp();
        door_interrupts_before = mode;
        EXPECT_EQ(ask(), PASS_QUESTION_TAKEN_BACK);
        EXPECT_EQ(answer_us, 77u);
        EXPECT_EQ(resets, 16u);
        EXPECT_EQ(off_too_early, 0u);
        EXPECT_EQ(door_interrupts_off, mode >> 7) << "as before";
        const U longest = single_pass_door_longest_read(PASS_PIECE_WRITER_ASK);
        EXPECT_TRUE(longest >= 15 && longest < 20) << longest;
        EXPECT_EQ(word(Stop), 0u);
        EXPECT_EQ(word(Reset), Pulse);
    }
    door_interrupts_before = 0x13;
}

// The request is over only with a clock and a 0. Without a clock it is not even read. One piece with the interrupts off
TEST_F(Question, IsTheRequestOver)
{
    for (unsigned mode : {0x13u, 0x93u})
        for (U clock : {0u, 1u})
            for (U stop : {0u, 1u}) {
                SetUp();
                door_interrupts_before = mode;
                fake_ram_set(WriterClock, clock);
                fake_ram_set(Stop, stop);
                static U stops;
                stops = 0;
                fake_ram_on_read = [](uint32_t address) {
                    off_too_early += !door_interrupts_off;
                    stops += address == Stop;
                };
                EXPECT_EQ(single_pass_door_is_request_over(), int(clock && !stop));
                EXPECT_EQ(stops, clock);
                EXPECT_EQ(off_too_early, 0u);
                EXPECT_EQ(door_interrupts_off, mode >> 7) << "as before";
            }
    door_interrupts_before = 0x13;
}

// What nobody has served is ended: the events that wait and those asked for, each in Canon's way, and the request in the same piece
TEST_F(Question, EventsAreEnded)
{
    struct Case { U waits, wanted, stop, clock, source, ended; };
    for (const Case &now : std::initializer_list<Case>{{0x40, 0x40, 1, 1, 0, 0x40}, {0, 0x40, 1, 1, 0, 0x40}, {0, 0x40, 0, 1, 0, 0x40}, {2, 0, 0, 1, 0, 2},
             {0x7F, 0, 0, 1, 0, 0x7F}, {2, 0x42, 1, 1, 0x1D, 0x42}, {0x80, 0, 0, 1, 0, 0}, {0x40, 0x42, 1, 0, 0x1E, 0x42}})
        for (unsigned mode : {0x13u, 0x93u}) {
            SetUp();
            door_calls_made = 0;
            door_interrupts_before = mode;
            SCOPED_TRACE(std::to_string(now.waits) + " " + std::to_string(now.wanted) + " " + std::to_string(now.clock));
            fake_ram_set(EventPlace, now.waits);
            fake_ram_set(Stop, now.stop);
            fake_ram_set(WriterClock, now.clock);
            fake_ram_set(Source, now.source ? WRITER_SOURCE_COUNTER : 0);
            const bool back = now.clock && now.stop;
            EXPECT_EQ(single_pass_door_writer_events_end(Map, now.wanted), now.ended);
            EXPECT_EQ(off_too_early, 0u) << "one piece with the interrupts off";
            EXPECT_EQ(door_interrupts_off, mode >> 7) << "as before";
            EXPECT_EQ(resets, back ? 16u : 0u);
            EXPECT_EQ(word(Stop), back ? 0u : now.stop) << "without a clock no write";
            EXPECT_EQ(word(Reset), back ? Pulse : 0u);
            U calls = 0;
            for (U event = 0; event < 7; event++)
                if (now.ended >> event & 1) {
                    ASSERT_LT(calls, door_calls_made);
                    EXPECT_STREQ(door_calls[calls].name, "WriterReceiverOut");
                    EXPECT_EQ(door_calls[calls].arguments[0], Writer);
                    EXPECT_EQ(door_calls[calls++].arguments[1], 1u << event);
                }
            EXPECT_EQ(calls, door_calls_made);
        }
    door_interrupts_before = 0x13;
}

// Somebody else has the writer: nothing is called and nothing is written
TEST_F(Question, NothingIsEndedForSomebodyElse)
{
    std::vector<std::pair<U, U>> strange = {{Source, WRITER_SOURCE_COUNTER + 1}, {Start, Map + 640}};
    for (U event = 0; event < 7; event++)
        strange.emplace_back(Places + 4 * event, 0xE0111111);
    for (const auto &[address, value] : strange) {
        SetUp();
        fake_ram_set(address, value);
        fake_ram_set(EventPlace, 0x42);
        fake_ram_set(Stop, 1);
        EXPECT_EQ(single_pass_door_writer_events_end(Map, 0x40), 0u) << std::hex << address;
        EXPECT_EQ(resets, 0u);
        EXPECT_EQ(door_interrupts_off, 0u);
        EXPECT_EQ(word(Stop), 1u);
        expect_calls({});
    }
}

// Another event is no answer
TEST_F(Question, AnotherEventIsNoAnswer)
{
    static U seen;
    seen = 0;
    fake_ram_on_read = [](uint32_t address) {
        if (address == Clock)
            fake_ram_set(Clock, --clock_now);
        if (address == EventPlace && ++seen == 3)
            fake_ram_set(EventPlace, 0x3F);
    };
    EXPECT_EQ(ask(), PASS_QUESTION_TAKEN_BACK);
}

// One word is not as we have left it: no question, not one write, and without a clock no register of the unit is read
TEST_F(Question, NotAsked)
{
    std::vector<std::pair<U, U>> strange = {{WriterClock, 0}, {Source, 0x1E}, {Start, Map + 640}};
    for (U event = 0; event < 7; event++) {
        strange.emplace_back(EventPlace, 1u << event);
        strange.emplace_back(Places + 4 * event, 0xE0111111);
    }
    strange.emplace_back(Places + 4, 0);
    strange.emplace_back(Places + 24, 0);
    for (const auto &[address, value] : strange) {
        SetUp();
        fake_ram_set(address, value);
        fake_ram_set(Reset, 0x1234);
        static bool inside;
        inside = false;
        fake_ram_on_read = [](uint32_t used) { inside = inside || used == Start; };
        EXPECT_EQ(ask(), PASS_QUESTION_NOT_ASKED) << std::hex << address;
        EXPECT_FALSE(inside && address == WriterClock);
        EXPECT_EQ(door_interrupts_off, 0u);
        EXPECT_EQ(word(Stop), 0u);
        EXPECT_EQ(word(Reset), 0x1234u);
    }
}

TEST_F(Door, TheReadersReceiverStaysWhenItsInterruptBelongsToTheOtherCore)
{
    for (U cores : {0u, 1u, 2u, 3u}) {
        fake_ram_set(OwnerPlace, cores << 6);
        const bool may = cores != 1;                                // our core is core 1, its bit is 2
        EXPECT_EQ(single_pass_door_reader_receiver_remove(), may) << cores;
        may ? expect_calls({{"ReaderReceiverOut", {Channel}}}) : expect_calls({});
    }
}

TEST_F(Door, EachReceiverCountsForItself)
{
    U before[PASS_RECEIVERS];
    for (int i = 0; i < PASS_RECEIVERS; i++)
        before[i] = single_pass_door_receiver_count(pass_receiver(i));
    EXPECT_TRUE(single_pass_door_wake_make());
    single_pass_door_receiver_enter(PASS_RECEIVER_READER_END);
    door_calls_made = 0;
    door_receiver(PASS_RECEIVER_READER_END);
    door_receiver(PASS_RECEIVER_READER_END);
    door_receiver(PASS_RECEIVER_COUNTER_EMPTY);
    door_receiver(PASS_RECEIVERS);                                  // none of ours: nothing happens
    expect_calls({{"Give", {Wake}}, {"Give", {Wake}}});             // only an end that somebody sleeps for wakes the task
    door_receiver(PASS_RECEIVER_WRITER_END);
    expect_calls({{"Give", {Wake}}});
    for (int i = 0; i < PASS_RECEIVERS; i++)
        EXPECT_EQ(single_pass_door_receiver_count(pass_receiver(i)) - before[i],
                  i == PASS_RECEIVER_READER_END ? 2u : i == PASS_RECEIVER_COUNTER_EMPTY || i == PASS_RECEIVER_WRITER_END ? 1u : 0u);
}

TEST_F(Door, TheCountersReceiverGoesInOnceAndIsLookedAt)
{
    EXPECT_FALSE(single_pass_door_counter_receiver_enter(0)) << "not in yet";
    expect_calls({});
    EXPECT_TRUE(single_pass_door_counter_receiver_enter(1));
    expect_calls({{"CounterReceiverIn", {Counter, 1, 1, PASS_RECEIVER_COUNTER_EMPTY}}});
    EXPECT_TRUE(single_pass_door_counter_receiver_enter(0));
    expect_calls({});
    pass_known known{};
    known.picture_end = 7;
    single_pass_door_known_read(&known);
    EXPECT_EQ(known.core, 1u);
    EXPECT_EQ(known.counter_receiver, *fake_ram_word(0x3A814));
    EXPECT_EQ(known.counter_receiver & 1, 1u);
    EXPECT_EQ(known.counter_argument, *fake_ram_word(0x3A818));
    EXPECT_EQ(known.picture_end, 7u) << "the rest is untouched";
    fake_ram_set(0x3A818, 0x30650);
    EXPECT_FALSE(single_pass_door_counter_receiver_enter(0)) << "the argument of somebody else";
    door_answers.breaks_receiver = 1;
    EXPECT_FALSE(single_pass_door_counter_receiver_enter(1));
}

TEST_F(Door, SaysWhetherTheNumbersOfThisFirmwareAreKnown)
{
    static unsigned reads;
    reads = 0;
    fake_ram_on_read = [](uint32_t) { reads++; };
    EXPECT_TRUE(single_pass_door_is_known());
    door_answers.unknown = 1;
    EXPECT_FALSE(single_pass_door_is_known());
    EXPECT_EQ(reads, 0u) << "an address of another firmware must not be read";
    expect_calls({});
}

TEST_F(Door, TheSemaphoreIsMadeOnceAndAskedForAgainAfterANo)
{
    door_answers.semaphore = 5;
    EXPECT_FALSE(single_pass_door_wake_make());
    expect_calls({{"Semaphore", {1, 0}}});
    door_answers.semaphore = Wake;
    EXPECT_TRUE(single_pass_door_wake_make());
    EXPECT_TRUE(single_pass_door_wake_make());
    expect_calls({{"Semaphore", {1, 0}}});
    single_pass_door_sleep(100);
    single_pass_door_receiver_wait();
    expect_calls({{"Sleep", {100}}, {"Take", {Wake, 10}}});         // never 0: that would wait for ever
}

TEST_F(Door, TheTaskGoesToACoreAndAsksWhereItIs)
{
    single_pass_door_core_go(1);
    single_pass_door_core_go(0);
    expect_calls({{"ToCore", {1}}, {"ToCore", {0}}});
    for (U core : {0u, 1u}) {
        door_answers.core = core;
        EXPECT_EQ(single_pass_door_core_find(), core);
    }
}

// Look and start are one piece with the interrupts off, and they come back as they were
TEST_F(Door, StartOnlyWhenNothingHasMoved)
{
    pass_look wanted{};
    single_pass_door_look_read(&wanted);                   // an empty camera: every word reads as the same strange number
    for (unsigned mode : {0x13u, 0x93u}) {                          // bit 7: they were off before
        door_interrupts_before = mode;
        door_triggered_with_interrupts_off = 0;
        EXPECT_TRUE(starts(wanted));
        EXPECT_EQ(door_triggered_with_interrupts_off, 1u);
        EXPECT_EQ(door_interrupts_off, mode >> 7) << "as before";
        expect_calls({{"Start", {Channel}}});
    }
    door_interrupts_before = 0x13, door_interrupts_off = 0;
    EXPECT_TRUE(single_pass_door_wake_make());
    door_receiver(PASS_RECEIVER_READER_END);                        // an end before the start
    door_calls_made = 0;
    EXPECT_FALSE(starts(wanted));
    EXPECT_EQ(door_interrupts_off, 0u);
    expect_calls({});
}

constexpr U Partners = 0x153690, OwnPartner = 0x1537E8, Frames = 0xAF54, WaitingList = 0x7B10;
bool is_partner_of_another(U address) { return address >= Partners && address < Partners + 4 * 118 && address != OwnPartner; }

// A camera in which every word of a look can be read, registers too. What is not set here reads as one strange number
struct Start : Door {
    static inline std::set<U> read_on, read_off;                    // places read by the first look, and by the last one with the interrupts off
    static inline U bare;                                           // registers read with the interrupts on
    static inline bool last;                                        // it is the last one: the interrupts were off when the clock was read before it
    static inline U moved, value;                                   // changes when the interrupts have just gone off. 0: nothing does
    pass_look wanted{};

    void SetUp() override
    {
        Door::SetUp();
        read_on.clear(), read_off.clear();
        moved = bare = 0, last = false;
        const U cache = 0x21A3F4, conductor = 0x226D1C, waiting = 0x23C0A8, pictures = 0x2485BC, entry = 0x40F2C8;
        fake_ram_set(0x45A4, 0);
        fake_ram_set(0x171DC, cache), fake_ram_set(0x2031C, conductor), fake_ram_set(WaitingList, waiting), fake_ram_set(0x19834, entry);
        fake_ram_set(LIVE_PICTURE_CONTEXT, pictures), fake_ram_set(pictures + 0xB028, 3 << 16);
        for (U region : {31, 32, 33, 34, 56, 224})
            fake_ram_set(waiting + 4 * region, 0);                  // nobody waits for them
        for (U unit = 0; unit < 10; unit++)
            fake_ram_set(0x182D20 + 4 * unit, 9);                   // users
        for (U clock : {WRITER_CLOCK, CUTTER_CLOCK, SCALER_CLOCK, COUNTER_CLOCK})
            fake_ram_set(clock, 1);
        for (U source : {CUTTER_SOURCE, SCALER_SOURCE, COUNTER_SOURCE})
            fake_ram_set(source, 0);                                // then the words behind them are read as well
        look_without_our_user();
        ASSERT_TRUE(single_pass_door_power_user_set(1));
        door_calls_made = 0;
        single_pass_door_look_read(&wanted);
        ASSERT_EQ(wanted.registers.taken, 1u);
        fake_ram_on_read = [](uint32_t address) {
            if (address == Clock) {
                last = door_interrupts_off;
                return last && moved ? fake_ram_set(moved, value) : void();
            }
            bare += !door_interrupts_off && address >= 0xD0000000;
            (last ? read_off : read_on).insert(address);
        };
    }
    // Canon's users are all there, but ours is not: a look reads the memory only
    void look_without_our_user()
    {
        static U registers;
        registers = 0;
        fake_ram_on_read = [](uint32_t address) { registers += address >= 0xD0000000; };
        pass_look look{};
        single_pass_door_look_read(&look);
        EXPECT_TRUE(!registers && !look.registers.taken);
        fake_ram_on_read = nullptr;
    }
    void TearDown() override
    {
        fake_ram_on_read = nullptr;
        single_pass_door_power_user_set(0);
        door_calls_made = 0;
        Door::TearDown();
    }
    // A start while this word changes between the two looks. Then the word is as before
    bool start_while_moving(U address, U becomes)
    {
        const U was = *fake_ram_word(address);
        moved = address, value = becomes;
        const bool started = starts(wanted);
        moved = 0;
        fake_ram_set(address, was);
        return started;
    }
};

// The table is what makes the look long, so it is left out while the interrupts are off. Nothing else is
TEST_F(Start, WithTheInterruptsOffOnlyTheTableOfPartnersIsLeftOut)
{
    EXPECT_TRUE(starts(wanted));
    std::set<U> expected;
    std::remove_copy_if(read_on.begin(), read_on.end(), std::inserter(expected, expected.end()), is_partner_of_another);
    EXPECT_EQ(read_on.size() - expected.size(), 117u) << "the first look reads the whole table";
    EXPECT_EQ(read_off, expected);
    EXPECT_TRUE(read_off.count(OwnPartner));
    EXPECT_EQ(bare, 0u) << "in both looks a register is read in one piece with the look at its power";
    EXPECT_GE(std::distance(read_off.lower_bound(0xD0000000), read_off.end()), 25) << "registers too";
}

TEST_F(Start, NoWordMayMoveBetweenTheTwoLooks)
{
    EXPECT_TRUE(starts(wanted));
    std::set<U> words = read_on;
    words.erase(Frames);                                            // goes on with each picture
    door_calls_made = 0;
    for (U address : words) {
        if (is_partner_of_another(address))
            continue;                                               // counted by the first look
        // no pointer at all reads as "nobody waits", as before; so this one goes to another list, in which somebody does
        const U becomes = address == WaitingList ? 0x300000 : ~*fake_ram_word(address);
        EXPECT_FALSE(start_while_moving(address, becomes)) << std::hex << address;
        EXPECT_EQ(door_interrupts_off, 0u) << "on again";
    }
    expect_calls({});
    EXPECT_TRUE(start_while_moving(Frames, 5)) << "a new picture is no reason, and all else is as before";
    EXPECT_EQ(door_triggered_with_interrupts_off, 1u);
}

// Whatever has moved before is found by the first look: the interrupts never go off
TEST_F(Start, ASecondChannelWithOurPartnerIsRefusedByTheFirstLook)
{
    for (U channel = 0; channel < 118; channel++) {
        const U address = Partners + 4 * channel, was = *fake_ram_word(address);
        fake_ram_set(address, address == OwnPartner ? 0x3B : 0x3A);
        read_off.clear();
        EXPECT_FALSE(starts(wanted)) << channel;
        EXPECT_TRUE(read_off.empty()) << channel;
        fake_ram_set(address, was);
    }
    expect_calls({});
    EXPECT_TRUE(starts(wanted));
}

// The other core may take the order back at any word of both looks. The question comes after the last word, so it sees that; and it costs nothing else
TEST_F(Start, AnOrderThatIsTakenBackDuringTheLooksIsNotStarted)
{
    static U reads, back_at, asked, reads_when_asked;               // back_at: at this read the order is taken back, 0: never
    static bool withdrawn;
    const auto start = [&](U at) {
        reads = asked = 0, back_at = at, withdrawn = false;
        const pass_start result = single_pass_door_start_if_still_good(&wanted, [] {
            asked++;
            reads_when_asked = reads;
            EXPECT_EQ(door_interrupts_off, 1u);
            return int(withdrawn);
        });
        EXPECT_EQ(asked, 1u);
        EXPECT_EQ(door_interrupts_off, 0u) << "on again";
        return result;
    };
    fake_ram_on_read = [](uint32_t) { withdrawn = withdrawn || ++reads == back_at; };
    EXPECT_EQ(start(0), PASS_START_DONE);
    EXPECT_EQ(door_triggered_with_interrupts_off, 1u);
    expect_calls({{"Start", {Channel}}});
    const U all = reads_when_asked;
    EXPECT_EQ(reads, all + 1) << "after the question only the clock is read";
    EXPECT_GT(all, 300u) << "two looks";
    for (U at = 1; at <= all; at++)
        EXPECT_EQ(start(at), PASS_START_STOP_WANTED) << at;
    expect_calls({});
    EXPECT_EQ(start(0), PASS_START_DONE);
}

TEST_F(Start, WhatHasMovedIsSaidBeforeAnOrderThatIsTakenBack)
{
    static unsigned asked;
    asked = 0;
    fake_ram_set(0x45A4, 1);
    EXPECT_EQ(single_pass_door_start_if_still_good(&wanted, [] { return int(++asked); }), PASS_START_MOVED);
    EXPECT_EQ(asked, 0u);
    expect_calls({});
}

TEST_F(Start, TheInterruptsAreAsBeforeOnEachWayOut)
{
    for (U off_before : {0u, 1u}) {
        door_interrupts_before = off_before ? 0x93 : 0x13;                       // bit 7
        const auto start = [&](U address, U becomes) {
            door_interrupts_off = off_before;
            const bool started = start_while_moving(address, becomes);
            EXPECT_EQ(door_interrupts_off, off_before);
            return started;
        };
        EXPECT_TRUE(start(Frames, 5));
        EXPECT_FALSE(start(0x45A4, 1)) << "the second look says no";
        wanted.power_off = 1;
        EXPECT_FALSE(start(Frames, 5)) << "the first look says no";
        wanted.power_off = 0;
    }
}

TEST_F(Door, WhatIsOursStandsInTheLook)
{
    pass_look look{};
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.own_power, 0u);
    single_pass_door_power_user_set(1);
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.own_power, 1u);
    fake_ram_set(0x10C550, 1u << 31);                               // regions 31 to 34, nothing else
    fake_ram_set(0x10C554, 7);
    fake_ram_set(0x10C56C, 0);
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.memory.regions_in_use, 4u) << "somebody else has the area";
    single_pass_door_area_ask(1);
    door_granted(1, Handle);
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.memory.regions_in_use, 0u) << "ours from the answer on";
    pass_grant grant{};
    EXPECT_TRUE(single_pass_door_area_grant_receive(&grant));
    single_pass_door_area_return(&grant);
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.memory.regions_in_use, 4u);
    pass_picture picture{};
    EXPECT_FALSE(single_pass_door_picture_find(&picture)) << "no picture in an empty camera";
}



// --- Copies in a camera with a cache: the processor sees only the cache, the copy engine only the memory ---

constexpr uint64_t AreaAddress = 0x33106D4A0;
constexpr U PictureBytes = 640 * 720, AreaBytes = 3 * PASS_BORDER_BYTES + PictureBytes + PASS_MAP_BYTES, MapPlace = 2 * PASS_BORDER_BYTES + PictureBytes;

struct Cache : Door {
    alignas(32) std::array<U, 1024> buffer{};
    std::array<U, 1024> behind{};         // the same place in the memory
    std::vector<uint8_t> area = std::vector<uint8_t>(AreaBytes);
    std::vector<uint8_t> taken;           // the pieces that the caller got

    void SetUp() override
    {
        Door::SetUp();
        behind.fill(0x01D01D01);          // what was there long ago
        for (size_t i = 0; i < area.size(); i++)
            area[i] = uint8_t(i * 7 + i / 640);
        door_memory = {reinterpret_cast<uint8_t *>(buffer.data()), reinterpret_cast<uint8_t *>(behind.data()), sizeof buffer, area.data(), AreaAddress, AreaBytes, nullptr, 0, 0, 0};
    }
    pass_fetched fetch(U place, U bytes) { return single_pass_fetch_piece(buffer.data(), AreaAddress + place, bytes, 0, PASS_FETCH_ROW_BYTES); }
    bool has(U place, U bytes) const { return !std::memcmp(buffer.data(), area.data() + place, bytes); }
    static void take(void *context, const void *piece, U first, U bytes)
    {
        auto &all = static_cast<Cache *>(context)->taken;
        EXPECT_EQ(all.size(), first);
        all.insert(all.end(), static_cast<const uint8_t *>(piece), static_cast<const uint8_t *>(piece) + bytes);
    }
};

// What went wrong on the camera: the copy was good, the memory had the new bytes, and the processor went on seeing its own marks
TEST_F(Cache, ReadWithTheDirectionOfAWriteNeverArrives)
{
    buffer.fill(0xFFFFFFFF);
    EXPECT_EQ(door_host_one_direction_read(buffer.data(), AreaAddress, 4096, 0), 0) << "every service says good";
    EXPECT_FALSE(std::memcmp(behind.data(), area.data(), 4096)) << "it is in the memory";
    EXPECT_TRUE(std::all_of(buffer.begin(), buffer.end(), [](U word) { return word == 0xFFFFFFFF; }));
    EXPECT_EQ(fetch(0, 4096).step, PASS_FETCH_GOOD);
    EXPECT_TRUE(has(0, 4096));
}

// Direction 1 alone reads right, but it throws the marks away: a copy that brings nothing looks like one that brought older bytes
TEST_F(Cache, ReadWithOneDirectionAloneHidesAMissedCopy)
{
    buffer.fill(0xFFFFFFFF);
    EXPECT_EQ(door_host_one_direction_read(buffer.data(), AreaAddress, 4096, 1), 0);
    EXPECT_TRUE(has(0, 4096));
    buffer.fill(0xFFFFFFFF);
    door_memory.copies_missed = 1;
    EXPECT_EQ(door_host_one_direction_read(buffer.data(), AreaAddress + 4096, 4096, 1), 0);
    EXPECT_TRUE(has(0, 4096)) << "the piece before, and no mark that gives it away";
    door_memory.copies_missed = 3;
    const pass_fetched fetched = fetch(4096, 4096);
    EXPECT_TRUE(fetched.step == PASS_FETCH_MISSED && fetched.answer == 0) << fetched.step;
    door_memory.copies_missed = 2;
    EXPECT_EQ(fetch(4096, 4096).step, PASS_FETCH_GOOD) << "the third try";
    EXPECT_TRUE(has(4096, 4096));
}

// The model itself: a piece that ends behind the buffer, begins behind or before it, or is so long that the sum runs over, is seen and moves nothing
TEST_F(Cache, APieceOutsideTheBufferIsSeenAndMovesNothing)
{
    const auto buffer_was = buffer, behind_was = behind;
    const struct { U offset, bytes; } pieces[] = {{4064, 64}, {4096, 32}, {8192, 32}, {0, 4128}, {U(0) - 32, 64}, {U(0) - 32, 32}, {32, U(0) - 32}};
    for (const auto &piece : pieces)
        for (U direction : {0u, 1u}) {
            SCOPED_TRACE(testing::Message() << std::hex << piece.offset << " " << piece.bytes << " direction " << direction);
            door_camera_stops = 0;
            uint8_t *const place = reinterpret_cast<uint8_t *>(uintptr_t(buffer.data()) + int32_t(piece.offset));
            EXPECT_NE(door_host_one_direction_read(place, AreaAddress, piece.bytes, direction), 0);
            EXPECT_GE(door_camera_stops, 2u) << "at the begin and at the end";
            EXPECT_EQ(buffer, buffer_was);
            EXPECT_EQ(behind, behind_was);
        }
    door_camera_stops = 0;
    EXPECT_EQ(door_host_one_direction_read(buffer.data() + 1016, AreaAddress, 32, 1), 0) << "the last piece that is inside";
}

TEST_F(Cache, WriteThenReadThroughTheSameBuffer)
{
    for (U round = 1; round < 4; round++) {
        std::array<U, 1024> written{};
        for (U word = 0; word < 1024; word++)
            written[word] = buffer[word] = round * 0x01000193 + word;
        ASSERT_EQ(single_pass_door_memory_write(AreaAddress + 8192, buffer.data(), 4096).step, PASS_FETCH_GOOD);
        EXPECT_FALSE(std::memcmp(area.data() + 8192, written.data(), 4096)) << "the engine has read what the processor had just written";
        ASSERT_EQ(fetch(8192, 4096).step, PASS_FETCH_GOOD);
        EXPECT_EQ(buffer, written);
        ASSERT_EQ(fetch(0, 640).step, PASS_FETCH_GOOD) << "then a shorter one from another place";
        EXPECT_TRUE(has(0, 640));
        EXPECT_TRUE(std::equal(buffer.begin() + 160, buffer.end(), written.begin() + 160)) << "behind it nothing is touched";
    }
}

// Each step refused in all three tries, and one that is good again at the last
TEST_F(Cache, APieceNamesTheStepOfItsLastTry)
{
    const struct { int *place; pass_fetch_step step; } cases[] = {{&door_answers.map[0], PASS_FETCH_MARKS_BEGIN}, {&door_answers.unmap[0], PASS_FETCH_MARKS_END},
        {&door_answers.map[1], PASS_FETCH_BUFFER_BEGIN}, {&door_answers.copy, PASS_FETCH_COPY}, {&door_answers.unmap[1], PASS_FETCH_BUFFER_END}};
    for (const auto &k : cases) {
        *k.place = -5;
        const pass_fetched fetched = fetch(0, 640);
        EXPECT_TRUE(fetched.step == k.step && fetched.answer == -5) << k.step;
        *k.place = 0;
        EXPECT_EQ(fetch(0, 640).step, PASS_FETCH_GOOD);
        EXPECT_TRUE(has(0, 640));
        door_calls_made = 0;
    }
}

// The borders as the driver paints them, then borders and map read back through the same buffer: the map is twenty times as long as one piece
TEST_F(Cache, BordersAndMapComeBack)
{
    pass_area borrowed{};
    borrowed.grant = {AreaAddress, AreaBytes, 1, 1};
    const pass_order order{360, 1, 0, PASS_BRIGHTNESS, 0, PASS_LEVELS_ALL};
    pass_words words{};
    pass_spoiled spoiled{};
    pass_picture_copy picture{};
    fake_ram_set(LIVE_PICTURE_CONTEXT, 0);
    EXPECT_EQ(single_pass_area_fill(&borrowed, &order, buffer.data(), &words, &picture), PASS_REFUSED_NO_PICTURE) << "no picture here, but the borders are painted by then";
    EXPECT_TRUE(single_pass_area_borders_compare(&borrowed, buffer.data(), &spoiled)) << spoiled.how << " step " << spoiled.step;
    const pass_taker taker{buffer.data(), sizeof buffer, take, this};
    EXPECT_TRUE(single_pass_area_map_read(&borrowed, &taker, &spoiled));
    EXPECT_TRUE(taken == std::vector<uint8_t>(area.begin() + MapPlace, area.begin() + MapPlace + PASS_MAP_BYTES));
    door_memory.copies_missed = 3;
    EXPECT_FALSE(single_pass_area_borders_compare(&borrowed, buffer.data(), &spoiled));
    EXPECT_TRUE(spoiled.how == PASS_SPOIL_UNREAD && spoiled.part == PASS_PART_BORDER_FIRST && spoiled.step == PASS_FETCH_MISSED && spoiled.answer == 0);
}
}
