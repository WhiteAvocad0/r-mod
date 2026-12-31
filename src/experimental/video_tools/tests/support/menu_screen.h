/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The menu of the camera with R Mod's pages, for a test: Canon's functions behind video_page_api, and what video_page.c takes from files that are not in
 * the test. It keeps what is seen on each page, and fails the test where Canon would stop the camera. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_MENU_SCREEN_H
#define VIDEO_TOOLS_MENU_SCREEN_H
#include "support/canon_memory.h"

#include <set>
#include <string>

extern "C" {
#include "live_dialog.h"
#include "video_line.h"
#include "video_menu.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_settings.h"
#include "scopes.h"
extern uint32_t (*const video_page_host_open)(void);
}

class MenuScreen {
public:
    static constexpr uint32_t kReason = 0x7F00, kTitles = 0x80; /* the page that says why; the window with the title, behind the dialog */
    struct Page {
        uint32_t id = 0, which = 0; /* which: its place among our descriptions, or none */
        std::string title;
        std::map<std::pair<uint32_t, uint32_t>, std::string> texts; /* item, property */
        std::map<std::pair<uint32_t, uint32_t>, uint32_t> numbers;
        std::map<uint32_t, uint32_t> values, can_be_chosen; /* of a list */
        std::set<uint32_t> grey, lists;
        uint32_t rows = 0, draws = 0;
        video_page_event event = nullptr;
        void (*end)(void) = nullptr;
        video_page_press press = nullptr;
        uint32_t (*opens)(void) = nullptr, (*closes)(uint32_t) = nullptr;
    };
    std::vector<Page> pages; /* the last one is on top */
    std::vector<std::string> steps;
    std::vector<std::pair<uint32_t, std::string>> typed; /* pages for a number that were opened: which one, title */
    std::string why; /* the last sentence of a grey row */
    bool refuses = false;
    uint32_t refusal = 0; /* what Canon answers then */

    MenuScreen()
    {
        now = this;
        canon_memory().clear();
        video_page_state = {};
        video_page_state.ready = 1;
    }
    ~MenuScreen() { now = nullptr; }
    static inline MenuScreen *now = nullptr;

    Page &top() { return pages.back(); }
    uint32_t item(const std::string &row) /* of the row with this name on the uppermost page */
    {
        for (uint32_t i = VIDEO_FIRST_ITEM; i < VIDEO_FIRST_ITEM + top().rows; ++i)
            if (name(i) == row)
                return i;
        ADD_FAILURE() << "no row " << row << " on " << top().title;
        return 0;
    }
    std::string name(uint32_t i) { return top().texts[{i, top().lists.count(i) ? 0x010C0D00u : 0x010C0B00u}]; }
    std::vector<std::string> names()
    {
        std::vector<std::string> out;
        for (uint32_t i = 0; i < top().rows; ++i)
            out.push_back(name(VIDEO_FIRST_ITEM + i));
        return out;
    }
    std::string value(const std::string &row) /* what stands at its right */
    {
        const uint32_t i = item(row);
        return top().lists.count(i) ? top().texts[{i, 0x011C7D00u + top().values[i]}] : top().texts[{i, 0x010C4300u}];
    }
    bool grey(const std::string &row) { return top().grey.count(item(row)); }
    std::vector<std::string> list(const std::string &row) /* the values of a list that can be chosen */
    {
        const uint32_t i = item(row);
        std::vector<std::string> out;
        for (uint32_t n = 0; n < top().can_be_chosen[i]; ++n)
            out.push_back(top().texts[{i, 0x011C7D00u + n}]);
        return out;
    }
    void press(const std::string &row) { EXPECT_EQ(top().event(item(row), 0, 0), 101u); } /* SET */
    void pick(const std::string &row, const std::string &value)
    {
        const uint32_t i = item(row);
        ASSERT_TRUE(top().lists.count(i) && !top().grey.count(i)) << row;
        const std::vector<std::string> all = list(row);
        const size_t n = std::find(all.begin(), all.end(), value) - all.begin();
        ASSERT_LT(n, all.size()) << value;
        focus = i;
        top().opens();
        taken = n;
        top().closes(1);
    }
    void back() /* MENU */
    {
        gone();
        if (!pages.empty())
            top().event(0x800, 0, 0);
    }

