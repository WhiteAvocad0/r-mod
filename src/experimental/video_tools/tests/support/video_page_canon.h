/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's pages of a menu for a test: gmock for the calls whose order counts, and a small model of what Canon keeps of each page behind them. A call that
 * would stop the camera, such as one for a page that is gone, fails the test. One file of a test program includes this one. */
#ifndef VIDEO_TOOLS_VIDEO_PAGE_CANON_H
#define VIDEO_TOOLS_VIDEO_PAGE_CANON_H
#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "support/canon_memory.h"

extern "C" {
#include "live_dialog.h"
#include "video_page.h"
}

/* What Canon keeps of one page */
struct CanonPage {
    using Key = std::pair<uint32_t, uint32_t>; /* item, property */
    uint32_t kind = 101u;                      /* VIDEO_PAGE_... , or one of the two below */
    uint32_t number = 0u;
    std::map<Key, std::string> title, properties; /* as bytes */
    std::map<uint32_t, uint32_t> values, counts;
    std::set<uint32_t> grey, hidden;
    std::vector<uint16_t> rows;
    std::vector<uint32_t> fields, buttons;
    std::vector<uint32_t> lists;
    uint32_t drawn = 0u, title_drawn = 0u;
    uint32_t dialog() const { return number << 8; }
    uint32_t titles() const { return number << 8 | 0x80u; }
    /* A property that is one word */
    uint32_t word(uint32_t item, uint32_t property) const
    {
        const std::string &bytes = properties.at({item, property});
        uint32_t word = 0u;
        EXPECT_EQ(bytes.size(), sizeof word) << std::hex << property;
        std::memcpy(&word, bytes.data(), std::min(bytes.size(), sizeof word));
        return word;
    }
};

class CanonPages {
public:
    static constexpr uint32_t REASON = 100u, CANONS = 101u; /* the screen that says why a row is grey; a page of Canon's own */
    static constexpr uint32_t FIRST_NUMBER = 623u;          /* of our descriptions in the table of dialogs */
    static constexpr uint32_t TOUCH = 0xE0C00001u;          /* Canon's function that says what a finger means */
    enum Finger : uint32_t { DOWN = 1u, UP = 2u, OUT = 0x10u, CANCELLED = 0x20u };

    MOCK_METHOD(uint32_t, make, (uint32_t number));
    MOCK_METHOD(uint32_t, dialog, (uint32_t page));
    MOCK_METHOD(uint32_t, title_dialog, (uint32_t page));
    MOCK_METHOD(void, title, (uint32_t page, uint32_t text));
    MOCK_METHOD(void, menu_field, (uint32_t page, uint32_t zero));
    MOCK_METHOD(void, touch, (uint32_t page));
    MOCK_METHOD(void, rows, (uint32_t page, uint32_t count));
    MOCK_METHOD(void, touch_fields, (uint32_t page, uint32_t count));
    MOCK_METHOD(void, lists, (uint32_t page, uint32_t count));
    MOCK_METHOD(void, tabs, (uint32_t page, uint32_t count));
    MOCK_METHOD(void, show, (uint32_t page));
    MOCK_METHOD(void, remove, (uint32_t page));
    MOCK_METHOD(uint32_t, row_event, (uint32_t page, uint32_t item, uint32_t a, uint32_t b));
    MOCK_METHOD(void, list_opens, (uint32_t page));
    MOCK_METHOD(void, list_closes, (uint32_t page));
    MOCK_METHOD(void, lock, ());
    MOCK_METHOD(void, hold, ());
    MOCK_METHOD(void, unlock, ());
    MOCK_METHOD(void, resume, ());
    MOCK_METHOD(uint32_t, reason, (uint32_t text)); /* opens the screen with a reason. Returns its number, which Canon writes into its memory */

    CanonPages()
    {
        now = this;
        ON_CALL(*this, make).WillByDefault([this](uint32_t number) { return new_page(number - FIRST_NUMBER); });
        ON_CALL(*this, reason).WillByDefault([this](uint32_t) { return new_page(REASON); });
        ON_CALL(*this, dialog).WillByDefault([this](uint32_t page) { return find(page) ? find(page)->dialog() : 0u; });
        ON_CALL(*this, title_dialog).WillByDefault([this](uint32_t page) { return find(page) ? find(page)->titles() : 0u; });
        ON_CALL(*this, remove).WillByDefault([this](uint32_t page) { leave(at(page).kind); });
        ON_CALL(*this, row_event).WillByDefault(::testing::Return(77u));
    }

