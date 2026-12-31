/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The camera with its live picture in movie mode, for the whole quick row: Canon's window system with a small model of its dialogs, fingers, keys, the
 * depth-of-field button, and what is seen. All C files of the row and of the settings are the real ones. One file of a test program includes it.
 *
 * Canon calls a timer at the next tick; with timers_late it does not come until that is false again. */
#ifndef VIDEO_TOOLS_LIVE_SCREEN_H
#define VIDEO_TOOLS_LIVE_SCREEN_H
#include "support/dialog_words.h"
#include "support/live_dialog_canon.h"
#include "support/quick_row_canon.h"
#include "support/touches.h"

#include <algorithm>
#include <memory>
#include <set>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_panel.h"
#include "video_settings.h"
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;

/* The pages of the menu, and the page of the user without any sign */
class OtherScreens {
public:
    MOCK_METHOD(void, open_page, ());
    uint32_t clean = 0u;     /* the live picture without any sign */
    uint32_t busy = 0u;      /* a page of the menu is open or opens */
    uint32_t busy_after = 0u; /* it begins to open after so many questions, 0: not */
    uint32_t page = 0u;
    uint32_t lines = 1080u;  /* of the movie size */
    static inline OtherScreens *now = nullptr;
    OtherScreens() { now = this; }
};

using Place = std::vector<uint32_t>; /* left, top, width, height */

struct SeenButton {
    std::string words;
    Place at;
    uint32_t colour, edge;
    bool bar; /* the yellow bar below it */
};
struct SeenDialog {
    uint32_t display = 0u;
    bool drawn = false;
    std::vector<SeenButton> buttons;
    std::vector<Place> grounds;
};

class LiveScreen : public Touches {
public:
    static constexpr uint32_t NUMBER = 700u + LIVE_QUICK_ROW, TAG = 0xE0D12340u, MODEL = 0x4000u, BUTTON = 0x720000u, LIVE_DIALOG = 0x45180000u, HEAD = 19u;
    static constexpr uint32_t LIVE_VIEW_ENDS = 0x804u, SECOND = 50u;
    static constexpr uint32_t BRIGHT = 0x4000005Au, USUAL = 0x40000019u, SOLID = 0x40000002u; /* colours of a button in Canon's table */

    LiveScreen()
    {
        canon_memory().clear();
        scopes_state = {};
        video_choice_state = {};
        video_settings_state = {};
        quick_row_state = {};
        quick_touch_state = {};
        quick_keys_state = {};
        quick_drag_state = {};
        quick_menu_state = {};
        quick_line_state = {};
        quick_hold_state = {};
        quick_tap_state = {};
        quick_hint_state = {};
        video_panel_state = {};
        video_setting_choose(VIDEO_SET_QUICK_HINT, VIDEO_OFF); /* test_quick_hint.cpp has it */
        CanonMemory &m = canon_memory();
        m[CANON_LIVE_VIEW_DIALOG] = LIVE_DIALOG;
        m[CANON_DIALOG_TAG] = TAG;
        m[CANON_DOF_BUTTON] = BUTTON;
        m[CANON_GUI_TIMERS] = WindowSystem::QUEUE;
        m[CANON_DIALOGS + 4u * LIVE_DIALOG_MODEL] = MODEL;
        const uint32_t model[HEAD] = {1u, 1u | 3u << 16, 20u, 0x77u, 0x78u, 0x79u, 0x7Au, 52u, 720u << 16, 480u | 7u << 16, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u};
        for (uint32_t i = 0u; i < HEAD; ++i)
            m[CANON_DIALOGS + MODEL + 4u * i] = model[i];
        behave();
    }

    /* ---- the worker, and the parts of R Mod around it ---- */
    LiveScreen &tick(uint32_t count = 1u)
    {
        while (count--) {
            for (size_t n = timers_late ? 0u : windows.timers.size(); n; --n)
                windows.run_timer();
            video_settings_use();
            make_diagram(std::min(word(CANON_GUI_DISPLAY), 1u));
            quick_row_step();
        }
        return *this;
    }
    LiveScreen &settle() { return tick(20u); }
    bool timers_late = false;
    bool refuses = false; /* Canon makes no dialog */

    static uint32_t &word(uint32_t address) { return canon_memory()[address]; }
    static uint32_t chosen(uint32_t setting) { return video_setting_chosen(setting); }

