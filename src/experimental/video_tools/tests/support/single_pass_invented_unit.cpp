// SPDX-License-Identifier: GPL-2.0-or-later
//
// The invented camera, see single_pass_invented_unit.h. The counting stands in single_pass_counting_model.h.
#include "support/single_pass_invented_unit.h"
#include "support/single_pass_counting_model.h"
#include "support/single_pass_registers.h"
extern "C" {
#include "single_pass_canon.h"
#include "single_pass.h"
}

namespace invented {
Camera *camera;

namespace {
U camera_ends;                            // of all cameras of this program together
enum { EmptyEnd = 100, WriterEventWaits, ReaderHalf, HandlerRuns };          // events beside enum pass_receiver
struct Unit {
    U clock, reset, trigger, control, source, block, source_value;
};
constexpr U BlockBytes = 0x400;
constexpr Unit Units[] = {
    {CUTTER_CLOCK, CUTTER_RESET, CUTTER_TRIGGER, CUTTER_CONTROL, CUTTER_SOURCE, 0xD2737C00, CUTTER_SOURCE_PORT},
    {SCALER_CLOCK, SCALER_RESET, SCALER_TRIGGER, SCALER_CONTROL, SCALER_SOURCE, 0xD2731800, SCALER_SOURCE_CUTTER},
    {COUNTER_CLOCK, COUNTER_RESET, COUNTER_TRIGGER, COUNTER_CONTROL, COUNTER_SOURCE, 0xD2736400, COUNTER_SOURCE_SCALER},
    {WRITER_CLOCK, WRITER_RESET, WRITER_TRIGGER, WRITER_CONTROL, WRITER_SOURCE, 0xD2738C00, WRITER_SOURCE_COUNTER}
};
// May be written while a source is set: they are no sizes
const std::set<U> NoSizes = {CUTTER_PULSE, CUTTER_HOLD, SCALER_PULSE, SCALER_HOLD, COUNTER_PULSE, COUNTER_HOLD,
    COUNTER_EMPTY, COUNTER_COUNT, WRITER_PULSE, WRITER_STOP};

bool runs(U control) { return (control & UNIT_CONTROL_BITS) == UNIT_CONTROL_RUNS; }
bool closed(U control) { return (control & UNIT_CONTROL_BITS) == UNIT_CONTROL_CLOSED; }
// The rule of the description, once more: only with our own user, and then one user for each unit of our list, which has neither 0 nor 5 nor 7
bool may_read(const pass_look &look)
{
    for (const size_t unit : {1, 2, 3, 4, 6, 8, 9})
        if (!look.users[unit] || look.users[unit] > 255)
            return false;
    return look.own_power != 0;
}
bool of_other_core(const pass_interrupt &i) { return i.cores && i.cores != 2; }
bool idle(U receiver) { return !receiver || receiver == READER_NOBODY; }

} // namespace

Camera::Camera()
{
    count[PASS_RECEIVER_COUNTER_EMPTY] = camera_ends;         // our driver remembers how often the counter was emptied, so the next camera goes on
    calm.live_view = {1, LIVE_VIEW_STANDBY, FirstFrame};
    calm.view = {25, 0, 360};
    calm.memory = {1, 1, 1, 1, 1, 1, 1, 1, 0x340022, 0, 0, 0, 0};
    calm.reader = {0, 0, 0, 0, 0, READER_PARTNER_VALUE, 1, {0, 0}, 0};
    calm.live_path = {0x0040F2C8, 2, 77, 1, 0, 2, 1, 1};
    calm.outputs = {0x10, 0, 0, LIVE_OUTPUT_PLACE_VALUE, 1, 0, 0, 0};
    calm.live_reader_receiver = READER_LIVE_END_FUNCTION;
    const U users[] = ENGINE_USERS_LIVE_VIEW;
    std::copy(std::begin(users), std::end(users), calm.users);
    for (const Unit &u : Units)
        registers[u.control] = UNIT_CONTROL_CLOSED;
    registers[PORT_UNIT_CONTROL] = UNIT_CONTROL_CLOSED;
    registers[LIVE_PORT_SELECTOR] = LIVE_PORT_SELECTOR_LIVE_VIEW;
    registers[COUNTER_EVENT_MASK] = 1;
    picture.assign(size_t(LIVE_PICTURE_WIDTH) * LIVE_PICTURE_LINES * LIVE_PICTURE_PIXEL_BYTES, 0);
    before = camera;
    camera = this;
}

Camera::~Camera()
{
    camera = before;
    if (camera)
        camera->count[PASS_RECEIVER_COUNTER_EMPTY] = camera_ends;
}

U Camera::value(U address) const
{
    const auto found = registers.find(address);
    return found == registers.end() ? 0 : found->second;
}

void Camera::fault_if(bool wrong, Fault f)
{
    if (wrong && !(taken && !taken_seen)) // between two looks nobody can know that Canon has taken a part
        faults.push_back(f);
}

uint8_t *Camera::memory(uint64_t address, U bytes)
{
    const U low = U(address), number = U(address >> 32);
    std::vector<uint8_t> *part = number == 1 ? &picture : number == 3 && area_ours ? &area : nullptr;
    const U first = number == 1 ? PictureLow + picture_moved : AreaLow;
    return part && low >= first && uint64_t(low - first) + bytes <= part->size() ? part->data() + (low - first) : nullptr;
}

// Of ours: a unit with another source than our own is Canon's
bool Camera::any_open() const
{
    const auto open = [&](const Unit &u) { return value(u.source) == u.source_value || (value(u.clock) && !value(u.source)); };
    return std::any_of(std::begin(Units), std::end(Units), open) || reader_runs || writer_runs || reader_open ||
           value(PORT_SELECTOR) == PORT_SELECTOR_READER || receiver[PASS_RECEIVER_WRITER_END] || receiver[PASS_RECEIVER_READER_END];
}

void Camera::call()
{
    const auto due = at_call.find(++calls);
    if (due != at_call.end())
        due->second();
}

void Camera::hardware_touch(bool writes)
{
    touches++;
    fault_if(at_core != 1, Fault::OnOtherCore);
    fault_if(!power, Fault::NoPower);
    fault_if(held && calm.power_off, Fault::AccessAfterPowerOff);
    fault_if(writes && taken && taken_seen, Fault::WriteAfterTaken);
    fault_if(writes && !locked, Fault::WithoutSemaphore);
}

void Camera::source_write(U address, U now_value)
{
    fault_if(now_value && value(address), Fault::SourceOverSource);
    clean[address] = false;
    if (address == PORT_SELECTOR)
        reader_clean = false;
}

// What one of the four units says to a write, whether it goes to this one or not
static void unit_write_check(Camera &c, const Unit &u, U address, U now_value)
{
    const bool inside = address >= u.block && address < u.block + BlockBytes;
    c.fault_if((inside || address == u.source || address == u.control) && !c.value(u.clock), Fault::NoClock);
    c.fault_if(inside && c.value(u.source) && !NoSizes.count(address), Fault::SizeAfterSource);
    c.fault_if(address == u.control && runs(now_value) && c.value(u.trigger), Fault::UnitListensToCanon);
    if (address == u.reset && now_value == UNIT_PULSE)
        c.clean[u.source] = true;
}

void Camera::events_forget(int what)
{
    events.erase(std::remove_if(events.begin(), events.end(), [what](const Event &e) { return e.what == what; }), events.end());
}

bool Camera::is_writer_left(U start) const
{
    const auto &w = calm.writer.receivers;
    return value(WRITER_CLOCK) && !value(WRITER_SOURCE) && value(WRITER_ADDRESS) == start &&
           !value(WRITER_EVENTS) && receiver[PASS_RECEIVER_WRITER_END] && receiver[PASS_RECEIVER_WRITER_ANSWER] &&
           std::none_of(std::begin(w), std::end(w), [](U r) { return r != 0; });
}

pass_question Camera::writer_question(U off, U &answer_us)
{
    constexpr U Answer = 1u << WRITER_EVENT_STOPPED, Patience = 15;
    const U asked_at = now;
    register_write(WRITER_STOP, 1);
    while (!(value(WRITER_EVENTS) & Answer) && now - off < Patience)
        time_pass(1);
    if (value(WRITER_EVENTS) & Answer) {
        answer_us = now - asked_at;
        return PASS_QUESTION_ANSWERED;
    }
    writer_deaf = proof_owed = true;
    proven = 0;
    register_write(WRITER_RESET, 0);
    register_write(WRITER_STOP, 0);
    register_write(WRITER_RESET, UNIT_PULSE);
    return PASS_QUESTION_TAKEN_BACK;
}

static U writer_bit(int what) { return 1u << (what == PASS_RECEIVER_WRITER_END ? WRITER_EVENT_END : WRITER_EVENT_STOPPED); }

void Camera::waiting_serve()
{
    const std::vector<int> served = std::move(waiting);
    waiting.clear();
    for (int what : served) {
        const U bit = writer_bit(what);
        if (!(value(WRITER_EVENTS) & bit))
            continue;
        registers[WRITER_EVENTS] &= ~bit;
        event_deliver(what);
    }
}

bool Camera::has_copy_rights() const
{
    const auto &m = calm.memory;
    return !calm.power_off && m.configuration == 1 && m.configuration_second == 1 && m.list_loaded == 1 && m.right_reader == 1 && m.right_live_reader == 1 &&
           m.right_writer == 1 && m.right_copy_own == 1 && m.right_copy_picture == 1;
}

void Camera::interrupts_restore()
{
    interrupts_off = false;
    if (!handler_late)
        waiting_serve();
    else if (!waiting.empty() && handler_late != Never)
        events.push_back({now + handler_late, HandlerRuns});
}

U Camera::writer_events_end(U start, U wanted)
{
    hardware_touch(false);
    if (at_events_end)
        at_events_end();
    const auto &w = calm.writer.receivers;
    const U source = value(WRITER_SOURCE);
    const bool clock = value(WRITER_CLOCK) != 0;
    if (std::any_of(std::begin(w), std::end(w), [](U r) { return r != 0; }) ||
        (clock && (value(WRITER_ADDRESS) != start || (source && source != WRITER_SOURCE_COUNTER))))
        return 0;
    const U ended = wanted | (value(WRITER_EVENTS) & WRITER_EVENT_BITS);
    if (ended)
        hardware_touch(true);
    fault_if(ended >> WRITER_EVENT_END & 1 && writer_runs && !writer_deaf, Fault::ClosedWhileRunning);
    receiver[PASS_RECEIVER_WRITER_END] = receiver[PASS_RECEIVER_WRITER_END] && !(ended >> WRITER_EVENT_END & 1);
    receiver[PASS_RECEIVER_WRITER_ANSWER] = receiver[PASS_RECEIVER_WRITER_ANSWER] && !(ended >> WRITER_EVENT_STOPPED & 1);
    for (U which : {WRITER_EVENT_END, WRITER_EVENT_STOPPED})
        if (ended >> which & 1)
            seen.writer.receivers[which] = 0;     // the piece itself has seen that only ours was there, and emptied the place
    registers[WRITER_EVENTS] &= ~ended;
    if (clock && value(WRITER_STOP)) {
        register_write(WRITER_RESET, 0);
        register_write(WRITER_STOP, 0);
        register_write(WRITER_RESET, UNIT_PULSE);
    }
    return ended;
}

void Camera::writer_go_on()
{
    if (!writer_deaf || !writer_runs)
        return;
    fault_if(!area_ours, Fault::WroteOutsideArea);
    std::memcpy(&area[value(WRITER_ADDRESS) - AreaLow + now % (PASS_MAP_BYTES / 4) * 4], &now, 4);
}

void Camera::proof_note(uint64_t source, const uint8_t *piece, U bytes)
{
    const bool next = U(source) == value(WRITER_ADDRESS) + proven, ones = std::all_of(piece, piece + bytes, [](uint8_t b) { return b == 0xFF; });
    if (!next || !ones || value(WRITER_CLOCK))
        proven = 0;
    if (ones && !value(WRITER_CLOCK) && U(source) == value(WRITER_ADDRESS) + proven)
        proven += bytes;
}

void Camera::area_return_check()
{
    const bool writer_open = writer_runs || value(WRITER_SOURCE) == WRITER_SOURCE_COUNTER || (value(WRITER_CLOCK) && !value(WRITER_SOURCE));
    const bool waited = calm.memory.waiting != 0, reader_moves = reader_runs && value(PORT_SELECTOR) == PORT_SELECTOR_READER;
    fault_if(writer_open || reader_moves, Fault::AreaReturnedWhileOpen);
    fault_if(locked, Fault::SemaphoreHeld);
    fault_if(!area_ours, Fault::SecondAreaReturn);
    fault_if(proof_owed && !waited && proven < PASS_MAP_BYTES, Fault::AreaWithoutProof);
    proof_owed = false;
}

void Camera::register_write(U address, U now_value)
{
    const U before = value(address);
    written.insert(address);
    hardware_touch(true);
    if (address == PORT_SELECTOR)
        source_write(address, now_value);
    fault_if(address == WRITER_CLOCK && !now_value && value(WRITER_STOP), Fault::RequestLeftOpen);
    fault_if(address == PORT_SIZE && value(PORT_SELECTOR), Fault::SizeAfterSource);
    for (const Unit &u : Units) {
        if (address == u.source)
            source_write(address, now_value);
        unit_write_check(*this, u, address, now_value);
    }
    if (address == WRITER_CLOCK && !now_value && writer_deaf) {          // now it stands for certain, and says nothing any more
        writer_runs = writer_deaf = false;
        events_forget(PASS_RECEIVER_WRITER_END);
        events_forget(PASS_RECEIVER_WRITER_ANSWER);
    }
    fault_if(writer_runs && !writer_deaf && (address == WRITER_RESET || address == WRITER_CLOCK), Fault::ClosedWhileRunning);
    registers[address] = now_value;
    if (address == PORT_RESET && !now_value && before == UNIT_PULSE)
        clean[PORT_SELECTOR] = true;
    if (address == COUNTER_EMPTY && now_value) {
        emptied = false;
        if (empty_end != Never)
            event_add(empty_end, EmptyEnd);
    }
    if (address == WRITER_STOP && now_value && writer_answer != Never)
        event_add(writer_answer, PASS_RECEIVER_WRITER_ANSWER);
}

void Camera::event_add(U after, int what)
{
    for (U i = 0; i < 1 + U(events_twice); i++)
        events.push_back({now + after, what});
}

// Canon's own receiver; at the reader's stop its function that does nothing stands there when ours is out
static bool has_canons_receiver(const pass_look &calm, int what)
{
    if (what == PASS_RECEIVER_WRITER_END)
        return calm.writer.receivers[1] != 0;
    if (what == PASS_RECEIVER_READER_END)
        return !idle(calm.reader.end_receiver);
    return what == PASS_RECEIVER_COUNTER_EMPTY ? calm.counter.receiver != 0 : what == PASS_RECEIVER_READER_ANSWER;
}

// The receiver of the reader's stop is good for one answer, then Canon's handler puts its idle function there
static void reader_answer_finish(Camera &c)
{
    c.receiver[PASS_RECEIVER_READER_ANSWER] = false;
    c.calm.reader.stop_receiver = READER_NOBODY;
    c.calm.reader.stop_argument = 0;
    c.stopping = false;
}

// The reader's own word of the place up to which it has read, and bit 0 of its status word. The place stands at the end only when nothing is left; the interrupt of the end may come later
void Camera::reader_read(U lines)
{
    registers[READER_PICTURE_END] = words.reader.address + words.reader.line_bytes * lines + reader_end_moved;
    reader_finished = lines == words.reader.last_line + 1;
    if (reader_finished)
        registers[READER_STATUS] |= 1;            // the end waits for Canon's handler
}

// What happens inside the units first. @param what becomes the receiver that is to be called. @return false: nobody hears of it, not now
static bool event_leaves_unit(Camera &c, int &what)
{
    if (what == ReaderHalf) {
        c.reader_read((c.words.reader.last_line + 1) / 2);
        return false;
    }
    if (what == HandlerRuns) {
        c.waiting_serve();
        return false;
    }
    if (what == EmptyEnd) {
        c.emptied = true;
        what = PASS_RECEIVER_COUNTER_EMPTY;
        return !c.value(COUNTER_EVENT_MASK);
    }
    if (what == PASS_RECEIVER_WRITER_END && c.writer_event_waits) {
        c.registers[WRITER_EVENTS] |= 2;
        c.writer_runs = false;
        c.map_put_down();
        if (c.writer_event_waits != Never)
            c.events.push_back({c.now + c.writer_event_waits, WriterEventWaits});
        return false;
    }
    if (what == WriterEventWaits) {
        const bool waits = (c.registers[WRITER_EVENTS] & 2) != 0;     // else it was acknowledged meanwhile: the handler finds nothing to do
        c.registers[WRITER_EVENTS] &= ~2u;
        what = PASS_RECEIVER_WRITER_END;
        return waits;
    }
    return true;
}

void Camera::map_put_down()
{
    std::copy(map_coming.begin(), map_coming.end(), area.begin() + long(map_from));
    map_coming.clear();                   // only once
}

// An end or an answer has come: it goes to its receiver, and without one it would stop the camera
void Camera::event_deliver(int what)
{
    if (!event_leaves_unit(*this, what))
        return;
    if (what == PASS_RECEIVER_WRITER_END)
        map_put_down();
    if (what == PASS_RECEIVER_WRITER_ANSWER)
        events_forget(PASS_RECEIVER_WRITER_END), registers[WRITER_STOP] = 0;                // the handler takes the request back
    if (what == PASS_RECEIVER_READER_ANSWER)
        events_forget(PASS_RECEIVER_READER_END), events_forget(ReaderHalf);
    if (what == PASS_RECEIVER_READER_END && reader_runs)
        reader_read(words.reader.last_line + 1);
    if (what == PASS_RECEIVER_READER_END)
        registers[READER_STATUS] &= ~1u;          // the handler takes it out, whoever's receiver it calls
    writer_runs = writer_runs && what != PASS_RECEIVER_WRITER_END && what != PASS_RECEIVER_WRITER_ANSWER;
    reader_runs = reader_runs && what != PASS_RECEIVER_READER_END && what != PASS_RECEIVER_READER_ANSWER;
    reader_finished = reader_finished || what == PASS_RECEIVER_READER_END;
    fault_if(!receiver[size_t(what)] && !has_canons_receiver(calm, what), Fault::EndWithoutReceiver);
    count[size_t(what)] += receiver[size_t(what)];
    wake = wake || what == PASS_RECEIVER_WRITER_END || what == PASS_RECEIVER_READER_END;
    if (what == PASS_RECEIVER_READER_ANSWER)
        reader_answer_finish(*this);
    if (what == PASS_RECEIVER_COUNTER_EMPTY)
        camera_ends = count[PASS_RECEIVER_COUNTER_EMPTY];
}

// What is due now. With the interrupts off an event of the writer only stands in its register, and is served later
void Camera::events_due_serve()
{
    for (;;) {
        const auto due = std::find_if(events.begin(), events.end(), [&](const Event &e) { return e.at == now; });
        if (due == events.end())
            return;
        const int what = due->what;
        events.erase(due);
        if (interrupts_off && (what == PASS_RECEIVER_WRITER_END || what == PASS_RECEIVER_WRITER_ANSWER)) {
            registers[WRITER_EVENTS] |= writer_bit(what);
            writer_runs = false;                                  // it is done, whenever the handler comes
            if (what == PASS_RECEIVER_WRITER_ANSWER)
                events_forget(PASS_RECEIVER_WRITER_END);
            if (std::find(waiting.begin(), waiting.end(), what) == waiting.end())
                waiting.push_back(what);
        } else {
            event_deliver(what);
        }
    }
}

void Camera::time_pass(U us)
{
    if (events.empty() && !question_out) {
        now += us;
        writer_go_on();
        return;
    }
    for (; us; us--) {
        now++;
        writer_go_on();
        events_due_serve();
        if (question_out && grant_after != Never && now - question_at >= grant_after) {
            question_out = false;
            area_ours = true;
            grants.push_back({window(3, AreaLow), AreaBytes, AreaHandle, question});
            if (grant_twice)
                grants.push_back(grants.back());
        }
    }
}

bool Camera::is_order_strange() const
{
    const auto other = [&](const Unit &u) { return value(u.source) != u.source_value; };
    const auto &w = calm.writer.receivers;
    return std::any_of(std::begin(Units), std::end(Units), other) || std::any_of(std::begin(w), std::end(w), [](U r) { return r != 0; }) ||
           !idle(calm.reader.end_receiver) || !receiver[PASS_RECEIVER_COUNTER_EMPTY] || of_other_core(calm.reader.interrupt) ||
           of_other_core(calm.writer.interrupt) || of_other_core(calm.counter.interrupt) || calm.reader.partner != READER_PARTNER_VALUE ||
           calm.reader.partner_channels != 1;
}

// Judged by the newest look: what has come since then nobody can know
void Camera::receiver_enter_check(pass_receiver which)
{
    const auto &w = seen.writer;
    const bool other = which == PASS_RECEIVER_READER_END ? !idle(seen.reader.end_receiver) || of_other_core(seen.reader.interrupt) :
        which == PASS_RECEIVER_COUNTER_EMPTY ? of_other_core(seen.counter.interrupt) || seen.counter.canon_waits ||
            (seen.counter.receiver && seen.counter.receiver != COUNTER_RECEIVER_CANONS) :
        w.receivers[which == PASS_RECEIVER_WRITER_END ? 1 : 6] || of_other_core(w.interrupt);
    fault_if(other, Fault::ReceiverOverOthers);
}

void Camera::start()
{
    bool linked = reader_open && value(PORT_SELECTOR) == PORT_SELECTOR_READER && value(PORT_ON) == 1 &&
                  runs(value(PORT_UNIT_CONTROL)) && value(COUNTER_COUNT) == 1;
    bool all_clean = reader_clean && clean[PORT_SELECTOR];
    for (const Unit &u : Units) {
        linked = linked && value(u.source) && runs(value(u.control));
        all_clean = all_clean && clean[u.source];
    }
    fault_if(!emptied, Fault::StartBeforeEmptied);
    fault_if(!receiver[PASS_RECEIVER_WRITER_END] || !receiver[PASS_RECEIVER_READER_END], Fault::StartWithoutReceiver);
    fault_if(!linked, Fault::StartWithoutLinks);
    fault_if(is_order_strange(), Fault::StartWithOthers);
    fault_if(!all_clean, Fault::StartWithOldPixels);
    if (!linked)
        return;
    reader_runs = writer_runs = reader_used = true;
    reader_finished = writer_deaf = proof_owed = false;
    if (at_start)
        at_start();
    emptied = false;                      // one emptying is good for one count
    const counting::Wiring wiring{[this](U address) { return value(address); }, [this](uint64_t address, U bytes) { return memory(address, bytes); },
        words.reader.address, words.reader.line_bytes, words.reader.colours == READER_COLOURS_SIGNED};
    const size_t map_at = std::min(size_t(value(WRITER_ADDRESS) - AreaLow), area.size());
    map_from = map_at - std::min(map_at, size_t(PASS_MAP_BYTES));
    const auto from = area.begin() + long(map_from), to = area.begin() + long(std::min(map_at + 2 * size_t(PASS_MAP_BYTES), area.size()));
    const std::vector<uint8_t> old(from, to);
    fault_if(!counting::picture_count(wiring), Fault::WroteOutsideArea);
    map_coming.assign(from, to);
    std::copy(old.begin(), old.end(), from);
    if (reader_end != Never) {
        event_add(reader_end / 2, ReaderHalf);
        event_add(reader_end, PASS_RECEIVER_READER_END);
    }
    if (writer_end != Never)
        event_add(writer_end, PASS_RECEIVER_WRITER_END);
}

// What a look shows of our receivers, each in Canon's own word for it
static void receivers_show(const Camera &c, pass_look &look)
{
    for (U which = 0; which < PASS_RECEIVERS; which++) {
        look.own.receivers |= U(c.receiver[which]) << which;
        look.own.ends += c.count[which];
    }
    if (c.receiver[PASS_RECEIVER_COUNTER_EMPTY])
        look.counter = {{COUNTER_HANDLER, c.calm.counter.interrupt.cores ? c.calm.counter.interrupt.cores : 2}, OwnReceiver, OwnArgument, 0};
    if (c.receiver[PASS_RECEIVER_WRITER_END])
        look.writer.receivers[1] = OwnReceiver;
    if (c.receiver[PASS_RECEIVER_WRITER_ANSWER])
        look.writer.receivers[6] = OwnReceiver;
    if (c.receiver[PASS_RECEIVER_READER_END]) {
        look.reader.end_receiver = OwnReceiver;
        look.reader.interrupt = {0xE07F3001, c.calm.reader.interrupt.cores ? c.calm.reader.interrupt.cores : 2};      // some function of Canon's
    }
    if (c.receiver[PASS_RECEIVER_READER_ANSWER]) {
        look.reader.stop_receiver = OwnReceiver;
        look.reader.stop_argument = PASS_RECEIVER_READER_ANSWER;
    }
}

// What stays in Canon's words of reader and writer once the reader was used
static void trace_show(const Camera &c, pass_look &look)
{
    if (!c.reader_used)
        return;
    if (!c.calm.reader.end_receiver)
        look.reader.end_receiver = look.reader.stop_receiver = READER_NOBODY;
    look.reader.interrupt_argument = READER_CHANNEL;
    look.writer.interrupt = {WRITER_HANDLER, c.calm.writer.interrupt.cores ? c.calm.writer.interrupt.cores : 2};
}

static void registers_show(const Camera &c, pass_look &look)
{
    const auto &w = c.words.reader;
    const auto value = [&](U address) { return c.value(address); };
    const auto with_clock = [&](U clock, U address) { return value(clock) ? value(address) : 0; };
    const auto left = [&](U clock, U source, U address) { return value(source) ? 0 : with_clock(clock, address); };
    look.registers = {1, value(READER_STATUS), c.reader_runs ? 7 : value(READER_ENABLE),
        value(READER_PICTURE_END), c.reader_used && w.colours ? U(READER_SIGN_OFFSET) : 0,
        value(PORT_SELECTOR), value(PORT_SELECTOR_BESIDE), value(PORT_UNIT_CONTROL), value(PORT_TRIGGER),
        value(LIVE_PORT_SELECTOR), value(WRITER_CLOCK), value(WRITER_CONTROL), value(WRITER_SOURCE), value(WRITER_EVENTS),
        value(CUTTER_SOURCE), value(SCALER_SOURCE), value(COUNTER_SOURCE), value(COUNTER_INPUT_MODE), value(CUTTER_CLOCK),
        value(SCALER_CLOCK), value(COUNTER_CLOCK), with_clock(WRITER_CLOCK, WRITER_ADDRESS),
        with_clock(SCALER_CLOCK, SCALER_LAST_COLUMN), left(CUTTER_CLOCK, CUTTER_SOURCE, CUTTER_CONTROL),
        left(SCALER_CLOCK, SCALER_SOURCE, SCALER_CONTROL), left(COUNTER_CLOCK, COUNTER_SOURCE, COUNTER_CONTROL),
        left(CUTTER_CLOCK, CUTTER_SOURCE, CUTTER_SIZE), left(COUNTER_CLOCK, COUNTER_SOURCE, COUNTER_TO_RGB + 8)};
}

// Everything that a look reads, at this moment
pass_look Camera::look_make(bool registers_too)
{
    static const uint8_t own_users[] = ENGINE_USERS_OWN;
    pass_look look = calm;
    look.own_power = power;
    look.live_view.pictures += (now + 0x1000) / 20000;
    taken = taken && (!visible || visible());
    taken_seen = taken;
    for (size_t i = 0; i < ENGINE_UNITS; i++)
        look.users[i] += power * own_users[i];
    trace_show(*this, look);
    receivers_show(*this, look);
    look.reader.hold |= stopping;
    look.memory.waiting += question_out;  // Canon keeps our question in its list until it is answered
    if (registers_too && may_read(look)) {
        fault_if(held && calm.power_off, Fault::AccessAfterPowerOff);
        registers_show(*this, look);
    }
    seen = look;
    return look;
}

U Camera::register_read(U address)
{
    hardware_touch(false);
    for (const Unit &u : Units)
        fault_if(address >= u.block && address < u.block + BlockBytes && !value(u.clock), Fault::NoClock);
    return value(address);
}

void Camera::rest_check()
{
    pass_colours colours{};
    single_pass_plan_canon_colours_fill(&colours);
    std::map<U, U> want = {{WRITER_NEXT_BLOCK, 0}, {WRITER_NEXT_BLOCK_ACROSS, 0}, {WRITER_NEXT_BLOCK_ROW, 0},
        {COUNTER_LIMITS_IN, colours.limits_in}, {COUNTER_FIRST_LEVEL, colours.first_level}, {COUNTER_LIMITS_OUT, colours.limits_out},
        {COUNTER_WINDOW, colours.window}};
    if (value(COUNTER_TYPE) != COUNTER_TYPE_VECTORSCOPE)
        want.erase(WRITER_NEXT_BLOCK), want.erase(WRITER_NEXT_BLOCK_ACROSS);
    plan_registers::matrix_put(want, COUNTER_TO_RGB, *colours.to_rgb);
    plan_registers::matrix_put(want, COUNTER_TO_LEVELS, *colours.to_levels);
    bool same = !any_open() && !power && !area_ours && closed(value(PORT_UNIT_CONTROL));
    for (const Unit &u : Units)
        same = same && closed(value(u.control));
    for (const auto &[address, wanted] : want)
        same = same && (!reader_used || canon_closed || value(address) == wanted);
    canon_closed = false;
    fault_if(!same, Fault::RegisterLeftDifferent);
    fault_if(locked, Fault::SemaphoreHeld);
}
} // namespace invented

