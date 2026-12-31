// SPDX-License-Identifier: GPL-2.0-or-later
//
// A whole count for a test: an order, the invented camera, and what came back. Used by the tests of the course.
#ifndef SINGLE_PASS_WHOLE_COUNT_H
#define SINGLE_PASS_WHOLE_COUNT_H
#include "support/single_pass_invented_unit.h"
extern "C" {
#include "single_pass.h"
}

namespace invented {
constexpr U Tick = 10, Second = 1000000;
inline volatile U stop_wish;

struct Course {
    Camera camera;
    alignas(32) std::array<U, 1024> buffer{};
    single_pass_order order{};
    single_pass_answer answer{};
    std::vector<uint8_t> map, lines;
    U pieces = 0;

    Course()
    {
        stop_wish = 0;
        camera.at_core = 0;               // where the caller's task is
        order = {{360, 1, 0, PASS_BRIGHTNESS, 0, PASS_LEVELS_ALL}, buffer.data(), sizeof buffer, take, this, &stop_wish, {0, 0}, take_lines};
        for (size_t i = 0; i < camera.picture.size(); i++)
            camera.picture[i] = i % 2 ? uint8_t(16 + i / 2 % 640 / 3) : uint8_t(i / 2 % 4 == 0 ? 30 : -30);
    }
    static void take(void *context, const void *piece, uint32_t first, uint32_t bytes)
    {
        Course &run = *static_cast<Course *>(context);
        if (!first)
            run.map.clear();
        EXPECT_EQ(run.map.size(), first);
        run.map.insert(run.map.end(), static_cast<const uint8_t *>(piece), static_cast<const uint8_t *>(piece) + bytes);
        run.pieces++;
    }
    static void take_lines(void *context, const void *piece, uint32_t first, uint32_t bytes)
    {
        Course &run = *static_cast<Course *>(context);
        EXPECT_EQ(run.lines.size(), first);
        EXPECT_EQ(run.map.size(), PASS_MAP_BYTES) << "after the map";
        run.lines.insert(run.lines.end(), static_cast<const uint8_t *>(piece), static_cast<const uint8_t *>(piece) + bytes);
    }
    static pass_why check_once(pass_misfit *misfit)     // both looks of the check, with the time between them
    {
        pass_why why;
        while ((why = single_pass_check(misfit)) == PASS_WHY_NOT_CHECKED)
            single_pass_door_sleep(Tick);
        return why;
    }
    static pass_why check()               // the first no may be about what the last camera has left behind
    {
        pass_misfit misfit{};
        const pass_why why = check_once(&misfit);
        return why ? check_once(&misfit) : why;
    }
    pass_result once()
    {
        map.clear();
        lines.clear();
        pieces = 0;
        single_pass_once(&order, &answer);
        return answer.result;
    }
    static bool is_open() { return single_pass_open_parts() != 0; }
    static bool is_told() { return !single_pass_may_replace_receiver(OwnReceiver); }        // to the hook at the opening of Canon's waveform
    static bool rest(U ticks)
    {
        for (U i = 0; i < ticks; i++) {
            if (single_pass_all_is_closed())
                return true;
            single_pass_door_sleep(Tick);
        }
        return false;
    }
    std::string text() const
    {
        std::string s = "result " + std::to_string(answer.result) + " refused " + std::to_string(answer.refused) + " why " + std::to_string(answer.why) +
                        " open " + std::to_string(answer.open) + " faults";
        for (Fault f : std::set<Fault>(camera.faults.begin(), camera.faults.end()))
            s += " " + std::to_string(int(f));
        return s;
    }
    // Everything is given back, no rule was broken, and counts are good again
    void good_again(const std::vector<uint8_t> *wanted = nullptr)
    {
        EXPECT_FALSE(is_open() || is_told());
        camera.rest_check();
        EXPECT_TRUE(camera.faults.empty()) << text();
        EXPECT_EQ(check(), PASS_FREE);
        U tries = 1;
        while (once() != PASS_RESULT_GOOD && tries < 3) {
            EXPECT_EQ(answer.refused, PASS_REFUSED_DOUBT) << text();
            tries++;
        }
        EXPECT_EQ(answer.result, PASS_RESULT_GOOD) << text();
        EXPECT_FALSE(is_open() || is_told());
        camera.rest_check();
        EXPECT_TRUE(camera.faults.empty()) << text();
        EXPECT_TRUE(!wanted || map == *wanted);
    }
};

// The map of the usual order, and how often the door is used for it
struct Usual {
    std::vector<uint8_t> map;
    U calls;
};
inline const Usual &usual()
{
    static const Usual good = [] {
        Course run;
        run.good_again();
        const U before = run.camera.calls;
        EXPECT_EQ(run.once(), PASS_RESULT_GOOD);
        return Usual{run.map, run.camera.calls - before};
    }();
    return good;
}
} // namespace invented
#endif
