/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The rows of R Mod's pages in Canon's menu, in their order on the screen (video_page.h). A row stands here only when its tool is in the image,
 * so the pages promise nothing that is not there. Another row is one line here and one in video_settings.h and video_settings.c. */
#include "markers.h"
#include "scopes.h"
#include "video_page.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

static const char on_off[][VIDEO_WORDS_BYTES] DATA = {"On", "Off"};
static const char kinds[][VIDEO_WORDS_BYTES] DATA = {
    "Waveform Monitor", "Vectorscope",
#ifdef R5_HISTOGRAM
    "Histogram",
#endif
#ifdef R5_CIE
    "CIE Diagram",
#endif
};
_Static_assert(sizeof kinds / sizeof *kinds == VIDEO_KINDS, "a name for each diagram");
static const char opacities[][VIDEO_WORDS_BYTES] DATA = {"Standard (60%)", "100%", "80%", "60%", "40%", "20%"};
static const char sizes[][VIDEO_WORDS_BYTES] DATA = {"Normal", "2x", "Fullscreen"};
static const char sides[][VIDEO_WORDS_BYTES] DATA = {"Right", "Left"};
static const char types[][VIDEO_WORDS_BYTES] DATA = {"Line", "Line+Spot", "Select Line", "RGB", "YPbPr"};
static const char vector_types[][VIDEO_WORDS_BYTES] DATA = {"Normal", "Spot"};
static const char gains[][VIDEO_WORDS_BYTES] DATA = {"1x", "2x", "4x"};
static const char hdr_scales[][VIDEO_WORDS_BYTES] DATA = {"IRE", "PQ/HLG"};
static const char more_lines[][VIDEO_WORDS_BYTES] DATA = {"Off", "Zebra"};
static const char histograms[][VIDEO_WORDS_BYTES] DATA = {"Hide with Scope", "Show"};
static const char attacks[][VIDEO_WORDS_BYTES] DATA = {"Normal", "High", "Max"};
static const char persistences[][VIDEO_WORDS_BYTES] DATA = {"Off", "Short", "Long"};
#ifdef R5_QUICK_ROW
static const char taps[][VIDEO_WORDS_BYTES] DATA = {"Off", "2x", "2x and Fullscreen"};
static const char buttons[][VIDEO_WORDS_BYTES] DATA = {"DOF button", "SET button", "Magnify button"};
#endif
/* The colours of Canon's tabs, in the order of menu_colours in video_page.c */
static const char menu_colours[][VIDEO_WORDS_BYTES] DATA = {"Cine Orange", "Red", "Magenta", "Blue", "Purple", "Yellow", "Green"};
static const char levels[][VIDEO_WORDS_BYTES] DATA = {"0%", "15%", "30%", "45%", "50%", "60%", "75%"};

#if defined(R5_FALSE_COLOR) || VIDEO_HAS_MARKERS
static const char displays[][VIDEO_WORDS_BYTES] DATA = {"Off", "LCD", "VF", "LCD+VF"};
#endif
#ifdef R5_FALSE_COLOR
static const char colour_levels[][VIDEO_WORDS_BYTES] DATA = {"Auto", "Standard", "Canon Log 3", "HDR PQ"};
#endif

#if VIDEO_HAS_MARKERS /* in the order of the values in markers.h */
static const char marker_colours[][VIDEO_WORDS_BYTES] DATA = {"Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White",
                                                               "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%"};
static const char center_types[][VIDEO_WORDS_BYTES] DATA = {"Cross 1", "Cross 2", "Dot 1", "Dot 2"};
static const char ratios[][VIDEO_WORDS_BYTES] DATA = {"4:3", "13:9", "14:9", "16:9", "1.375:1", "1.66:1", "1.75:1", "1.85:1",
                                                      "1.90:1", "2.35:1", "2.39:1", "9:16", "4:5", "2:1", "1:1", "Custom"};
static const char bases[][VIDEO_WORDS_BYTES] DATA = {"Whole Picture", "Aspect Marker"};
static const char percents[][VIDEO_WORDS_BYTES] DATA = {"80% of Side", "88% of Side", "90% of Side", "93% of Side", "95% of Side",
                                                        "80% of Area", "90% of Area", "92.5% of Area", "95% of Area"};