    /* ---- what the C code calls ---- */
    Page &see(uint32_t id) /* Canon stops the camera when a page or dialog is gone */
    {
        for (Page &page : pages)
            if (id == page.id || id == dialog(page.id))
                return page;
        ADD_FAILURE() << "no such page: " << id;
        return pages.front();
    }
    static uint32_t dialog(uint32_t page) { return 0x45000000 + (page << 8); }
    uint32_t make(uint32_t number, video_page_event event, void (*end)(void))
    {
        if (refuses)
            return refusal;
        Page page;
        page.id = next += 2;
        page.which = number;
        page.event = event;
        page.end = end;
        canon_memory()[dialog(page.id) + LIVE_DIALOG_NUMBER] = number;
        pages.push_back(page);
        return page.id;
    }
    void gone()
    {
        EXPECT_FALSE(inside) << "Canon still works with the page";
        const auto end = top().end;
        pages.pop_back();
        end();
    }
    uint32_t row_event(uint32_t id, uint32_t i)
    {
        Page &page = see(id);
        EXPECT_EQ(&page, &top());
        inside = true;
        if (!page.lists.count(i) || page.grey.count(i))
            page.press(i, 0);
        inside = false;
        return 101;
    }
    uint32_t focus = 2, taken = 0, next = 0x400;
    bool inside = false;
};

#define MENU (*MenuScreen::now)