// --- The door ---
using invented::camera;
using invented::Fault;
using invented::U;

uint32_t single_pass_door_register_read(uint32_t address)
{
    camera->call();
    return camera->register_read(address);
}
void single_pass_door_register_write(uint32_t address, uint32_t value)
{
    camera->call();
    for (U opening : {CUTTER_CLOCK, SCALER_CLOCK, COUNTER_CLOCK, WRITER_CLOCK, CUTTER_SOURCE, SCALER_SOURCE, COUNTER_SOURCE, WRITER_SOURCE, PORT_SELECTOR})
        camera->fault_if(address == opening && value && !camera->quiet, Fault::OpenedWithInterruptsOn);
    camera->register_write(address, value);
}

uint32_t single_pass_door_claim_begin(void)
{
    camera->call();                       // Canon can come until here
    camera->quiet_since = camera->now;
    return std::exchange(camera->quiet, true);
}
void single_pass_door_claim_end(uint32_t before)
{
    const U took = camera->now - camera->quiet_since;
    camera->longest[PASS_PIECE_CLAIM] = std::max(camera->longest[PASS_PIECE_CLAIM], took);
    camera->fault_if(took > 20, Fault::InterruptsOffTooLong);
    camera->quiet = before;
}

void single_pass_door_look_read(pass_look *look)
{
    camera->call();
    camera->fault_if(!camera->power, Fault::NoPower);
    camera->fault_if(camera->at_core != 1, Fault::OnOtherCore);
    *look = camera->look_make();
}
void single_pass_door_memory_look_read(pass_look *look)
{
    camera->call();
    *look = camera->look_make(false);
}
int single_pass_door_is_power_off(void)
{
    camera->call();
    return camera->calm.power_off != 0;
}
void single_pass_door_known_read(pass_known *known)
{
    camera->checks = true;
    known->core = 1;
    known->counter_receiver = invented::OwnReceiver;
    known->counter_argument = invented::OwnArgument;
}

