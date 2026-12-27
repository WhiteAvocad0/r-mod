// SPDX-License-Identifier: GPL-2.0-or-later
//
// The invented camera itself: a count in the right order has no fault and gives the right map, and each rule is shown once to catch its fault.
// Real: single_pass_plan.c and single_pass_look.c, for the numbers of a good count; the test makes the calls itself.
// Mocks: support/single_pass_invented_unit.cpp, and here it is what is tested.
// Limits: each rule of the camera broken at least once, a writer that never answers, the reader before its first and behind its last byte.
#include "support/single_pass_invented_unit.h"
#include "support/single_pass_registers.h"
#include <functional>

namespace {
using namespace invented;
using plan_registers::Registers;
constexpr U MapLow = AreaLow + 0x200000;
constexpr U Clocks[] = {CUTTER_CLOCK, SCALER_CLOCK, COUNTER_CLOCK, WRITER_CLOCK};
constexpr U Controls[] = {CUTTER_CONTROL, SCALER_CONTROL, COUNTER_CONTROL, WRITER_CONTROL, PORT_UNIT_CONTROL};
constexpr U Resets[] = {CUTTER_RESET, SCALER_RESET, COUNTER_RESET, WRITER_RESET, PORT_UNIT_RESET};
constexpr U Pulse = UNIT_PULSE;

void put(U address, U value) { single_pass_door_register_write(address, value); }
U get(U address) { return single_pass_door_register_read(address); }
void put(const Registers &registers)
{
    for (const auto &[address, value] : registers)
        put(address, value);
}

// One count in the order of the description, in pieces, so that a test can do something wrong between two of them
struct Count {
    Camera camera;
    pass_order order{360, 1, 0, PASS_BRIGHTNESS, 0, PASS_LEVELS_ALL};
    pass_words words{};
    pass_grant grant{};

