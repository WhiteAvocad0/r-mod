// SPDX-License-Identifier: GPL-2.0-or-later
//
// Is each word of a look taken from its own place? The places are written here once more as numbers, from the description. A camera in standby gives a look
// that is free; every place on its own changes its own word and no other one; and no register is read when a unit may have no clock.
// Real: single_pass_read_driver.c, single_pass_look.c.
// Mocks: Canon's memory and the registers (support/single_pass_memory.h).
// Limits: each place alone, but for power and clocks, which have tests of their own, pointers that are none, units without a clock or without our user, power
// that goes just before the registers are read. The program is built twice, with the last part of the borrowed memory as on 2.2.1 (LAST_REGION 224) and as
// on 2.1.0 and older (223, access/single_pass_read_driver.c).
#include "support/single_pass_gtest.h"
#include "support/single_pass_memory.h"
extern "C" {
#include "single_pass_canon.h"
#include "single_pass_read.h"
// All that this file needs of the camera: a word at its place
const struct single_pass_api single_pass_api = {[](uint32_t address) { return *fake_ram_word(address); }, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
}

namespace {
using U = uint32_t;
constexpr U Receiver = 0x00A3C5D7, Entry = 0x0040F2C8, Cache = 0x0021A3F4, Conductor = 0x00226D1C, Waiting = 0x0023C0A8, Pictures = 0x002485BC;
constexpr U Owners = 0xFF558, LastMemoryAddress = 0xD0000000;
#define INDEX(field) U(offsetof(pass_look, field) / 4)

std::map<U, U> camera;              // what stands where
std::set<U> read_places;
void on_read(U address) { read_places.insert(address); }

void put(U address, U value)
{
    camera[address] = value;
    fake_ram_set(address, value);
}
void put_byte(U address, U value) { put(address & ~3u, (camera[address & ~3u] & ~(0xFFu << 8 * (address & 3))) | value << 8 * (address & 3)); }
U word(const pass_look &look, U index) { return reinterpret_cast<const U *>(&look)[index]; }

// One word of Canon's that comes into the look as it is
struct Place {
    U address, index;
};
const Place memory_places[] = {
    {0x45A4, INDEX(power_off)}, {0xAF54, INDEX(live_view.pictures)}, {0xB9E8, INDEX(view.drive_mode)}, {0x16DD4, INDEX(view.recording)},
    {0x4F48, INDEX(memory.configuration)}, {0x4F4C, INDEX(memory.configuration_second)}, {0x4F50, INDEX(memory.semaphore)},
    {0x106EC, INDEX(memory.display_flags)}, {0x1539C0, INDEX(reader.hold)}, {0x1540A0, INDEX(reader.end_receiver)}, {0x1540A4, INDEX(reader.end_argument)},
    {0x154450, INDEX(reader.stop_receiver)}, {0x154454, INDEX(reader.stop_argument)}, {0xFDF70, INDEX(reader.interrupt.handler)},
    {0xFDF74, INDEX(reader.interrupt_argument)}, {0x39F64, INDEX(live_path.number)}, {0x39F68, INDEX(live_path.flags)}, {0x3A148, INDEX(live_path.ending)},
    {0x17D5C, INDEX(live_path.sign_2)}, {0xA2F4, INDEX(live_path.sign_1)}, {0x7304, INDEX(live_path.sign_1_again)}, {0x1E70C, INDEX(outputs.units_in_use)},
    {0x6898, INDEX(outputs.resize_mode)}, {0x1E7BC, INDEX(outputs.parts)}, {0x1E728, INDEX(outputs.place)}, {0x1E730, INDEX(outputs.one)},
    {0x1E724, INDEX(outputs.one_zero)}, {0x1E7EC, INDEX(outputs.port_mode)}, {0x154088, INDEX(live_reader_receiver)},
    {0xFEA00, INDEX(writer.interrupt.handler)}, {0x41B40, INDEX(writer.colour_job[0])}, {0x41B44, INDEX(writer.colour_job[1])},
    {0xFED80, INDEX(counter.interrupt.handler)}, {0x3A814, INDEX(counter.receiver)}, {0x3A818, INDEX(counter.argument)}, {0x30650, INDEX(counter.canon_waits)}
};
const Place byte_places[] = {
    {0x13850, INDEX(memory.list_loaded)}, {0x13C7D, INDEX(memory.right_reader)}, {0x13C7A, INDEX(memory.right_live_reader)},
    {0x13B71, INDEX(memory.right_writer)}, {0x13BC0, INDEX(memory.right_copy_own)}, {0x138E2, INDEX(memory.right_copy_picture)}
};
const Place register_places[] = {
    {READER_STATUS, INDEX(registers.reader_status)}, {READER_ENABLE, INDEX(registers.reader_enable)},
    {READER_PICTURE_END, INDEX(registers.reader_picture_end)}, {READER_SIGN, INDEX(registers.reader_sign)},
    {PORT_SELECTOR, INDEX(registers.port_selector)}, {PORT_SELECTOR_BESIDE, INDEX(registers.port_selector_beside)},
    {PORT_UNIT_CONTROL, INDEX(registers.port_control)}, {PORT_TRIGGER, INDEX(registers.port_trigger)},
    {LIVE_PORT_SELECTOR, INDEX(registers.live_selector)}, {WRITER_CLOCK, INDEX(registers.writer_clock)},
    {WRITER_CONTROL, INDEX(registers.writer_control)}, {WRITER_SOURCE, INDEX(registers.writer_source)},
    {WRITER_EVENTS, INDEX(registers.writer_events)}, {CUTTER_SOURCE, INDEX(registers.cutter_source)},
    {SCALER_SOURCE, INDEX(registers.scaler_source)}, {COUNTER_SOURCE, INDEX(registers.counter_source)},
    {COUNTER_INPUT_MODE, INDEX(registers.counter_input_mode)}, {CUTTER_CLOCK, INDEX(registers.cutter_clock)},
    {SCALER_CLOCK, INDEX(registers.scaler_clock)}, {COUNTER_CLOCK, INDEX(registers.counter_clock)}
};
constexpr U Ring[] = {0x132A6B70, 0x1333CB70, 0x133D2B70, 0x13468B70}, FirstFrame = 0xFFFFFFFE;        // the buffers as seen on a camera; the frames run over
constexpr U Users[] = {8, 1, 1, 2, 1, 0, 2, 2, 1, 1}, Own[] = {0, 1, 1, 1, 1, 0, 1, 0, 1, 1};      // Canon's for live view, and what our own user adds

// The record of a picture: number of the buffer, 0 to 3
U record(U buffer) { return Pictures + 0x40 + 0xA0 * buffer; }

struct Read : testing::Test {
    pass_own own{Receiver, 0, 0, 0, 0};
    void SetUp() override
    {
        own.power = 1;                    // without it no register is read at all
        camera.clear();
        read_places.clear();
        fake_ram_reset();
        for (const Place &p : memory_places)
            put(p.address, 0);
        for (const Place &p : byte_places)
            put_byte(p.address, 1);
        for (const Place &p : register_places)
            put(p.address, 0);
        put(0x171DC, Cache), put(Cache + GUI_STATE_MOVIE_SELECT, 1);
        put(0x2031C, Conductor), put(Conductor + CONDUCTOR_SHOOTING_TYPE, 3);
        put(0x19834, Entry), put(Entry + 8, 2);
        put(0x7B10, Waiting);
        for (U region : {31, 32, 33, 34, 56, LAST_REGION})
            put(Waiting + 4 * region, 0), put(0x10C550 + 4 * (region / 32), 0);
        put(DISPLAY_TYPE, 0), put(0x1E718, 0);
        for (U channel = 0; channel < 118; channel++)
            put(0x153690 + 4 * channel, channel == 0x56 ? 0x3A : 0);
        for (U number : {0x003, 0x155, 0x1C5})
            put(Owners + 4 * (number / 16), 0);
        for (U event = 0; event < 7; event++)
            put(0x2FC18 + 4 * event, 0);
        for (U unit = 0; unit < 10; unit++)
            put(0x182D20 + 4 * unit, Users[unit] + Own[unit]);
        for (const auto &[address, value] : std::map<U, U>{{0xAF54, 100}, {0xB9E8, 25}, {0x4F48, 1}, {0x4F4C, 1}, {0x4F50, 0x340022}, {0x39F64, 77},
                 {0x39F68, 1}, {0x17D5C, 2}, {0xA2F4, 1}, {0x7304, 1}, {0x1E70C, 0x01801001}, {0x1E728, 0x76}, {0x1E730, 1}, {0x154088, 0xE0AAF3A7}})
            put(address, value);
        put(PORT_UNIT_CONTROL, 2), put(WRITER_CONTROL, 2), put(LIVE_PORT_SELECTOR, 7);
        put(WRITER_ADDRESS, 0x1111), put(SCALER_LAST_COLUMN, 0x2222);
        put(0x18144, Pictures);
        pictures(3, 360);
        fake_ram_on_read = on_read;
    }
    void TearDown() override { fake_ram_on_read = nullptr; }
    // next: the buffer that is filled next
    static void pictures(U next, U lines)
    {
        put(Pictures + 0xB028, 0xAA00BBCC | next << 16);
        for (U buffer = 0; buffer < 4; buffer++) {
            put(record(buffer), 1), put(record(buffer) + 4, FirstFrame + buffer);
            put(record(buffer) + 0x10, Ring[buffer]), put(record(buffer) + 0x14, 1);
            put(record(buffer) + 0x18, 640), put(record(buffer) + 0x1C, 640), put(record(buffer) + 0x20, lines);
        }
    }
    std::function<void()> between;        // something happens between the words in memory and the registers
    pass_look look()
    {
        pass_look l{};
        memset(&l, 0xEE, sizeof l);
        single_pass_read_look_fill(&l, &own);
        if (between)
            between();
        single_pass_read_registers_add(&l);
        EXPECT_EQ(fake_ram_unexpected, 0u) << "a place that is none of Canon's words";
        return l;
    }
    static bool register_was_read() { return !read_places.empty() && *read_places.rbegin() >= LastMemoryAddress; }
};
// The words in which two looks differ
std::vector<U> differences(const pass_look &a, const pass_look &b)
{
    std::vector<U> found;
    for (U i = 0; i < sizeof a / 4; i++)
        if (word(a, i) != word(b, i))
            found.push_back(i);
    return found;
}

// A task of Canon's comes between the words and the registers and takes the power away: no register is read
TEST_F(Read, ThePowerIsAskedDirectlyBeforeTheRegisters)
{
    EXPECT_TRUE(look().registers.taken);
    for (U place : {0x182D24u, 0x182D44u}) {      // no user of the unit is left
        SetUp();
        read_places.clear();
        between = [&] { put(place, 0); };
        const pass_look l = look();
        EXPECT_FALSE(l.registers.taken) << std::hex << place;
        EXPECT_FALSE(register_was_read()) << std::hex << place;
    }
}

TEST_F(Read, StandbyIsFree)
{
    pass_known known{};
    known.core = 1;
    known.counter_receiver = Receiver;
    known.counter_argument = PASS_RECEIVER_COUNTER_EMPTY;
    pass_misfit misfit{};
    const pass_look l = look();
    EXPECT_EQ(single_pass_look_why_refused(&l, &known, &misfit), PASS_FREE) << "word " << misfit.place / 4;
    EXPECT_EQ(l.registers.taken, 1u);
    EXPECT_EQ(l.view.lines, 360u);
    EXPECT_EQ(l.own.receivers, 0u);
}

TEST_F(Read, EachPlaceChangesItsOwnWordOnly)
{
    const pass_look before = look();
    auto check = [&](U address, U index, U wanted, auto &&change) {
        const U old = camera[address & ~3u];
        change();
        const pass_look now = look();
        EXPECT_EQ(differences(before, now), std::vector<U>{index}) << std::hex << address;
        EXPECT_EQ(word(now, index), wanted) << std::hex << address;
        put(address & ~3u, old);
    };
    for (const Place &p : memory_places)
        if (p.index != INDEX(power_off))          // then no register is read, see below
            check(p.address, p.index, 0x5A, [&] { put(p.address, 0x5A); });
    for (const Place &p : byte_places)
        check(p.address, p.index, 0xA5, [&] { put_byte(p.address, 0xA5); });
    const std::set<U> clocks = {INDEX(registers.writer_clock), INDEX(registers.cutter_clock), INDEX(registers.scaler_clock), INDEX(registers.counter_clock)};
    for (const Place &p : register_places)
        if (!clocks.count(p.index))       // with a clock more is read, see below
            check(p.address, p.index, 0x5B, [&] { put(p.address, 0x5B); });
    check(0x1E718, INDEX(outputs.one_zero_second), 0x5C, [] { put(0x1E718, 0x5C); });
    check(DISPLAY_TYPE, INDEX(memory.display), 1, [] { put(DISPLAY_TYPE, 1); });
    check(Cache, INDEX(live_view.movie), 7, [] { put(Cache + GUI_STATE_MOVIE_SELECT, 7); });
    put(Cache + GUI_STATE_MOVIE_SELECT, 1);
    check(Conductor, INDEX(live_view.state), 8, [] { put(Conductor + CONDUCTOR_SHOOTING_TYPE, 8); });
    put(Conductor + CONDUCTOR_SHOOTING_TYPE, 3);
    check(Entry + 8, INDEX(live_path.entry_state), 9, [] { put(Entry + 8, 9); });
    for (U event = 0; event < 7; event++)
        check(0x2FC18 + 4 * event, INDEX(writer.receivers) + event, 0x5D, [&] { put(0x2FC18 + 4 * event, 0x5D); });
    for (U unit = 0; unit < 10; unit++)
        check(0x182D20 + 4 * unit, INDEX(users) + unit, Users[unit] + Own[unit] + 1, [&] { put(0x182D20 + 4 * unit, Users[unit] + Own[unit] + 1); });
}

TEST_F(Read, OwnersOfAnInterruptAreItsTwoBits)
{
    const struct { U number, index; } interrupts[] = {
        {0x003, INDEX(reader.interrupt.cores)}, {0x155, INDEX(writer.interrupt.cores)}, {0x1C5, INDEX(counter.interrupt.cores)}
    };
    for (const auto &i : interrupts)
        for (U cores = 0; cores < 4; cores++) {
            const U shift = 2 * (i.number & 15), address = Owners + 4 * (i.number / 16);
            put(address, ~(3u << shift) | cores << shift);          // the neighbours belong to both
            EXPECT_EQ(word(look(), i.index), cores) << i.number;
            EXPECT_EQ(single_pass_read_interrupt_find(i.number).cores, cores);
            put(address, 0);
        }
}

TEST_F(Read, PartnersAreCountedInAllChannels)
{
    EXPECT_EQ(look().reader.partner, 0x3Au);
    EXPECT_EQ(look().reader.partner_channels, 1u);
    put(0x153690, 0x3A), put(0x153690 + 4 * 117, 0x3A);
    EXPECT_EQ(look().reader.partner_channels, 3u);
    put(0x153690 + 4 * 0x56, 0);
    EXPECT_EQ(look().reader.partner, 0u);
}

// Counted a moment ago: the number is taken, and of the table only the word of our own reader is read
TEST_F(Read, PartnersThatWereJustCountedAreNotReadAgain)
{
    const pass_look counted = look();
    own.partner_channels = counted.reader.partner_channels;
    read_places.clear();
    EXPECT_EQ(differences(look(), counted), std::vector<U>{});
    const std::vector<U> table(read_places.lower_bound(0x153690), read_places.lower_bound(0x153690 + 4 * 118));
    EXPECT_EQ(table, std::vector<U>{0x1537E8});
    own.partner_channels = 2;
    EXPECT_EQ(look().reader.partner_channels, 2u);
}

TEST_F(Read, RegionsOfTheAreaAreCountedAndOursNot)
{
    for (U region : {31, 32, 33, 34, 56, LAST_REGION})
        for (U ours : {0, 1}) {
            own.area = ours;
            put(0x10C550 + 4 * (region / 32), 1u << region % 32);
            EXPECT_EQ(look().memory.regions_in_use, region > 34 || !ours ? 1u : 0u) << region;
            put(0x10C550 + 4 * (region / 32), ~(1u << region % 32) & (region / 32 == 1 ? ~(7u | 1u << 24) : ~(1u << 31 | 1u)));
            EXPECT_EQ(look().memory.regions_in_use, 0u) << region;
            put(0x10C550 + 4 * (region / 32), 0);
            put(Waiting + 4 * region, 0x1234);
            EXPECT_EQ(look().memory.waiting, 1u) << "somebody waits also for ours: " << region;
            put(Waiting + 4 * region, 0);
        }
}

// Its bit and its word, written out: that of this firmware counts, that of the others does not
TEST_F(Read, TheLastRegionIsThatOfTheFirmware)
{
    const struct { U region, used, bit, waiting; } places[] = {{224, 0x10C56C, 0, 896}, {223, 0x10C568, 31, 892}};
    for (const auto &p : places) {
        const U counts = p.region == LAST_REGION;
        put(p.used, 1u << p.bit);
        EXPECT_EQ(look().memory.regions_in_use, counts) << p.region;
        put(p.used, 0);
        put(Waiting + p.waiting, 0x1234);
        EXPECT_EQ(look().memory.waiting, counts) << p.region;
        put(Waiting + p.waiting, 0);
    }
}

// A pointer that is no address in RAM: a no of the look, and never a read of what lies there
TEST_F(Read, WrongPointersGiveZero)
{
    const struct { U pointer, index; } pointers[] = {
        {0x171DC, INDEX(live_view.movie)}, {0x2031C, INDEX(live_view.state)}, {0x19834, INDEX(live_path.entry)}, {0x19834, INDEX(live_path.entry_state)},
        {0x18144, INDEX(view.lines)}
    };
    for (const auto &p : pointers)
        for (U wrong : {0u, 0x00200001u, 0xFFFFFFFCu}) {
            const U old = camera[p.pointer];
            put(p.pointer, wrong);
            EXPECT_EQ(word(look(), p.index), 0u) << std::hex << p.pointer << " " << wrong;
            put(p.pointer, old);
            EXPECT_NE(word(look(), p.index), 0u) << "right again";
        }
}

// Canon can take its users away at any time, from the other core too. So its numbers never allow a register, only our own user does
TEST_F(Read, NoRegisterWithoutOurOwnPower)
{
    own.power = 0;
    for (U users : {0u, 1u, 8u, 255u}) {
        for (U unit = 0; unit < 10; unit++)
            put(0x182D20 + 4 * unit, users);
        read_places.clear();
        const pass_look l = look();
        EXPECT_FALSE(register_was_read()) << users;
        for (U i = INDEX(registers.taken); i < sizeof l / 4; i++)
            EXPECT_EQ(word(l, i), 0u);
    }
    own.power = 1;
    EXPECT_EQ(look().registers.taken, 1u);
    EXPECT_TRUE(register_was_read());
}

TEST_F(Read, NoRegisterWhenAUnitMayHaveNoClock)
{
    for (U unit = 0; unit < 10; unit++) {
        const bool ours = Own[unit];
        for (U users : {0u, 256u}) {
            put(0x182D20 + 4 * unit, users);
            read_places.clear();
            const pass_look l = look();
            EXPECT_EQ(register_was_read(), !ours) << unit << ": " << (ours ? "ours has gone" : "a unit that this way does not use");
            for (U i = INDEX(registers.taken); ours && i < sizeof l / 4; i++)
                EXPECT_EQ(word(l, i), 0u);
        }
        put(0x182D20 + 4 * unit, Own[unit]);
        EXPECT_EQ(look().registers.taken, 1u) << "one is enough, as in playback";
        put(0x182D20 + 4 * unit, Users[unit] + Own[unit]);
    }
}

// What is open is closed by its registers while the camera switches off: our own user keeps the units on
TEST_F(Read, WhileTheCameraSwitchesOffOurOwnPowerStays)
{
    put(0x45A4, 1);
    const pass_look l = look();
    EXPECT_EQ(l.registers.taken, 1u);
    EXPECT_EQ(l.own_power, 1u);
    EXPECT_EQ(l.power_off, 1u);
    own.power = 0;
    read_places.clear();
    EXPECT_EQ(look().registers.taken, 0u);
    EXPECT_FALSE(register_was_read());
}

TEST_F(Read, RegistersInsideAUnitOnlyWithItsClock)
{
    pass_look l = look();
    EXPECT_EQ(l.registers.writer_address, 0u);
    EXPECT_EQ(l.registers.scaler_last_column, 0u);
    EXPECT_FALSE(read_places.count(WRITER_ADDRESS) || read_places.count(SCALER_LAST_COLUMN));
    put(WRITER_CLOCK, 1);
    l = look();
    EXPECT_EQ(l.registers.writer_address, 0x1111u);
    EXPECT_EQ(l.registers.scaler_last_column, 0u);
    put(WRITER_CLOCK, 0), put(SCALER_CLOCK, 1), put(SCALER_CONTROL, 0);      // the control: see the next test
    l = look();
    EXPECT_EQ(l.registers.writer_address, 0u);
    EXPECT_EQ(l.registers.scaler_last_column, 0x2222u);
}

// What tells whose a unit without a source is. In every other state its places are not even read
TEST_F(Read, WhatIsLeftInAUnitWithoutASource)
{
    const struct { U clock, source; std::vector<Place> words; } units[] = {
        {CUTTER_CLOCK, CUTTER_SOURCE, {{0xD273056C, INDEX(registers.cutter_control)}, {0xD2737C34, INDEX(registers.cutter_size)}}},
        {SCALER_CLOCK, SCALER_SOURCE, {{0xD2730520, INDEX(registers.scaler_control)}}},
        {COUNTER_CLOCK, COUNTER_SOURCE, {{0xD2730554, INDEX(registers.counter_control)}, {0xD2736444, INDEX(registers.counter_factor)}}}
    };
    for (const auto &unit : units)
        for (const Place &p : unit.words)
            put(p.address, p.address ^ 0x77);
    for (const auto &unit : units)
        for (U clock : {0u, 1u})
            for (U source : {0u, 5u}) {
                put(unit.clock, clock), put(unit.source, source);
                read_places.clear();
                const pass_look l = look();
                for (const auto &other : units)
                    for (const Place &p : other.words) {
                        const bool left = &other == &unit && clock && !source;
                        EXPECT_EQ(word(l, p.index), left ? p.address ^ 0x77 : 0u) << std::hex << p.address;
                        EXPECT_EQ(read_places.count(p.address), left ? 1u : 0u) << std::hex << p.address;
                    }
                put(unit.clock, 0), put(unit.source, 0);
            }
}

TEST_F(Read, OurReceiversAreKnownByFunctionAndArgument)
{
    own.ends = 12;
    const struct { U address, argument; pass_receiver which; } places[] = {
        {0x2FC18 + 4 * 1, 0, PASS_RECEIVER_WRITER_END}, {0x2FC18 + 4 * 6, 0, PASS_RECEIVER_WRITER_ANSWER},
        {0x1540A0, 0x1540A4, PASS_RECEIVER_READER_END}, {0x154450, 0x154454, PASS_RECEIVER_READER_ANSWER}, {0x3A814, 0x3A818, PASS_RECEIVER_COUNTER_EMPTY}
    };
    for (const auto &p : places) {
        put(p.address, Receiver);
        if (p.argument) {
            put(p.argument, 0x99);
            EXPECT_EQ(look().own.receivers, 0u) << "the argument of somebody else";
            put(p.argument, p.which);
        }
        EXPECT_EQ(look().own.receivers, 1u << p.which);
        EXPECT_EQ(look().own.ends, 12u);
        put(p.address, Receiver + 2);
        EXPECT_EQ(look().own.receivers, 0u) << "another function";
        put(p.address, 0);
    }
    put(0x2FC18, Receiver);
    EXPECT_EQ(look().own.receivers, 0u) << "an event that we never use";
}

TEST_F(Read, TheNewestWholePictureIsTwoBeforeTheNext)
{
    for (U next = 0; next < 4; next++) {
        const U newest = (next + 2) % 4;
        pictures(next, 338);
        pass_picture picture{};
        ASSERT_TRUE(single_pass_read_picture_find(&picture));
        EXPECT_EQ(picture.address, uint64_t(1) << 32 | Ring[newest]);
        EXPECT_EQ(picture.frame, FirstFrame + newest);
        EXPECT_EQ(picture.lines, 338u);
        put(record(newest), 0);
        EXPECT_FALSE(single_pass_read_picture_find(&picture)) << "not whole";
        put(record(newest), 1), put(record(newest) + 0x18, 1280);
        EXPECT_FALSE(single_pass_read_picture_find(&picture)) << "another width";
        put(record(newest) + 0x18, 640), put(record(newest) + 0x1C, 1280);
        EXPECT_FALSE(single_pass_read_picture_find(&picture)) << "the two widths differ";
    }
    pass_picture picture{};
    pictures(4, 360);
    EXPECT_FALSE(single_pass_read_picture_find(&picture)) << "no such buffer";
    put(0x18144, 0);
    EXPECT_FALSE(single_pass_read_picture_find(&picture)) << "no context";
}
}
