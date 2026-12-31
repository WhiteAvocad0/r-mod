/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What the diagrams of the processor (counted.h) find around them, for a test: the state of the waveform unit, Canon's memory, and four maps that
 * the test can read. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_COUNTED_OUTSIDE_H
#define VIDEO_TOOLS_COUNTED_OUTSIDE_H
#include "support/canon_memory.h"

#include <array>

extern "C" {
#include "counted.h"
#include "scopes.h"
#include "video_settings.h"
}

struct Outside {
    static constexpr uint32_t WORDS = SCOPES_MAP_BYTES / 4u;
    unsigned active = 1u; /* the boot checks passed */
    std::array<std::array<uint32_t, WORDS + 1u>, SCOPES_MAPS> maps{}; /* the word behind each map must stay 0 */
};
inline Outside &outside()
{
    static Outside now;
    return now;
}

/* Of the unit only what the processor's diagrams use. A call of any other function stops the test program */
inline struct scopes_api only_what_is_used()
{
    struct scopes_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.map = [](uint32_t n) -> volatile uint32_t * { return outside().maps.at(n).data(); };
    api.active = [] { return outside().active; };
    return api;
}
extern "C" const struct scopes_api scopes_api = only_what_is_used();
struct scopes_state scopes_state;

/* A cell of a map: the light, and the quarter of the line that its two lowest bits name */
struct Cell {
    uint32_t light, quarter;
    bool operator==(const Cell &other) const { return light == other.light && quarter == other.quarter; }
};
inline Cell cell(const uint32_t *line, uint32_t x)
{
    const uint32_t bit = 10u * x, low = line[bit / 32u] >> bit % 32u, high = bit % 32u > 22u ? line[bit / 32u + 1u] << (32u - bit % 32u) : 0u;
    return {(low | high) >> 2 & 0xFFu, (low | high) & 3u};
}
#endif
