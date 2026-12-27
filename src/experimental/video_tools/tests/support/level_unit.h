/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's level unit for a test: the functions behind false_color_api as a gmock object. One file of a test program includes it.
 *
 * Canon can switch a display off at each read and each call, but only while core 0 has its interrupts on: LevelUnit::moment stands for that. */
#ifndef VIDEO_TOOLS_LEVEL_UNIT_H
#define VIDEO_TOOLS_LEVEL_UNIT_H
#include "support/canon_memory.h"

extern "C" {
#include "level_ranges_driver.h"
}

class LevelUnit {
public:
    MOCK_METHOD(unsigned, active, ());
    MOCK_METHOD(uint32_t, set_range, (uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width, uint32_t from, uint32_t to));
    MOCK_METHOD(uint32_t, set_colour, (uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr));
    MOCK_METHOD(uint32_t, range_on, (uint32_t display, uint32_t range, uint32_t on));

    LevelUnit() { now = this; }
    ~LevelUnit() { now = nullptr; }
    static inline LevelUnit *now = nullptr;
    uint32_t core = 0u; /* which one the code runs on */
    bool quiet = false;
    std::function<void()> moment; /* what Canon does as soon as it can */
    void next_moment() const
    {
        if (moment && !(core == 0u && quiet))
            moment();
    }
};

extern "C" {
const struct false_color_api false_color_api = {
    [](uint32_t address) {
        LevelUnit::now->next_moment();
        return canon_memory().read(address);
    },
    [] { return LevelUnit::now->core; },
    [] {
        LevelUnit::now->next_moment();
        const uint32_t before = LevelUnit::now->quiet ? 0xD3u : 0x13u;
        LevelUnit::now->quiet = true;
        return before;
    },
    [](uint32_t before) {
        LevelUnit::now->quiet = before & 0x80u;
        LevelUnit::now->next_moment();
    },
    [] { return LevelUnit::now->active(); },
    [](uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width, uint32_t from, uint32_t to) {
        LevelUnit::now->next_moment();
        return LevelUnit::now->set_range(display, range, mode, direction, c, width, from, to);
    },
    [](uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr) {
        LevelUnit::now->next_moment();
        return LevelUnit::now->set_colour(display, range, y, cb, cr);
    },
    [](uint32_t display, uint32_t range, uint32_t on) {
        LevelUnit::now->next_moment();
        return LevelUnit::now->range_on(display, range, on);
    },
};
}
#endif
