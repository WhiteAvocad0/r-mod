// SPDX-License-Identifier: GPL-2.0-or-later
//
// The parts of the hardware one by one: is what stands there still ours, and which part is proven closed. Whole courses stand in test_single_pass_run.cpp.
// Real: single_pass_units_driver.c, with the other files of a count.
// Mocks: the door to the camera with the invented unit (support/single_pass_invented_unit.h).
// Limits: words of each part that show that it is not ours, numbers that would hurt, an answer or an event that nobody serves, a second close.
#include "support/single_pass_invented_unit.h"
extern "C" {
#include "single_pass_canon.h"
#include "single_pass_units.h"
}

namespace {
using namespace invented;
constexpr U Foreign = 0xE0111111;
constexpr U Parts[] = {PASS_OPEN_CUTTER, PASS_OPEN_SCALER, PASS_OPEN_COUNTER, PASS_OPEN_WRITER, PASS_OPEN_PORT, PASS_OPEN_READER};

// Everything open, linked, both receivers in
struct Parted {
    Camera camera;
    pass_units units{};
    pass_look look{};
    U open = PASS_OPEN_HARDWARE;

    Parted()
    {
        const pass_order order{360, 1, 0, PASS_VECTORSCOPE, 0, PASS_LEVELS_ALL};
        camera.power = camera.locked = camera.area_ours = true;
        EXPECT_TRUE(single_pass_plan_fill(&order, AreaLow, AreaLow + 0x200000, &units.words));
        for (U part : Parts)
            single_pass_units_part_open(&units, part);
        single_pass_units_numbers_write(&units);
        EXPECT_TRUE(single_pass_units_link(&units));
        single_pass_door_look_read(&look);
    }
    bool ours(const pass_look &l) const { return single_pass_units_are_ours(&units, &l, open) != 0; }
    U closed(const pass_look &l) const
    {
        pass_units copy = units;
        return single_pass_units_closed_find(&copy, &l, open);
    }
};

// The whole stop: the supply, then the questions
bool stop(pass_units &units, U open) { return !single_pass_units_supply_cut(&units, open) || !single_pass_units_stop_ask(&units, open); }

TEST(PassUnits, NumbersThatWouldHurt)
{
    Parted p;
    EXPECT_TRUE(single_pass_units_numbers_compare(&p.units));
    for (U address : {SCALER_LAST_COLUMN, WRITER_ADDRESS, WRITER_BLOCKS, WRITER_NEXT_LINE, WRITER_NEXT_LINE + 8,
                      WRITER_NEXT_BLOCK, WRITER_NEXT_BLOCK_ACROSS, WRITER_NEXT_BLOCK_ROW, WRITER_WINDOW}) {
        p.camera.registers[address] ^= 0x80000000;
        EXPECT_FALSE(single_pass_units_numbers_compare(&p.units)) << std::hex << address;
        p.camera.registers[address] ^= 0x80000000;
    }
}

TEST(PassUnits, EachWordThatIsNotOurs)
{
    const Parted p;
    EXPECT_TRUE(p.ours(p.look));
    const std::vector<std::pair<const char *, std::function<void(pass_look &)>>> changes = {
        {"registers", [](pass_look &l) { l.registers.taken = 0; }}, {"port", [](pass_look &l) { l.registers.port_selector = 5; }},
        {"cutter", [](pass_look &l) { l.registers.cutter_source = 3; }}, {"cutter's clock", [](pass_look &l) { l.registers.cutter_clock = 0; }},
        {"scaler", [](pass_look &l) { l.registers.scaler_source = 0; }}, {"scaler's clock", [](pass_look &l) { l.registers.scaler_clock = 0; }},
        {"counter", [](pass_look &l) { l.registers.counter_source = 3; }}, {"counter's clock", [](pass_look &l) { l.registers.counter_clock = 0; }},
        {"writer", [](pass_look &l) { l.registers.writer_source = 3; }}, {"writer's clock", [](pass_look &l) { l.registers.writer_clock = 0; }},
        {"address", [](pass_look &l) { l.registers.writer_address++; }}, {"last column", [](pass_look &l) { l.registers.scaler_last_column++; }},
        {"our receiver", [](pass_look &l) { l.own.receivers &= ~(1u << PASS_RECEIVER_READER_END); }},
        {"answer of the writer", [](pass_look &l) { l.writer.receivers[WRITER_EVENT_STOPPED] = Foreign; }},
        {"another event of the writer", [](pass_look &l) { l.writer.receivers[3] = Foreign; }}
    };
    for (const auto &[name, change] : changes) {
        pass_look l = p.look;
        change(l);
        EXPECT_FALSE(p.ours(l)) << name;
        EXPECT_TRUE(single_pass_units_are_ours(&p.units, &l, PASS_OPEN_AREA | PASS_OPEN_POWER)) << name << ": nothing of the hardware is open";
    }
}

// Somebody has taken a source away and left the clock on. Not good for a start; for the way back it is still ours, as long as our words stand in it
TEST(PassUnits, AUnitWithoutItsSourceIsOursOnTheWayBack)
{
    const struct { U source, control, number; } units[] = {
        {CUTTER_SOURCE, CUTTER_CONTROL, CUTTER_SIZE}, {SCALER_SOURCE, SCALER_CONTROL, SCALER_LAST_COLUMN},
        {COUNTER_SOURCE, COUNTER_CONTROL, COUNTER_TO_RGB + 8}, {WRITER_SOURCE, WRITER_CONTROL, WRITER_ADDRESS}
    };
    for (const auto &unit : units)
        for (U numbers : {0u, 1u}) {      // 0: they were not written yet, then the control has to tell
            Parted p;
            p.units.numbers = numbers;
            const auto answers = [&p](bool ours, bool may_close) {
                pass_look l{};
                single_pass_door_look_read(&l);
                EXPECT_EQ(p.ours(l), ours);
                EXPECT_EQ(single_pass_units_may_close(&p.units, &l, p.open), may_close);
            };
            SCOPED_TRACE(std::to_string(unit.source) + " numbers " + std::to_string(numbers));
            answers(true, true);
            p.camera.registers[unit.source] = 0;
            answers(false, true);
            p.camera.registers[unit.control] = UNIT_CONTROL_CLOSED;
            answers(false, numbers);
            p.camera.registers[unit.control] = 0xF0;          // the other bits are not ours
            answers(false, true);
            p.camera.registers[unit.number] ^= 0x100;
            answers(false, !numbers);
            p.camera.registers[unit.number] ^= 0x100;
            p.camera.registers[unit.source] = 9;
            answers(false, false);
        }
}

// The writer without its source: our receivers may be gone when no event can come any more. Before that they have to be there
TEST(PassUnits, ReceiversOfAWriterThatHasFinished)
{
    Parted p;
    p.camera.registers[WRITER_SOURCE] = 0;
    single_pass_door_look_read(&p.look);
    p.look.own.receivers &= ~(1u << PASS_RECEIVER_WRITER_END | 1u << PASS_RECEIVER_WRITER_ANSWER);
    p.look.writer.receivers[WRITER_EVENT_END] = 0;
    const auto may_close = [&p] { return single_pass_units_may_close(&p.units, &p.look, p.open) != 0; };
    EXPECT_TRUE(may_close()) << "it never had work";
    p.units.started = 1;
    EXPECT_FALSE(may_close());
    p.camera.count[PASS_RECEIVER_WRITER_ANSWER]++;
    EXPECT_FALSE(may_close()) << "nobody has asked for it";
    p.camera.count[PASS_RECEIVER_WRITER_END]++;
    EXPECT_TRUE(may_close());
    p.look.writer.receivers[3] = Foreign;
    EXPECT_FALSE(may_close());
    p.look.writer.receivers[3] = 0;
    p.camera.count[PASS_RECEIVER_WRITER_END]--;
    p.units.asked = PASS_OPEN_WRITER;
    p.units.question = PASS_QUESTION_ANSWERED;
    EXPECT_TRUE(may_close()) << "it has answered";
    p.units.question = PASS_QUESTION_TAKEN_BACK;
    EXPECT_FALSE(may_close()) << "a late answer may still come";
}

TEST(PassUnits, ReaderWithoutOurReceiver)
{
    Parted p;
    p.units.receivers &= ~(1u << PASS_RECEIVER_READER_END);
    for (U receiver : {0u, U(READER_NOBODY), Foreign}) {
        pass_look l = p.look;
        l.own.receivers &= ~(1u << PASS_RECEIVER_READER_END);
        l.reader.end_receiver = receiver;
        EXPECT_EQ(p.ours(l), receiver != Foreign) << receiver;
        EXPECT_TRUE(single_pass_units_are_ours(&p.units, &l, PASS_OPEN_HARDWARE & ~PASS_OPEN_READER));
    }
}

// Canon's handler takes our receiver of a stop out by itself, right after it has called it
TEST(PassUnits, ReceiverOfAStopIsGoodForOneAnswer)
{
    Parted p;
    p.camera.reader_answer = p.camera.writer_answer = Never;
    EXPECT_TRUE(stop(p.units, p.open));
    pass_look before{};
    single_pass_door_look_read(&before);
    EXPECT_TRUE(p.ours(before));
    pass_look gone = before;
    gone.own.receivers &= ~(1u << PASS_RECEIVER_READER_ANSWER);
    gone.reader.stop_receiver = READER_NOBODY;
    gone.reader.stop_argument = 0;
    EXPECT_FALSE(p.ours(gone)) << "no answer yet: somebody has taken it out";
    p.camera.event_deliver(PASS_RECEIVER_READER_ANSWER);
    pass_look after{};
    single_pass_door_look_read(&after);
    EXPECT_EQ(after.reader.stop_receiver, gone.reader.stop_receiver);
    EXPECT_TRUE(p.ours(after));
    EXPECT_TRUE(p.ours(before)) << "a look from just before the answer";
    after.reader.stop_receiver = Foreign;
    EXPECT_FALSE(p.ours(after));
    EXPECT_TRUE(single_pass_units_are_ours(&p.units, &after, PASS_OPEN_HARDWARE & ~PASS_OPEN_READER));
    after.reader.stop_receiver = 0;
    EXPECT_TRUE(p.ours(after));
}

TEST(PassUnits, WhatIsProvenClosed)
{
    Parted p;
    EXPECT_EQ(p.closed(p.look), 0u);
    pass_look unread = p.look;
    unread.registers = {};
    unread.own.receivers = 0;
    EXPECT_EQ(p.closed(unread), 0u) << "registers that were not read prove nothing";
    // The four units: neither a source nor a clock, one of them alone is no proof
    pass_look l = p.look;
    const struct { U part, *clock, *source; } units[] = {
        {PASS_OPEN_CUTTER, &l.registers.cutter_clock, &l.registers.cutter_source}, {PASS_OPEN_SCALER, &l.registers.scaler_clock, &l.registers.scaler_source},
        {PASS_OPEN_COUNTER, &l.registers.counter_clock, &l.registers.counter_source}, {PASS_OPEN_WRITER, &l.registers.writer_clock, &l.registers.writer_source}
    };
    for (const auto &unit : units) {
        l = p.look;
        *unit.source = 0;
        EXPECT_EQ(p.closed(l), 0u) << unit.part;
        *unit.clock = 0;
        EXPECT_EQ(p.closed(l), unit.part);
        *unit.source = 3;
        EXPECT_EQ(p.closed(l), 0u) << unit.part;
    }
    // The port: selector and control
    l = p.look;
    l.registers.port_selector = 0;
    EXPECT_EQ(p.closed(l), 0u);
    l.registers.port_control = UNIT_CONTROL_CLOSED;
    EXPECT_EQ(p.closed(l), U(PASS_OPEN_PORT));
    p.units.selector = 0;
    EXPECT_EQ(p.closed(l), U(PASS_OPEN_PORT)) << "our own close is a close too";
    // Its end alone does not close the writer
    l = p.look;
    l.registers.writer_source = 0;
    p.units.started = 1;
    p.camera.count[PASS_RECEIVER_WRITER_END]++;
    EXPECT_EQ(p.closed(l), 0u) << "its clock is on, and nobody else would switch it off";
    p.camera.count[PASS_RECEIVER_WRITER_END]--;
    // The writer: with a receiver of somebody else it is in use
    l = p.look;
    l.registers.writer_source = l.registers.writer_clock = 0;
    EXPECT_EQ(p.closed(l), U(PASS_OPEN_WRITER));
    l.writer.receivers[2] = Foreign;
    EXPECT_EQ(p.closed(l), 0u);
    // The reader: our receiver is gone, nobody's is there, and it does nothing
    l = p.look;
    l.own.receivers = 0;
    l.reader.end_receiver = Foreign;
    EXPECT_EQ(p.closed(l) & PASS_OPEN_READER, 0u);
    for (U receiver : {0u, U(READER_NOBODY)}) {
        l.reader.end_receiver = receiver;
        EXPECT_EQ(p.closed(l), U(PASS_OPEN_READER | PASS_OPEN_RECEIVERS));
        for (U *word : {&l.reader.hold, &l.registers.reader_status, &l.registers.reader_enable}) {
            *word = 1;
            EXPECT_EQ(p.closed(l), U(PASS_OPEN_RECEIVERS));
            *word = 0;
        }
    }
}

TEST(PassUnits, OurReceiverAtTheCounterIsExpectedUntilTheCounterIsClosed)
{
    Parted p;
    EXPECT_FALSE(single_pass_units_counter_receiver_enter(&p.units, 0)) << "none is there";
    pass_look l = p.look;
    EXPECT_TRUE(p.ours(l));
    EXPECT_TRUE(single_pass_units_counter_receiver_enter(&p.units, 1));
    EXPECT_FALSE(p.ours(l)) << "it is in, but this look does not show it";
    single_pass_door_look_read(&l);
    EXPECT_TRUE(p.ours(l));
    l.own.receivers &= ~(1u << PASS_RECEIVER_COUNTER_EMPTY);
    single_pass_units_closed_find(&p.units, &l, p.open);
    EXPECT_FALSE(p.ours(l)) << "the counter is still open";
    pass_units forgotten = p.units;
    single_pass_units_counter_receiver_forget(&forgotten);
    EXPECT_TRUE(single_pass_units_are_ours(&forgotten, &l, p.open));
    l.registers.counter_source = l.registers.counter_clock = 0;
    EXPECT_EQ(single_pass_units_closed_find(&p.units, &l, p.open), U(PASS_OPEN_COUNTER));
    EXPECT_TRUE(single_pass_units_are_ours(&p.units, &l, p.open & ~PASS_OPEN_COUNTER));
}

// Canon has closed the port or the reader already: neither a stop nor the close touches it
TEST(PassUnits, APartThatCanonHasClosedIsLeftAlone)
{
    for (U closed : {PASS_OPEN_PORT, PASS_OPEN_READER})
        for (bool stopped : {false, true}) {
            Parted p;
            p.units.started = 1;
            p.camera.written.clear();
            if (stopped) {
                EXPECT_TRUE(stop(p.units, p.open & ~closed));
                p.camera.time_pass(100);
                EXPECT_TRUE(single_pass_units_have_answered(&p.units, p.open & ~closed));
            }
            EXPECT_TRUE(single_pass_units_close(&p.units, p.open & ~closed));
            for (U port : {PORT_SELECTOR, PORT_ON, PORT_UNIT_RESET, PORT_UNIT_CONTROL})
                EXPECT_EQ(p.camera.written.count(port), closed == PASS_OPEN_PORT ? 0u : 1u) << std::hex << port;
            EXPECT_EQ(p.camera.reader_open, closed == PASS_OPEN_READER);
            EXPECT_TRUE(p.camera.faults.empty());
        }
}

// The reader has read all, and nobody serves its end: it is not asked, it does not count as finished, and the writer is asked all the same
TEST(PassUnits, AnEndOfTheReaderThatWaits)
{
    Parted p;
    p.units.started = 1;
    p.camera.writer_end = Never;
    pass_look waits = p.look;
    waits.registers.reader_picture_end = p.units.words.reader.address + p.units.words.reader.line_bytes * (p.units.words.reader.last_line + 1u);
    waits.registers.reader_status = 1;
    EXPECT_TRUE(single_pass_units_has_untold_end(&p.units, &waits, p.open));
    U since = p.camera.now;
    single_pass_units_reader_end_await(&p.units);
    EXPECT_GE(p.camera.now - since, 1000u);
    single_pass_units_untold_end_note(&p.units, &waits);
    EXPECT_TRUE(p.units.reader_waits && !(p.units.finished & PASS_OPEN_READER));
    since = p.camera.now;
    single_pass_units_reader_end_await(&p.units);
    EXPECT_LT(p.camera.now - since, 10u) << "only once";
    EXPECT_TRUE(single_pass_units_is_writer_silent(&p.units, p.open)) << "the whole picture is through";
    EXPECT_TRUE(stop(p.units, p.open));
    EXPECT_EQ(p.units.asked, U(PASS_OPEN_WRITER));
    EXPECT_FALSE(single_pass_units_have_answered(&p.units, p.open));
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, p.open & ~PASS_OPEN_READER));
    p.camera.count[PASS_RECEIVER_READER_END]++;                 // served after all
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, p.open));
    pass_look served = waits;
    served.registers.reader_status = 0;
    pass_units other = p.units;
    other.finished = 0;
    single_pass_units_untold_end_note(&other, &served);
    EXPECT_TRUE(!other.reader_waits && other.finished & PASS_OPEN_READER);
}