static const char size_methods[][VIDEO_WORDS_BYTES] DATA = {"Pixel", "Ref. Area & Ratio", "Ref. Area & Magn."};
static const char place_methods[][VIDEO_WORDS_BYTES] DATA = {"Center Coordinates", "Upper-left Coordinates", "Center on Marker 1", "Center on Marker 2"};
static const char areas[][VIDEO_WORDS_BYTES] DATA = {"Whole Picture", "User Marker 1", "User Marker 2"};
#endif

static const struct video_row first[] DATA = {
    {VIDEO_SET_SCOPE_REAR, "WFM: LCD", on_off},
    {VIDEO_SET_SCOPE_FINDER, "WFM: VF", on_off},
    {VIDEO_SET_SCOPE_OPACITY, "WFM Opacity Level", opacities},
    {VIDEO_SET_SCOPE_KIND, "WFM Function", kinds},
    {VIDEO_OPENS + VIDEO_PAGE_WAVEFORM, "Waveform Settings", 0},
    {VIDEO_OPENS + VIDEO_PAGE_VECTOR, "Vectorscope Settings", 0},
};
static const struct video_row waveform[] DATA = {
    {VIDEO_SET_WAVEFORM_SIZE, "Size: LCD/VF", sizes},
    {VIDEO_SET_WAVEFORM_SIDE, "Position", sides},
    {VIDEO_SET_WAVEFORM_TYPE, "Type", types},
    {VIDEO_SET_WAVEFORM_GAIN, "Gain", gains},
    {VIDEO_SET_WAVEFORM_HDR_SCALE, "Vertical Scale for HDR", hdr_scales},
    {VIDEO_SET_WAVEFORM_LEVEL, "Y Position", levels},
    {VIDEO_NUMBER, "Select Line", 0},
    {VIDEO_SET_WAVEFORM_SCALE, "Scale", on_off},
};
static const struct video_row vector[] DATA = {
    {VIDEO_SET_VECTOR_SIZE, "Size: LCD/VF", sizes},
    {VIDEO_SET_VECTOR_SIDE, "Position", sides},
    {VIDEO_SET_VECTOR_TYPE, "Type", vector_types},
    {VIDEO_SET_VECTOR_GAIN, "Gain", gains},
    {VIDEO_SET_VECTOR_SCALE, "Scale", on_off},
};
static const struct video_row extended[] DATA = {
    {VIDEO_SET_WAVEFORM_LINES, "Waveform Lines", more_lines},
    {VIDEO_OPENS + VIDEO_PAGE_TRACE, "Trace and Lines", 0},
    {VIDEO_SET_CANON_HISTOGRAM, "Canon Histogram", histograms},
#ifdef R5_FALSE_COLOR
    {VIDEO_OPENS + VIDEO_PAGE_FALSE_COLOR, "False Color", 0},
#endif
#if VIDEO_HAS_MARKERS
    {VIDEO_OPENS + VIDEO_PAGE_MARKERS, "Markers", 0},
#endif
#ifdef R5_QUICK_ROW
    {VIDEO_OPENS + VIDEO_PAGE_TOUCH, "Button and Touch", 0},
#endif
    {VIDEO_SET_MENU_COLOUR, "Menu Color", menu_colours},
#ifdef R5_QUICK_ROW
    {VIDEO_RESETS, "Reset Position", 0},
#endif
};
#ifdef R5_QUICK_ROW
static const struct video_row touch[] DATA = {
    {VIDEO_SET_QUICK_BUTTON, "Quick Row Button", buttons},
    {VIDEO_SET_QUICK_HINT, "Viewfinder Hint", on_off},
    {VIDEO_SET_SCOPE_TAP, "Tap on Scope", taps},
};
#endif
static const struct video_row trace[] DATA = {
    {VIDEO_SET_TRACE_ATTACK, "Attack", attacks},
    {VIDEO_SET_TRACE_PERSISTENCE, "Persistence", persistences},
};
#ifdef R5_FALSE_COLOR
static const struct video_row false_color[] DATA = {
    {VIDEO_SET_FALSE_COLOR, "Show on", displays},
    {VIDEO_SET_COLOUR_LEVELS, "Levels", colour_levels},
#ifdef R5_FALSE_COLOR_KEY
    {VIDEO_SET_COLOUR_KEY, "Color Key", on_off},
#endif
};
#endif
#if VIDEO_HAS_MARKERS
static const struct video_row markers[] DATA = {
    {VIDEO_SET_MARKERS, "Show on", displays},
    {VIDEO_OPENS + VIDEO_PAGE_CENTER, "Center Marker", marker_colours},
    {VIDEO_SET_MARKER_HORIZONTAL, "Horizontal Marker", marker_colours},
    {VIDEO_SET_MARKER_VERTICAL, "Vertical Marker", marker_colours},
    {VIDEO_SET_MARKER_GRID, "Grid Marker", marker_colours},
    {VIDEO_OPENS + VIDEO_PAGE_FRAMES, "Frames and Masks", 0},
    {VIDEO_OPENS + VIDEO_PAGE_USERS, "User Markers", 0},
};
static const struct video_row center[] DATA = {
    {VIDEO_SET_MARKER_CENTER, "Color", marker_colours},
    {VIDEO_SET_MARKER_CENTER_TYPE, "Type", center_types},
};
static const struct video_row frames[] DATA = {
    {VIDEO_LONG + VIDEO_SET_MARKER_ASPECT, "Aspect Marker", marker_colours},
    {VIDEO_LONG + VIDEO_SET_MARKER_RATIO, "Marker Aspect Ratio", ratios},
    {VIDEO_TYPED + VIDEO_MARKER_WIDE, "Custom Ratio W", 0},
    {VIDEO_TYPED + VIDEO_MARKER_HIGH, "Custom Ratio H", 0},
    {VIDEO_LONG + VIDEO_SET_MARKER_SAFE, "Safe Area Marker", marker_colours},
    {VIDEO_SET_MARKER_SAFE_BASIS, "Safe Area Basis", bases},
    {VIDEO_LONG + VIDEO_SET_MARKER_SAFE_PERCENT, "Marker Safe Area %", percents},
};
static const struct video_row users[] DATA = {
    {VIDEO_USER, "User Marker 1", marker_colours},
    {VIDEO_USER + 1u, "User Marker 2", marker_colours},
    {VIDEO_USER + 2u, "User Marker 3", marker_colours},
};
static const struct video_row user[] DATA = {
    {VIDEO_SET_USER_COLOUR, "Color", marker_colours},
    {VIDEO_OPENS + VIDEO_PAGE_USER_SIZE, "Size", 0},
    {VIDEO_OPENS + VIDEO_PAGE_USER_PLACE, "Position", 0},
    {VIDEO_SET_USER_AREA, "Reference Area", areas},
    {VIDEO_LONG + VIDEO_SET_USER_RATIO, "Aspect Ratio", ratios},
    {VIDEO_TYPED + VIDEO_MARKER_USER_WIDE, "Custom Ratio W", 0},
    {VIDEO_TYPED + VIDEO_MARKER_USER_HIGH, "Custom Ratio H", 0},
};
static const struct video_row user_size[] DATA = {
    {VIDEO_SET_USER_SIZE, "Size Method", size_methods},
    {VIDEO_TYPED + VIDEO_MARKER_WIDTH, "Width", 0},
    {VIDEO_TYPED + VIDEO_MARKER_HEIGHT, "Height", 0},
    {VIDEO_TYPED + VIDEO_MARKER_MAGNIFICATION, "Magnification (%)", 0},
};
static const struct video_row user_place[] DATA = {
    {VIDEO_SET_USER_PLACE, "Position Method", place_methods},
    {VIDEO_TYPED + VIDEO_MARKER_X, "Horizontal", 0},
    {VIDEO_TYPED + VIDEO_MARKER_Y, "Vertical", 0},
};
static const struct video_row choices[] DATA = { /* the first six get their names when the page opens */
    {VIDEO_CHOICE, "", 0},      {VIDEO_CHOICE + 1u, "", 0}, {VIDEO_CHOICE + 2u, "", 0},           {VIDEO_CHOICE + 3u, "", 0},
    {VIDEO_CHOICE + 4u, "", 0}, {VIDEO_CHOICE + 5u, "", 0}, {VIDEO_CHOICE + 6u, "More values", 0},
};
#endif
#define ROWS(rows) (sizeof(rows) / sizeof *(rows))
_Static_assert(ROWS(first) <= VIDEO_ROWS_MOST && ROWS(waveform) <= VIDEO_ROWS_MOST && ROWS(vector) <= VIDEO_ROWS_MOST &&
               ROWS(extended) <= VIDEO_ROWS_MOST && ROWS(trace) <= VIDEO_ROWS_MOST,
               "the lists and pages of this camera do not scroll");
