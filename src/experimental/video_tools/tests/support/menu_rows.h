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
    static const Values on_off = {"On", "Off"}, sides = {"Right", "Left"}, displays = {"Off", "LCD", "VF", "LCD+VF"};
    static const Values colours = {"Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White"};
    static const Values masks = {"Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White", "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%"};
    static const Values ratios = {"4:3", "13:9", "14:9", "16:9", "1.375:1", "1.66:1", "1.75:1", "1.85:1", "1.90:1", "2.35:1", "2.39:1", "9:16", "4:5", "2:1", "1:1",
                                  "Custom"};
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
          {"Vertical Scale for HDR", {"IRE", "PQ/HLG"}, VIDEO_SET_WAVEFORM_HDR_SCALE},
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
         {{"Waveform Lines", {"Off", "Zebra"}, VIDEO_SET_WAVEFORM_LINES},
          {"Trace and Lines", {}, VIDEO_OPENS + VIDEO_PAGE_TRACE},
          {"Canon Histogram", {"Hide with Scope", "Show"}, VIDEO_SET_CANON_HISTOGRAM},
#ifdef R5_FALSE_COLOR
          {"False Color", {}, VIDEO_OPENS + VIDEO_PAGE_FALSE_COLOR},
#endif
#ifdef R5_MARKERS
          {"Markers", {}, VIDEO_OPENS + VIDEO_PAGE_MARKERS},
#endif
#ifdef R5_QUICK_ROW
          {"Button and Touch", {}, VIDEO_OPENS + VIDEO_PAGE_TOUCH},
#endif
          {"Menu Color", {"Cine Orange", "Red", "Magenta", "Blue", "Purple", "Yellow", "Green"}, VIDEO_SET_MENU_COLOUR},
#ifdef R5_QUICK_ROW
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
#ifdef R5_FALSE_COLOR
        {"False Color",
         {{"Show on", displays, VIDEO_SET_FALSE_COLOR},
          {"Levels", {"Auto", "Standard", "Canon Log 3", "HDR PQ"}, VIDEO_SET_COLOUR_LEVELS},
#ifdef R5_FALSE_COLOR_KEY
          {"Color Key", on_off, VIDEO_SET_COLOUR_KEY},
#endif
         }},
#endif
#ifdef R5_MARKERS
        {"Markers",
         {{"Show on", displays, VIDEO_SET_MARKERS},
          {"Center Marker", colours, VIDEO_OPENS + VIDEO_PAGE_CENTER},
          {"Horizontal Marker", colours, VIDEO_SET_MARKER_HORIZONTAL},
          {"Vertical Marker", colours, VIDEO_SET_MARKER_VERTICAL},
          {"Grid Marker", colours, VIDEO_SET_MARKER_GRID},
          {"Frames and Masks", {}, VIDEO_OPENS + VIDEO_PAGE_FRAMES},
          {"User Markers", {}, VIDEO_OPENS + VIDEO_PAGE_USERS}}},
        {"Center Marker", {{"Color", colours, VIDEO_SET_MARKER_CENTER}, {"Type", {"Cross 1", "Cross 2", "Dot 1", "Dot 2"}, VIDEO_SET_MARKER_CENTER_TYPE}}},
        {"Frames and Masks",
         {{"Aspect Marker", masks, VIDEO_LONG + VIDEO_SET_MARKER_ASPECT},
          {"Marker Aspect Ratio", ratios, VIDEO_LONG + VIDEO_SET_MARKER_RATIO},
          {"Custom Ratio W", {}, VIDEO_TYPED + VIDEO_MARKER_WIDE},
          {"Custom Ratio H", {}, VIDEO_TYPED + VIDEO_MARKER_HIGH},
          {"Safe Area Marker", masks, VIDEO_LONG + VIDEO_SET_MARKER_SAFE},
          {"Safe Area Basis", {"Whole Picture", "Aspect Marker"}, VIDEO_SET_MARKER_SAFE_BASIS},
          {"Marker Safe Area %",
           {"80% of Side", "88% of Side", "90% of Side", "93% of Side", "95% of Side", "80% of Area", "90% of Area", "92.5% of Area", "95% of Area"},
           VIDEO_LONG + VIDEO_SET_MARKER_SAFE_PERCENT}}},
        {"User Markers", {{"User Marker 1", colours, VIDEO_USER}, {"User Marker 2", colours, VIDEO_USER + 1u}, {"User Marker 3", colours, VIDEO_USER + 2u}}},
        {"", /* the name of the row that opens it, as that of the last page */
         {{"Color", colours, VIDEO_SET_USER_COLOUR},
          {"Size", {}, VIDEO_OPENS + VIDEO_PAGE_USER_SIZE},
          {"Position", {}, VIDEO_OPENS + VIDEO_PAGE_USER_PLACE},
          {"Reference Area", {"Whole Picture"}, VIDEO_SET_USER_AREA}, /* of marker 1; the others can take one before them */
          {"Aspect Ratio", ratios, VIDEO_LONG + VIDEO_SET_USER_RATIO},
          {"Custom Ratio W", {}, VIDEO_TYPED + VIDEO_MARKER_USER_WIDE},
          {"Custom Ratio H", {}, VIDEO_TYPED + VIDEO_MARKER_USER_HIGH}}},
        {"Marker Size",
         {{"Size Method", {"Pixel", "Ref. Area & Ratio", "Ref. Area & Magn."}, VIDEO_SET_USER_SIZE},
          {"Width", {}, VIDEO_TYPED + VIDEO_MARKER_WIDTH},
          {"Height", {}, VIDEO_TYPED + VIDEO_MARKER_HEIGHT},
          {"Magnification (%)", {}, VIDEO_TYPED + VIDEO_MARKER_MAGNIFICATION}}},
        {"Marker Position",
         {{"Position Method", {"Center Coordinates", "Upper-left Coordinates"}, VIDEO_SET_USER_PLACE},
          {"Horizontal", {}, VIDEO_TYPED + VIDEO_MARKER_X},
          {"Vertical", {}, VIDEO_TYPED + VIDEO_MARKER_Y}}},
        {"", /* the values of a long list */
         {{"", {}, VIDEO_CHOICE},
          {"", {}, VIDEO_CHOICE + 1u},
          {"", {}, VIDEO_CHOICE + 2u},
          {"", {}, VIDEO_CHOICE + 3u},
          {"", {}, VIDEO_CHOICE + 4u},
          {"", {}, VIDEO_CHOICE + 5u},
          {"More values", {}, VIDEO_CHOICE + 6u}}},
#endif
    };
    return pages;
}

inline bool has_tabs(uint32_t page) { return page == VIDEO_PAGE_FIRST || page == VIDEO_PAGE_EXTENDED; }
/* A page of the framing lines: its lists have up to eight values, and an open one needs the room of as many rows */
inline bool of_markers([[maybe_unused]] uint32_t page)
{
#ifdef R5_MARKERS
    return page >= VIDEO_PAGE_MARKERS;
#else
    return false;
#endif
}

/* From row to row, in steps of the screen */
inline uint32_t row_height(uint32_t page)
{
    const size_t rows = menu_pages()[page].rows.size();
    return of_markers(page) || rows > 7u ? 38u : rows > 5u || page == VIDEO_PAGE_EXTENDED ? 44u : 52u; /* that one has a list of seven values */
}
#endif