TEST(PassUnits, WhichReceiversMustBeGoneAfterTheClose)
{
    Parted p;
    const U end = 1u << PASS_RECEIVER_READER_END, answer = 1u << PASS_RECEIVER_READER_ANSWER;
    EXPECT_EQ(single_pass_units_receivers_gone_find(&p.units, p.open), end) << "no stop was asked for: an old one may stand there";
    EXPECT_TRUE(stop(p.units, p.open));
    EXPECT_EQ(single_pass_units_receivers_gone_find(&p.units, p.open), end | answer);
    EXPECT_EQ(single_pass_units_receivers_gone_find(&p.units, p.open & ~PASS_OPEN_READER), end) << "Canon has closed the reader";
    Parted finished;
    finished.camera.count[PASS_RECEIVER_READER_END]++;
    EXPECT_TRUE(stop(finished.units, finished.open));
    EXPECT_EQ(finished.units.asked, U(PASS_OPEN_WRITER));
    EXPECT_EQ(single_pass_units_receivers_gone_find(&finished.units, finished.open), end) << "only the writer was asked";
}

// Its registers are not touched: without the clock that would stop the camera
TEST(PassUnits, AStopLeavesAUnitWithoutAClockAlone)
{
    Parted p;
    p.units.clocks &= ~U(PASS_OPEN_SCALER);
    p.camera.registers[SCALER_CLOCK] = 0;
    EXPECT_TRUE(stop(p.units, p.open));
    EXPECT_TRUE(p.camera.faults.empty());
}

