// SPDX-License-Identifier: GPL-2.0-or-later
//
// One whole count of Canon's live picture, from the public call to the map, with every file of the driver and a camera behind Canon's services: the picture
// stands where a camera has it, the copy engine takes what it takes there and nothing else, and the map is compared cell by cell.
// Real: single_pass_run.c and every other file of the driver, with single_pass_door_driver.c and single_pass_read_driver.c.
// Mocks: Canon's services, the copy engine and the units (support/single_pass_live_camera.h).
// Limits: orders of each height and width for the brightness, each of the four buffers, a picture that goes on in every copy, rights that go between two
// copies, a place 8 bytes beside a good one.
#include "support/single_pass_live_camera.h"
extern "C" {
#include "support/single_pass_door_host.h"
#include "single_pass.h"
}

namespace {
using live::Camera;
using live::MapBytes;
using live::PictureLineBytes;
using live::Setting;
using U = uint32_t;
constexpr U Clip120 = 8342, Ring[] = {0x132A6B70, 0x1333CB70, 0x133D2B70, 0x13468B70};
volatile U stop_wish = 0;

// Both looks of the check, with the time between them
pass_why check_through(pass_misfit *misfit)
{
    pass_why why;
    while ((why = single_pass_check(misfit)) == PASS_WHY_NOT_CHECKED)
        single_pass_door_sleep(10);
    return why;
}

struct Count {
    Camera camera;
    alignas(32) std::array<U, 1024> buffer{};
    single_pass_order order{};
    single_pass_answer answer{};
    std::vector<uint8_t> map;

