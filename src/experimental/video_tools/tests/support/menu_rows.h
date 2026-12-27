/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What the pages of R Mod's menu have to show, written down once more: titles, rows, values. The tests compare the C code with it. */
#ifndef VIDEO_TOOLS_MENU_ROWS_H
#define VIDEO_TOOLS_MENU_ROWS_H
#include <cstdint>
#include <string>
#include <vector>

extern "C" {
#include "video_line.h"
#include "video_page.h"
#include "video_settings.h"
}

struct MenuRow {
    std::string name;
    std::vector<std::string> values; /* of its list, or of the value that it shows beside its name; none: it shows none, or a number */
    uint32_t setting;
};
struct MenuRows {
    std::string title;
    std::vector<MenuRow> rows;
};

/* 1: SET opens a list in the place of this row. The others open a page, show a number, or put the diagrams back */
inline bool has_list(const MenuRow &row) { return row.setting < VIDEO_OPENS; }

inline const std::vector<MenuRows> &menu_pages()
{
    using Values = std::vector<std::string>;
    static const Values on_off = {"On", "Off"}, sides = {"Right", "Left"};
    static const std::vector<MenuRows> pages = {
        {"Assistance Functions",
         {{"WFM: LCD", on_off, VIDEO_SET_SCOPE_REAR},
          {"WFM: VF", on_off, VIDEO_SET_SCOPE_FINDER},
          {"WFM Opacity Level", {"Standard (60%)", "100%", "80%", "60%", "40%", "20%"}, VIDEO_SET_SCOPE_OPACITY},
          {"WFM Function", {"Waveform Monitor", "Vectorscope"}, VIDEO_SET_SCOPE_KIND},
          {"Waveform Settings", {}, VIDEO_OPENS + VIDEO_PAGE_WAVEFORM},
          {"Vectorscope Settings", {}, VIDEO_OPENS + VIDEO_PAGE_VECTOR}}},
        {"Waveform Settings",
         {{"Size: LCD/VF", {"Normal", "2x", "Fullscreen"}, VIDEO_SET_WAVEFORM_SIZE},
          {"Position", sides, VIDEO_SET_WAVEFORM_SIDE},
          {"Type", {"Line", "Line+Spot", "Select Line", "RGB", "YPbPr"}, VIDEO_SET_WAVEFORM_TYPE},
          {"Gain", {"1x", "2x", "4x"}, VIDEO_SET_WAVEFORM_GAIN},
          {"Y Position", {"0%", "15%", "30%", "45%", "50%", "60%", "75%"}, VIDEO_SET_WAVEFORM_LEVEL},
          {"Select Line", {}, VIDEO_NUMBER},
          {"Scale", on_off, VIDEO_SET_WAVEFORM_SCALE}}},
        {"Vectorscope Settings",
         {{"Size: LCD/VF", {"Normal", "2x", "Fullscreen"}, VIDEO_SET_VECTOR_SIZE},
          {"Position", sides, VIDEO_SET_VECTOR_SIDE},
          {"Type", {"Normal", "Spot"}, VIDEO_SET_VECTOR_TYPE},
          {"Gain", {"1x", "2x", "4x"}, VIDEO_SET_VECTOR_GAIN},
          {"Scale", on_off, VIDEO_SET_VECTOR_SCALE}}},
        {"Extended Settings",
         {{"Trace and Lines", {}, VIDEO_OPENS + VIDEO_PAGE_TRACE},
          {"Canon Histogram", {"Hide with Scope", "Show"}, VIDEO_SET_CANON_HISTOGRAM},
#ifdef R5_FALSE_COLOR_KEY
          {"False Color Key", on_off, VIDEO_SET_COLOUR_KEY},
#endif
#ifdef R5_MARKERS
          {"Markers", on_off, VIDEO_SET_MARKERS},
#endif
#ifdef R5_QUICK_ROW
          {"Button and Touch", {}, VIDEO_OPENS + VIDEO_PAGE_TOUCH},
          {"Reset Position", {}, VIDEO_RESETS},
#endif
         }},
        {"Trace and Lines",
         {{"Attack", {"Normal", "High", "Max"}, VIDEO_SET_TRACE_ATTACK}, {"Persistence", {"Off", "Short", "Long"}, VIDEO_SET_TRACE_PERSISTENCE}}},
#ifdef R5_QUICK_ROW
        {"Button and Touch",
         {{"Quick Row Button", {"DOF button", "SET button", "Magnify button"}, VIDEO_SET_QUICK_BUTTON},
          {"Viewfinder Hint", on_off, VIDEO_SET_QUICK_HINT},
          {"Tap on Scope", {"Off", "2x", "2x and Fullscreen"}, VIDEO_SET_SCOPE_TAP}}},
#endif
    };
    return pages;
}

inline bool has_tabs(uint32_t page) { return page == VIDEO_PAGE_FIRST || page == VIDEO_PAGE_EXTENDED; }
/* From row to row, in steps of the screen */
inline uint32_t row_height(uint32_t page)
{
    const size_t rows = menu_pages()[page].rows.size();
    return rows > 7u ? 38u : rows > 5u ? 44u : 52u;
}
#endif
