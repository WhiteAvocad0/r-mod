// SPDX-License-Identifier: GPL-2.0-or-later
//
// An invented camera behind the door single_pass_door.h. It keeps the registers, the memory and Canon's services that one count needs, lets time pass, and
// knows the rules of the description as checks of its own: a step out of its order is written down as a fault. It asks none of the module's own
// comparisons. It counts a made picture by the exact models of the unit, so a test can compare every cell of the map.
//
// What it does not know: a fact that is wrong in the description itself, for unit and test share it; and how the three colours side by side are
// counted, which is not described: for them it writes a made pattern, another one for each type, which shows where the map lies and nothing more.
#ifndef SINGLE_PASS_INVENTED_UNIT_H
#define SINGLE_PASS_INVENTED_UNIT_H
#include "support/single_pass_gtest.h"
#include <functional>
extern "C" {
#include "single_pass_door.h"
}

namespace invented {
using U = uint32_t;
constexpr U Never = 0xFFFFFFFF;
// Made-up values are no rounder than those of a camera: a round one hides a rule that is too strict. Only what the description says of them is kept
constexpr U AreaBytes = 0x23C760, AreaLow = 0x3106D4A0;         // the borrowed area, window 3: a multiple of 32, of no more
constexpr U PictureLow = 0x132A6B70;                           // Canon's picture, window 1: seen there, a multiple of 16 and not of 32
constexpr U AreaHandle = 0x004D1B2C;
constexpr U OwnReceiver = 0x00A3C5D7, OwnArgument = PASS_RECEIVER_COUNTER_EMPTY;      // ours at the counter, as a look shows it: odd, as Canon keeps it
constexpr U GrantAfter = 2713, ReaderEnd = 413, WriterEnd = 437, WriterAnswer = 4;                // us, usual times
constexpr U FirstFrame = 0xFFFFFFFA;       // of the picture and of Canon's count of pictures: both run over early in each test
constexpr uint64_t window(U number, U low) { return uint64_t(number) << 32 | low; }

enum class Fault {
    NoPower,                              // a register, but our own power is not in
    NoClock,                              // a register of a unit whose clock is off
    WithoutSemaphore,                     // a write to the hardware while Canon may change the memory configuration
    UnitListensToCanon,                   // a unit runs with an outside trigger
    SourceOverSource,
    SizeAfterSource,
    StartBeforeEmptied,
    StartWithOldPixels,                   // no reset after the links were made
    StartWithoutLinks,
    StartWithoutReceiver,
    StartWithOthers,                      // a source, a receiver, an interrupt or the partner of the reader is not as it must be
    ReceiverOverOthers,                   // put in over somebody else's, or while the other core has the interrupt
    EndWithoutReceiver,
    ClosedWhileRunning,                   // reader or writer closed before its end or its answer, or the writer before it was asked in vain
    UnknownColours,                       // a value that Canon's service for the format does not take
    CounterReceiverTwice,
    AreaReturnedWhileOpen,                // a reader may still be open, but no picture may flow out of it. The writer never
    AreaWithoutProof,                     // the writer never answered, nobody waits, and nobody has seen that nothing is written there any more
    InterruptsOffTooLong,                 // above 20 us
    SecondAreaReturn,
    SemaphoreHeld,                        // taken twice, or still held when power or area go back
    SecondReturn,                         // of the semaphore
    PowerOutTooEarly,                     // a clock is still on
    OpenedAtRest,                         // our word for the opening of Canon's waveform still says that nothing is open
    SecondQuestion,                       // for the area, before the first one is answered and its grant given back
    WroteOutsideArea,
    NoSuchCopy,                           // the engine takes targets and lengths at multiples of 32 and sources at multiples of 16
    WriteAfterTaken,
    AccessAfterPowerOff,                  // in HELD
    RegisterLeftDifferent,
    RequestLeftOpen,                      // the writer is closed, or the semaphore given back, while its stop is still asked: a late answer would find no receiver
    StoppedAfterItsEnd,                   // the reader: nobody knows whether it still answers. This one never does, and is held for ever
    OpenedWithInterruptsOn,               // a unit gets its clock or a source, and Canon could have come between that and the question whether it is free
    PowerUserTwice,                       // put in while it is in, or taken out while it is not: that would be Canon's
    PowerUserWithInterruptsOff,           // both wait for a lock of Canon's
    PowerUserWithoutLiveView,             // the newest look says that live view is closed: our user would switch the units on
    OnOtherCore                           // hardware, power or semaphore while our task does not run on core 1
};
// What becomes of a copy out of the borrowed memory. Missed: the engine says "done", but the buffer keeps its old content, all of it or its last 32 bytes
enum class Read { Good, Refused, Missed, LastBytesMissed };

struct Camera {
    // --- What a test may change. Times in us from the question on, Never: it does not come ---
    std::map<U, std::function<void()>> at_call;     // something happens when the door is used for the n-th time from 1 on
    U calls = 0;
    U core = 1;                           // where our task lands when it wants to go to core 1
    U at_core = 1;                        // where it is now
    bool checks = false;                  // whole counts are made here, so our word that something is open is right
    std::function<Read(U)> read_how;      // of the n-th copy into a buffer of the CPU, from 1 on. Empty: all good
    U reads = 0;
    U touches = 0;                        // how often the hardware was written or read, or Canon was asked for memory, power or semaphore
    bool grant_twice = false, events_twice = false, wake_refused = false;
    std::function<void()> at_first_look, at_second_look;         // of the start: as each of them begins, whatever the other core does then
    std::function<void()> at_start;       // directly after the start of a picture
    std::function<void(pass_receiver)> at_receiver_enter;       // directly after one of writer or reader went in
    std::function<void()> at_writer_ask;  // after the last whole look, before the question to the writer begins
    std::function<void(pass_question)> at_writer_asked;        // directly after it, the interrupts are on again
    std::function<void()> at_events_end;  // directly before events that nobody has served are ended
    std::function<void()> at_last_moment; // between the look at the waiting events and the writer's receivers going out
    std::function<void()> at_copy;        // directly after a copy of Canon's picture
    std::function<void()> at_unlock;      // directly after the semaphore went back
    std::function<void()> at_time_read;   // each time somebody asks for the time
    U grant_after = GrantAfter, empty_end = 22, reader_end = ReaderEnd, writer_end = WriterEnd, reader_answer = 50, writer_answer = WriterAnswer;
    std::array<U, PASS_PIECES> longest{};           // us
    U reader_end_moved = 0;               // bytes: so far from the right place the reader's word says that its last picture ended
    U piece_slow = 0;                     // us that the question to the writer takes longer
    U own_finishes = 0;                   // how often the reader's own work after an end was done
    U writer_event_waits = 0;             // so long an event of the writer waits for its receiver, Never: for ever
    U handler_late = 0;                   // so long after the question Canon's handler serves the answer, Never: only waiting_serve() does it
    bool area_refused = false, copy_refused = false, lock_refused = false, unlock_fails = false, start_refused = false;
    bool power_refused = false;           // our user does not go in
    U power_users = 0, copies = 0;        // how often it went in; orders that the copy engine got
    bool held = false;                    // the driver is in HELD
    bool taken = false;                   // Canon has a part of ours: any write is a fault as soon as a look has shown it
    std::function<bool()> visible;        // can a look show it? Not when we have written over Canon's word in between. Empty: always
    pass_look calm{};                     // what a look finds in memory while nothing is wrong
    std::vector<uint8_t> picture;         // Canon's live picture, empty: there is none
    U picture_frame = FirstFrame, picture_moved = 0, picture_window = 1;         // moved: bytes behind PictureLow
    bool picture_whole = true;