    explicit Count(const Setting &setting, U copies = 1, U wide = 0) : camera(setting)
    {
        order = {{uint16_t(setting.lines), uint16_t(copies), uint8_t(wide), PASS_BRIGHTNESS, 0, PASS_LEVELS_ALL}, buffer.data(), sizeof buffer, take, this, &stop_wish,
                 {0, 0}, nullptr};
        camera.buffer_lend(buffer.data(), sizeof buffer);
        pass_misfit misfit{};
        pass_why why = check_through(&misfit);
        if (why)                          // the first no may be about what the camera before has left behind
            why = check_through(&misfit);
        EXPECT_EQ(why, PASS_FREE) << "word " << misfit.place / 4 << " wanted " << misfit.wanted << " found " << misfit.found;
    }
    static void take(void *context, const void *piece, uint32_t first, uint32_t bytes)
    {
        auto &map = static_cast<Count *>(context)->map;
        EXPECT_EQ(map.size(), first);
        map.insert(map.end(), static_cast<const uint8_t *>(piece), static_cast<const uint8_t *>(piece) + bytes);
    }
    pass_result once()
    {
        map.clear();
        single_pass_once(&order, &answer);
        return answer.result;
    }
    std::string text() const
    {
        return "refused " + std::to_string(answer.refused) + " why " + std::to_string(answer.why) + " open " + std::to_string(answer.open) + " " + camera.faults();
    }
    // The count of a cell of 10 bits: four cells lie in 5 bytes, the lowest bits first; four blocks of 128 columns side by side
    U cell(U column, U row) const
    {
        const size_t group = size_t(row) * 640 + size_t(column / 4) * 5;
        uint64_t bits = 0;
        for (size_t i = 0; i < 5 && group + i < map.size(); i++)
            bits |= uint64_t(map[group + i]) << (8 * i);
        return U(bits >> (10 * (column % 4)) >> 2 & 0xFF);
    }
    void good_count_check()
    {
        const U before = camera.copies_of_live;
        ASSERT_EQ(once(), PASS_RESULT_GOOD) << text();
        EXPECT_EQ(camera.faults(), "");
        EXPECT_EQ(answer.open, 0u);
        EXPECT_EQ(map.size(), MapBytes);
        EXPECT_TRUE(map == camera.map_written());
        EXPECT_EQ(camera.copies_of_live, before + 1) << "one copy of Canon's picture, the others are made from it";
    }
};

// The map of 160 columns, calculated from the picture itself and without the model of the units: a map column is four pixels wide, a row four levels of
// 8 bits high, two pixels beside each other make one step of 2, and a cell holds a sixteenth
void compare_with_picture(const Count &run, U copies)
{
    std::vector<U> counts(160 * 128);
    const std::vector<uint8_t> &picture = run.camera.counted;
    for (size_t at = 0; at + 3 < picture.size(); at += 4) {
        const U x = U(at % PictureLineBytes / 2), up = (U(picture[at + 1]) + picture[at + 3]) / 4;
        counts[(127 - up) * 160 + x / 4] += 2 * copies;
    }
    U wrong = 0;
    for (U row = 0; row < 128; row++)
        for (U column = 0; column < 512; column++)
            wrong += run.cell(column, row) != (column < 160 ? std::min(counts[row * 160 + column] / 16, 254u) : 0);
    EXPECT_EQ(wrong, 0u) << "cells";
}
// A picture of one level: every column of the map has the same count, in one row. 256 columns: a line of the map is made from two of the picture, 1280
// pixels wide, and widened to 2048, so there are 512 columns and half as many lines
void compare_with_grey(const Count &run, U lines, U columns)
{
    const U up = U(run.camera.counted[1]) / 2;
    U wrong = 0;
    for (U row = 0; row < 128; row++)
        for (U column = 0; column < 512; column++)
            wrong += run.cell(column, row) != (row == 127 - up && column < columns ? std::min(lines * 4 / 16, 254u) : 0);
    EXPECT_EQ(wrong, 0u) << "cells";
}

// Both numbers of lines, one, two and four copies, 160 and 256 columns. The first one that fails is enough to read
void each_order_count(Setting setting, const std::function<void(const Count &, U copies, U wide)> &compare)
{
    for (U i = 0; i < 12 && !testing::Test::HasFailure(); i++) {
        const U copies = 1u << i % 3, wide = i / 3 % 2;
        setting.lines = i < 6 ? 360 : 338;
        SCOPED_TRACE(std::to_string(setting.lines) + " lines, copies " + std::to_string(copies) + (wide ? ", 256 columns" : ", 160 columns") +
                     (setting.two_outputs ? ", two outputs" : ", one output"));
        Count run(setting, copies, wide);
        run.good_count_check();
        compare(run, copies, wide);
    }
}
void compare_160_columns(const Count &run, U copies, U wide)
{
    if (!wide)
        compare_with_picture(run, copies);
}

TEST(LiveCount, EveryOrderWithOneOutput) { each_order_count(Setting{}, compare_160_columns); }

TEST(LiveCount, EveryOrderWithTwoOutputs)
{
    Setting setting;
    setting.two_outputs = true;
    setting.picture_us = Clip120;
    each_order_count(setting, compare_160_columns);
}

TEST(LiveCount, AGreyPictureOfEveryOrder)
{
    Setting setting;
    setting.grey = true;
    each_order_count(setting, [](const Count &run, U copies, U wide) {
        const U lines = run.order.count.lines * copies;
        compare_with_grey(run, wide ? lines / 2 : lines, wide ? 512 : 160);
    });
}

// Each of the four buffers is the newest one once, at the places that were seen on a camera
TEST(LiveCount, EachBufferOfTheRing)
{
    std::set<U> seen;
    for (U next = 0; next < 4; next++) {
        Setting setting;
        setting.next = next;
        Count run(setting);
        for (U round = 0; round < 3 && !HasFailure(); round++) {
            run.good_count_check();
            compare_with_picture(run, 1);
            seen.insert(run.camera.copied_from);
        }
    }
    EXPECT_EQ(seen, (std::set<U>(std::begin(Ring), std::end(Ring))));
}

// As a clip in 4K 120P begins, one user of unit 6 goes out between the check and the count. Another one comes back later
TEST(LiveCount, UsersComeAndGoBetweenCheckAndCount)
{
    for (U before : {3u, 2u}) {
        Setting setting;
        setting.two_outputs = true;
        setting.picture_us = Clip120;
        std::array<U, 10> users = {8, 2, 2, 2, 2, 0, before, 2, 1, 1};
        Count run(setting);
        run.camera.users_put(users);
        pass_misfit misfit{};
        ASSERT_EQ(check_through(&misfit), PASS_FREE);
        users[6] = 5 - before;
        run.camera.users_put(users);
        run.good_count_check();
        users[6] = 1;
        run.camera.users_put(users);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED) << "fewer than live view needs";
        EXPECT_EQ(run.camera.faults(), "");
    }
}

