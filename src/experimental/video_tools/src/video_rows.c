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
static const char kinds[][VIDEO_WORDS_BYTES] DATA = {"Waveform Monitor", "Vectorscope"};
static const char opacities[][VIDEO_WORDS_BYTES] DATA = {"Standard (60%)", "100%", "80%", "60%", "40%", "20%"};
static const char sizes[][VIDEO_WORDS_BYTES] DATA = {"Normal", "2x", "Fullscreen"};
static const char sides[][VIDEO_WORDS_BYTES] DATA = {"Right", "Left"};
static const char types[][VIDEO_WORDS_BYTES] DATA = {"Line", "Line+Spot", "Select Line", "RGB", "YPbPr"};
static const char vector_types[][VIDEO_WORDS_BYTES] DATA = {"Normal", "Spot"};
static const char gains[][VIDEO_WORDS_BYTES] DATA = {"1x", "2x", "4x"};
static const char histograms[][VIDEO_WORDS_BYTES] DATA = {"Hide with Scope", "Show"};
static const char attacks[][VIDEO_WORDS_BYTES] DATA = {"Normal", "High", "Max"};
static const char persistences[][VIDEO_WORDS_BYTES] DATA = {"Off", "Short", "Long"};
#ifdef R5_QUICK_ROW
static const char taps[][VIDEO_WORDS_BYTES] DATA = {"Off", "2x", "2x and Fullscreen"};
static const char buttons[][VIDEO_WORDS_BYTES] DATA = {"DOF button", "SET button", "Magnify button"};
#endif
static const char levels[][VIDEO_WORDS_BYTES] DATA = {"0%", "15%", "30%", "45%", "50%", "60%", "75%"};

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
    {VIDEO_OPENS + VIDEO_PAGE_TRACE, "Trace and Lines", 0},
    {VIDEO_SET_CANON_HISTOGRAM, "Canon Histogram", histograms},
#ifdef R5_FALSE_COLOR_KEY
    {VIDEO_SET_COLOUR_KEY, "False Color Key", on_off},
#endif
#if defined(R5_MARKERS) && R5_MARKERS
    {VIDEO_SET_MARKERS, "Markers", on_off},
#endif
#ifdef R5_QUICK_ROW
    {VIDEO_OPENS + VIDEO_PAGE_TOUCH, "Button and Touch", 0},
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
#define ROWS(rows) (sizeof rows / sizeof *rows)
_Static_assert(ROWS(first) <= VIDEO_ROWS_MOST && ROWS(waveform) <= VIDEO_ROWS_MOST && ROWS(vector) <= VIDEO_ROWS_MOST &&
               ROWS(extended) <= VIDEO_ROWS_MOST && ROWS(trace) <= VIDEO_ROWS_MOST,
               "the lists and pages of this camera do not scroll");

const struct video_page_rows video_pages[VIDEO_ROW_PAGES] DATA = {
    [VIDEO_PAGE_FIRST] = {"", first, ROWS(first)}, /* its tab has the name of the entry */
    [VIDEO_PAGE_WAVEFORM] = {"Waveform Settings", waveform, ROWS(waveform)},
    [VIDEO_PAGE_VECTOR] = {"Vectorscope Settings", vector, ROWS(vector)},
    [VIDEO_PAGE_EXTENDED] = {"Extended Settings", extended, ROWS(extended)}, /* the name of its tab */
    [VIDEO_PAGE_TRACE] = {"Trace and Lines", trace, ROWS(trace)},
#ifdef R5_QUICK_ROW
    [VIDEO_PAGE_TOUCH] = {"Button and Touch", touch, ROWS(touch)},
#endif
};

/* Asked on Canon's GUI task each time a page is shown or a value was taken */
CODE const char *video_row_grey(uint32_t setting)
{
    static const char movies[] DATA = "Not available in photo mode.";
    static const char gain[] DATA = "Set Gain to 2x or 4x to use this function.";
    static const char type[] DATA = "Set Type to Select Line to use this function.";
    static const char size[] DATA = "Set Size to Normal or 2x to use this function.";
    static const char vector_gain[] DATA = "Set Gain to 1x or 2x to use this function.";
    if (setting <= VIDEO_SET_SCOPE_FINDER)
        return scopes_state.hindered == SCOPES_PHOTOS ? movies : 0;
    if (setting == VIDEO_NUMBER)
        return video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE) == VIDEO_TYPE_ONE_LINE ? 0 : type;
    if (setting == VIDEO_SET_WAVEFORM_SIDE || setting == VIDEO_SET_VECTOR_SIDE)
        return video_setting_chosen(setting == VIDEO_SET_VECTOR_SIDE ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) == VIDEO_FULLSCREEN ? size : 0;
    if (setting == VIDEO_SET_VECTOR_SIZE) /* scopes_look.c: eight times in all */
        return video_setting_chosen(VIDEO_SET_VECTOR_GAIN) == VIDEO_GAIN_FOUR ? vector_gain : 0;
    return setting == VIDEO_SET_WAVEFORM_LEVEL && video_setting_chosen(VIDEO_SET_WAVEFORM_GAIN) == VIDEO_GAIN_NONE ? gain : 0;
}
