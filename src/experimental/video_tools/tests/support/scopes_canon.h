/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's waveform unit and its layer for a test: the functions behind scopes_api as a gmock object. What Canon gets as a pointer to words arrives
 * in the mock as a list of these words. The functions themselves are in scopes_canon.cpp, which is compiled once for all test programs. */
#ifndef VIDEO_TOOLS_SCOPES_CANON_H
#define VIDEO_TOOLS_SCOPES_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "scopes.h"
}

using Words = std::vector<uint32_t>;

/* With --video-menu Canon's table is longer. A program that gets scopes_canon.cpp with the other one does not link */
template <size_t bytes> struct ScopesTableOf {};

class WaveformUnit {
public:
    MOCK_METHOD(uint32_t, core, ());
    MOCK_METHOD(uint32_t, quiet, ());
    MOCK_METHOD(void, loud, (uint32_t before));
    MOCK_METHOD(void, log, (Words row));
    MOCK_METHOD(unsigned, active, ());
    MOCK_METHOD(void, to_core, (uint32_t core));
    MOCK_METHOD(void, on_done, (void (*done)(uint32_t), uint32_t argument));
    MOCK_METHOD(void, area, (Words area));
    MOCK_METHOD(void, levels, (Words levels));
    MOCK_METHOD(void, matrix, (uint32_t unit, Words matrix));
    MOCK_METHOD(void, spot, (uint32_t select, const uint32_t *edges));
    MOCK_METHOD(void, line, (uint32_t line));
    MOCK_METHOD(void, start, (Words map));
    MOCK_METHOD(int, colour, (Words colour));
    MOCK_METHOD(int, opacity, (uint32_t display, uint32_t opacity));
    MOCK_METHOD(int, show, (Words layer));
    MOCK_METHOD(uint32_t, unhide, (uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too));
    MOCK_METHOD(uint32_t, hide, (uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too));
    MOCK_METHOD(uint32_t, finder_unhide, (uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too));
    MOCK_METHOD(uint32_t, finder_hide, (uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too));

    explicit WaveformUnit(ScopesTableOf<sizeof(struct scopes_api)> table = {});
    ~WaveformUnit();
    static inline WaveformUnit *now = nullptr;
};

/* The memory of the diagrams */
extern uint32_t waveform_maps[SCOPES_MAPS][SCOPES_MAP_BYTES / 4u];
#endif