    /* ---- what is seen ---- */
    std::map<uint32_t, SeenDialog> dialogs; /* by Canon's address */
    uint32_t made = 0u;
    const SeenDialog *there() const
    {
        for (const auto &d : dialogs)
            if (d.second.drawn)
                return &d.second;
        return nullptr;
    }
    std::vector<std::string> buttons() const
    {
        return named([](const SeenButton &) { return true; });
    }
    std::vector<std::string> bright() const
    {
        return named([](const SeenButton &b) { return b.colour == BRIGHT; });
    }
    std::vector<std::string> marked() const
    {
        return named([](const SeenButton &b) { return b.bar; });
    }
    bool has(const std::string &words) const
    {
        const auto all = buttons();
        return std::find(all.begin(), all.end(), words) != all.end();
    }
    const SeenButton &button(const std::string &words) const
    {
        static const SeenButton none = {"", {0u, 0u, 0u, 0u}, 0u, 0u, false};
        if (there())
            for (const SeenButton &b : there()->buttons)
                if (b.words == words)
                    return b;
        ADD_FAILURE() << "there is no button " << words;
        return none;
    }
    /* Left, top, width and height of the diagram, in points of the display */
    static Place diagram()
    {
        uint32_t size[2];
        scopes_look_size(&scopes_state.plan, size);
        return {scopes_state.plan.layer[8], scopes_state.plan.layer[9], size[0], size[1]};
    }
    /* Its middle, in the steps of a finger */
    static Spot middle()
    {
        const Place d = diagram();
        return {(d[0] + d[2] / 2u) * 720u / 1024u, (d[1] + d[3] / 2u) * 480u / 682u};
    }

    /* ---- fingers ---- */
    std::vector<uint32_t> tap(Spot at)
    {
        tick();
        const std::vector<uint32_t> got = {touch(DOWN, at), touch(UP, at)};
        settle();
        return got;
    }
    LiveScreen &press(const std::vector<std::string> &names)
    {
        for (const std::string &name : names) {
            const Place at = button(name).at;
            EXPECT_EQ(tap({at[0] + at[2] / 2u, at[1] + at[3] / 2u}), (std::vector<uint32_t>{1u, 1u})) << name;
        }
        return *this;
    }
    LiveScreen &open() { return settle().press({"Scope"}); }
    /* A finger from here over these points, each for a while. 1: ours all the time, 0: Canon's */
    uint32_t drag(Spot start, const std::vector<Spot> &way, bool ends = true)
    {
        std::set<uint32_t> got = {touch(DOWN, start)};
        tick();
        for (const Spot &point : way) {
            got.insert(touch(MOVED, point));
            tick(6u);
        }
        if (ends)
            got.insert(touch(UP, way.empty() ? start : way.back()));
        tick(6u);
        EXPECT_EQ(got.size(), 1u) << "Canon gets a part of a touch";
        return *got.begin();
    }

    /* ---- keys ---- */
    uint32_t dialog() const { return dialogs.empty() ? 0u : dialogs.begin()->first; }
    /* A dial comes as an event of the dialog, SET and the joystick as a code below 256 through the hook. 1: Canon gets it */
    uint32_t event(uint32_t number)
    {
        if (number > 255u)
            return handler(dialog(), 0u, number, 0u, 0u);
        const uint32_t slot[4] = {0u, number, number == last_code ? 1u : 0u /* a repeat */, 1u};
        last_code = number;
        return !quick_touch_take(slot);
    }
    std::vector<uint32_t> events(const std::vector<uint32_t> &numbers)
    {
        std::vector<uint32_t> out;
        for (const uint32_t number : numbers)
            out.push_back(event(number));
        return out;
    }
    /* Keys as Canon's GUI gives them to the dialog, the worker after each. 1: goes on to Canon */
    std::vector<uint32_t> key(const std::vector<uint32_t> &numbers)
    {
        std::vector<uint32_t> out;
        for (const uint32_t number : numbers) {
            out.push_back(event(number));
            tick();
        }
        settle();
        return out;
    }
    /* Canon removes the dialog by itself */
    uint32_t canon_removes_it()
    {
        const uint32_t gone = dialog(), answer = event(LIVE_VIEW_ENDS);
        dialogs.erase(gone);
        word(gone) = 0u;
        return answer;
    }
    LiveScreen &level(uint32_t value) /* of the depth-of-field button */
    {
        word(BUTTON + 0xE0u) = value << 24;
        return *this;
    }
    LiveScreen &hold(uint32_t ticks = SECOND + 2u)
    {
        level(0u).tick(2u).level(1u).tick(ticks);
        return level(0u).settle();
    }
    LiveScreen &finder(uint32_t on = VIDEO_ON)
    {
        video_setting_choose(VIDEO_SET_SCOPE_FINDER, on);
        word(CANON_GUI_DISPLAY) = 1u;
        return settle().hold();
    }

    ::testing::NiceMock<WindowSystem> windows;
    ::testing::NiceMock<CanonKeys> canon;
    ::testing::NiceMock<OtherScreens> others;

private:
    live_dialog_handler handler = nullptr;
    uint32_t last_code = 0u;