TEST(PassUnits, AnAnswerIsOwedOnlyByAnOpenPart)
{
    Parted p;
    p.camera.reader_answer = p.camera.writer_answer = Never;
    EXPECT_TRUE(stop(p.units, p.open));
    EXPECT_FALSE(single_pass_units_have_answered(&p.units, p.open));
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, PASS_OPEN_CUTTER | PASS_OPEN_PORT));
    p.camera.event_deliver(PASS_RECEIVER_READER_ANSWER);
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, PASS_OPEN_READER));
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, p.open)) << "the writer was asked, and its request is gone";
    const U calls = p.camera.calls;
    EXPECT_TRUE(stop(p.units, 0));
    EXPECT_EQ(p.camera.calls, calls) << "nothing is open, so nothing is written";
    EXPECT_TRUE(p.camera.faults.empty());
}

// Only a writer that may have the whole picture behind it is silent: the reader is done, or closed by Canon, and nobody has asked the writer yet
TEST(PassUnits, WhichWriterIsSilent)
{
    const U reader = PASS_OPEN_READER, writer = PASS_OPEN_WRITER;
    const struct { U open, finished, asked; bool silent; } cases[] = {
        {reader | writer, reader, 0, true}, {writer, 0, 0, true}, {PASS_OPEN_HARDWARE, reader, 0, true}, {reader | writer, 0, 0, false},
        {reader | writer, 0, reader, false}, {reader | writer, reader | writer, 0, false}, {reader | writer, reader, writer, false}, {writer, 0, writer, false},
        {writer, writer, 0, false}, {reader, reader, 0, false}, {0, 0, 0, false}
    };
    for (const auto &c : cases) {
        pass_units units{};
        units.finished = c.finished;
        units.asked = c.asked;
        EXPECT_EQ(single_pass_units_is_writer_silent(&units, c.open) != 0, c.silent) << c.open << " " << c.finished << " " << c.asked;
    }
}