#if VIDEO_HAS_MARKERS
_Static_assert(ROWS(choices) == VIDEO_CHOICES + 1u && ROWS(users) == VIDEO_USERS, "a row for each");
#endif

const struct video_page_rows video_pages[VIDEO_ROW_PAGES] DATA = {
    [VIDEO_PAGE_FIRST] = {"", first, ROWS(first)}, /* its tab has the name of the entry */
    [VIDEO_PAGE_WAVEFORM] = {"Waveform Settings", waveform, ROWS(waveform)},
    [VIDEO_PAGE_VECTOR] = {"Vectorscope Settings", vector, ROWS(vector)},
    [VIDEO_PAGE_EXTENDED] = {"Extended Settings", extended, ROWS(extended)}, /* the name of its tab */
    [VIDEO_PAGE_TRACE] = {"Trace and Lines", trace, ROWS(trace)},
#ifdef R5_QUICK_ROW
    [VIDEO_PAGE_TOUCH] = {"Button and Touch", touch, ROWS(touch)},
#endif
#ifdef R5_FALSE_COLOR
    [VIDEO_PAGE_FALSE_COLOR] = {"False Color", false_color, ROWS(false_color)},
#endif
#if VIDEO_HAS_MARKERS
    [VIDEO_PAGE_MARKERS] = {"Markers", markers, ROWS(markers)},
    [VIDEO_PAGE_CENTER] = {"Center Marker", center, ROWS(center)},
    [VIDEO_PAGE_FRAMES] = {"Frames and Masks", frames, ROWS(frames)},
    [VIDEO_PAGE_USERS] = {"User Markers", users, ROWS(users)},
    [VIDEO_PAGE_USER] = {"", user, ROWS(user)}, /* the name of the row that opens it, as the last one */
    [VIDEO_PAGE_USER_SIZE] = {"Marker Size", user_size, ROWS(user_size)},
    [VIDEO_PAGE_USER_PLACE] = {"Marker Position", user_place, ROWS(user_place)},
    [VIDEO_PAGE_CHOICES] = {"", choices, ROWS(choices)},
#endif
};

