/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What scopes_canon.h declares. gmock takes long to compile, and many test programs need this mock: so it is in a library (CMakeLists.txt). */
#include "support/scopes_canon.h"

WaveformUnit::WaveformUnit(ScopesTableOf<sizeof(struct scopes_api)>) { now = this; }
WaveformUnit::~WaveformUnit() { now = nullptr; }

uint32_t waveform_maps[SCOPES_MAPS][SCOPES_MAP_BYTES / 4u];

extern "C" const struct scopes_api scopes_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [](uint32_t address, uint32_t value) { canon_memory().write(address, value); },
    [] { return WaveformUnit::now->core(); },
    [] { return WaveformUnit::now->quiet(); },
    [](uint32_t before) { WaveformUnit::now->loud(before); },
    [](const uint32_t *w) { WaveformUnit::now->log(Words(w, w + SCOPES_LOG_WORDS)); },
    [](uint32_t n) -> volatile uint32_t * { return waveform_maps[n]; },
    [] { return WaveformUnit::now->active(); },
    [](uint32_t core) { WaveformUnit::now->to_core(core); },
    [](void (*done)(uint32_t), uint32_t argument) { WaveformUnit::now->on_done(done, argument); },
    [](const uint32_t *w) { WaveformUnit::now->area(Words(w, w + 8)); },
    [](const uint32_t *w) { WaveformUnit::now->levels(Words(w, w + 2)); },
    [](uint32_t unit, const uint32_t *w) { WaveformUnit::now->matrix(unit, Words(w, w + 13)); },
    [](uint32_t select, const uint32_t *edges) { WaveformUnit::now->spot(select, edges); },
    [](uint32_t line) { WaveformUnit::now->line(line); },
    [](const uint32_t *w) { WaveformUnit::now->start(Words(w, w + 6)); },
    [](const uint32_t *w) { return WaveformUnit::now->colour(Words(w, w + 25)); },
    [](uint32_t display, uint32_t opacity) { return WaveformUnit::now->opacity(display, opacity); },
    [](const uint32_t *w) { return WaveformUnit::now->show(Words(w, w + 14)); },
    [](uint32_t who, uint32_t layers, uint32_t a, uint32_t b) { return WaveformUnit::now->unhide(who, layers, a, b); },
    [](uint32_t who, uint32_t layers, uint32_t a, uint32_t b) { return WaveformUnit::now->hide(who, layers, a, b); },
#ifdef R5_VIDEO_MENU
    [](uint32_t who, uint32_t layers, uint32_t a, uint32_t b) { return WaveformUnit::now->finder_unhide(who, layers, a, b); },
    [](uint32_t who, uint32_t layers, uint32_t a, uint32_t b) { return WaveformUnit::now->finder_hide(who, layers, a, b); },
#endif
};