TEST(PassUnits, AWholeMapEndsTheWriter)
{
    Parted p;
    p.units.finished = PASS_OPEN_READER;
    const U calls = p.camera.calls;
    single_pass_units_written_map_note(&p.units);
    EXPECT_EQ(p.units.finished, U(PASS_OPEN_READER | PASS_OPEN_WRITER));
    EXPECT_TRUE(single_pass_units_have_answered(&p.units, p.open));
    EXPECT_EQ(p.camera.calls, calls) << "it touches nothing";
}

// It is asked once. Whatever becomes of the question, no request stands when it is over
TEST(PassUnits, TheQuestionToTheWriter)
{
    for (bool answers : {true, false}) {
        Parted p;
        SCOPED_TRACE(answers);
        p.units.started = 1;
        p.camera.writer_answer = answers ? 3 : Never;
        EXPECT_FALSE(single_pass_units_have_answered(&p.units, PASS_OPEN_WRITER)) << "nobody has asked it, and it has not finished";
        EXPECT_TRUE(single_pass_units_supply_cut(&p.units, p.open));
        p.camera.at_writer_ask = [&p] { p.camera.registers[WRITER_EVENTS] = 8; };
        EXPECT_EQ(single_pass_units_stop_ask(&p.units, p.open), PASS_WHY_WRITER) << "an event waits";
        EXPECT_TRUE(p.units.question == PASS_QUESTION_NOT_ASKED && !(p.units.asked & PASS_OPEN_WRITER) && !p.camera.value(WRITER_STOP));
        EXPECT_FALSE(single_pass_units_have_answered(&p.units, PASS_OPEN_WRITER));
        p.camera.at_writer_ask = {};
        p.camera.registers[WRITER_EVENTS] = 0;
        single_pass_door_look_read(&p.look);
        EXPECT_EQ(single_pass_units_stop_ask(&p.units, p.open), PASS_FREE) << "the receiver is not put in twice";
        EXPECT_EQ(p.units.question, answers ? PASS_QUESTION_ANSWERED : PASS_QUESTION_TAKEN_BACK);
        EXPECT_EQ(p.units.answer_us, answers ? 3u : 0u);
        EXPECT_EQ(p.camera.value(WRITER_STOP), 0u);
        EXPECT_TRUE(single_pass_units_have_answered(&p.units, PASS_OPEN_WRITER));
        EXPECT_TRUE(p.camera.receiver[PASS_RECEIVER_WRITER_ANSWER]) << "a late answer is still served";
        const U calls = p.camera.calls;
        EXPECT_EQ(single_pass_units_stop_ask(&p.units, PASS_OPEN_WRITER), PASS_FREE);
        EXPECT_EQ(p.camera.calls, calls) << "only once";
        EXPECT_TRUE(p.camera.faults.empty());
    }
}