// In 4K 120P the next picture begins at each moment of a count once, in steps shorter than a copy. Every count is good at its first order, and its map is that
// of one picture, never of two. With orders at a whole number of pictures the driver would meet a bad moment again and again
TEST(LiveCount, NoMomentOfThePictureIsABadOne)
{
    Setting setting;
    setting.two_outputs = true;
    setting.picture_us = Clip120;
    Count run(setting);
    U twice = 0;
    for (U moment = 0; moment < Clip120 && !HasFailure(); moment += 90) {
        SCOPED_TRACE(moment);
        run.camera.next_picture_in(moment);
        const U before = run.camera.copies_of_live;
        ASSERT_EQ(run.once(), PASS_RESULT_GOOD) << run.text();
        EXPECT_EQ(run.camera.copies_of_live - before, run.answer.picture.tries);
        EXPECT_EQ(run.answer.picture.frame_before, run.answer.picture.frame_after);
        twice += run.answer.picture.tries == 2;
        EXPECT_TRUE(run.map == run.camera.map_written());
        compare_with_picture(run, 1);
        EXPECT_EQ(run.camera.faults(), "");
    }
    EXPECT_GE(twice, 2u) << "some of them met a copy";
    EXPECT_LE(twice, 4u);
}

// Canon goes on to its next picture at every copy, for ever: this count is refused. Then it is right again, and so is the next count
TEST(LiveCount, ThePictureGoesOnDuringEachCopy)
{
    Count run(Setting{});
    run.camera.at_live_copy = [&] { run.camera.next_picture_now(); };
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(int(run.answer.refused), 3) << "moved: " << run.text();
    EXPECT_EQ(run.camera.counts, 0u) << "no unit was used";
    run.camera.at_live_copy = {};
    run.good_count_check();
}

// The caller takes its order back while the driver looks for the last time, at any word of the look before, of the first one with the interrupts on and of
// the one with them off: no picture goes through the units, all is given back, and the next count is good without a new check
TEST(LiveCount, AnOrderIsTakenBackDuringTheLastLooks)
{
    Count run(Setting{});
    // Counted from the reader's receiver on: the first read of the last piece with the interrupts off, and the last one in it, that is the clock after the start
    U off_from = 0, start = 0;
    bool was_off = false;
    run.camera.at_read = [&] {
        if (door_interrupts_off && !run.camera.counts) {
            off_from = was_off ? off_from : run.camera.reads_since_receiver;
            start = run.camera.reads_since_receiver;
        }
        was_off = door_interrupts_off;
    };
    EXPECT_EQ(run.once(), PASS_RESULT_GOOD) << "nobody takes it back";
    ASSERT_GT(off_from, 400u) << "two whole looks before that";
    ASSERT_GT(start, off_from + 100);
    std::set<U> places = {1, off_from - 1, off_from, off_from + 1, start - 2, start - 1};
    for (U at = 1; at < start; at += 29)
        places.insert(at);
    for (U at : places) {
        SCOPED_TRACE(at);
        const U counts = run.camera.counts;
        run.camera.at_read = [&, at] { stop_wish = stop_wish || run.camera.reads_since_receiver == at; };
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
        EXPECT_TRUE(run.answer.refused == PASS_REFUSED_STOPPED && run.answer.why == PASS_FREE && !run.answer.open) << run.text();
        EXPECT_EQ(run.camera.counts, counts);
        run.camera.at_read = {};
        stop_wish = 0;
        run.good_count_check();
    }
}