    template <typename Which> std::vector<std::string> named(Which which) const
    {
        std::vector<std::string> out;
        if (there())
            for (const SeenButton &b : there()->buttons)
                if (which(b))
                    out.push_back(b.words);
        return out;
    }
    /* As scopes.c does it: the plan of what is chosen for this display */
    static void make_diagram(uint32_t display)
    {
        const uint32_t vector = video_setting_used(VIDEO_SET_SCOPE_KIND), type = video_setting_used(VIDEO_SET_WAVEFORM_TYPE);
        scopes_state.scope = vector ? SCOPES_VECTORSCOPE : type >= VIDEO_TYPE_RGB ? SCOPES_PARADE : SCOPES_WAVEFORM;
        scopes_state.shown = video_setting_used(VIDEO_SET_SCOPE_REAR + display) == VIDEO_ON && scopes_plan_make(scopes_state.scope, 2048u, 1080u, &scopes_state.plan);
        if (scopes_state.shown)
            scopes_look(&scopes_state.plan, scopes_state.scope, display);
    }
    void behave()
    {
        using ::testing::_;
        ON_CALL(windows, create(_, _, _, _, _)).WillByDefault([this](uint32_t, uint32_t, live_dialog_handler event, uint32_t number, uint32_t) { return create(event, number); });
        ON_CALL(windows, place(_, _)).WillByDefault([this](uint32_t d, uint32_t display) { known(d).display = display; });
        ON_CALL(windows, show(_)).WillByDefault([this](uint32_t d) { known(d); });
        ON_CALL(windows, draw(_)).WillByDefault([this](uint32_t d) { known(d).drawn = true; });
        ON_CALL(windows, destroy(_)).WillByDefault([this](uint32_t d) {
            known(d);
            dialogs.erase(d);
            word(d) = 0u;
        });
    }
    SeenDialog &known(uint32_t d)
    {
        EXPECT_EQ(dialogs.count(d), 1u) << "no dialog: Canon stops the camera";
        return dialogs[d];
    }
    uint32_t create(live_dialog_handler event, uint32_t number)
    {
        EXPECT_EQ(number, +NUMBER);
        EXPECT_TRUE(dialogs.empty()) << "a second dialog";
        if (refuses)
            return 0u;
        handler = event;
        const uint32_t d = 0x45190000u + 0x100u * ++made;
        word(d) = TAG;
        word(d + 8u) = NUMBER;
        word(d + 0x54u) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(event));
        dialogs[d] = read_dialog();
        return d;
    }
    static Place place_of(const DialogItem &i) { return {static_cast<uint32_t>(i.x), static_cast<uint32_t>(i.y), i.w, i.h}; }
    /* What Canon draws from the description */
    static SeenDialog read_dialog()
    {
        const uint32_t *words = quick_row_state.resource, bytes = dialog_bytes(words, HEAD);
        EXPECT_LE(bytes, sizeof quick_row_state.resource);
        SeenDialog out;
        for (const DialogItem &i : dialog_items(words, bytes, HEAD)) {
            if (i.kind == 14u)
                write_on(out, i, i.at(9u).text());
            else if (i.kind == 1u)
                write_on(out, i, i.at(0x0Eu).value() == 0x40000623u ? "Scope" : i.at(0x0Eu).value() == 0x40000750u ? "Close" : "another picture");
            else if (i.properties.count(0x0Du))
                out.buttons.push_back({"", place_of(i), i.at(0x10u).value(), i.at(0x11u).value(), false});
            else if (i.at(0x11u).value() == 0x40000002u)
                out.grounds.push_back(place_of(i));
            else if (!out.buttons.empty())
                out.buttons.back().bar = true;
        }
        return out;
    }
    /* Two lines on one button are one name: "Wave-" and "form" */
    static void write_on(SeenDialog &out, const DialogItem &i, const std::string &text)
    {
        if (out.buttons.empty())
            return;
        SeenButton &b = out.buttons.back();
        EXPECT_TRUE(place_of(i)[0] >= b.at[0] && place_of(i)[1] >= b.at[1]) << text;
        if (!b.words.empty() && b.words.back() == '-')
            b.words.pop_back();
        else if (!b.words.empty())
            b.words += " ";
        b.words += text;
    }
};

extern "C" {
uint32_t live_table_ready(void) { return 1u; }
uint32_t live_table_in_use(void) { return 1u; }
uint32_t live_table_number(uint32_t owner) { return 700u + owner; }
void live_table_put(uint32_t, const uint32_t *) {}
uint32_t video_movie_lines(void) { return OtherScreens::now->lines; }
uint32_t scopes_clean_page(void) { return OtherScreens::now->clean; }
uint32_t video_page_busy(void)
{
    OtherScreens &o = *OtherScreens::now;
    if (o.busy_after && !--o.busy_after) {
        o.busy = 1u;
        return 0u;
    }
    return o.busy;
}
uint32_t video_page_open(void) { return OtherScreens::now->page; }
void video_page_from_row(void) { OtherScreens::now->open_page(); }
}
#endif