#ifdef VIDEO_COUNTED_KINDS
/* Rows that do nothing while the processor makes the diagram: it counts whole pictures, each one alone */
CODE static const char *counted_grey(uint32_t setting)
{
    static const char waveform_only[] DATA = "Set WFM Function to Waveform Monitor to use this function.";
    static const char vector_only[] DATA = "Set WFM Function to Vectorscope to use this function.";
    static const char not_counted[] DATA = "Not available for Histogram and CIE Diagram.";
    if (video_setting_chosen(VIDEO_SET_SCOPE_KIND) <= VIDEO_KIND_VECTOR)
        return 0;
    if (setting == VIDEO_SET_WAVEFORM_GAIN || setting == VIDEO_SET_WAVEFORM_LEVEL || setting == VIDEO_NUMBER)
        return waveform_only;
    if (setting == VIDEO_SET_VECTOR_GAIN)
        return vector_only;
    return setting == VIDEO_SET_TRACE_ATTACK || setting == VIDEO_SET_TRACE_PERSISTENCE ? not_counted : 0;
}
#endif

#if VIDEO_HAS_MARKERS
/* 1: this setting or number stands on the pages of a user marker, as that of marker 1 */
CODE static uint32_t of_first_user(uint32_t kind, uint32_t n)
{
    if (kind == VIDEO_TYPED)
        return n >= VIDEO_MARKER_USER && n < VIDEO_MARKER_USER_2;
    return (kind == 0u || kind == VIDEO_LONG) && n >= VIDEO_SET_USER_COLOUR && n < VIDEO_SET_USER_2;
}

