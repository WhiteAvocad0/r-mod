/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The settings of the user for a test, in place of video_settings.c: a table that the test fills. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_CHOSEN_SETTINGS_H
#define VIDEO_TOOLS_CHOSEN_SETTINGS_H
#include <array>
#include <cstdint>

extern "C" {
#include "video_settings.h"
}

struct ChosenSettings {
    std::array<uint32_t, VIDEO_SETTINGS> value{};
    uint32_t place[2] = {0u, 0u}; /* where a finger has put the waveform and the vectorscope */
};
inline ChosenSettings chosen;

extern "C" {
struct video_settings_state video_settings_state; /* the line of Select Line is read here */
uint32_t video_setting_used(uint32_t setting) { return chosen.value.at(setting); }
uint32_t video_setting_chosen(uint32_t setting) { return chosen.value.at(setting); }
uint32_t video_setting_is(uint32_t setting, uint32_t value) { return chosen.value.at(setting) == value; }
#ifdef R5_QUICK_ROW
uint32_t video_place(uint32_t vector) { return chosen.place[vector]; }
#endif
}
#endif