    void area_take()
    {
        pass_picture picture{};
        EXPECT_TRUE(single_pass_door_area_ask(5));
        camera.time_pass(camera.grant_after);
        EXPECT_TRUE(single_pass_door_area_grant_receive(&grant) && grant.question == 5);
        EXPECT_TRUE(single_pass_door_picture_find(&picture));
        const U bytes = 640u * 2u * order.lines;
        for (U copy = 0; copy < order.copies; copy++)
            EXPECT_EQ(single_pass_door_memory_copy(grant.address + copy * bytes, picture.address, bytes).step, PASS_FETCH_GOOD);
        EXPECT_TRUE(single_pass_plan_fill(&order, U(grant.address), MapLow, &words));
    }
    static void power_in()
    {
        pass_look look{};
        single_pass_door_memory_look_read(&look);
        EXPECT_TRUE(single_pass_door_power_user_set(1));
    }
    void lock()
    {
        power_in();
        EXPECT_TRUE(single_pass_door_configuration_lock());
    }
    static void resets()
    {
        for (U block : {CUTTER_PULSE, SCALER_PULSE, COUNTER_PULSE, WRITER_PULSE})
            put(block, Pulse);
        put(CUTTER_HOLD, 1);
        put(SCALER_HOLD, SCALER_HOLD_VALUE);
        put(COUNTER_HOLD, 0);
        for (U reset : Resets)
            put(reset, 0);
        put(SCALER_HOLD, 0);
        for (U reset : Resets)
            put(reset, Pulse);
        put(CUTTER_HOLD, 0);
        put(COUNTER_HOLD, 1);
        put(PORT_ON, 0);
        put(PORT_RESET, Pulse);
        put(PORT_RESET_SHARED, Pulse);
        put(PORT_RESET_SHARED, 0);
        put(PORT_RESET, 0);
        put(PORT_ON, 1);
        single_pass_door_reader_reset();
    }
    void units_open()
    {
        const U before = single_pass_door_claim_begin();
        for (U clock : Clocks)
            put(clock, 1);
        single_pass_door_claim_end(before);
        for (U zero : {CUTTER_INPUT_MODE, SCALER_INPUT_MODE, COUNTER_INPUT_MODE, WRITER_INPUT_MODE, CUTTER_TRIGGER,
                       SCALER_TRIGGER, COUNTER_TRIGGER, WRITER_TRIGGER, PORT_TRIGGER})
            put(zero, 0);
        single_pass_door_reader_open(&words);
        resets();
        controls_set(UNIT_CONTROL_RUNS);
    }
    static void controls_set(U lowest)
    {
        for (U control : Controls)
            put(control, (get(control) & ~UNIT_CONTROL_BITS) | lowest);
    }
    void counter_empty()
    {
        if (single_pass_door_counter_receiver_enter(0)) {
            put(COUNTER_EVENT_DONE, 1);
            put(COUNTER_EVENT_MASK, 0);
        } else {
            single_pass_door_counter_receiver_enter(1);
        }
        const U before = single_pass_door_receiver_count(PASS_RECEIVER_COUNTER_EMPTY);
        put(COUNTER_HOLD, 0);
        put(COUNTER_EMPTY, 1);
        camera.time_pass(30);
        EXPECT_EQ(single_pass_door_receiver_count(PASS_RECEIVER_COUNTER_EMPTY), before + 1);
        put(COUNTER_HOLD, 1);
        put(COUNTER_EVENT_DONE, 1);
    }
    void sizes_set() { put(plan_registers::written(words)); }
    void links_make()
    {
        const U before = single_pass_door_claim_begin();
        put(COUNTER_SOURCE, COUNTER_SOURCE_SCALER);
        put(SCALER_SOURCE, SCALER_SOURCE_CUTTER);
        put(PORT_SELECTOR, PORT_SELECTOR_READER);
        put(WRITER_SOURCE, WRITER_SOURCE_COUNTER);
        put(CUTTER_SOURCE, CUTTER_SOURCE_PORT);
        single_pass_door_claim_end(before);
        single_pass_door_receiver_enter(PASS_RECEIVER_WRITER_END);
        single_pass_door_receiver_enter(PASS_RECEIVER_READER_END);
        controls_set(UNIT_CONTROL_RUNS);
        put(COUNTER_COUNT, 1);
    }
    bool start()
    {
        pass_look now{};
        single_pass_door_look_read(&now);
        return single_pass_door_start_if_still_good(&now, [] { return 0; }) == PASS_START_DONE;
    }
    void to_before_links()
    {
        area_take();
        lock();
        units_open();
        counter_empty();
        sizes_set();
    }
    void to_before_start()
    {
        to_before_links();
        links_make();
        resets();
    }
    void to_end()
    {
        to_before_start();
        EXPECT_TRUE(start());
        camera.time_pass(500);
        single_pass_door_reader_end_finish();
    }
    static void sources_out()
    {
        for (U source : {PORT_SELECTOR, CUTTER_SOURCE, SCALER_SOURCE, COUNTER_SOURCE, WRITER_SOURCE})
            put(source, 0);
    }
    pass_question writer_ask()
    {
        U answer_us = 0;
        single_pass_door_receiver_enter(PASS_RECEIVER_WRITER_ANSWER);
        return single_pass_door_writer_ask(words.writer.start, &answer_us);
    }
    void receivers_out()
    {
        single_pass_door_writer_receivers_remove();
        single_pass_door_reader_receiver_remove();
    }
    void units_close()
    {
        sources_out();
        controls_set(UNIT_CONTROL_CLOSED);
        pass_words back = words;
        single_pass_plan_canon_colours_fill(&back.counter.colours);
        if (order.kind == PASS_VECTORSCOPE)
            std::fill(std::begin(back.writer.next_block), std::end(back.writer.next_block), 0);
        put(plan_registers::written(back));
        single_pass_door_reader_close();
        for (U clock : Clocks)
            put(clock, 0);
    }
    void give_back()
    {
        EXPECT_TRUE(single_pass_door_configuration_unlock());
        single_pass_door_power_user_set(0);
        EXPECT_EQ(single_pass_door_memory_read(camera.own.data(), window(3, MapLow), PASS_MAP_BYTES).step, PASS_FETCH_GOOD);
        single_pass_door_area_return(&grant);
    }
    void whole()
    {
        to_end();
        resets();
        receivers_out();
        units_close();
        give_back();
        camera.rest_check();
    }
    void picture_fill(uint8_t cb, uint8_t y0, uint8_t cr, uint8_t y1)
    {
        for (size_t i = 0; i < camera.picture.size(); i += 4) {
            camera.picture[i] = cb;
            camera.picture[i + 1] = y0;
            camera.picture[i + 2] = cr;
            camera.picture[i + 3] = y1;
        }
    }
    // Cell of the map that was copied out. Lines of 640 bytes, for the vectorscope of 320
    U cell(U row, U column) const
    {
        const size_t bit = size_t(column) * 10, at = size_t(row) * (order.kind == PASS_VECTORSCOPE ? 320 : 640) + bit / 8;
        return (U(camera.own[at]) | U(camera.own[at + 1]) << 8) >> (bit % 8) & 0x3FF;
    }
};
std::string text_of(const std::vector<Fault> &faults)
{
    std::string text;
    for (Fault f : faults)
        text += std::to_string(int(f)) + " ";
    return text;
}

TEST(InventedUnit, ACountInTheRightOrderHasNoFault)
{
    for (U kind = 0; kind < PASS_KINDS; kind++)
        for (U wide = 0; wide < 2; wide++) {
            Count c;
            c.order.kind = uint8_t(kind);
            c.order.columns_256 = uint8_t(wide);
            if (!single_pass_plan_fill(&c.order, AreaLow, MapLow, &c.words))
                continue;
            for (U round = 0; round < 3; round++) {       // the second one finds what the first one has left
                pass_look look{};
                pass_misfit misfit{};
                pass_known known{1, OwnReceiver, OwnArgument, 0, 0, 0};
                c.power_in();
                single_pass_door_look_read(&look);
                single_pass_door_power_user_set(0);
                EXPECT_EQ(single_pass_look_why_refused(&look, &known, &misfit), PASS_FREE) << round << " place " << misfit.place;
                c.whole();
                ASSERT_TRUE(c.camera.faults.empty()) << "kind " << kind << " wide " << wide << " round " << round << ": " << text_of(c.camera.faults);
            }
        }
}

TEST(InventedUnit, BrightnessOfAGreyPicture)
{
    for (U copies : {1u, 2u}) {
        Count c;
        c.order.copies = uint16_t(copies);
        c.picture_fill(0, 128, 0, 128);
        c.whole();
        for (U column = 0; column < 512; column++)
            for (U row = 0; row < 128; row++) {
                // 4 pixels in 360 lines for each column = 1440, a 16th of it; level 512 is row 63
                const U want = (row == 63 && column < 160 ? std::min(90 * copies, 254u) << 2 : 0) | column >> 7;
                ASSERT_EQ(c.cell(row, column), want) << row << " " << column;
            }
    }
}

TEST(InventedUnit, WiderByItsFilter)
{
    Count c;
    c.order.columns_256 = 1;
    for (size_t line = 0; line < 360; line++)             // two lines are read as one: the left half black, the right half white
        for (size_t x = 0; x < 640; x++)
            c.camera.picture[(line * 640 + x) * 2 + 1] = line % 2 ? 255 : 0;
    c.whole();
    // 180 lines, 4 pixels a column: 720 / 16 = 45, at the edge two pixels each: 22
    EXPECT_EQ(c.cell(127, 10), 45u << 2);
    EXPECT_EQ(c.cell(0, 500), 45u << 2 | 3);
    // pixel 1022 is black, 1023 is 191, 1024 is 829, 1025 is white (1020): means 95 and 924
    EXPECT_EQ(c.cell(127 - (95 >> 3), 255), 22u << 2 | 1);
    EXPECT_EQ(c.cell(127 - (924 >> 3), 256), 22u << 2 | 2);
}

TEST(InventedUnit, WindowOfLevels)
{
    const struct { uint8_t y; U row; } cases[] = {{0, 127}, {76, 127}, {100, 127 - (400 - 306) / 4}, {128, 127 - (512 - 306) / 4}, {200, 127 - (800 - 306) / 4}, {255, Never}};
    for (const auto &k : cases) {
        Count c;
        c.order.first_level = 306;
        c.order.levels = PASS_LEVELS_HALF;
        c.picture_fill(0, k.y, 0, k.y);
        c.whole();
        for (U row = 0; row < 128; row++) {
            EXPECT_EQ(c.cell(row, 20), row == k.row ? 90u << 2 : 0u) << int(k.y) << " row " << row;
            const U above = k.row == Never && row == 127;
            EXPECT_EQ(c.cell(row, 140), (row == k.row || above ? 90u << 2 : 0u) | 1) << int(k.y) << " row " << row;
        }
    }
    Count low;                            // from level 0 on: the lowest codes count as 4
    low.order.levels = PASS_LEVELS_HALF;
    low.whole();
    EXPECT_EQ(low.cell(126, 0), 90u << 2);
}

// One of the seven windows of a quarter, over a picture of two brightnesses side by side: 2 levels a row, two pixels make one
void quarter_check(U first, uint8_t left, uint8_t right)
{
    const auto taken_off = [first](uint8_t y) { return U(std::max(0, std::min(4 * int(y), int(first) + 256) - int(first))); };
    const U sum = taken_off(left) + taken_off(right), rows_up = sum >> 2;
    Count c;
    c.order.first_level = uint16_t(first);
    c.order.levels = PASS_LEVELS_QUARTER;
    c.picture_fill(0, left, 0, right);
    c.whole();
    ASSERT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
    for (U row = 0; row < 128; row++) {
        const bool here = rows_up < 128 && row == 127 - rows_up, above = rows_up >= 128 && row == 127;
        ASSERT_EQ(c.cell(row, 20), here ? 90u << 2 : 0u) << first << ": " << int(left) << " " << int(right) << " row " << row;
        ASSERT_EQ(c.cell(row, 140), (here || above ? 90u << 2 : 0u) | 1) << first << ": " << int(left) << " " << int(right) << " row " << row;
    }
}
TEST(InventedUnit, AQuarterOfTheLevels)
{
    for (U first : {150u, 304u, 458u, 510u, 612u, 766u}) {
        const auto below = uint8_t(first / 4), behind = uint8_t(std::min((first + 256) / 4 + 1, 255u));
        for (const auto &[left, right] : std::vector<std::pair<uint8_t, uint8_t>>{{0, 0}, {below, below}, {uint8_t(below + 1), uint8_t(below + 1)},
                 {uint8_t(below + 30), uint8_t(below + 33)}, {below, behind}, {uint8_t(behind - 2), uint8_t(behind - 2)}, {behind, behind}, {255, 255}})
            quarter_check(first, left, right);
    }
    quarter_check(0, 1, 40);
    Count low;                            // from level 0 on: the lowest codes count as 4 here too
    low.order.levels = PASS_LEVELS_QUARTER;
    low.whole();
    EXPECT_EQ(low.cell(125, 0), 90u << 2);
}

TEST(InventedUnit, VectorscopeOfGreyAndOfAColour)
{
    Count grey;
    grey.order.kind = PASS_VECTORSCOPE;
    grey.picture_fill(0, 100, 0, 128);
    grey.whole();
    for (U row = 0; row < 256; row++)
        for (U column = 0; column < 256; column++)
            ASSERT_EQ(grey.cell(row, column), (row == 127 && column == 128 ? 254u << 2 : 0) | (row < 128 ? 2 : 0) | column >> 7) << row << " " << column;
    Count blue;                           // more blue: to the right; less red: downwards
    blue.order.kind = PASS_VECTORSCOPE;
    blue.picture_fill(40, 128, uint8_t(-20), 128);
    blue.whole();
    U found = 0, at_row = 0, at_column = 0;
    for (U row = 0; row < 256; row++)
        for (U column = 0; column < 256; column++)
            if (blue.cell(row, column) >> 2) {
                found++;
                at_row = row;
                at_column = column;
            }
    EXPECT_EQ(found, 1u);
    EXPECT_NEAR(int(at_column), 128 + 40, 1) << "both matrices are of the same standard, so the colour comes back";
    EXPECT_NEAR(int(at_row), 127 + 20, 1);
}

TEST(InventedUnit, NothingOutsideTheMapIsWritten)
{
    // Counted over two different grounds: what still has both of them was not written
    const auto area_after = [](U kind, uint8_t ground) {
        Count c;
        c.order.kind = uint8_t(kind);
        std::fill(c.camera.area.begin(), c.camera.area.end(), ground);
        c.whole();
        return c.camera.area;
    };
    const size_t map = MapLow - AreaLow, picture = 640 * 360 * 2;
    for (U kind = 0; kind < PASS_KINDS; kind++) {
        const auto one = area_after(kind, 0xA5), other = area_after(kind, 0x5A);
        U in_map = 0, outside = 0;
        for (size_t i = picture; i < AreaBytes; i++)
            (i >= map && i < map + PASS_MAP_BYTES ? in_map : outside) += one[i] != 0xA5 || other[i] != 0x5A;
        EXPECT_EQ(outside, 0u) << kind;
        EXPECT_EQ(in_map, kind == PASS_RGB || kind == PASS_YPBPR ? 128u * 480u : PASS_MAP_BYTES) << "three blocks leave the last quarter of each line";
    }
}

// The driver looks, then puts this receiver in
void enter(Count &c, pass_receiver which)
{
    pass_look look{};
    single_pass_door_look_read(&look);
    EXPECT_FALSE(c.camera.has(Fault::ReceiverOverOthers));
    which == PASS_RECEIVER_COUNTER_EMPTY ? void(single_pass_door_counter_receiver_enter(1)) : single_pass_door_receiver_enter(which);
}

TEST(InventedUnit, EachRuleCatchesItsFault)
{
    using Do = std::function<void(Count &)>;
    const std::vector<std::pair<Fault, Do>> cases = {
        {Fault::NoPower, [](Count &) { get(CUTTER_CONTROL); }},
        {Fault::NoClock, [](Count &c) { c.lock(); put(CUTTER_CONTROL, 0); }},
        {Fault::WithoutSemaphore, [](Count &c) { c.power_in(); put(CUTTER_CLOCK, 1); }},
        {Fault::UnitListensToCanon, [](Count &c) { c.camera.registers[SCALER_TRIGGER] = 5; c.lock(); put(SCALER_CLOCK, 1); put(SCALER_CONTROL, 0); }},
        {Fault::SourceOverSource, [](Count &c) { c.to_before_start(); put(CUTTER_SOURCE, CUTTER_SOURCE_PORT); }},
        {Fault::SourceOverSource, [](Count &c) { c.to_before_start(); put(PORT_SELECTOR, 5); }},
        {Fault::SizeAfterSource, [](Count &c) { c.to_before_start(); put(COUNTER_TYPE, 0); }},
        {Fault::SizeAfterSource, [](Count &c) { c.to_before_start(); put(PORT_SIZE, 0); }},
        {Fault::StartBeforeEmptied, [](Count &c) { c.area_take(); c.lock(); c.units_open(); c.sizes_set(); c.links_make(); c.resets(); c.start(); }},
        {Fault::StartBeforeEmptied, [](Count &c) { c.to_before_start(); put(COUNTER_EMPTY, 1); c.start(); }},
        {Fault::StartWithOldPixels, [](Count &c) { c.to_before_links(); c.links_make(); c.start(); }},
        {Fault::StartWithOldPixels, [](Count &c) { c.to_before_links(); c.links_make(); single_pass_door_reader_reset(); c.start(); }},
        {Fault::StartWithoutLinks, [](Count &c) { c.to_before_start(); put(COUNTER_COUNT, 0); c.start(); }},
        {Fault::StartWithoutLinks, [](Count &c) { c.to_before_start(); put(WRITER_CONTROL, 3); c.start(); }},
        {Fault::StartWithoutReceiver, [](Count &c) { c.to_before_start(); single_pass_door_reader_receiver_remove(); c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.reader.partner = 0x3B; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.reader.partner_channels = 2; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.registers[SCALER_SOURCE] = 9; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.writer.receivers[3] = 0xE0111111; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.receiver[PASS_RECEIVER_COUNTER_EMPTY] = false; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.reader.interrupt.cores = 1; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.writer.interrupt.cores = 1; c.start(); }},
        {Fault::StartWithOthers, [](Count &c) { c.to_before_start(); c.camera.calm.counter.interrupt.cores = 1; c.start(); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.reader.end_receiver = 0xE0111111; enter(c, PASS_RECEIVER_READER_END); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.reader.interrupt.cores = 1; enter(c, PASS_RECEIVER_READER_END); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.writer.receivers[1] = 0xE0111111; enter(c, PASS_RECEIVER_WRITER_END); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.writer.receivers[6] = 0xE0111111; enter(c, PASS_RECEIVER_WRITER_ANSWER); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.writer.interrupt.cores = 1; enter(c, PASS_RECEIVER_WRITER_END); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.counter.receiver = 0xE0111111; enter(c, PASS_RECEIVER_COUNTER_EMPTY); }},
        {Fault::ReceiverOverOthers, [](Count &c) { c.lock(); c.camera.calm.counter.interrupt.cores = 1; enter(c, PASS_RECEIVER_COUNTER_EMPTY); }},
        {Fault::EndWithoutReceiver, [](Count &c) { c.to_before_start(); c.camera.receiver[PASS_RECEIVER_WRITER_END] = false; c.start(); c.camera.time_pass(500); }},
        {Fault::ClosedWhileRunning, [](Count &c) { c.to_before_start(); c.start(); put(WRITER_RESET, 0); }},
        {Fault::ClosedWhileRunning, [](Count &c) { c.to_before_start(); c.start(); single_pass_door_reader_close(); }},
        {Fault::ClosedWhileRunning, [](Count &c) { c.to_before_start(); c.start(); single_pass_door_reader_receiver_remove(); }},
        {Fault::ClosedWhileRunning, [](Count &c) { c.to_before_start(); c.start(); single_pass_door_writer_receivers_remove(); }},
        {Fault::UnknownColours, [](Count &c) { c.lock(); pass_words words{}; words.reader.colours = 2; single_pass_door_reader_open(&words); }},
        {Fault::CounterReceiverTwice, [](Count &c) { c.whole(); c.lock(); single_pass_door_counter_receiver_enter(1); }},
        {Fault::AreaReturnedWhileOpen, [](Count &c) { c.to_before_start(); c.start(); single_pass_door_area_return(&c.grant); }},
        {Fault::AreaWithoutProof, [](Count &c) { c.whole(); c.camera.area_ours = c.camera.proof_owed = true; single_pass_door_area_return(&c.grant); }},
        {Fault::InterruptsOffTooLong, [](Count &c) { c.to_before_start(); c.start(); c.sources_out(); c.camera.piece_slow = 17; c.writer_ask(); }},
        {Fault::NoClock, [](Count &c) { c.lock(); get(WRITER_ADDRESS); }},
        {Fault::SecondAreaReturn, [](Count &c) { c.whole(); single_pass_door_area_return(&c.grant); }},
        {Fault::WroteOutsideArea, [](Count &c) { c.to_before_start(); c.camera.area_ours = false; c.start(); }},
        {Fault::SemaphoreHeld, [](Count &c) { c.lock(); single_pass_door_power_user_set(0); }},
        {Fault::SemaphoreHeld, [](Count &c) { c.lock(); c.camera.rest_check(); }},
        {Fault::SemaphoreHeld, [](Count &c) { c.lock(); single_pass_door_configuration_lock(); }},
        {Fault::SecondReturn, [](Count &c) { c.whole(); single_pass_door_configuration_unlock(); }},
        {Fault::PowerOutTooEarly, [](Count &c) { c.lock(); c.units_open(); single_pass_door_power_user_set(0); }},
        {Fault::OpenedAtRest, [](Count &c) { c.camera.checks = true; single_pass_door_area_ask(1); }},
        {Fault::SecondQuestion, [](Count &) { single_pass_door_area_ask(1); single_pass_door_area_ask(2); }},
        {Fault::WroteOutsideArea, [](Count &c) { c.to_before_links(); put(WRITER_ADDRESS, AreaLow + AreaBytes - 640); c.links_make(); c.resets(); c.start(); }},
        {Fault::WroteOutsideArea, [](Count &c) { c.area_take(); single_pass_door_memory_copy(window(3, AreaLow + AreaBytes - 32), window(1, PictureLow), 64); }},
        {Fault::WroteOutsideArea, [](Count &) { single_pass_door_memory_copy(window(3, AreaLow), window(1, PictureLow), 64); }},
        {Fault::NoSuchCopy, [](Count &c) { c.area_take(); single_pass_door_memory_copy(window(3, AreaLow + 16), window(1, PictureLow), 64); }},
        {Fault::NoSuchCopy, [](Count &c) { c.area_take(); single_pass_door_memory_copy(window(3, AreaLow), window(1, PictureLow + 8), 64); }},
        {Fault::NoSuchCopy, [](Count &c) { c.area_take(); single_pass_door_memory_copy(window(3, AreaLow), window(1, PictureLow), 48); }},
        {Fault::WriteAfterTaken, [](Count &c) { c.to_before_start(); c.camera.taken = true; c.start(); put(CUTTER_SOURCE, 0); }},
        {Fault::AccessAfterPowerOff, [](Count &c) { c.to_before_start(); c.camera.held = true; c.camera.calm.power_off = 1; get(WRITER_EVENTS); }},
        {Fault::RegisterLeftDifferent, [](Count &c) { c.whole(); c.camera.registers[COUNTER_TO_RGB] ^= 1; c.camera.rest_check(); }},
        {Fault::RegisterLeftDifferent, [](Count &c) { c.whole(); c.camera.registers[WRITER_NEXT_BLOCK_ROW] = 4; c.camera.rest_check(); }},
        {Fault::RegisterLeftDifferent, [](Count &c) { c.whole(); c.camera.registers[CUTTER_CONTROL] = 0; c.camera.rest_check(); }},
        {Fault::RequestLeftOpen, [](Count &c) { c.lock(); c.units_open(); put(WRITER_STOP, 1); put(WRITER_CLOCK, 0); }},
        {Fault::RequestLeftOpen, [](Count &c) { c.lock(); c.units_open(); put(WRITER_STOP, 1); single_pass_door_configuration_unlock(); }},
        {Fault::RequestLeftOpen, [](Count &c) { c.lock(); c.units_open(); put(WRITER_STOP, 1); single_pass_door_writer_receivers_remove(); }},
        {Fault::StoppedAfterItsEnd, [](Count &c) { c.to_before_start(); c.start(); c.camera.time_pass(ReaderEnd + 10); single_pass_door_reader_stop(); }},
        {Fault::OpenedWithInterruptsOn, [](Count &c) { c.lock(); put(SCALER_CLOCK, 1); }},
        {Fault::OpenedWithInterruptsOn, [](Count &c) { c.lock(); c.units_open(); put(PORT_SELECTOR, PORT_SELECTOR_READER); }},
        {Fault::PowerUserTwice, [](Count &c) { c.power_in(); single_pass_door_power_user_set(1); }},
        {Fault::PowerUserTwice, [](Count &c) { c.power_in(); single_pass_door_power_user_set(0); single_pass_door_power_user_set(0); }},
        {Fault::PowerUserWithInterruptsOff, [](Count &c) { c.power_in(); c.camera.quiet = true; single_pass_door_power_user_set(0); }},
        {Fault::PowerUserWithoutLiveView, [](Count &) { single_pass_door_power_user_set(1); }},
        {Fault::PowerUserWithoutLiveView, [](Count &c) { c.camera.calm.live_view.movie = 0; c.power_in(); }},
        {Fault::PowerUserWithoutLiveView, [](Count &c) { c.camera.calm.power_off = 1; c.power_in(); }},
        {Fault::NoPower, [](Count &) { pass_look look{}; single_pass_door_look_read(&look); }},
        {Fault::OnOtherCore, [](Count &c) { c.power_in(); c.camera.at_core = 0; pass_look look{}; single_pass_door_look_read(&look); }},
        {Fault::OnOtherCore, [](Count &c) { c.lock(); c.camera.at_core = 0; get(CUTTER_CONTROL); }},
        {Fault::OnOtherCore, [](Count &c) { c.camera.at_core = 0; single_pass_door_power_user_set(1); }},
        {Fault::OnOtherCore, [](Count &c) { c.camera.at_core = 0; single_pass_door_configuration_lock(); }}
    };
    std::set<Fault> shown;
    for (size_t i = 0; i < cases.size(); i++) {
        Count c;
        cases[i].second(c);
        EXPECT_TRUE(c.camera.has(cases[i].first)) << "case " << i << " found " << text_of(c.camera.faults);
        shown.insert(cases[i].first);
    }
    EXPECT_EQ(shown.size(), size_t(Fault::OnOtherCore) + 1) << "every rule is shown";
}

// A writer that is at work and does not answer goes on after its resets, until its clock is off. So its area may go back only after a proof
TEST(InventedUnit, AWriterThatDoesNotAnswer)
{
    enum Proof { None, Whole, Short, Waited };
    for (int proof : {None, Whole, Short, Waited}) {
        Count c;
        c.camera.reader_end = c.camera.writer_end = c.camera.writer_answer = Never;
        c.to_before_start();
        c.start();
        c.sources_out();
        EXPECT_EQ(c.writer_ask(), PASS_QUESTION_TAKEN_BACK);
        EXPECT_EQ(get(WRITER_STOP), 0u);
        EXPECT_LE(c.camera.longest[PASS_PIECE_WRITER_ASK], 20u);
        EXPECT_TRUE(single_pass_door_reader_stop());
        c.camera.time_pass(100);
        std::vector<uint8_t> ones(PASS_MAP_BYTES, 0xFF), back(PASS_MAP_BYTES);
        const auto fill = [&] { EXPECT_EQ(single_pass_door_memory_write(window(3, MapLow), ones.data(), PASS_MAP_BYTES).step, PASS_FETCH_GOOD); };
        const auto read = [&](U from, U bytes) { single_pass_door_memory_read(back.data(), window(3, MapLow + from), bytes); };
        fill();
        c.camera.time_pass(100);
        read(0, PASS_MAP_BYTES);
        EXPECT_NE(back, ones) << "it writes on";
        c.resets();
        c.receivers_out();
        c.units_close();
        EXPECT_FALSE(c.camera.writer_runs);
        fill();
        if (proof == Whole)
            read(0, PASS_MAP_BYTES);
        if (proof == Short)
            read(0, PASS_MAP_BYTES - 32);
        c.camera.calm.memory.waiting = proof == Waited;
        EXPECT_TRUE(single_pass_door_configuration_unlock());
        single_pass_door_power_user_set(0);
        EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
        single_pass_door_area_return(&c.grant);
        EXPECT_EQ(c.camera.has(Fault::AreaWithoutProof), proof == None || proof == Short) << proof;
    }
}

// The question is asked only at a writer that is ours, and an answer is served as soon as the interrupts are on
TEST(InventedUnit, TheQuestionToTheWriter)
{
    Count c;
    c.camera.reader_end = c.camera.writer_end = Never;
    c.to_before_start();
    c.start();
    EXPECT_EQ(c.writer_ask(), PASS_QUESTION_NOT_ASKED) << "it still has its source";
    c.sources_out();
    U answer_us = 0;
    EXPECT_EQ(single_pass_door_writer_ask(MapLow + 640, &answer_us), PASS_QUESTION_NOT_ASKED) << "another map";
    EXPECT_EQ(single_pass_door_writer_ask(MapLow, &answer_us), PASS_QUESTION_ANSWERED);
    EXPECT_EQ(answer_us, c.camera.writer_answer);
    EXPECT_EQ(c.camera.count[PASS_RECEIVER_WRITER_ANSWER], 1u);
    EXPECT_TRUE(!get(WRITER_STOP) && !get(WRITER_EVENTS) && !c.camera.writer_runs);
    EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
}

// Canon's handler comes later than the answer, or not by itself: until then event and request stand
TEST(InventedUnit, TheHandlerOfTheWriterComesLate)
{
    for (U late : {50u, Never}) {
        Count c;
        c.camera.reader_end = c.camera.writer_end = Never;
        c.camera.handler_late = late;
        c.to_before_start();
        c.start();
        c.sources_out();
        EXPECT_EQ(c.writer_ask(), PASS_QUESTION_ANSWERED);
        c.camera.time_pass(49);
        EXPECT_TRUE(get(WRITER_STOP) == 1 && get(WRITER_EVENTS) == 0x40 && !single_pass_door_is_request_over());
        EXPECT_EQ(c.camera.count[PASS_RECEIVER_WRITER_ANSWER], 0u);
        c.camera.time_pass(1000);
        if (late == Never) {
            EXPECT_FALSE(single_pass_door_is_request_over());
            c.camera.waiting_serve();
        }
        EXPECT_TRUE(!get(WRITER_STOP) && !get(WRITER_EVENTS) && single_pass_door_is_request_over());
        EXPECT_EQ(c.camera.count[PASS_RECEIVER_WRITER_ANSWER], 1u);
        EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
    }
}

// The piece that ends the answer: a handler directly after it finds nothing. With somebody else's receiver, map or source nothing is changed
TEST(InventedUnit, AnAnswerIsEnded)
{
    const std::vector<std::function<void(Camera &)>> others = {
        [](Camera &c) { c.calm.writer.receivers[3] = 0xE0111111; },
        [](Camera &c) { c.registers[WRITER_ADDRESS] += 640; },
        [](Camera &c) { c.registers[WRITER_SOURCE] = WRITER_SOURCE_COUNTER + 1; },
        {},
    };
    for (const auto &other : others) {
        Count c;
        c.camera.reader_end = c.camera.writer_end = c.camera.handler_late = Never;
        c.to_before_start();
        c.start();
        c.sources_out();
        EXPECT_EQ(c.writer_ask(), PASS_QUESTION_ANSWERED);
        const U start = get(WRITER_ADDRESS);
        if (other)
            other(c.camera);
        EXPECT_EQ(single_pass_door_writer_events_end(start, 0x40), other ? 0u : 0x40u);
        EXPECT_EQ(get(WRITER_STOP), U(bool(other)));
        EXPECT_EQ(get(WRITER_EVENTS), other ? 0x40u : 0u);
        EXPECT_EQ(c.camera.receiver[PASS_RECEIVER_WRITER_ANSWER], bool(other));
        EXPECT_TRUE(c.camera.receiver[PASS_RECEIVER_WRITER_END]);
        if (!other)
            c.camera.waiting_serve();
        EXPECT_EQ(c.camera.count[PASS_RECEIVER_WRITER_ANSWER], 0u);
        EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
    }
}

// A writer at work must not lose the receiver of its end
TEST(InventedUnit, TheEndOfARunningWriterIsNotEnded)
{
    Count c;
    c.camera.reader_end = c.camera.writer_end = Never;
    c.to_before_start();
    c.start();
    single_pass_door_writer_events_end(get(WRITER_ADDRESS), 2);
    EXPECT_TRUE(c.camera.has(Fault::ClosedWhileRunning));
}

// The area may go back with a reader that never ends, but not with the writer, and not while the picture still flows
TEST(InventedUnit, TheAreaGoesBackBeforeTheReader)
{
    for (bool flows : {false, true}) {
        Count c;
        c.camera.reader_end = c.camera.reader_answer = Never;
        c.to_before_start();
        c.start();
        c.camera.time_pass(500);
        c.sources_out();
        single_pass_door_writer_receivers_remove();
        put(WRITER_CLOCK, 0);
        if (flows)
            c.camera.registers[PORT_SELECTOR] = PORT_SELECTOR_READER;
        EXPECT_TRUE(single_pass_door_configuration_unlock());
        single_pass_door_area_return(&c.grant);
        EXPECT_EQ(c.camera.has(Fault::AreaReturnedWhileOpen), flows);
    }
}

// The same when somebody waits for it
TEST(InventedUnit, SomebodyWaitsForTheArea)
{
    for (bool writer_open : {false, true}) {
        Count c;
        c.camera.reader_end = c.camera.reader_answer = Never;
        c.to_before_start();
        c.start();
        c.camera.time_pass(500);
        c.sources_out();
        c.camera.calm.memory.waiting = 1;
        if (!writer_open) {
            single_pass_door_writer_receivers_remove();
            put(WRITER_CLOCK, 0);
        }
        EXPECT_TRUE(single_pass_door_configuration_unlock());
        single_pass_door_area_return(&c.grant);
        EXPECT_EQ(c.camera.has(Fault::AreaReturnedWhileOpen), writer_open);
    }
}

// 0 after the preparing, then somewhere in the picture, and behind its last byte only when all is read
TEST(InventedUnit, TheReaderSaysHowFarItHasRead)
{
    Count c;
    const auto place = [] { return get(READER_PICTURE_END); };
    for (U round = 0; round < 2; round++) {
        c.to_before_start();
        const U first = c.camera.words.reader.address, bytes = 640 * 2 * 360;
        EXPECT_EQ(place(), 0u);
        EXPECT_TRUE(c.start());
        c.camera.time_pass(ReaderEnd - 1);
        EXPECT_TRUE(place() > first && place() < first + bytes);
        c.camera.time_pass(1);
        EXPECT_EQ(place(), first + bytes);
        EXPECT_EQ(get(READER_STATUS), 0u) << "served at once";
        c.camera.time_pass(500);
        single_pass_door_reader_end_finish();
        c.resets();
        c.receivers_out();
        c.units_close();
        EXPECT_EQ(place(), first + bytes) << "it stays until the next preparing";
        c.give_back();
    }
}

// The status word says that an end waits for Canon's handler, and that takes it out whoever's receiver stands there
TEST(InventedUnit, AnEndOfTheReaderWaitsForItsHandler)
{
    for (bool ours : {true, false}) {
        Count c;
        c.camera.reader_end = Never;
        c.to_before_start();
        EXPECT_TRUE(c.start());
        c.camera.reader_read(359);
        EXPECT_EQ(get(READER_STATUS), 0u);
        c.camera.reader_read(360);
        EXPECT_EQ(get(READER_STATUS), 1u);
        c.camera.receiver[PASS_RECEIVER_READER_END] = ours;
        c.camera.calm.reader.end_receiver = ours ? 0 : 0xE0111111;
        c.camera.event_deliver(PASS_RECEIVER_READER_END);
        EXPECT_EQ(get(READER_STATUS), 0u);
        EXPECT_EQ(c.camera.count[PASS_RECEIVER_READER_END], U(ours));
        EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
    }
}

TEST(InventedUnit, AStopWithBothAnswers)
{
    for (U answered = 0; answered < 4; answered++) {
        Count c;
        c.camera.reader_end = c.camera.writer_end = Never;
        c.camera.reader_answer = answered & 1 ? 50 : Never;
        c.camera.writer_answer = answered & 2 ? 60 : Never;
        c.to_before_start();
        c.start();
        c.camera.time_pass(10000);
        put(PORT_SELECTOR, 0);
        for (U source : {CUTTER_SOURCE, SCALER_SOURCE, COUNTER_SOURCE, WRITER_SOURCE})
            put(source, 0);
        EXPECT_TRUE(single_pass_door_reader_stop());
        single_pass_door_receiver_enter(PASS_RECEIVER_WRITER_ANSWER);
        put(WRITER_STOP, 1);
        c.camera.time_pass(1000);
        EXPECT_EQ(single_pass_door_receiver_count(PASS_RECEIVER_READER_ANSWER), answered & 1);
        EXPECT_EQ(single_pass_door_receiver_count(PASS_RECEIVER_WRITER_ANSWER), answered >> 1);
        EXPECT_EQ(single_pass_door_receiver_count(PASS_RECEIVER_WRITER_END), 0u);
        pass_look look{};
        single_pass_door_look_read(&look);
        EXPECT_EQ(look.own.receivers >> PASS_RECEIVER_READER_ANSWER & 1, !(answered & 1)) << "Canon empties the place after the answer";
        EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
        c.resets();
        c.receivers_out();
        c.units_close();
        c.give_back();
        c.camera.rest_check();
        EXPECT_EQ(c.camera.faults.empty(), answered == 3) << "only both answers make the memory safe: " << text_of(c.camera.faults);
    }
}

TEST(InventedUnit, ServicesThatSayNo)
{
    Count c;
    pass_grant grant{};
    pass_picture picture{};
    c.camera.area_refused = true;
    EXPECT_FALSE(single_pass_door_area_ask(1));
    c.camera.area_refused = false;
    c.camera.grant_after = Never;
    EXPECT_TRUE(single_pass_door_area_ask(2));
    c.camera.time_pass(200000);
    EXPECT_FALSE(single_pass_door_area_grant_receive(&grant));
    c.camera.grant_after = 200001;        // late, and it says to which question it belongs
    c.camera.time_pass(2);
    EXPECT_TRUE(single_pass_door_area_grant_receive(&grant));
    EXPECT_EQ(grant.question, 2u);
    EXPECT_FALSE(single_pass_door_area_grant_receive(&grant)) << "once for each grant";
    c.camera.copy_refused = true;
    EXPECT_EQ(single_pass_door_memory_copy(window(3, AreaLow), window(1, PictureLow), 64).step, PASS_FETCH_COPY);
    c.camera.picture.clear();
    EXPECT_FALSE(single_pass_door_picture_find(&picture));
    c.camera.lock_refused = true;
    EXPECT_FALSE(single_pass_door_configuration_lock());
    c.camera.lock_refused = false;
    c.camera.unlock_fails = true;
    EXPECT_TRUE(single_pass_door_configuration_lock());
    EXPECT_FALSE(single_pass_door_configuration_unlock());
    c.camera.start_refused = true;
    c.power_in();
    EXPECT_FALSE(c.start());
    c.camera.unlock_fails = false;
    EXPECT_TRUE(single_pass_door_configuration_lock());
    single_pass_door_receiver_enter(PASS_RECEIVER_READER_END);
    c.camera.calm.reader.interrupt.cores = 1;
    EXPECT_FALSE(single_pass_door_reader_receiver_remove());
    EXPECT_TRUE(c.camera.receiver[PASS_RECEIVER_READER_END]);
    c.camera.calm.reader.partner = 0x3B;
    EXPECT_FALSE(single_pass_door_reader_stop());
    EXPECT_TRUE(c.camera.faults.empty()) << text_of(c.camera.faults);
    c.camera.calm.users[1] = U(0) - 1;
    pass_look look{};
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.registers.taken, 0u) << "a unit without power: its registers are not read";
    c.camera.calm.users[1] = 1;
    single_pass_door_look_read(&look);
    EXPECT_EQ(look.registers.taken, 1u);
    single_pass_door_memory_look_read(&look);
    EXPECT_EQ(look.registers.taken, 0u) << "a look at the memory alone";
    single_pass_door_configuration_unlock();
    single_pass_door_power_user_set(0);
    c.camera.power_refused = true;
    single_pass_door_memory_look_read(&look);
    EXPECT_FALSE(single_pass_door_power_user_set(1) || c.camera.power);
    c.camera.calm.memory.right_writer = 0;
    EXPECT_EQ(single_pass_door_memory_copy(window(3, AreaLow), window(1, PictureLow), 64).step, PASS_FETCH_RIGHT);
}
} // namespace