    /* ---- the camera and its user ---- */
    std::vector<std::unique_ptr<CanonPage>> open; /* the uppermost one last */
    uint32_t focus = 2u, taken = 0u, taken_bytes = 4u; /* the item with the focus, and the value of its list */
    bool list_on_top = false; /* an open list, which nobody may change */
    bool unsure = false;      /* the number of the description stands elsewhere in the dialog */
    bool finger = true;       /* the camera has touch */
    /* What the C code gave with each page. Canon's late calls use it too when the page has gone */
    video_page_event event[VIDEO_PAGES] = {};
    void (*end[VIDEO_PAGES])(void) = {};
    video_page_press press[VIDEO_PAGES] = {};
    uint32_t (*list_opened[VIDEO_PAGES])(void) = {};
    uint32_t (*list_closed[VIDEO_PAGES])(uint32_t) = {};

    std::vector<uint32_t> kinds() const
    {
        std::vector<uint32_t> kinds;
        for (const auto &page : open)
            kinds.push_back(page->kind);
        return kinds;
    }
    CanonPage &page(uint32_t kind)
    {
        for (auto page = open.rbegin(); page != open.rend(); ++page)
            if ((*page)->kind == kind)
                return **page;
        throw std::runtime_error("this page is not open");
    }
    bool is_open(uint32_t kind) const { return ::testing::Matches(::testing::Contains(kind))(kinds()); }
    /* Canon removes a page: first it says so, then the page is gone */
    void leave(uint32_t kind)
    {
        CanonPage *const gone = &page(kind);
        if (kind < VIDEO_PAGES)
            end[kind]();
        open.erase(std::find_if(open.begin(), open.end(), [gone](const auto &page) { return page.get() == gone; }));
    }
    uint32_t new_page(uint32_t kind)
    {
        last_ += 2u;
        open.push_back(std::make_unique<CanonPage>());
        open.back()->kind = kind;
        open.back()->number = last_;
        canon_memory()[(last_ << 8) + LIVE_DIALOG_NUMBER] = kind < VIDEO_PAGES && !unsure ? FIRST_NUMBER + kind : 0x55u;
        return last_;
    }