// Without a whole picture its place and its frame are told all the same, as the reader of Canon's record does
int single_pass_door_picture_find(pass_picture *picture)
{
    camera->call();
    *picture = {};
    if (camera->picture.empty())
        return 0;
    const U lines = U(camera->picture.size() / (LIVE_PICTURE_WIDTH * LIVE_PICTURE_PIXEL_BYTES));
    *picture = {invented::window(camera->picture_window, invented::PictureLow + camera->picture_moved), camera->picture_frame, lines};
    return camera->picture_whole;
}

int single_pass_door_is_own_receiver(uint32_t receiver) { return receiver == invented::OwnReceiver; }
int single_pass_door_area_ask(uint32_t question)
{
    camera->call();
    camera->touches++;
    camera->fault_if(camera->checks && single_pass_may_replace_receiver(invented::OwnReceiver), Fault::OpenedAtRest);
    camera->fault_if(camera->question_out || camera->area_ours, Fault::SecondQuestion);
    if (camera->area_refused)
        return 0;
    camera->question = question;
    camera->question_at = camera->now;
    camera->question_out = true;
    return 1;
}
int single_pass_door_area_grant_receive(pass_grant *grant)
{
    camera->call();
    if (camera->grants.empty())
        return 0;
    *grant = camera->grants.front();
    camera->grants.erase(camera->grants.begin());
    return 1;
}
void single_pass_door_area_return(const pass_grant *)
{
    camera->call();
    camera->area_return_check();
    camera->area_ours = false;
}

