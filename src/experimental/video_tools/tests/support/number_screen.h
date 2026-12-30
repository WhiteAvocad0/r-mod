/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The screen of the camera with the page for a number, for a test: Canon's functions behind video_page_api and video_number_api, and those of
 * video_page.c and video_settings.c that video_number_page.c calls. It keeps what is seen, and fails the test where Canon would stop the camera or
 * show something wrong. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_NUMBER_SCREEN_H
#define VIDEO_TOOLS_NUMBER_SCREEN_H
#include "support/canon_memory.h"

#include <set>
#include <string>

extern "C" {
#include "video_line.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_settings.h"
}

class NumberScreen {
public:
    static constexpr uint32_t kPage = 0x4402, kDialog = 0x45180000;
    static constexpr uint32_t kDigitFunction = 0xE0C00011, kArrowFunction = 0xE0C00021, kButtonFunction = 0xE0C00001;

    /* What Canon's functions say about a finger */
    MOCK_METHOD(uint32_t, finger, (uint32_t function, uint32_t focus, uint32_t item, uint32_t action));
    MOCK_METHOD(uint32_t, arrow, (uint32_t function, uint32_t action));

    bool touch = true;     /* touch is switched on in the camera */
    bool refuses = false;  /* Canon makes no page */
    uint32_t line = VIDEO_LINE_MIDDLE; /* the line that is chosen */
    uint32_t chosen = 0;   /* how often one was chosen */

    /* the page while it is there */
    bool there = false, shown = false;
    std::vector<std::vector<uint32_t>> frames;
    std::vector<std::vector<uint32_t>> targets;
    std::set<uint32_t> hidden;
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> places;
    std::map<uint32_t, uint32_t> looks;
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> numbers; /* item, property */
    std::map<uint32_t, std::string> texts;
    std::string title;
    uint32_t focus = 0, draws = 0, colours = 0;
    std::vector<std::string> steps; /* the calls whose order counts */

    NumberScreen() { now = this; }
    ~NumberScreen()
    {
        now = nullptr;
        video_page_state = {};
        canon_memory().clear();
    }
    static inline NumberScreen *now = nullptr;

    uint32_t event(uint32_t number, uint32_t a = 0, uint32_t b = 0) { return on_event(number, a, b); }
    void canon_closes_it() { remove(); }

    /* ---- what the C code calls ---- */
    uint32_t make(uint32_t n, video_page_event event, void (*end)(void), uint32_t *dialog)
    {
        EXPECT_EQ(n, static_cast<uint32_t>(VIDEO_PAGE_NUMBER));
        if (refuses)
            return 0;
        steps.push_back("make");
        there = true;
        on_event = event;
        on_end = end;
        video_page_state.page[n] = kPage;
        *dialog = kDialog;
        return kPage;
    }
    void remove()
    {
        steps.push_back("remove");
        on_end();
        EXPECT_EQ(video_page_state.page[VIDEO_PAGE_NUMBER], 0u) << "the page counts as open";
        there = shown = false;
    }
    void see(uint32_t of) const /* Canon stops the camera when a page or dialog is gone */
    {
        EXPECT_TRUE(there && (of == kPage || of == kDialog)) << "no such page: " << of;
    }

private:
    video_page_event on_event = nullptr;
    void (*on_end)(void) = nullptr;
};

#define SCREEN (*NumberScreen::now)