// It has answered, but Canon's handler comes late: the request stands until our receiver was called and the word of the unit is 0. An end of its own that
// comes meanwhile changes nothing
TEST(PassUnits, TheRequestStandsUntilTheHandlerHasRun)
{
    for (bool end_comes : {false, true}) {
        Parted p;
        SCOPED_TRACE(end_comes);
        p.units.started = 1;
        p.camera.handler_late = Never;
        EXPECT_TRUE(stop(p.units, p.open));
        const auto request = [&p] { return single_pass_units_has_request(&p.units, p.open) != 0; };
        const auto answered = [&p] { return single_pass_units_have_answered(&p.units, PASS_OPEN_WRITER) != 0; };
        EXPECT_TRUE(p.units.question == PASS_QUESTION_ANSWERED && request() && !answered());
        EXPECT_FALSE(single_pass_units_has_request(&p.units, PASS_OPEN_READER)) << "Canon has closed the writer";
        if (end_comes) {
            p.camera.count[PASS_RECEIVER_WRITER_END]++;
            EXPECT_TRUE(single_pass_units_late_end_note(&p.units));
        }
        EXPECT_FALSE(answered());
        EXPECT_TRUE(single_pass_units_supply_cut(&p.units, PASS_OPEN_WRITER)) << "the stop is not over";
        single_pass_door_look_read(&p.look);
        EXPECT_TRUE(single_pass_units_may_close(&p.units, &p.look, p.open));
        p.look.own.receivers &= ~(1u << PASS_RECEIVER_WRITER_ANSWER);
        p.look.writer.receivers[WRITER_EVENT_STOPPED] = 0;
        EXPECT_TRUE(single_pass_units_may_close(&p.units, &p.look, p.open)) << "it has answered, so only the request is left";
        p.camera.count[PASS_RECEIVER_WRITER_ANSWER]++;
        EXPECT_FALSE(answered()) << "called, but the request stands";
        p.camera.count[PASS_RECEIVER_WRITER_ANSWER]--;
        p.camera.registers[WRITER_STOP] = 0;
        EXPECT_FALSE(answered()) << "the request is gone, but nobody has called us";
        p.camera.waiting_serve();
        EXPECT_TRUE(answered() && !request());
        EXPECT_TRUE(p.camera.faults.empty());
    }
}