    // --- What came of it ---
    std::vector<Fault> faults;
    std::map<U, U> registers;
    std::set<U> written;                  // registers that the driver has written, a test may empty it
    std::vector<uint8_t> area = std::vector<uint8_t>(AreaBytes), own = std::vector<uint8_t>(PASS_MAP_BYTES);
    U now = 0xFFFFF000;                   // us. It runs over early in each test

    Camera();                             // from now on this one is behind the door, until it ends: then the one before is there again
    ~Camera();
    Camera(const Camera &) = delete;
    bool has(Fault f) const { return std::find(faults.begin(), faults.end(), f) != faults.end(); }
    void time_pass(U us);
    void rest_check();                    // after a count: is everything given back, and do the registers stand as they must?

    // --- For the functions of the door ---
    Camera *before = nullptr;
    struct Event {
        U at;
        int what;                         // enum pass_receiver, or one of the two inside the unit
    };
    std::vector<Event> events;
    std::array<U, PASS_RECEIVERS> count{};
    std::array<bool, PASS_RECEIVERS> receiver{};
    std::vector<pass_grant> grants;
    U question_at = 0, question = 0;
    bool quiet = false;                   // the interrupts of our core are off for a claim
    U quiet_since = 0;
    bool taken_seen = false, stopping = false;      // stopping: the reader was asked to stop and has not answered
    bool wake = false;                    // an end came: whoever sleeps for one goes on
    bool has_locked = false;              // the semaphore was asked for since our user went in: this is a count and no check
    bool question_out = false, area_ours = false, power = false, locked = false;
    bool emptied = false, reader_open = false, reader_clean = false, reader_used = false, reader_finished = false, reader_runs = false, writer_runs = false;
    pass_words words{};
    pass_look seen{};                     // the newest look: what the driver can know
    std::map<U, bool> clean;              // by source register: reset since its link was made