// The live view closes between two copies, or in the pause between two tries of one that has failed. Canon takes the right of the engine away then, and a copy
// without it stops the camera: none is ordered any more. For ever, then the right is back
TEST(LiveCount, TheRightOfTheEngineGoesBetweenTwoCopies)
{
    const std::pair<U, U> words[] = {{0x4F48, 3}, {0x4F4C, 3}, {0x13850, 0}, {0x13C7C, 0}, {0x13C78, 0}, {0x13B70, 0}, {0x13BC0, 0}, {0x138E0, 0}, {0x45A4, 1}};
    U copies = 0;
    {
        Count run(Setting{});
        const U before = run.camera.copies;
        run.good_count_check();
        copies = run.camera.copies - before;
    }
    ASSERT_GT(copies, 20u) << "the picture, the borders, and the map in pieces";
    for (bool in_pause : {false, true})
        for (U copy = 1; copy <= copies && !HasFailure(); copy++) {
            const U address = words[copy % std::size(words)].first, wrong = words[copy % std::size(words)].second;
            SCOPED_TRACE(std::to_string(copy) + (in_pause ? " fails, and the right goes in the pause" : " done, then the right goes"));
            Count run(Setting{});
            const U before = run.camera.copies, right = run.camera.word(address);
            const std::function<void()> right_goes = [&] {
                door_answers.copy = 0;
                run.camera.word_put(address, wrong);
            };
            bool gone = false;
            run.camera.at_sleep = [&] {
                if (door_answers.copy && !gone)
                    gone = true, right_goes();
            };
            run.camera.at_copy = [&] {
                if (gone || run.camera.copies - before < copy)
                    return;
                if (in_pause)
                    door_answers.copy = -6;
                else
                    gone = true, right_goes();
            };
            const pass_result result = run.once();
            EXPECT_EQ(result, !in_pause && copy == copies ? PASS_RESULT_GOOD : PASS_RESULT_REFUSED) << run.text();
            for (U tick = 0; tick < 50; tick++) {
                single_pass_all_is_closed();
                single_pass_door_sleep(10);
            }
            EXPECT_EQ(run.camera.faults(), "");
            EXPECT_EQ(run.camera.copies - before, copy) << "no order after that";
            run.camera.at_copy = {};
            run.camera.at_sleep = {};
            door_answers.copy = 0;
            run.camera.word_put(address, right);
            for (U tick = 0; tick < 50 && !single_pass_all_is_closed(); tick++)
                single_pass_door_sleep(10);
            pass_misfit misfit{};
            EXPECT_EQ(check_through(&misfit), PASS_FREE);
            run.good_count_check();
        }
}

// No live view, with the numbers of a camera in playback: neither the check nor a count switches the units on, and no register is read
TEST(LiveCount, WithoutLiveViewNothingIsSwitchedOn)
{
    Count run(Setting{});
    const U powers = run.camera.powers;
    EXPECT_GE(powers, 2u) << "once for each look of the check";
    run.camera.live_view_close(true);
    pass_misfit misfit{};
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    for (U round = 0; round < 5; round++) {
        EXPECT_NE(check_through(&misfit), PASS_FREE);
        EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    }
    EXPECT_EQ(run.camera.powers, powers);
    EXPECT_EQ(run.camera.faults(), "");
    run.camera.live_view_close(false);
    EXPECT_EQ(check_through(&misfit), PASS_FREE);
    run.good_count_check();
}

// 8 bytes beside a place that the engine takes: no copy, no unit
TEST(LiveCount, ARingAtAnOddMultipleOf8)
{
    Setting setting;
    setting.moved = 8;
    Count run(setting);
    EXPECT_EQ(run.once(), PASS_RESULT_REFUSED);
    EXPECT_EQ(run.camera.copies_of_live, 0u);
    EXPECT_EQ(run.camera.counts, 0u);
    EXPECT_EQ(run.camera.faults(), "");
}
} // namespace