// Nobody serves the answer within the limit: receiver, event and request go in one piece. Not when somebody else has the writer
TEST(PassUnits, AnAnswerThatNobodyServes)
{
    for (bool end_waits : {false, true}) {
        Parted p;
        SCOPED_TRACE(end_waits);
        p.units.started = 1;
        p.camera.handler_late = Never;
        EXPECT_TRUE(stop(p.units, p.open));
        if (end_waits)
            p.camera.registers[WRITER_EVENTS] |= 2;
        p.camera.at_events_end = [&p] { p.camera.calm.writer.receivers[3] = Foreign; };
        p.camera.written.clear();
        EXPECT_FALSE(single_pass_units_answer_end(&p.units));
        EXPECT_TRUE(single_pass_units_has_request(&p.units, p.open) && p.camera.written.empty());
        p.camera.at_events_end = {};
        p.camera.calm.writer.receivers[3] = 0;
        EXPECT_TRUE(single_pass_units_answer_end(&p.units));
        EXPECT_FALSE(single_pass_units_has_request(&p.units, p.open));
        EXPECT_TRUE(single_pass_units_have_answered(&p.units, PASS_OPEN_WRITER));
        EXPECT_TRUE(p.units.finished & PASS_OPEN_WRITER && !p.camera.value(WRITER_STOP) && !p.camera.value(WRITER_EVENTS));
        EXPECT_FALSE(p.camera.receiver[PASS_RECEIVER_WRITER_ANSWER]);
        EXPECT_EQ(p.camera.receiver[PASS_RECEIVER_WRITER_END], !end_waits);
        p.camera.waiting_serve();
        EXPECT_EQ(p.camera.count[PASS_RECEIVER_WRITER_ANSWER], 0u) << "a handler that comes now does nothing";
        EXPECT_TRUE(p.camera.faults.empty());
    }
}