/* The place of a user marker has two pairs of numbers, one for each method, and the page shows the one that counts */
CODE uint32_t video_row_for(uint32_t setting, uint32_t user)
{
    const uint32_t kind = VIDEO_KIND(setting), n = setting - kind;
    if (!of_first_user(kind, n))
        return setting;
    if (kind != VIDEO_TYPED)
        return setting + user * VIDEO_SET_OF_USER;
    const uint32_t corner = (n == VIDEO_MARKER_X || n == VIDEO_MARKER_Y) &&
                            video_setting_chosen(VIDEO_SET_USER_PLACE + user * VIDEO_SET_OF_USER) == MARKERS_UPPER_LEFT;
    return setting + user * VIDEO_MARKER_OF_USER + (corner ? VIDEO_MARKER_LEFT - VIDEO_MARKER_X : 0u);
}

CODE uint32_t video_row_shows(uint32_t setting)
{
    if (VIDEO_KIND(setting) == VIDEO_LONG)
        return setting - VIDEO_LONG;
    if (VIDEO_KIND(setting) == VIDEO_USER)
        return VIDEO_SET_USER_COLOUR + (setting - VIDEO_USER) * VIDEO_SET_OF_USER;
    return setting == VIDEO_OPENS + VIDEO_PAGE_CENTER ? VIDEO_SET_MARKER_CENTER : VIDEO_NOTHING;
}

/* Why a number of a user marker counts for nothing now, or 0. "n" is that of marker 1, "list" the first setting of this marker */
CODE static const char *user_number_grey(uint32_t n, uint32_t list)
{
    static const char pixel[] DATA = "Set Size Method to Pixel to use this function.";
    static const char magnified[] DATA = "Set Size Method to Ref. Area & Magn. to use this function.";
    static const char method[] DATA = "Set Size Method to Ref. Area & Ratio to use this function.";
    static const char custom[] DATA = "Set Aspect Ratio to Custom to use this function.";
    static const char place[] DATA = "Set Position Method to Center Coordinates to use this function.";
    const uint32_t size = video_setting_chosen(list + VIDEO_SET_USER_SIZE - VIDEO_SET_USER_COLOUR);
    if (n == VIDEO_MARKER_WIDTH || n == VIDEO_MARKER_HEIGHT)
        return size == MARKERS_PIXEL ? 0 : pixel;
    if (n == VIDEO_MARKER_MAGNIFICATION)
        return size == MARKERS_AREA_MAGNIFIED ? 0 : magnified;
    if (n >= VIDEO_MARKER_X)
        return video_setting_chosen(list + VIDEO_SET_USER_PLACE - VIDEO_SET_USER_COLOUR) <= MARKERS_UPPER_LEFT ? 0 : place;
    if (size != MARKERS_AREA_RATIO)
        return method;
    return video_setting_chosen(list + VIDEO_SET_USER_RATIO - VIDEO_SET_USER_COLOUR) == MARKERS_CUSTOM ? 0 : custom;
}

CODE static const char *typed_grey(uint32_t n)
{
    static const char custom[] DATA = "Set Marker Aspect Ratio to Custom to use this function.";
    uint32_t list = VIDEO_SET_USER_COLOUR;
    if (n < VIDEO_MARKER_USER)
        return video_setting_chosen(VIDEO_SET_MARKER_RATIO) == MARKERS_CUSTOM ? 0 : custom;
    for (; n >= VIDEO_MARKER_USER_2; n -= VIDEO_MARKER_OF_USER)
        list += VIDEO_SET_OF_USER;
    return user_number_grey(n, list);
}

/* The same for a row that chooses from a list */
CODE static const char *marker_grey(uint32_t setting)
{
    static const char colour[] DATA = "Set Color to Yellow or another color to use this function.";
    static const char area[] DATA = "Set Size Method to one with Ref. Area to use this function.";
    static const char method[] DATA = "Set Size Method to Ref. Area & Ratio to use this function.";
    if (setting == VIDEO_SET_MARKER_CENTER_TYPE)
        return video_setting_chosen(VIDEO_SET_MARKER_CENTER) ? 0 : colour;
    uint32_t n = setting >= VIDEO_LONG ? setting - VIDEO_LONG : setting, list = VIDEO_SET_USER_COLOUR;
    if (n < VIDEO_SET_USER_COLOUR || n >= VIDEO_SET_SCOPE_TAP)
        return 0;
    for (; n >= VIDEO_SET_USER_2; n -= VIDEO_SET_OF_USER)
        list += VIDEO_SET_OF_USER;
    const uint32_t size = video_setting_chosen(list + VIDEO_SET_USER_SIZE - VIDEO_SET_USER_COLOUR);
    if (n == VIDEO_SET_USER_AREA)
        return size == MARKERS_PIXEL ? area : 0;
    return n == VIDEO_SET_USER_RATIO && size != MARKERS_AREA_RATIO ? method : 0;
}
#endif