// All copies: both places have to exist
static pass_fetched copy(uint8_t *to, const uint8_t *from, U bytes)
{
    camera->call();
    if (!camera->has_copy_rights())
        return {PASS_FETCH_RIGHT, 0};     // the door asks before each order, an engine without them stops the camera
    camera->copies++;
    camera->fault_if(!to || !from, Fault::WroteOutsideArea);
    if (camera->copy_refused || !to || !from)
        return {PASS_FETCH_COPY, -1};
    std::copy(from, from + bytes, to);
    camera->time_pass(bytes / 2000);
    return {PASS_FETCH_GOOD, 0};
}
pass_fetched single_pass_door_memory_copy(uint64_t target, uint64_t source, uint32_t bytes)
{
    camera->fault_if(target % 32 || source % 16 || bytes % 32, Fault::NoSuchCopy);
    const pass_fetched copied = copy(camera->memory(target, bytes), camera->memory(source, bytes), bytes);
    if (camera->at_copy && source >> 32 != target >> 32)
        camera->at_copy();
    return copied;
}
pass_fetched single_pass_door_memory_write(uint64_t target, const void *buffer, uint32_t bytes)
{
    return copy(camera->memory(target, bytes), static_cast<const uint8_t *>(buffer), bytes);
}
pass_fetched single_pass_door_memory_read(void *buffer, uint64_t source, uint32_t bytes)
{
    using invented::Read;
    camera->reads++;
    const Read how = camera->read_how ? camera->read_how(camera->reads) : Read::Good;
    if (how == Read::Refused) {
        camera->call();
        return {PASS_FETCH_COPY, -5};
    }
    const auto *old = static_cast<const uint8_t *>(buffer);
    const std::vector<uint8_t> before(old, old + bytes);
    const pass_fetched copied = copy(static_cast<uint8_t *>(buffer), camera->memory(source, bytes), bytes);
    camera->proof_note(source, static_cast<const uint8_t *>(buffer), bytes);
    if (how != Read::Good)
        std::copy(before.begin() + (how == Read::Missed ? 0 : bytes - 32), before.end(), static_cast<uint8_t *>(buffer) + (how == Read::Missed ? 0 : bytes - 32));
    return copied;
}