// An old event waits before the question. Nobody serves it: it is ended, and its receiver goes in anew before the question
TEST(PassUnits, AnOldEventBeforeTheQuestion)
{
    for (U event : {WRITER_EVENT_END, 3u, WRITER_EVENT_STOPPED}) {
        Parted p;
        SCOPED_TRACE(event);
        p.units.started = 1;
        p.camera.time_pass(WriterEnd);
        EXPECT_TRUE(single_pass_units_supply_cut(&p.units, p.open));
        const U since = p.camera.now;
        single_pass_units_old_events_await();
        EXPECT_LT(p.camera.now - since, 10u) << "nothing waits";
        single_pass_units_old_events_end(&p.units);
        EXPECT_TRUE(p.camera.receiver[PASS_RECEIVER_WRITER_END]);
        p.camera.registers[WRITER_EVENTS] = 1u << event;
        single_pass_units_old_events_await();
        EXPECT_NEAR(p.camera.now - since, 1000u, 20u);
        single_pass_units_old_events_end(&p.units);
        EXPECT_EQ(p.camera.value(WRITER_EVENTS), 0u);
        EXPECT_EQ(p.camera.receiver[PASS_RECEIVER_WRITER_END], event != WRITER_EVENT_END);
        EXPECT_FALSE(p.units.finished & PASS_OPEN_WRITER) << "no proof of anything";
        EXPECT_EQ(single_pass_units_stop_ask(&p.units, p.open), PASS_FREE);
        EXPECT_EQ(p.units.question, PASS_QUESTION_ANSWERED);
        EXPECT_TRUE(p.camera.receiver[PASS_RECEIVER_WRITER_END]);
        EXPECT_TRUE(p.camera.faults.empty());
    }
}