/* Asked on Canon's GUI task each time a page is shown or a value was taken */
CODE const char *video_row_grey(uint32_t setting)
{
#ifndef R5_PLAYBACK
    static const char movies[] DATA = "Not available in photo mode.";
#endif
#if defined(R5_SINGLE_PASS) && !defined(R5_PLAYBACK)
    static const char held[] DATA = "Switch the camera off and on to use this function.";
#endif
    static const char gain[] DATA = "Set Gain to 2x or 4x to use this function.";
    static const char type[] DATA = "Set Type to Select Line to use this function.";
    static const char size[] DATA = "Set Size to Normal or 2x to use this function.";
    static const char vector_gain[] DATA = "Set Gain to 1x or 2x to use this function.";
#if defined(R5_SINGLE_PASS) && !defined(R5_PLAYBACK) /* with diagrams in playback these rows switch that one too, and it needs no unit */
#ifdef VIDEO_COUNTED_KINDS
    const uint32_t of_unit = video_setting_chosen(VIDEO_SET_SCOPE_KIND) <= VIDEO_KIND_VECTOR; /* the processor's need no unit */
#else
    const uint32_t of_unit = 1u;
#endif
    if (of_unit && setting <= VIDEO_SET_SCOPE_FINDER && scopes_state.hindered == SCOPES_HELD)
        return held;
#endif
#ifdef VIDEO_COUNTED_KINDS
    const char *const counted = counted_grey(setting);
    if (counted)
        return counted;
#endif
    static const char waveforms[] DATA = "Set WFM Function to Waveform Monitor to use this function.";
    static const char colours[] DATA = "Set Show on to LCD or VF to use this function.";
#if VIDEO_HAS_MARKERS
    if (VIDEO_KIND(setting) == VIDEO_TYPED)
        return typed_grey(setting - VIDEO_TYPED);
    if ((setting >= VIDEO_SET_MARKER_CENTER && setting < VIDEO_SET_SCOPE_TAP) || VIDEO_KIND(setting) == VIDEO_LONG)
        return marker_grey(setting);
#endif
    if (setting == VIDEO_SET_COLOUR_LEVELS || setting == VIDEO_SET_COLOUR_KEY)
        return video_setting_chosen(VIDEO_SET_FALSE_COLOR) ? 0 : colours;
    if (setting == VIDEO_SET_WAVEFORM_LINES)
        return video_setting_chosen(VIDEO_SET_SCOPE_KIND) ? waveforms : 0;
    if (setting <= VIDEO_SET_SCOPE_FINDER)
#ifdef R5_PLAYBACK /* there they switch the diagram over a photo */
        return 0;
#else
        return scopes_state.hindered == SCOPES_PHOTOS ? movies : 0;
#endif
    if (setting == VIDEO_NUMBER)
        return video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE) == VIDEO_TYPE_ONE_LINE ? 0 : type;
    if (setting == VIDEO_SET_WAVEFORM_SIDE || setting == VIDEO_SET_VECTOR_SIDE)
        return video_setting_chosen(setting == VIDEO_SET_VECTOR_SIDE ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) == VIDEO_FULLSCREEN ? size : 0;
    if (setting == VIDEO_SET_VECTOR_SIZE) /* scopes_look.c: eight times in all */
        return !CIE_CHOSEN && video_setting_chosen(VIDEO_SET_VECTOR_GAIN) == VIDEO_GAIN_FOUR ? vector_gain : 0;
    return setting == VIDEO_SET_WAVEFORM_LEVEL && video_setting_chosen(VIDEO_SET_WAVEFORM_GAIN) == VIDEO_GAIN_NONE ? gain : 0;
}