int single_pass_door_configuration_lock(void)
{
    camera->call();
    camera->touches++;
    camera->fault_if(camera->at_core != 1, Fault::OnOtherCore);
    camera->fault_if(camera->locked, Fault::SemaphoreHeld);
    camera->locked = !camera->lock_refused;
    camera->has_locked = true;
    return camera->locked;
}
int single_pass_door_configuration_unlock(void)
{
    camera->call();
    camera->fault_if(!camera->locked, Fault::SecondReturn);
    camera->fault_if(!camera->taken && camera->value(WRITER_STOP) != 0, Fault::RequestLeftOpen);     // Canon may open the writer from now on
    camera->locked = false;
    if (camera->at_unlock)
        camera->at_unlock();
    return !camera->unlock_fails;
}
int single_pass_door_power_user_set(int add)
{
    camera->call();
    camera->touches++;
    camera->fault_if(camera->at_core != 1, Fault::OnOtherCore);
    camera->fault_if(camera->power == (add != 0), Fault::PowerUserTwice);
    camera->fault_if(camera->quiet || camera->interrupts_off, Fault::PowerUserWithInterruptsOff);
    const pass_look &seen = camera->seen;
    camera->fault_if(add && (!seen.live_view.movie || (seen.live_view.state != LIVE_VIEW_STANDBY && seen.live_view.state != LIVE_VIEW_CLIP) || seen.power_off),
                     Fault::PowerUserWithoutLiveView);
    if (add && camera->power_refused)
        return 0;
    if (add)
        camera->power_users++;
    if (!add && camera->has_locked) {     // a check takes no semaphore, and what is open then is not ours
        const auto clock = [](U address) { return camera->value(address) != 0; };
        camera->fault_if(!camera->taken && (clock(CUTTER_CLOCK) || clock(SCALER_CLOCK) || clock(COUNTER_CLOCK) || clock(WRITER_CLOCK)), Fault::PowerOutTooEarly);
        camera->fault_if(camera->locked, Fault::SemaphoreHeld);
        camera->registers[COUNTER_EVENT_MASK] = 1;         // a unit without power may lose its mask
    }
    camera->power = add;
    camera->has_locked = false;
    return 1;
}