// An event still waits when the limit of the close is over: the receivers go all the same, but not when somebody else has the writer
TEST(PassUnits, AnEventThatWaitsForEverAtTheClose)
{
    for (U events : {2u, 0x20u, 0x40u, 0x62u}) {
        Parted p;
        SCOPED_TRACE(events);
        p.camera.registers[WRITER_EVENTS] = events;
        p.camera.at_events_end = [&p] { p.camera.calm.writer.receivers[3] = Foreign; };
        EXPECT_FALSE(single_pass_units_close(&p.units, p.open));
        EXPECT_TRUE(p.camera.receiver[PASS_RECEIVER_WRITER_END] && p.camera.value(WRITER_CLOCK));
        p.camera.at_events_end = {};
        p.camera.calm.writer.receivers[3] = 0;
        const U since = p.camera.now;
        EXPECT_TRUE(single_pass_units_close(&p.units, p.open));
        EXPECT_GE(p.camera.now - since, 1000u) << "the handler gets its time";
        EXPECT_FALSE(p.camera.any_open() || p.camera.value(WRITER_EVENTS));
        EXPECT_TRUE(p.camera.faults.empty());
    }
}

TEST(PassUnits, WhichEventsHoldAWriterUp)
{
    pass_look look{};
    pass_units units{};
    const auto is_new = [&](U events, U open) {
        look.registers.writer_events = events;
        return single_pass_units_has_new_event(&units, &look, open) != 0;
    };
    EXPECT_FALSE(is_new(0x80, PASS_OPEN_WRITER));
    EXPECT_TRUE(is_new(2, PASS_OPEN_WRITER));
    EXPECT_FALSE(is_new(2, PASS_OPEN_WRITER)) << "it had a whole tick";
    EXPECT_TRUE(is_new(0x42, PASS_OPEN_WRITER)) << "one more";
    EXPECT_FALSE(is_new(0x40, PASS_OPEN_WRITER));
    EXPECT_TRUE(is_new(2, PASS_OPEN_WRITER)) << "served, and then another one";
    EXPECT_FALSE(is_new(0x7F, PASS_OPEN_READER)) << "somebody else's writer";
    for (U bit = 0; bit < 8; bit++) {
        look.registers.writer_events = 1u << bit;
        EXPECT_EQ(single_pass_units_has_writer_event(&look, PASS_OPEN_HARDWARE) != 0, bit < 7) << bit;
        EXPECT_FALSE(single_pass_units_has_writer_event(&look, PASS_OPEN_READER)) << "somebody else's writer";
    }
}

// A close that is made once more takes no receiver out twice
TEST(PassUnits, ASecondCloseFindsNoReceiver)
{
    Parted p;
    EXPECT_TRUE(single_pass_units_close(&p.units, p.open));
    EXPECT_EQ(p.units.receivers & (1u << PASS_RECEIVER_READER_END), 0u);
    EXPECT_TRUE(single_pass_units_close(&p.units, p.open));
    EXPECT_FALSE(p.camera.any_open());
    EXPECT_TRUE(p.camera.faults.empty());
}

// Everything but the reader: it keeps its receivers, and what it still reads goes nowhere
TEST(PassUnits, AReaderThatIsLeftOpen)
{
    Parted p;
    p.units.started = 1;
    p.camera.reader_answer = Never;
    EXPECT_TRUE(stop(p.units, p.open));
    EXPECT_TRUE(single_pass_units_close(&p.units, p.open & ~U(PASS_OPEN_READER)));
    EXPECT_TRUE(p.camera.reader_open && p.camera.receiver[PASS_RECEIVER_READER_END] && p.camera.receiver[PASS_RECEIVER_READER_ANSWER]);
    EXPECT_FALSE(p.camera.receiver[PASS_RECEIVER_WRITER_END] || p.camera.receiver[PASS_RECEIVER_WRITER_ANSWER]);
    single_pass_door_look_read(&p.look);
    EXPECT_EQ(p.closed(p.look), U(PASS_OPEN_UNITS & ~PASS_OPEN_READER));
    EXPECT_TRUE(single_pass_units_may_close(&p.units, &p.look, PASS_OPEN_READER | PASS_OPEN_RECEIVERS));
    p.camera.event_deliver(PASS_RECEIVER_READER_ANSWER);
    EXPECT_TRUE(single_pass_units_close(&p.units, PASS_OPEN_READER | PASS_OPEN_RECEIVERS));
    EXPECT_FALSE(p.camera.any_open());
    EXPECT_TRUE(p.camera.faults.empty());
}
} // namespace