    U value(U address) const;
    void fault_if(bool wrong, Fault f);
    void call();                          // the door is used
    pass_look look_make(bool registers_too = true);
    bool has_copy_rights() const;
    void hardware_touch(bool writes);     // the checks that every access to the hardware has in common
    U register_read(U address);
    void register_write(U address, U value);
    bool canon_closed = false;            // Canon has switched one of our units off: its numbers could not be put back, once
    bool any_open() const;
    uint8_t *memory(uint64_t address, U bytes);     // nullptr: not a place that a count may touch
    void start();
    bool is_order_strange() const;        // does somebody else have a part of the way, at the start?
    void receiver_enter_check(pass_receiver which);
    void event_add(U after, int what);
    void event_deliver(int what);
    void reader_read(U lines);            // the reader has read so many lines of its picture
    bool known = true;                    // Canon's numbers are known on this firmware
    bool interrupts_off = false;          // an event of the writer only shows in its word then
    std::vector<int> waiting;             // these
    bool writer_deaf = false;             // asked in vain. If it was at work it goes on writing after the resets, until its clock is off
    bool proof_owed = false;              // since then, until the area goes back
    U proven = 0;                         // bytes of the map's place that were read as ones, one behind the other, since the clock went off
    bool is_writer_left(U start) const;   // as we have left it, with nothing that waits
    pass_question writer_question(U off, U &answer_us);       // the piece itself. off: when the interrupts went off
    U writer_events_end(U start, U wanted);         // bits of what is ended, 0: the writer is somebody else's
    void interrupts_restore();
    void waiting_serve();                 // the handler: what still waits goes to its receiver. It does nothing with an event that was acknowledged
    void events_due_serve();
    void writer_go_on();                  // a deaf one writes one more word
    void proof_note(uint64_t source, const uint8_t *piece, U bytes);
    void area_return_check();
    void events_forget(int what);
    void map_put_down();                  // the writer has put down its whole map. Until then the old content stands there

private:
    size_t map_from = 0;                  // the place around the map in the area, and what comes there
    std::vector<uint8_t> map_coming;
    void source_write(U address, U value);
};
extern Camera *camera;                    // the one behind the door
} // namespace invented
#endif