void single_pass_door_reader_open(const pass_words *words)
{
    camera->call();
    camera->hardware_touch(true);
    camera->fault_if(words->reader.colours > 1, Fault::UnknownColours);
    camera->words = *words;
    camera->reader_open = true;
    camera->reader_clean = false;
    camera->registers[READER_PICTURE_END] = 0;    // Canon's preparing of the channel does that
}
void single_pass_door_reader_reset(void)
{
    camera->call();
    camera->hardware_touch(true);
    camera->reader_clean = true;
}
pass_start single_pass_door_start_if_still_good(const pass_look *wanted, int (*is_stop_wanted)())
{
    camera->call();
    for (const auto &happens : {camera->at_first_look, camera->at_second_look}) {
        if (happens)
            happens();
        pass_look now = camera->look_make();
        now.live_view.pictures = wanted->live_view.pictures;  // the only word that goes on
        if (camera->start_refused || std::memcmp(&now, wanted, sizeof now) != 0)
            return PASS_START_MOVED;
    }
    if (is_stop_wanted())
        return PASS_START_STOP_WANTED;
    camera->hardware_touch(true);
    camera->start();
    return PASS_START_DONE;
}
uint32_t single_pass_door_longest_read(pass_piece which) { return camera->longest[which]; }
void single_pass_door_reader_end_finish(void)
{
    camera->call();
    camera->own_finishes++;
    camera->hardware_touch(true);
    camera->fault_if(camera->reader_runs, Fault::ClosedWhileRunning);
}
int single_pass_door_reader_stop(void)
{
    camera->call();
    if (camera->calm.reader.partner != READER_PARTNER_VALUE)
        return 0;
    camera->hardware_touch(true);
    camera->receiver[PASS_RECEIVER_READER_ANSWER] = true;
    camera->stopping = true;
    camera->fault_if(camera->reader_finished, Fault::StoppedAfterItsEnd);
    if (camera->reader_answer != invented::Never && !camera->reader_finished)
        camera->event_add(camera->reader_answer, PASS_RECEIVER_READER_ANSWER);
    return 1;
}
void single_pass_door_reader_close(void)
{
    camera->call();
    camera->hardware_touch(true);
    camera->fault_if(camera->reader_runs, Fault::ClosedWhileRunning);
    camera->reader_open = false;
}