    /* ---- Canon's functions ---- */
    CanonPage *find(uint32_t number)
    {
        for (const auto &page : open)
            if (page->number == number)
                return page.get();
        return nullptr;
    }
    CanonPage &at(uint32_t number)
    {
        CanonPage *const page = find(number);
        if (!page)
            ADD_FAILURE() << "a call for a page that is gone: Canon stops the camera";
        return page ? *page : nowhere_;
    }
    CanonPage &of_dialog(uint32_t dialog) { return at(dialog >> 8); }
    void keep_touch(uint32_t page, uint32_t state[6], uint32_t six, uint32_t zeros, video_page_press pressed)
    {
        EXPECT_EQ(six, 6u);
        EXPECT_EQ(zeros, 0u);
        EXPECT_TRUE(std::all_of(state, state + 6, [](uint32_t word) { return word == 0u; }));
        state[0] = 1u; /* Canon keeps its state here as long as the page is open */
        press[at(page).kind] = pressed;
        touch(page);
    }
    void keep_rows(uint32_t page, const uint16_t *items, uint32_t count, uint32_t zero)
    {
        EXPECT_EQ(zero, 0u);
        at(page).rows.assign(items, items + count);
        rows(page, count);
    }
    void keep_fields(uint32_t page, const video_page_touch *fields, uint32_t count)
    {
        CanonPage &p = at(page);
        for (uint32_t i = 0u; i < count; ++i) {
            EXPECT_EQ(std::vector<uint32_t>({fields[i].kind, fields[i].zero}), std::vector<uint32_t>({6u, 0u}));
            p.fields.push_back(fields[i].item);
        }
        for (auto property = p.properties.begin(); property != p.properties.end();) /* Canon sets all colours anew */
            property = property->first.second >> 8 == 0x090C1Du || property->first.second >> 8 == 0x090C1Fu ? p.properties.erase(property) : std::next(property);
        touch_fields(page, count);
    }
    void keep_lists(uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t), const video_page_list *items, uint32_t count)
    {
        CanonPage &p = of_dialog(dialog);
        list_opened[p.kind] = opens;
        list_closed[p.kind] = closes;
        for (uint32_t i = 0u; i < count; ++i) {
            EXPECT_EQ(items[i].two, 2u);
            p.lists.push_back(items[i].item);
        }
        lists(p.number, count);
    }
    void set(uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item)
    {
        CanonPage &p = of_dialog(dialog);
        const std::string stored(static_cast<const char *>(value), bytes);
        if (dialog == p.titles()) {
            p.title[{item, property}] = stored;
            return;
        }
        if (property >> 8 == 0x011C7Du) {
            EXPECT_LT(property & 0xFFu, p.word(item, 0x001D3100u)) << "Canon has no room for this text";
        }
        p.properties[{item, property}] = stored;
    }
    void get(uint32_t dialog, uint32_t property, const void **value, uint16_t *bytes, uint32_t item)
    {
        of_dialog(dialog);
        EXPECT_EQ(property, 0x001F2200u);
        EXPECT_EQ(item, focus);
        if (taken_bytes) {
            *value = &taken;
            *bytes = static_cast<uint16_t>(taken_bytes);
        }
    }
    void value(uint32_t dialog, uint32_t item, uint32_t value)
    {
        CanonPage &p = of_dialog(dialog);
        EXPECT_FALSE(list_on_top) << "the open list is changed";
        EXPECT_EQ(p.grey.count(item), 0u) << "a grey row counts no values";
        EXPECT_LT(value, p.counts[item]);
        p.values[item] = value;
    }
    void grey(uint32_t dialog, uint32_t item, uint32_t values, uint32_t on)
    {
        CanonPage &p = of_dialog(dialog);
        EXPECT_FALSE(list_on_top) << "the open list is changed";
        if (p.properties.count({item, 0x010C0B00u})) {
            EXPECT_EQ(values, 0u); /* a row without a list */
        } else {
            EXPECT_NE(values == 0u, on == 0u);
        }
        p.counts[item] = values;
        if (on)
            p.grey.insert(item);
        else
            p.grey.erase(item);
    }
    void draw(uint32_t dialog)
    {
        CanonPage &p = of_dialog(dialog);
        ++(dialog == p.titles() ? p.title_drawn : p.drawn);
    }
    void make_reason(uint32_t *state, uint32_t one, uint32_t kind, uint32_t kind2)
    {
        EXPECT_EQ(std::vector<uint32_t>({one, kind, kind2}), std::vector<uint32_t>({1u, 30u, 33u}));
        EXPECT_TRUE(std::all_of(state, state + 114, [](uint32_t word) { return word == 0u; }));
        state[0] = 0xCAu;
    }
    void open_reason(uint32_t text, uint32_t zero, const uint32_t *state)
    {
        EXPECT_EQ(zero, 0u);
        EXPECT_EQ(state[0], 0xCAu) << "without its state";
        canon_memory()[CANON_REASON_PAGE] = reason(text);
    }
    void make_buttons(uint32_t dialog, uint32_t kind, uint32_t state[6], uint32_t bytes, const video_page_touch *targets, uint32_t count)
    {
        of_dialog(dialog);
        EXPECT_EQ(std::vector<uint32_t>({kind, bytes}), std::vector<uint32_t>({0u, 24u}));
        EXPECT_TRUE(std::all_of(state, state + 6, [](uint32_t word) { return word == 0u; }));
        state[0] = 1u;
        state[5] = finger ? TOUCH : 0u;
        buttons_ = items_of(targets, count);
    }
    void add_buttons(uint32_t dialog, const video_page_touch *targets, uint32_t count)
    {
        CanonPage &p = of_dialog(dialog);
        p.buttons = items_of(targets, count);
        EXPECT_EQ(p.buttons, buttons_);
        tabs(p.number, count);
    }
    /* 2: pressed, 1: tapped, 4: no longer pressed, 0: nothing. Canon keeps the item in the state */
    static uint32_t ask(uint32_t function, uint32_t item, uint32_t action, uint32_t *state)
    {
        EXPECT_EQ(function, TOUCH) << "a call into nowhere";
        EXPECT_EQ(state[0], 1u);
        const uint32_t was = state[1];
        state[1] = action == DOWN ? item : 0u;
        return action == DOWN ? 2u : was != item ? 0u : action == UP ? 1u : 4u;
    }
    static inline CanonPages *now = nullptr;
    static inline unsigned boot_checks_passed = 1u;

