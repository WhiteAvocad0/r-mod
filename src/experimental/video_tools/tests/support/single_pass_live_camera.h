// SPDX-License-Identifier: GPL-2.0-or-later
//
// A whole camera behind the driver, one level lower than single_pass_invented_unit.h: here single_pass_door_driver.c itself is under test, and behind it stand Canon's services
// (single_pass_door_host.c), Canon's words in memory and the registers. It shows live view with four buffers in a ring, as they were seen on a camera, lets time
// pass, grants the memory, empties the counter and counts what the engine has copied, by the models of the description (single_pass_counting_model.h).
//
// The numbers of the places stand here once more, and not from our headers, so that a wrong number in a header is found.
#ifndef SINGLE_PASS_LIVE_CAMERA_H
#define SINGLE_PASS_LIVE_CAMERA_H
#include "support/single_pass_gtest.h"

struct door_call;

namespace live {
using U = uint32_t;
constexpr U PictureLineBytes = 1280, MapBytes = 81920;
constexpr U RingFirst = 0x132A6B70, RingStep = 0x96000;        // window 1: 132A6B70, 1333CB70, 133D2B70, 13468B70

struct Setting {
    U lines = 360;
    bool two_outputs = false;             // a clip in 4K 120P, else standby
    U picture_us = 41708;                 // from one picture to the next: 24P. 120P: 8342
    U next = 2;                           // the buffer that is filled next. The newest one that is whole is two before it
    U moved = 0;                          // bytes: the ring stands so far behind the places that were seen
    bool grey = false;                    // each picture has one level only
};

class Camera {
public:
    explicit Camera(const Setting &setting);
    ~Camera();
    Camera(const Camera &) = delete;

    void buffer_lend(void *buffer, U bytes);              // of the processor: it sees the cache, the engine only the memory behind it
    void users_put(std::array<U, 10> users);              // without ours
    void word_put(U address, U value);
    U word(U address) const;
    std::vector<uint8_t> map_written() const;             // where the writer was told to put it
    void next_picture_in(U us);                           // Canon goes on with its ring then, and from there on at its usual distance
    void next_picture_now();
    std::string faults() const;                           // what a camera would not have let pass, empty: nothing

    std::vector<uint8_t> counted;                         // the picture of Canon's that the engine has copied last, as it stood in the ring
    U copied_from = 0, copies_of_live = 0, counts = 0;    // low half of its address, how many of them, how many pictures went through the units
    std::function<void()> at_live_copy;                   // while the engine copies Canon's picture
    std::function<void()> at_copy, at_sleep;              // after each copy and each pause of the driver
    void live_view_close(bool is_closed);
    U copies = 0, powers = 0;                             // orders to the engine; how often our user of the power went in
    std::function<void()> at_read;                        // before each word that the driver reads
    U reads_since_receiver = 0;                           // how many, since the receiver of the reader went in: once in each count, soon before the start

private:
    struct Event {
        uint64_t at;
        void (Camera::*happens)();
        bool interrupt;                                   // has to wait while the processor keeps interrupts off
    };
    uint64_t now = 0xFFFF0000;                            // us. The clock of the camera has 32 bits, so it runs over early
    std::vector<Event> events;
    Setting is;
    U frame = 0xFFFFFFF9;                                 // of the newest picture, runs over early too
    std::vector<uint8_t> pictures, area, behind;
    std::set<U> registers;                                // that somebody has used
    std::vector<std::string> wrong;
    U last_place = 0;
    bool wake = false, own_power = false, area_ours = false, emptied = false, reader_runs = false, writer_runs = false;
    bool signed_colours = false;
    U reader_address = 0, reader_line_bytes = 0, reader_lines = 0;

    bool closed = false;
    std::array<U, 10> open_users{};

    static void on_call(const door_call *call);
    static void on_read(U address);
    void call_serve(const door_call &call);
    bool call_of_the_system(const std::string &name, const uint64_t *a);
    bool call_of_the_memory(const std::string &name, const uint64_t *a);
    bool call_of_the_reader(const std::string &name, const uint64_t *a);
    void place_use(U address);
    void events_of_registers();
    void fault_if(bool is_wrong, const std::string &what);
    void standby_put();
    void outputs_put();
    void ring_put();
    void picture_fill(U buffer, U of_frame, U lines);
    U record(U buffer) const;
    void after(U us, void (Camera::*happens)(), bool interrupt);
    void time_pass(U us);
    void copy_serve(const uint64_t *a);
    void receivers_of_writer(U mask, bool in);
    void power_put(bool in);
    void next_picture();
    void memory_granted();
    void counter_emptied();
    void count_begin();
    void reader_ended();
    void writer_ended();
};
} // namespace live
#endif