void single_pass_door_receiver_enter(pass_receiver which)
{
    camera->call();
    camera->hardware_touch(true);
    camera->receiver_enter_check(which);
    camera->receiver[which] = true;
    if (camera->at_receiver_enter)
        camera->at_receiver_enter(which);
    if (which == PASS_RECEIVER_WRITER_END)
        camera->calm.writer.receivers[1] = 0;
    if (which == PASS_RECEIVER_READER_END)
        camera->calm.reader.end_receiver = 0;
}
pass_question single_pass_door_writer_ask(uint32_t start, uint32_t *answer_us)
{
    camera->call();
    camera->hardware_touch(true);
    if (camera->at_writer_ask)
        camera->at_writer_ask();
    camera->interrupts_off = true;
    const U off = camera->now;
    const pass_question question = camera->is_writer_left(start) ? camera->writer_question(off, *answer_us) : PASS_QUESTION_NOT_ASKED;
    camera->time_pass(camera->piece_slow);
    camera->longest[PASS_PIECE_WRITER_ASK] = std::max(camera->longest[PASS_PIECE_WRITER_ASK], camera->now - off);
    camera->fault_if(camera->now - off > 20, Fault::InterruptsOffTooLong);
    camera->interrupts_restore();
    if (camera->at_writer_asked)
        camera->at_writer_asked(question);
    return question;
}
uint32_t single_pass_door_writer_events_end(uint32_t start, uint32_t events)
{
    camera->call();
    return camera->writer_events_end(start, events);
}
int single_pass_door_is_request_over(void)
{
    camera->call();
    camera->hardware_touch(false);
    return camera->value(WRITER_CLOCK) && !camera->value(WRITER_STOP);
}
int single_pass_door_writer_receivers_remove(void)
{
    camera->call();
    camera->hardware_touch(true);
    if (camera->value(WRITER_EVENTS) & WRITER_EVENT_BITS)
        return 0;
    camera->fault_if(camera->writer_runs && !camera->writer_deaf, Fault::ClosedWhileRunning);
    camera->fault_if(camera->value(WRITER_STOP) != 0, Fault::RequestLeftOpen);
    if (camera->at_last_moment)
        camera->at_last_moment();
    camera->registers[WRITER_EVENTS] = 0;                // acknowledged, whatever has come since the look
    camera->receiver[PASS_RECEIVER_WRITER_END] = camera->receiver[PASS_RECEIVER_WRITER_ANSWER] = false;
    camera->calm.writer.receivers[1] = 0;
    return 1;
}
int single_pass_door_reader_receiver_remove(void)
{
    camera->call();
    camera->hardware_touch(true);
    camera->fault_if(camera->reader_runs, Fault::ClosedWhileRunning);
    if (camera->calm.reader.interrupt.cores == 1)
        return 0;                         // it belongs to the other core alone
    camera->receiver[PASS_RECEIVER_READER_END] = false;
    camera->calm.reader.end_receiver = 0;
    return 1;
}
int single_pass_door_counter_receiver_enter(int first)
{
    camera->call();
    bool &in = camera->receiver[PASS_RECEIVER_COUNTER_EMPTY];
    if (!first)
        return in;
    camera->hardware_touch(true);
    camera->fault_if(in, Fault::CounterReceiverTwice);
    if (!in)
        camera->receiver_enter_check(PASS_RECEIVER_COUNTER_EMPTY);
    camera->registers[COUNTER_EVENT_MASK] = 0;
    in = true;
    return 1;
}
uint32_t single_pass_door_core_find(void) { return camera->at_core; }
int single_pass_door_is_known(void) { return camera->known; } // no use of the camera, so it is not counted as one
void single_pass_door_core_go(uint32_t core) { camera->at_core = core ? camera->core : 0; }
uint32_t single_pass_door_receiver_count(pass_receiver which) { return camera->count[which]; }

int single_pass_door_wake_make(void)
{
    camera->call();
    return !camera->wake_refused;
}
void single_pass_door_receiver_wait(void)
{
    camera->call();
    for (U us = 0; us < 10000 && !camera->wake; us++)         // one tick at most
        camera->time_pass(1);
    camera->wake = false;
}
void single_pass_door_sleep(uint32_t ms)
{
    camera->call();
    camera->time_pass(ms * 1000);
}
uint32_t single_pass_door_time_read(void)
{
    camera->time_pass(1);
    if (camera->at_time_read) {
        const auto work = camera->at_time_read;     // it may take itself out
        work();
    }
    return camera->now;
}
