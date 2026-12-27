/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The settings and their places in the file on the card, written down once more: how many values each one has, which one counts at the start, and which
 * byte of which word it gets. Users have such files, so nothing here may ever change; new settings come at the end. */
#ifndef VIDEO_TOOLS_FILE_NUMBERS_H
#define VIDEO_TOOLS_FILE_NUMBERS_H
#include <cstdint>

extern "C" {
#include "video_settings.h"
}

struct SettingValues {
    uint32_t values, start;
};
/* In the order of the file */
inline constexpr SettingValues setting_values[VIDEO_SETTINGS] = {
    {2u, 0u}, {2u, 1u}, {2u, 0u}, {6u, 0u}, {3u, 0u}, {2u, 0u}, {5u, 0u}, {3u, 0u}, {7u, 0u}, {2u, 0u},  /* the displays, the diagram, the waveform */
    {2u, 0u}, {3u, 0u}, {2u, 0u}, {2u, 0u}, {2u, 0u}, {2u, 0u}, {3u, 0u}, {3u, 0u}, {2u, 0u}, {3u, 0u},  /* the vectorscope, lines, Canon's histogram, trace */
    {3u, 0u}, {3u, 0u}, {2u, 0u},                                                                         /* tap on the diagram, button and hint of the quick row */
};

/* The byte for a value: value + 1, 0 is "never chosen". The types of the waveform have numbers of their own there, which stay the
 * same when the list of the menu changes */
inline uint32_t byte_in_file(uint32_t setting, uint32_t value)
{
    static constexpr uint32_t types[] = {1u, 4u, 5u, 2u, 3u}; /* Line, Line+Spot, Select Line, RGB, YPbPr */
    return setting == VIDEO_SET_WAVEFORM_TYPE && value < 5u ? types[value] : value + 1u;
}

/* The word with it, counted from the one that says how many settings there are. Behind the first 20 stand the places of the diagrams and the line of Select Line */
inline uint32_t word_in_file(uint32_t setting) { return setting < 20u ? 1u + setting / 4u : 8u + (setting - 20u) / 4u; }
#endif