extern "C" {
struct video_page_state video_page_state;
#ifdef R5_MARKERS
struct video_settings_state video_settings_state; /* only its count is used here */
#endif

const struct video_page_api video_page_api = [] {
    struct video_page_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.title = [](uint32_t page, uint32_t text) {
        SCREEN.see(page);
        EXPECT_EQ(text, CANON_TEXT_ID_BATTERY_INFO);
        SCREEN.steps.push_back("title");
    };
    api.touch_fields = [](uint32_t page, const struct video_page_touch *fields, uint32_t count) {
        SCREEN.see(page);
        EXPECT_TRUE(!fields && !count);
        SCREEN.steps.push_back("ready");
    };
    api.show = [](uint32_t page) {
        SCREEN.see(page);
        SCREEN.shown = true;
        SCREEN.steps.push_back("show");
    };
    api.remove = [](uint32_t page) {
        SCREEN.see(page);
        SCREEN.remove();
    };
    api.draw = [](uint32_t dialog) {
        SCREEN.see(dialog);
        ++SCREEN.draws;
    };
    api.visible = [](uint32_t dialog, uint32_t item, uint32_t visible) {
        SCREEN.see(dialog);
        if (visible)
            SCREEN.hidden.erase(item);
        else
            SCREEN.hidden.insert(item);
    };
    api.touch_state = [](uint32_t dialog, uint32_t kind, uint32_t *state, uint32_t bytes, const struct video_page_touch *, uint32_t count) {
        SCREEN.see(dialog);
        EXPECT_EQ(bytes, 24u);
        EXPECT_EQ(count, 8u);
        EXPECT_EQ(std::vector<uint32_t>(state, state + 6), std::vector<uint32_t>(6)) << "Canon takes what is left there for its own";
        state[0] = 1;
        state[5] = kind == 16 ? NumberScreen::kDigitFunction : kind == 9 ? NumberScreen::kArrowFunction : NumberScreen::kButtonFunction;
        SCREEN.steps.push_back("touch " + std::to_string(kind));
    };
    api.touch_more = [](uint32_t dialog, const struct video_page_touch *targets, uint32_t count) {
        SCREEN.see(dialog);
        for (uint32_t i = 0; i < count; ++i)
            SCREEN.targets.push_back({targets[i].item, targets[i].kind, targets[i].zero});
        SCREEN.steps.push_back("touch more");
    };
    api.lock = [] { SCREEN.steps.push_back("lock"); };
    api.hold = [] { SCREEN.steps.push_back("hold"); };
    api.unlock = [] { SCREEN.steps.push_back("unlock"); };
    api.resume = [] { SCREEN.steps.push_back("resume"); };
    return api;
}();

const struct video_number_api video_number_api = [] {
    struct video_number_api api = {};
    api.finger = [](uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state) {
        EXPECT_EQ(state[5], function);
        return SCREEN.finger(function, focus, item, action);
    };
    api.arrow = [](uint32_t function, uint32_t action, uint32_t *state) {
        EXPECT_EQ(state[5], function);
        return SCREEN.arrow(function, action);
    };
    api.frames = [](uint32_t page, uint32_t(*frames)[4], uint32_t count) {
        SCREEN.see(page);
        for (uint32_t i = 0; i < count; ++i)
            SCREEN.frames.emplace_back(frames[i], frames[i] + 4);
        SCREEN.steps.push_back("frames");
    };
    api.focus = [](uint32_t page, uint32_t item) {
        SCREEN.see(page);
        SCREEN.focus = item;
        SCREEN.steps.push_back("focus");
    };
    api.touch_is_on = [] { return static_cast<uint32_t>(SCREEN.touch); };
    api.only_touch = [](uint32_t dialog, const struct video_number_pair *items, uint32_t count) {
        SCREEN.see(dialog);
        for (uint32_t i = 0; i < count; ++i) {
            EXPECT_EQ(items[i].how, 1u);
            if (!SCREEN.touch)
                SCREEN.hidden.insert(items[i].item);
        }
        SCREEN.steps.push_back("only touch");
    };
    api.look = [](uint32_t dialog, uint32_t item, uint32_t free) {
        SCREEN.see(dialog);
        SCREEN.looks[item] = free;
    };
    api.move = [](uint32_t dialog, uint32_t x, uint32_t y, uint32_t item) {
        SCREEN.see(dialog);
        SCREEN.places[item] = {x, y};
    };
    return api;
}();

uint32_t video_page_make(uint32_t n, video_page_event event, void (*end)(void), uint32_t *dialog)
{
    return SCREEN.make(n, event, end, dialog);
}
void video_page_colours(void) { ++SCREEN.colours; } /* test_video_page.cpp tries it */
uint32_t video_page_dialog(uint32_t n)
{
    return video_page_state.page[n] ? NumberScreen::kDialog : 0u;
}
void video_page_over(uint32_t n)
{
    video_page_state.page[n] = 0;
}
void video_page_title(uint32_t page, const char *words)
{
    SCREEN.see(page);
    SCREEN.title = words;
}
void video_page_text(uint32_t dialog, uint32_t item, uint32_t property, const char *text)
{
    SCREEN.see(dialog);
    EXPECT_EQ(property, 0x0Bu);
    SCREEN.texts[item] = text;
}
void video_page_number(uint32_t dialog, uint32_t item, uint32_t property, uint32_t value)
{
    SCREEN.see(dialog);
    SCREEN.numbers[{item, property}] = value;
}
uint32_t video_line(void)
{
    return SCREEN.line;
}
void video_line_choose(uint32_t part)
{
    SCREEN.line = part;
    ++SCREEN.chosen;
}
}
#endif