extern "C" {
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;

const struct video_page_api video_page_api = [] {
    struct video_page_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.write = [](uint32_t address, uint32_t value) { canon_memory()[address] = value; };
    api.active = [] { return 1u; };
    api.make = [](uint32_t number, video_page_event event, void (*end)(void)) { return MENU.make(number, event, end); };
    api.dialog = [](uint32_t id) {
        for (const auto &page : MENU.pages)
            if (page.id == id)
                return MenuScreen::dialog(id);
        return id == MenuScreen::kReason ? MenuScreen::dialog(id) : 0u;
    };
    api.title = [](uint32_t page, uint32_t) { /* Canon gives the title its colours here */
        MENU.see(page);
        EXPECT_EQ(canon_memory()[CANON_MENU_COLOURS], 0xAEu /* the orange group */) << "the title would not be orange";
    };
    api.menu_field = [](uint32_t page, uint32_t) { MENU.see(page); };
    api.touch = [](uint32_t page, uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t, video_page_press press) { MENU.see(page).press = press; };
    api.rows = [](uint32_t page, const uint16_t *, uint32_t count, uint32_t) { MENU.see(page).rows = count; };
    api.touch_fields = [](uint32_t page, const struct video_page_touch *, uint32_t) { MENU.see(page); };
    api.show = [](uint32_t page) { MENU.see(page); };
    api.remove = [](uint32_t page) {
        EXPECT_EQ(&MENU.see(page), &MENU.top());
        MENU.steps.push_back("remove");
        MENU.gone();
    };
    api.row_event = [](uint32_t page, uint32_t item, uint32_t, uint32_t) { return MENU.row_event(page, item); };
    api.list_opens = [](uint32_t page) { MENU.see(page); };
    api.list_closes = [](uint32_t page) { MENU.see(page); };
    api.lists = [](uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t), const struct video_page_list *lists, uint32_t count) {
        auto &page = MENU.see(dialog);
        page.opens = opens;
        page.closes = closes;
        for (uint32_t i = 0; i < count; ++i)
            EXPECT_TRUE(page.lists.count(lists[i].item)) << lists[i].item;
    };
    api.set = [](uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item) {
        if ((dialog & 0xFF) == MenuScreen::kTitles) {
            if (bytes != 4 && (dialog & ~0xFFu) != MenuScreen::dialog(MenuScreen::kReason))
                MENU.see(dialog - MenuScreen::kTitles).title = static_cast<const char *>(value);
            return;
        }
        if (dialog == MenuScreen::dialog(MenuScreen::kReason)) {
            MENU.why = static_cast<const char *>(value);
            return;
        }
        auto &page = MENU.see(dialog);
        const uint32_t kind = property & 0xFFFFFF00u;
        if (kind == 0x010C0D00 || kind == 0x011C7D00 || kind == 0x010C0B00 || kind == 0x010C4300) {
            page.texts[{item, property}] = static_cast<const char *>(value);
            EXPECT_EQ((page.texts[{item, property}].size() + 1), bytes);
            if (kind == 0x010C0D00)
                page.lists.insert(item);
        } else if (bytes == 4) {
            page.numbers[{item, property}] = *static_cast<const uint32_t *>(value);
        }
    };
    api.get = [](uint32_t dialog, uint32_t, const void **value, uint16_t *bytes, uint32_t) {
        MENU.see(dialog);
        *value = &MENU.taken;
        *bytes = 4;
    };
    api.focus = [](uint32_t dialog, uint16_t *item) {
        MENU.see(dialog);
        *item = static_cast<uint16_t>(MENU.focus);
    };
    api.value = [](uint32_t dialog, uint32_t item, uint32_t value) { MENU.see(dialog).values[item] = value; };
    api.draw = [](uint32_t dialog) {
        if ((dialog & 0xFF) != MenuScreen::kTitles && dialog != MenuScreen::dialog(MenuScreen::kReason))
            ++MENU.see(dialog).draws;
    };
    api.grey = [](uint32_t dialog, uint32_t item, uint32_t values, uint32_t grey) {
        auto &page = MENU.see(dialog);
        if (values)
            page.can_be_chosen[item] = values;
        if (grey)
            page.grey.insert(item);
        else
            page.grey.erase(item);
    };
    api.visible = [](uint32_t, uint32_t, uint32_t) {};
    api.title_dialog = [](uint32_t page) { return MenuScreen::dialog(page) + MenuScreen::kTitles; };
    api.reason_make = [](uint32_t *, uint32_t, uint32_t, uint32_t) {};
    api.reason_open = [](uint32_t, uint32_t, uint32_t *) { canon_memory()[CANON_REASON_PAGE] = MenuScreen::kReason; };
    api.touch_state = [](uint32_t, uint32_t, uint32_t *, uint32_t, const struct video_page_touch *, uint32_t) {};
    api.touch_more = [](uint32_t, const struct video_page_touch *, uint32_t) {};
    api.lock = [] { MENU.steps.push_back("lock"); };
    api.hold = [] { MENU.steps.push_back("hold"); };
    api.unlock = [] { MENU.steps.push_back("unlock"); };
    api.resume = [] { MENU.steps.push_back("resume"); };
    return api;
}();

/* The descriptions and the table in which Canon finds them have tests of their own */
uint32_t live_table_ready(void) { return 1; }
uint32_t live_table_in_use(void) { return 1; }
uint32_t live_table_number(uint32_t place) { return 622 + place; }
void live_table_put(uint32_t, const uint32_t *) {}
uint32_t video_page_form(uint32_t, uint32_t *, uint32_t) { return 1; }
uint32_t video_number_form(uint32_t *, uint32_t) { return 1; }
uint32_t video_row_height(uint32_t) { return 38; }
struct video_page_columns video_page_columns(uint32_t) { return {}; }
#ifndef MENU_SCREEN_WITH_NUMBER_PAGE /* else video_number_page.c is in the test */
uint32_t video_movie_lines(void) { return 1080; }
void video_number_open(uint32_t number, const char *title) { MENU.typed.emplace_back(number, title); }
#endif
}
#endif
