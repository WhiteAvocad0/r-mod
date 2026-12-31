// SPDX-License-Identifier: GPL-2.0-or-later
//
// See single_pass_live_camera.h.
#include "support/single_pass_live_camera.h"
#include "support/single_pass_counting_model.h"
extern "C" {
#include "single_pass_door.h"
#include "support/single_pass_door_host.h"
#include "support/single_pass_memory.h"
}

namespace live {
namespace {
Camera *camera;                           // the one behind the services
constexpr U AreaLow = 0x3106D4A0, AreaBytes = 0x23C760, Handle = 0x4D1B2C;       // the memory that Canon grants, in window 3
constexpr U Wake = 0xA7003A, Semaphore = 0x340022;
constexpr U Context = 0x002485BC, Movie = 0x0021A3F4, Conductor = 0x00226D1C, Entry = 0x0040F2C8, Waiting = 0x0023C0A8;   // where pointers of Canon's lead
constexpr U Idle = 0xE07F3055, Clock = 0xC021000C, Registers = 0xD0000000;
constexpr U Users = 0x182D20, Receivers = 0x2FC18, ReaderEnd = 0x1540A0, ReaderOn = 0xD246A634;
constexpr U GrantUs = 2713, EmptyUs = 23, ReaderUs = 413, WriterUs = 437;        // on the camera all four are of this order
constexpr std::array<U, 10> OwnUsers = {0, 1, 1, 1, 1, 0, 1, 0, 1, 1};

// Where Canon says that the copy engine may use the memory
constexpr U Rights[][2] = {{0x45A4, 0}, {0x4F48, 1}, {0x4F4C, 1}, {0x13850, 0x5D3E0001}, {0x13C7C, 0x100}, {0x13C78, 0x10000}, {0x13B70, 0x100}, {0x13BC0, 1}, {0x138E0, 0x10000}};

// The four units: clock, source, the source of ours, control, and the block of their own registers
struct Unit {
    U clock, source, ours, control, block;
};
constexpr Unit Units[] = {{0xD2730064, 0xD27303D8, 2, 0xD273056C, 0xD2737C00}, {0xD2730018, 0xD2730340, 0x24, 0xD2730520, 0xD2731800},
    {0xD273004C, 0xD27303A8, 0x0D, 0xD2730554, 0xD2736400}, {0xD2730074, 0xD27303F8, 0x1E, 0xD273057C, 0xD2738C00}};
} // namespace

Camera::Camera(const Setting &setting) : is(setting), pictures(4 * RingStep), area(AreaBytes)
{
    EXPECT_EQ(camera, nullptr);
    fake_ram_reset();
    door_host_reset();
    camera = this;
    for (size_t i = 0; i < area.size(); i++)
        area[i] = uint8_t(i * 29 + i / 999);                  // what somebody else has left there
    door_memory.area = area.data(), door_memory.area_address = uint64_t(3) << 32 | AreaLow, door_memory.area_bytes = AreaBytes;
    door_memory.pictures = pictures.data(), door_memory.pictures_address = uint64_t(1) << 32 | (RingFirst + is.moved);
    door_memory.pictures_bytes = U(pictures.size());
    standby_put();
    outputs_put();
    for (U buffer = 0; buffer < 4; buffer++)                  // the oldest is the one that is filled next
        picture_fill((is.next + buffer) % 4, frame - 3 + buffer, buffer == 3 ? is.lines / 2 : is.lines);
    ring_put();
    after(is.picture_us / 2, &Camera::next_picture, false);
    door_on_call = on_call;
    fake_ram_on_read = on_read;
}

Camera::~Camera()
{
    fake_ram_on_read = nullptr;
    door_host_reset();
    camera = nullptr;
}

void Camera::fault_if(bool is_wrong, const std::string &what)
{
    if (is_wrong)
        wrong.push_back(what);
}
std::string Camera::faults() const
{
    std::string all = door_camera_stops ? "a service was used so that the camera stops; " : "";
    all += fake_ram_unexpected ? "a word that is none of Canon's; " : "";
    for (const std::string &one : wrong)
        all += one + "; ";
    return all;
}

// --- Words of Canon's ---

void Camera::word_put(U address, U value) { fake_ram_set(address, value); }
U Camera::word(U address) const
{
    void (*const heard)(uint32_t) = fake_ram_on_read;
    fake_ram_on_read = nullptr;
    const U value = *fake_ram_word(address);
    fake_ram_on_read = heard;
    return value;
}

// Live view for a movie, nobody else at the units
void Camera::standby_put()
{
    for (U channel = 0; channel < 118; channel++)
        word_put(0x153690 + 4 * channel, channel == 0x56 ? 0x3A : channel + 0x100);
    for (U event = 0; event < 7; event++)
        word_put(Receivers + 4 * event, 0);
    for (U region : {31, 56, 224})
        word_put(0x10C550 + 4 * (region / 32), 0);
    for (U region : {31, 32, 33, 34, 56, 224})
        word_put(Waiting + 4 * region, 0);
    for (U zero : {0x45A4, 0x16DD4, 0x106D8, 0x106EC, 0x1539C0, 0x1540A0, 0x1540A4, 0x154450, 0x154454, 0xFDF70, 0xFDF74, 0xFF558, 0x3A148, 0x41B40, 0x41B44, 0xFEA00,
                   0xFF5AC, 0xFED80, 0xFF5C8, 0x3A814, 0x3A818, 0x30650})
        word_put(zero, 0);
    const std::map<U, U> words = {{0xB9E8, 25}, {0x4F48, 1}, {0x4F4C, 1}, {0x4F50, Semaphore}, {0x13850, 0x5D3E0001}, {0x13C7C, 0x00000100}, {0x13C78, 0x00010000},
        {0x13B70, 0x00000100}, {0x13BC0, 1}, {0x138E0, 0x00010000}, {0x154088, 0xE0AAF3A7}, {0x39F64, 77}, {0x39F68, 0x13}, {0x17D5C, 2}, {0xA2F4, 1},
        {0x7304, 1}, {0x1E728, 0x76}, {0x171DC, Movie}, {Movie + 0x214, 1}, {0x2031C, Conductor}, {Conductor + 0x9EC, 3}, {0x19834, Entry}, {Entry + 8, 2},
        {0x7B10, Waiting}, {0x18144, Context}, {0xD246B22C, 7}, {0xD2730504, 2}, {0xD27307C4, 1}};
    for (const auto &[address, value] : words)
        word_put(address, value);
    for (const Unit &unit : Units)
        word_put(unit.control, 2);
    for (U address : {0xD246B22Cu, 0xD2730504u, 0xD27307C4u, Units[0].control, Units[1].control, Units[2].control, Units[3].control})
        registers.insert(address);
}

// The words that were read on a camera, with one output in standby and with two as a clip in 4K 120P ran
void Camera::outputs_put()
{
    const std::map<U, U> one = {{0x1E730, 1}, {0x6898, 0}, {0x1E7BC, 0}, {0x1E724, 0}, {0x1E718, 0}, {0x1E70C, 0x01801001}, {0x1E7EC, 3}},
        two = {{0x1E730, 0}, {0x6898, 2}, {0x1E7BC, 5}, {0x1E724, 7}, {0x1E718, 9}, {0x1E70C, 0}, {0x1E7EC, 0}};
    for (const auto &[address, value] : is.two_outputs ? two : one)
        word_put(address, value);
    if (is.two_outputs)
        word_put(Conductor + 0x9EC, 4), word_put(0x16DD4, 3);
    users_put(is.two_outputs ? std::array<U, 10>{8, 2, 2, 2, 2, 0, 2, 2, 1, 1} : std::array<U, 10>{8, 1, 1, 2, 1, 0, 2, 2, 1, 1});
}
void Camera::users_put(std::array<U, 10> users)
{
    for (U unit = 0; unit < 10; unit++)
        word_put(Users + 4 * unit, users[unit] + own_power * OwnUsers[unit]);
}

// --- The ring of live pictures ---

U Camera::record(U buffer) const { return Context + 0x40 + 0xA0 * buffer; }

// No two frames, lines or neighbours are the same, except in a grey picture. lines: what is there so far, behind them stands the older picture
void Camera::picture_fill(U buffer, U of_frame, U lines)
{
    uint8_t *to = &pictures[size_t(buffer) * RingStep];
    for (U line = 0; line < lines; line++)
        for (U x = 0; x < 640; x++) {
            to[(line * 640 + x) * 2] = is.grey ? 0 : uint8_t(x * 3 + line);
            to[(line * 640 + x) * 2 + 1] = uint8_t(is.grey ? 40 + of_frame % 100 : 16 + (x * 7 / 5 + line * 3 / 2 + of_frame * 31 + (x * line) % 23) % 220);
        }
    const U low = RingFirst + is.moved + RingStep * buffer;
    const std::map<U, U> words = {{0x00, lines == is.lines}, {0x04, of_frame}, {0x10, low}, {0x14, 1}, {0x18, 640}, {0x1C, 640}, {0x20, is.lines}};
    for (const auto &[member, value] : words)
        word_put(record(buffer) + member, value);
}
void Camera::ring_put()
{
    word_put(Context + 0xB028, 0xA500BBCC | is.next << 16);
    word_put(0xAF54, frame);
}
// The picture before the next one is whole now, and the next one begins
void Camera::next_picture()
{
    picture_fill((is.next + 3) % 4, frame, is.lines);
    frame++;
    picture_fill(is.next, frame, is.lines / 2);
    is.next = (is.next + 1) % 4;
    ring_put();
    after(is.picture_us, &Camera::next_picture, false);
}

void Camera::next_picture_in(U us)
{
    events.erase(std::remove_if(events.begin(), events.end(), [](const Event &e) { return e.happens == &Camera::next_picture; }), events.end());
    after(us, &Camera::next_picture, false);
}
void Camera::next_picture_now()
{
    next_picture_in(0);
    time_pass(0);
}

// --- Time ---

void Camera::after(U us, void (Camera::*happens)(), bool interrupt) { events.push_back({now + us, happens, interrupt}); }
void Camera::time_pass(U us)
{
    const uint64_t until = now + us;
    for (;;) {
        auto first = events.end();
        for (auto e = events.begin(); e != events.end(); e++)
            if (e->at <= until && !(e->interrupt && door_interrupts_off) && (first == events.end() || e->at < first->at))
                first = e;
        if (first == events.end())
            break;
        now = std::max(now, first->at);
        void (Camera::*const happens)() = first->happens;
        events.erase(first);
        (this->*happens)();
    }
    now = until;
}

// --- What the driver uses ---

void Camera::on_read(U address)
{
    camera->reads_since_receiver++;
    if (camera->at_read)
        camera->at_read();
    camera->place_use(address);
}
void Camera::place_use(U address)
{
    events_of_registers();
    last_place = address;
    if (address == Clock) {
        time_pass(1);
        word_put(Clock, 0u - U(now));                         // it counts down
    }
    if (address < Registers)
        return;
    fault_if(!own_power, "a register, but our own user of the power is not in");
    for (const Unit &unit : Units)
        fault_if(address >= unit.block && address < unit.block + 0x400 && !(registers.count(unit.clock) && word(unit.clock)), "a register of a unit without a clock");
    if (registers.insert(address).second)
        word_put(address, 0);
}

// A write is only seen when the next place is used
void Camera::events_of_registers()
{
    constexpr U Empty = 0xD2736410;
    if (last_place != Empty || !word(Empty))
        return;
    word_put(Empty, 0);
    emptied = false;
    after(EmptyUs, &Camera::counter_emptied, true);
}

void Camera::on_call(const door_call *call) { camera->call_serve(*call); }
void Camera::call_serve(const door_call &call)
{
    events_of_registers();
    const std::set<std::string> silent = {"Map", "Unmap", "Semaphore", "Mode", "Clear", "Reset"};
    const std::string name = call.name;
    if (name == "ReaderReceiverIn")
        reads_since_receiver = 0;
    if (!silent.count(name) && !call_of_the_system(name, call.arguments) && !call_of_the_memory(name, call.arguments) && !call_of_the_reader(name, call.arguments))
        fault_if(true, "a service that a good count does not need: " + name);
}

bool Camera::call_of_the_system(const std::string &name, const uint64_t *a)
{
    if (name == "Sleep") {
        time_pass(U(a[0]) * 1000);
        if (at_sleep)
            at_sleep();
    } else if (name == "Take" && a[0] == Wake) {
        for (U us = 0; us < a[1] * 1000 && !wake; us++)
            time_pass(1);
        wake = false;
    } else if (name == "Take" || (name == "Give" && a[0] != Wake)) {
        fault_if(a[0] != Semaphore, "another semaphore");
    } else if (name == "Give") {
        wake = true;
    } else if (name == "ToCore") {
        door_answers.core = U(a[0]);
    } else {
        return false;
    }
    return true;
}

bool Camera::call_of_the_memory(const std::string &name, const uint64_t *a)
{
    if (name == "RequestArea") {
        fault_if(a[0] != 0x1C, "another area");
        after(GrantUs, &Camera::memory_granted, false);
    } else if (name == "ReturnArea") {
        fault_if(!area_ours || reader_runs || writer_runs || own_power, "the memory goes back too early");
        area_ours = false;
        word_put(0x10C550, 0), word_put(0x10C554, 0);
    } else if (name == "PowerOn" || name == "PowerOff") {
        fault_if(a[0] != 0xE172EA38, "another list of units");
        power_put(name == "PowerOn");
    } else if (name == "Copy") {
        copy_serve(a);
    } else {
        return false;
    }
    return true;
}

bool Camera::call_of_the_reader(const std::string &name, const uint64_t *a)
{
    const U own = door_host_own_receiver();
    if (name == "WriterReceiverIn" || name == "WriterReceiverOut") {
        receivers_of_writer(U(a[1]), name == "WriterReceiverIn");
    } else if (name == "CounterReceiverIn") {
        word_put(0xFED80, 0xE0A3D057), word_put(0xFF5C8, 2 << 10), word_put(0xD27307C4, 0);
    } else if (name == "ReaderReceiverIn") {
        word_put(ReaderEnd, own), word_put(ReaderEnd + 4, U(a[2]));
        word_put(0xFDF70, 0xE07F2C91), word_put(0xFDF74, 0x56), word_put(0xFF558, 2 << 6);
    } else if (name == "ReaderReceiverOut") {
        word_put(ReaderEnd, Idle), word_put(ReaderEnd + 4, 0);
        word_put(0xFDF70, 0), word_put(0xFF558, 0);           // the number of the channel stays
    } else if (name == "Prepare") {
        registers.insert(0xD246A6D8);
        word_put(0xD246A6D8, 0);
    } else if (name == "Address") {
        fault_if(a[1] || a[3] != 3, "the reader in another window");
        reader_address = U(a[2]);
    } else if (name == "Size") {
        reader_line_bytes = door_reader_sizes[2] * 2;
        reader_lines = door_reader_sizes[6];
    } else if (name == "Format") {
        signed_colours = !a[2];
        registers.insert(0xD246A8F4);
        word_put(0xD246A8F4, a[2] ? 2 : 0);
    } else if (name == "Start") {
        count_begin();
    } else if (name == "Finish") {
        fault_if(reader_runs, "the reader finished before its end");
    } else {
        return false;
    }
    return true;
}

void Camera::receivers_of_writer(U mask, bool in)
{
    for (U event = 0; event < 7; event++)
        if (mask >> event & 1)
            word_put(Receivers + 4 * event, in ? door_host_own_receiver() : 0);
    if (in)
        word_put(0xFEA00, 0xE06F5FED), word_put(0xFF5AC, 2 << 10);
}

void Camera::power_put(bool in)
{
    fault_if(in == own_power, "our power twice");
    fault_if(in && closed, "the units are switched on behind a closed live view");
    powers += in;
    for (const Unit &unit : Units)
        fault_if(!in && registers.count(unit.clock) && word(unit.clock), "our power goes while a clock is on");
    for (U unit = 0; unit < 10; unit++)
        word_put(Users + 4 * unit, word(Users + 4 * unit) + (in ? OwnUsers[unit] : 0u - OwnUsers[unit]));
    own_power = in;
}

void Camera::memory_granted()
{
    area_ours = true;
    word_put(0x10C550, 1u << 31), word_put(0x10C554, 7);      // regions 31 to 34
    door_granted(door_granted_argument, Handle);
}

// 460,800 bytes in a quarter of a millisecond. The engine itself stands in single_pass_door_host.c
void Camera::copy_serve(const uint64_t *a)
{
    bool right = true;
    for (const auto &[address, value] : Rights)
        right = right && word(address) == value;
    fault_if(!right, "a copy without the right of the engine");
    copies++;
    if (a[3] == 1) {
        copies_of_live++;
        copied_from = U(a[2]);
        const size_t first = copied_from - RingFirst - is.moved;
        fault_if(first % RingStep || a[4] != is.lines * PictureLineBytes, "not one whole picture in one copy");
        counted.assign(pictures.begin() + long(first), pictures.begin() + long(first) + long(a[4]));
        if (at_live_copy)
            at_live_copy();
    }
    time_pass(U(a[4]) / 1843);
    if (at_copy)
        at_copy();
}

// Playback or a menu: Canon's words and users as seen on a camera
void Camera::live_view_close(bool is_closed)
{
    closed = is_closed;
    for (U unit = 0; unit < 10; unit++)
        if (closed)
            open_users[unit] = word(Users + 4 * unit), word_put(Users + 4 * unit, own_power ? OwnUsers[unit] : 0);
        else
            word_put(Users + 4 * unit, open_users[unit]);
    word_put(Movie + 0x214, !closed);
}

// --- The units ---

void Camera::counter_emptied()
{
    emptied = true;
    if (!word(0xD27307C4) && word(0x3A814) == door_host_own_receiver())
        door_host_end_deliver(word(0x3A818));
}

void Camera::count_begin()
{
    bool linked = word(0xD246B230) == 0x17 && word(0xD2466204) == 1 && !(word(0xD2730504) & 3) && word(0xD2736414) == 1;
    for (const Unit &unit : Units)
        linked = linked && word(unit.source) == unit.ours && !(word(unit.control) & 3) && word(unit.clock) == 1;
    fault_if(!linked, "a start without the whole way");
    fault_if(!emptied, "a start with the counts of an older picture");
    fault_if(!door_interrupts_off || door_answers.core != 1, "a start on the wrong core or with the interrupts on");
    fault_if(!area_ours || word(ReaderEnd) != door_host_own_receiver() || word(Receivers + 4) != door_host_own_receiver(), "a start without memory or receivers");
    emptied = false;
    reader_runs = writer_runs = true;
    registers.insert(ReaderOn);
    word_put(ReaderOn, 7);
    after(ReaderUs, &Camera::reader_ended, true);
    after(WriterUs, &Camera::writer_ended, true);
}

void Camera::reader_ended()
{
    reader_runs = false;
    word_put(ReaderOn, 0);
    registers.insert(0xD246A6D8);
    word_put(0xD246A6D8, reader_address + reader_line_bytes * reader_lines);
    door_host_end_deliver(word(ReaderEnd + 4));
}

void Camera::writer_ended()
{
    const auto memory = [this](uint64_t address, U bytes) {
        const uint64_t first = uint64_t(3) << 32 | AreaLow;
        return address >= first && address + bytes <= first + area.size() ? &area[size_t(address - first)] : nullptr;
    };
    const counting::Wiring wiring{[this](U address) { return word(address); }, memory, reader_address, reader_line_bytes, signed_colours};
    fault_if(!counting::picture_count(wiring), "reader or writer outside of the memory");
    writer_runs = false;
    counts++;
    door_host_end_deliver(PASS_RECEIVER_WRITER_END);
}

std::vector<uint8_t> Camera::map_written() const
{
    const size_t first = 640 + reader_line_bytes * reader_lines + 640;         // behind border, copies and border
    return {area.begin() + long(first), area.begin() + long(first + MapBytes)};
}

void Camera::buffer_lend(void *buffer, U bytes)
{
    behind.assign(bytes, 0xD1);
    door_memory.buffer = static_cast<unsigned char *>(buffer);
    door_memory.behind = behind.data();
    door_memory.buffer_bytes = bytes;
}
} // namespace live