private:
    static std::vector<uint32_t> items_of(const video_page_touch *targets, uint32_t count)
    {
        std::vector<uint32_t> items;
        for (uint32_t i = 0u; i < count; ++i) {
            EXPECT_EQ(std::vector<uint32_t>({targets[i].kind, targets[i].zero}), std::vector<uint32_t>({0u, 0u}));
            items.push_back(targets[i].item);
        }
        return items;
    }
    uint32_t last_ = 0x1000u;
    std::vector<uint32_t> buttons_;
    CanonPage nowhere_;
};

/* Canon's functions as the C code finds them */
extern "C" const struct video_page_api video_page_api = {
    [](uint32_t address) { return canon_memory().read(address); }, [](uint32_t address, uint32_t value) { canon_memory().write(address, value); },
    CanonPages::ask, [] { return CanonPages::boot_checks_passed; },
    [](uint32_t number, video_page_event event, void (*end)(void)) {
        CanonPages::now->event[number - CanonPages::FIRST_NUMBER] = event;
        CanonPages::now->end[number - CanonPages::FIRST_NUMBER] = end;
        return CanonPages::now->make(number);
    },
    [](uint32_t page) { return CanonPages::now->dialog(page); }, [](uint32_t page, uint32_t text) { CanonPages::now->title(page, text); },
    [](uint32_t page, uint32_t zero) { CanonPages::now->menu_field(page, zero); },
    [](uint32_t page, uint32_t state[6], uint32_t six, uint32_t zero, uint32_t zero2, uint32_t zero3, video_page_press press) {
        CanonPages::now->keep_touch(page, state, six, zero | zero2 | zero3, press);
    },
    [](uint32_t page, const uint16_t *items, uint32_t count, uint32_t zero) { CanonPages::now->keep_rows(page, items, count, zero); },
    [](uint32_t page, const video_page_touch *fields, uint32_t count) { CanonPages::now->keep_fields(page, fields, count); },
    [](uint32_t page) { CanonPages::now->show(page); }, [](uint32_t page) { CanonPages::now->remove(page); },
    [](uint32_t page, uint32_t item, uint32_t a, uint32_t b) { return CanonPages::now->row_event(page, item, a, b); },
    [](uint32_t page) { CanonPages::now->list_opens(page); }, [](uint32_t page) { CanonPages::now->list_closes(page); },
    [](uint32_t dialog, uint32_t (*opens)(void), uint32_t (*closes)(uint32_t), const video_page_list *lists, uint32_t count) {
        CanonPages::now->keep_lists(dialog, opens, closes, lists, count);
    },
    [](uint32_t dialog, uint32_t property, const void *value, uint32_t bytes, uint32_t item) {
        CanonPages::now->set(dialog, property, value, bytes, item);
    },
    [](uint32_t dialog, uint32_t property, const void **value, uint16_t *bytes, uint32_t item) {
        CanonPages::now->get(dialog, property, value, bytes, item);
    },
    [](uint32_t, uint16_t *item) { *item = static_cast<uint16_t>(CanonPages::now->focus); },
    [](uint32_t dialog, uint32_t item, uint32_t value) { CanonPages::now->value(dialog, item, value); },
    [](uint32_t dialog) { CanonPages::now->draw(dialog); },
    [](uint32_t dialog, uint32_t item, uint32_t values, uint32_t grey) { CanonPages::now->grey(dialog, item, values, grey); },
    [](uint32_t dialog, uint32_t item, uint32_t on) {
        EXPECT_EQ(on, 0u);
        CanonPages::now->of_dialog(dialog).hidden.insert(item);
    },
    [](uint32_t page) { return CanonPages::now->title_dialog(page); },
    [](uint32_t *state, uint32_t one, uint32_t kind, uint32_t kind2) { CanonPages::now->make_reason(state, one, kind, kind2); },
    [](uint32_t text, uint32_t zero, uint32_t *state) { CanonPages::now->open_reason(text, zero, state); },
    [](uint32_t dialog, uint32_t kind, uint32_t state[6], uint32_t bytes, const video_page_touch *targets, uint32_t count) {
        CanonPages::now->make_buttons(dialog, kind, state, bytes, targets, count);
    },
    [](uint32_t dialog, const video_page_touch *targets, uint32_t count) { CanonPages::now->add_buttons(dialog, targets, count); },
    [] { CanonPages::now->lock(); }, [] { CanonPages::now->hold(); }, [] { CanonPages::now->unlock(); }, [] { CanonPages::now->resume(); },
};
#endif
