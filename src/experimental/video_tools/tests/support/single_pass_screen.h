// SPDX-License-Identifier: GPL-2.0-or-later
//
// A camera in 8K for the diagram: the invented units of single_pass_invented_unit.h behind the driver, Canon's words in canon_memory.h, and a screen that
// remembers which map it shows. scopes.c and everything below it are the real files, and time passes with the ticks of the worker.
#ifndef SINGLE_PASS_SCREEN_H
#define SINGLE_PASS_SCREEN_H
#include "support/single_pass_whole_count.h"
#include "support/canon_memory.h"
extern "C" {
#include "scopes.h"
#include "single_pass_diagram.h"
#include "single_pass_map.h"
#include "video_menu.h"
#include "video_settings.h"
#include "waveform_driver.h"
}

namespace screen {
using invented::Never;
using U = uint32_t;
constexpr U TwoOutputs = 2, Closed = 4, OneOutput = 1, TickUs = 20000, UnitOpen = 1u << 25;
using Map = std::array<U, SCOPES_MAP_BYTES / 4>;

struct Screen {
    invented::Camera camera;
    std::array<Map, SCOPES_MAPS> maps{};
    std::vector<U> shown;                 // the numbers of the maps, in their order
    bool visible = false;
    U view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;

    Screen()
    {
        now = this;
        canon_memory().clear();
        scopes_state = {};
        scopes_opening = {};
        single_pass_diagram_state = {};
        video_settings_state = {};
        video_choice_state = {};
        for (size_t i = 0; i < camera.picture.size(); i++)       // each column has a level of its own, and some colour
            camera.picture[i] = i % 2 ? uint8_t(16 + i / 2 % 640 / 3) : uint8_t(i / 2 % 4 == 0 ? 30 : -30);
        canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
        choose(VIDEO_SET_SCOPE_KIND, 0);
    }
    ~Screen() { now = nullptr; }
    void choose(U setting, U value)
    {
        video_setting_choose(setting, value);
        video_settings_use();
    }
    void type(U value) { choose(VIDEO_SET_WAVEFORM_TYPE, value); }
    void tick(U number = 1)
    {
        for (U i = 0; i < number; i++) {
            camera.time_pass(TickUs);
            scopes_step();
        }
    }
    // Ticks until the next map is on the screen, at most so many. @return how many it took, 0: none came
    U ticks_to_map(U most)
    {
        const size_t before = shown.size();
        for (U i = 1; i <= most; i++) {
            tick();
            if (shown.size() > before)
                return i;
        }
        return 0;
    }
    // A cell of the map that was shown last: 10 bits, the count in the upper 8
    U cell(U n) const
    {
        const Map &map = maps[shown.back()];
        const U bit = n * 10, at = bit / 32, up = bit % 32;
        const uint64_t two = map[at] | uint64_t(at + 1 < map.size() ? map[at + 1] : 0) << 32;
        return U(two >> up) & 0x3FF;
    }
    U count(U column, U row) const { return cell(row * 512 + column) >> 2; }
    std::string faults() const
    {
        std::string s;
        for (invented::Fault f : std::set<invented::Fault>(camera.faults.begin(), camera.faults.end()))
            s += std::to_string(int(f)) + " ";
        return s;
    }
    static Screen *now;
};
inline Screen *Screen::now;
} // namespace screen

extern "C" {
struct video_choice_state video_choice_state;
uint32_t video_choice(void) { return video_choice_state.choice; }
uint32_t scopes_view(void)
{
    scopes_state.hindered = scopes_state.trouble;                   // as scopes_view.c does it when nothing else is in the way
    return screen::Screen::now->view;
}
uint32_t scopes_signal(void) { return SCOPES_SIGNAL_NORMAL; }
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t) { return pointer >= 0x1000u && !(pointer & 3u); }
void scopes_lines_draw(const struct scopes_plan *, uint32_t, uint32_t, volatile uint32_t *) {}
void scopes_lines_zebra(const struct scopes_plan *, uint32_t, const uint32_t[2], uint32_t, volatile uint32_t *) {}
void scopes_zebra(uint32_t percent[2]) { percent[0] = percent[1] = 0; }
const struct scopes_api scopes_api = [] {
    struct scopes_api api = {};
    api.active = [] { return 1u; };
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.write = [](uint32_t address, uint32_t value) { canon_memory().write(address, value); };
    api.core = [] { return 0u; };
    api.quiet = [] { return 0u; };
    api.loud = [](uint32_t) {};
    api.to_core = [](uint32_t) {};
    api.log = [](const uint32_t *) {};
    api.map = [](uint32_t n) -> volatile uint32_t * {
        const auto &shown = screen::Screen::now->shown;
        EXPECT_TRUE(shown.empty() || shown.back() != n || !screen::Screen::now->visible || scopes_state.last[0] == n);
        return screen::Screen::now->maps[n].data();
    };
    api.colour = [](const uint32_t *) { return 0; };
    api.opacity = [](uint32_t, uint32_t) { return 0; };
    api.show = [](const uint32_t *layer) {
        for (uint32_t n = 0; n < SCOPES_MAPS; n++)
            if (layer[SCOPES_LAYER_LOW] == SCOPES_MAP_LOW(n))
                screen::Screen::now->shown.push_back(n);
        screen::Screen::now->visible = true;
        return 0;
    };
    api.unhide = [](uint32_t, uint32_t, uint32_t, uint32_t) { return 0u; };
    api.hide = [](uint32_t, uint32_t, uint32_t, uint32_t) {
        screen::Screen::now->visible = false;
        return 0u;
    };
    api.finder_unhide = api.unhide;
    api.finder_hide = api.hide;
    return api;
}();
}
#endif
