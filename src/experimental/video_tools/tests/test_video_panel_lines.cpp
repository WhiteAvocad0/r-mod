// SPDX-License-Identifier: GPL-2.0-or-later
// Draw the pages and write their dialogs. Only the window at the start comes from a table here.
// Real: video_panel_lines.c, live_dialog_items.c, video_line.c, video_rows.c, video_settings.c, video_marker_numbers.c; with PANEL_LIMITS video_panel_go.c
// and, in place of the last three, a table of rows of the test.
// Mocks: the head of Canon's dialog.
// Limits: the largest dialog to its last word, 3, 4 and 17 values, a reason of 64 letters whose first line has 16 to 40, the last screen and one line behind
// it, a row that goes between two looks.
#include <gtest/gtest.h>
#include <algorithm>
#include <array>
#include <string>
#include <vector>

extern "C" {
#include "scopes.h"
#include "video_panel.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {
constexpr uint32_t table = 0xE0020000u;
}

extern "C" {
const struct live_dialog_api live_dialog_api = [] {
    struct live_dialog_api api = {};
    api.read = [](uint32_t address) {
        switch (address - table) {
        case 4 * LIVE_DIALOG_MODEL: return 0x1000u;
        case 0x1000: case 0x1004: return 1u;
        case 0x101C: return 52u;
        case 0x1020: return 720u << 16;
        case 0x1024: return 480u;
        default: return 0u;
        }
    };
    return api;
}();
}

namespace {
struct Drawing {
    video_panel_words words = {};
    std::array<live_dialog_item, VIDEO_PANEL_ITEMS + 1> items = {};
    uint32_t count = 0;

    uint32_t draw(const video_panel_view &v)
    {
        count = video_panel_items(&v, &words, items.data());
        EXPECT_GT(count, 0u);
        EXPECT_LE(count, VIDEO_PANEL_ITEMS);
        EXPECT_EQ(items.back().w, 0u);
        std::array<uint32_t, VIDEO_PANEL_RESOURCE_BYTES / 4 + 1> out = {};
        out.back() = 0xDEADBEEF;
        const uint32_t bytes = live_dialog_write(table, items.data(), count, out.data(), VIDEO_PANEL_RESOURCE_BYTES);
        EXPECT_NE(bytes, 0u);
        EXPECT_EQ(out.back(), 0xDEADBEEFu);
        return bytes;
    }

    std::vector<std::string> text(int top) const
    {
        std::vector<std::string> found;
        for (uint32_t i = 0; i < count; ++i) {
            const auto &a = items[i];
            if (a.kind == LIVE_ITEM_TEXT && a.y >= top && a.y < top + 40)
                found.emplace_back(a.text);
        }
        return found;
    }
};
} // namespace

#ifdef PANEL_LIMITS
// A second table for the bounds, independent of which lists the menu has today.
namespace {
constexpr char values[17][VIDEO_WORDS_BYTES] = {"12345678901234567890123"};
constexpr video_row rows[] = {
    {0, "12345678901234567890123", values}, {1, "12345678901234567890123", values},
    {2, "12345678901234567890123", values}, {3, "12345678901234567890123", values},
    {4, "12345678901234567890123", values}, {VIDEO_OPENS + VIDEO_ROW_PAGES, "Other", nullptr},
    {6, "12345678901234567890123", values}, {7, "12345678901234567890123", values},
};
constexpr video_row reset[] = {{VIDEO_RESETS, "Reset Position", nullptr}};
std::string sentence;
uint32_t looks_with_place; /* so many times more a diagram stands somewhere else, then it is back */
}
extern "C" {
extern const struct video_page_rows video_pages[VIDEO_ROW_PAGES] = {
    {"", rows, 8}, {"12345678901234567890123", rows, 8}, {"Reset", reset, 1},
};
const char *video_row_grey(uint32_t setting) { return setting == 4 ? sentence.c_str() : nullptr; }
uint32_t video_setting_chosen(uint32_t) { return 0; }
uint32_t video_setting_values(uint32_t setting) { return setting == 0 ? 3 : setting == 1 ? 4 : 17; }
uint32_t video_place(uint32_t) { return looks_with_place ? looks_with_place-- : 0; }
uint32_t video_row_shows(uint32_t) { return 0; }
}

namespace {
TEST(PanelLimits, the_largest_dialog_takes_the_last_word)
{
    // Five pairs of names and values. A list has only one name per line and at most one mark.
    // Replace one pair by a sentence and try every break, since each half has its own padding.
    Drawing d;
    video_panel_view v = {};
    v.page = 1;
    v.solid = 1;
    uint32_t most = d.draw(v);
    EXPECT_EQ(d.count, VIDEO_PANEL_ITEMS);
    v.note = 5;
    for (unsigned i = 1; i <= 40; ++i) {
        sentence = std::string(i, 'a') + " " + std::string(63 - i, 'b'); // VIDEO_PANEL_REASON_MOST letters
        if (63 - i > 47)
            continue;
        most = std::max(most, d.draw(v));
        auto text = d.text(video_panel_y(&v) + 5 * 40);
        ASSERT_EQ(text.size(), 2u);
        EXPECT_EQ(text[0] + " " + text[1], sentence);
    }
    EXPECT_EQ(most, VIDEO_PANEL_RESOURCE_BYTES);
    EXPECT_EQ(most % 4, 0u);
}

/* The row Reset Position goes while Canon's task draws the panel, or while SET is on it: the diagram has just gone back */
TEST(PanelLimits, a_row_that_goes_between_two_looks_is_left_out)
{
    video_panel_view v = {};
    v.page = 2;
    video_panel_words words = {};
    std::array<live_dialog_item, VIDEO_PANEL_ITEMS> items = {};
    const auto texts = [&](uint32_t looks) {
        looks_with_place = looks;
        const uint32_t count = video_panel_items(&v, &words, items.data());
        EXPECT_GT(count, 0u);
        EXPECT_EQ(looks_with_place, 0u);
        return std::count_if(items.begin(), items.begin() + count, [](const live_dialog_item &a) { return a.kind == LIVE_ITEM_TEXT && std::string(a.text) == "Reset Position"; });
    };
    EXPECT_EQ(texts(2), 1);
    EXPECT_EQ(texts(1), 0);
    video_panel_way w = {};
    w.page = 2;
    looks_with_place = 1;
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_GOES_ON);
    looks_with_place = 2;
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_RESETS);
    looks_with_place = 0;
}

/* Nothing is drawn for a page or a list that is not there, or from a line on that leaves the last screen with a gap */
TEST(PanelLimits, a_view_that_cannot_be_draws_nothing)
{
    const auto drawn = [](uint32_t page, uint32_t list, uint32_t first) {
        video_panel_view v = {};
        v.page = page;
        v.list = list;
        v.first = first;
        video_panel_words words = {};
        std::array<live_dialog_item, VIDEO_PANEL_ITEMS> items = {};
        return video_panel_items(&v, &words, items.data());
    };
    EXPECT_GT(drawn(1, 0, 3), 0u) << "eight rows: the last screen begins with the fourth";
    EXPECT_EQ(drawn(1, 0, 4), 0u);
    EXPECT_GT(drawn(1, 3, 12), 0u) << "seventeen values";
    EXPECT_EQ(drawn(1, 3, 13), 0u);
    EXPECT_EQ(drawn(1, 9, 0), 0u) << "the list of a ninth row";
    EXPECT_EQ(drawn(VIDEO_ROW_PAGES, 0, 0), 0u);
    EXPECT_EQ(drawn(0xFFFFFFFF, 0, 0), 0u);
}

TEST(PanelLimits, three_step_four_open)
{
    video_panel_way w = {};
    video_panel_begin(&w);
    EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CHOOSES);
    EXPECT_EQ(w.value, 1u);
    EXPECT_EQ(w.list, 0u);
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_LINE + 1), VIDEO_PANEL_GOES_ON);
    ASSERT_EQ(w.list, 2u);
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_LINE + 3), VIDEO_PANEL_CHOOSES);
    EXPECT_EQ(w.setting, 1u);
    EXPECT_EQ(w.value, 3u);
    EXPECT_EQ(w.focus, 1u);
}

TEST(PanelLimits, a_row_for_the_menu_only_is_grey_and_explains_itself)
{
    video_panel_way w = {};
    video_panel_begin(&w);
    video_panel_tap(&w, VIDEO_PANEL_DOWN);
    ASSERT_LT(5u - w.first, 5u);
    EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_LINE + 5 - w.first), VIDEO_PANEL_GOES_ON);
    EXPECT_EQ(w.page, VIDEO_PAGE_FIRST);
    EXPECT_EQ(w.focus, 5u);
    EXPECT_EQ(w.note, 6u);
    video_panel_view v = {};
    v.first = w.first;
    v.focus = w.focus;
    const int top = video_panel_y(&v) + (6 - v.first) * 40;
    Drawing d;
    d.draw(v);
    EXPECT_EQ(d.text(top), std::vector<std::string>{"Other"});
    for (uint32_t i = 0; i < d.count; ++i) {
        const auto &a = d.items[i];
        if (a.kind == LIVE_ITEM_TEXT && a.y >= top && a.y < top + 40) {
            EXPECT_EQ(a.colour, LIVE_TEXT_LEFT | LIVE_TEXT_GREY);
        }
    }
    v.note = w.note;
    d.draw(v);
    EXPECT_EQ(d.text(top), std::vector<std::string>{"Set this in the menu, before the clip."});
}

TEST(PanelLimits, every_value_of_seventeen_by_dial_and_by_finger)
{
    for (uint32_t value = 0; value < 17; ++value) {
        video_panel_way w = {};
        video_panel_begin(&w);
        video_panel_tap(&w, VIDEO_PANEL_LINE + 2);
        ASSERT_EQ(w.list, 3u);
        for (uint32_t n = 0; n < value; ++n)
            video_panel_move(&w, 1);
        EXPECT_EQ(w.focus, value);
        EXPECT_LT(value - w.first, 5u);
        EXPECT_EQ(video_panel_press(&w), VIDEO_PANEL_CHOOSES);
        EXPECT_EQ(w.value, value);

        video_panel_press(&w);
        for (unsigned n = 0; n < 4 && value >= w.first + 5; ++n)
            video_panel_tap(&w, VIDEO_PANEL_DOWN);
        ASSERT_LT(value - w.first, 5u);
        video_panel_view v = {};
        v.list = w.list;
        v.first = w.first;
        v.focus = w.focus;
        Drawing d;
        d.draw(v);
        EXPECT_EQ(video_panel_tap(&w, VIDEO_PANEL_LINE + value - w.first), VIDEO_PANEL_CHOOSES);
        EXPECT_EQ(w.value, value);
        EXPECT_EQ(w.list, 0u);
    }
}
} // namespace
#else
constexpr uint32_t PAGES = VIDEO_PAGE_USER; // those behind it belong to one user marker, or show a long list of the menu: the panel opens none of them
namespace {
TEST(PanelWord, each_bit_and_all_fields_together)
{
    for (unsigned bit = 0; bit <= 26; ++bit) {
        const uint32_t fields = bit == 26 ? 0x03FFFFFFu : 1u << bit;
        video_panel_view v = {};
        v.finder = 1;
        v.number = 2160;
        video_panel_from_word(fields | 0xFC000000u, &v);
        EXPECT_EQ(v.page, fields & 63);
        EXPECT_EQ(v.list, fields >> 6 & 15);
        EXPECT_EQ(v.first, fields >> 10 & 31);
        EXPECT_EQ(v.focus, fields >> 15 & 31);
        EXPECT_EQ(v.note, fields >> 20 & 15);
        EXPECT_EQ(v.right, fields >> 24 & 1);
        EXPECT_EQ(v.solid, fields >> 25 & 1);
        EXPECT_EQ(v.finder, 1u);
        EXPECT_EQ(v.number, 2160u);
        EXPECT_EQ(video_panel_word(&v), fields | 0x80000000u);
    }
}

struct Button {
    int left, top, end, bottom;
    uint32_t at;
    bool contains(int x, int y, int gap = 0) const
    {
        return x >= left - gap && x < end + gap && y >= top - gap && y < bottom + gap;
    }
};

class PanelLines : public ::testing::Test {
protected:
    video_panel_view v = {};
    Drawing d;
    void SetUp() override
    {
        scopes_state.hindered = 0;
        video_settings_state = {};
        video_place_choose(0, VIDEO_PLACE(120, 120));
        v.number = 1324;
    }

    // The title has a button behind it too. It takes no finger.
    uint32_t action(int x, int y, int width) const
    {
        if (y >= 40)
            return VIDEO_PANEL_LINE + y / 40 - 1;
        if (x + width >= 340)
            return VIDEO_PANEL_CLOSE;
        const auto text = d.text(video_panel_y(&v));
        if (x == 0 && text.front() == "Back")
            return VIDEO_PANEL_BACK;
        if (width <= 44)
            return x < 256 ? VIDEO_PANEL_UP : VIDEO_PANEL_DOWN;
        return VIDEO_PANEL_NOTHING;
    }

    void geometry()
    {
        const int left = video_panel_x(&v), top = video_panel_y(&v), height = video_panel_height(&v);
        EXPECT_EQ(left, v.finder ? (v.right ? 332 : 46) : (v.right ? 248 : 4));
        EXPECT_EQ(top, v.finder ? 92 : 72);
        const int lines = std::min(5u, video_panel_count(&v));
        EXPECT_EQ(height, (1 + lines) * 40);
        std::vector<Button> buttons;
        int ground = 0, focus = 0, close = 0;
        for (uint32_t i = 0; i < d.count; ++i) {
            const auto &a = d.items[i];
            const int x = a.x - left, y = a.y - top;
            EXPECT_GE(x, 0);
            EXPECT_GE(y, 0);
            EXPECT_LE(x + a.w, 344);
            EXPECT_LE(y + a.h, height);
            if (a.kind == LIVE_ITEM_GROUND) {
                ++ground;
                EXPECT_EQ(i, 0u);
                EXPECT_EQ(a.w, 344);
                EXPECT_EQ(a.h, height);
            } else if (a.kind == LIVE_ITEM_PICTURE) {
                ++close;
                EXPECT_EQ(a.colour, 0x750);
                EXPECT_EQ(a.w, 30);
                EXPECT_EQ(a.h, 30);
                EXPECT_EQ(video_panel_at(&v, x + 15, y + 15), VIDEO_PANEL_CLOSE);
            } else if (a.kind == LIVE_ITEM_TEXT) {
                EXPECT_EQ(a.points, 14);
                EXPECT_EQ(a.h, 20);
            } else if (a.kind == LIVE_ITEM_BUTTON) {
                const uint32_t at = action(x, y, a.w);
                buttons.push_back({x, y, x + a.w, y + a.h, at});
                if (a.colour == LIVE_BUTTON_CHOSEN) {
                    ++focus;
                    if (v.focus == VIDEO_PANEL_HEAD)
                        EXPECT_EQ(at, v.list || v.page ? VIDEO_PANEL_BACK : VIDEO_PANEL_CLOSE);
                    else
                        EXPECT_EQ(at, VIDEO_PANEL_LINE + v.focus - v.first);
                } else {
                    EXPECT_EQ(a.colour, v.solid || v.finder ? LIVE_BUTTON_SOLID : LIVE_BUTTON_USUAL);
                }
            }
        }
        EXPECT_EQ(ground, v.solid || v.finder ? 1 : 0);
        EXPECT_EQ(focus, 1);
        EXPECT_EQ(close, 1);
        EXPECT_EQ(buttons.size(), lines + 2u + (v.list || v.page) + (video_panel_count(&v) > 5 ? 2u : 0u));
        fingers(buttons, height);
    }

    void fingers(const std::vector<Button> &buttons, int height)
    {
        for (const Button &b : buttons) {
            EXPECT_EQ(video_panel_at(&v, (b.left + b.end) / 2, (b.top + b.bottom) / 2), b.at);
            for (const Button &other : buttons)
                if (&b != &other) {
                    EXPECT_TRUE(b.end <= other.left || b.left >= other.end || b.bottom <= other.top || b.top >= other.bottom);
                }
        }
        for (int y = -1; y <= height; ++y) {
            for (int x = -1; x <= 344; ++x) {
                const uint32_t hit = video_panel_at(&v, x, y);
                if (hit == VIDEO_PANEL_NOTHING)
                    continue;
                const auto near = [&](const Button &b) { return hit == b.at && b.contains(x, y, 2); };
                if (std::none_of(buttons.begin(), buttons.end(), near))
                    FAIL() << x << ", " << y << " gave " << hit;
            }
        }
    }

    void page(uint32_t p)
    {
        const auto &page = video_pages[p];
        const uint32_t count = page.count + (p == VIDEO_PAGE_FIRST);
        v.page = p;
        ASSERT_EQ(video_panel_rows(p), count);
        EXPECT_EQ(video_panel_row(p, count), nullptr);
        for (v.first = 0; v.first + std::min(count, 5u) <= count; ++v.first) {
            v.focus = v.first;
            d.draw(v);
            geometry();
            const auto head = d.text(video_panel_y(&v));
            ASSERT_GE(head.size(), p ? 2u : 1u);
            EXPECT_EQ(head[p ? 1 : 0], p ? page.title : "Assistance Functions");
            EXPECT_EQ(std::count(head.begin(), head.end(), "Up"), count > 5);
            EXPECT_EQ(std::count(head.begin(), head.end(), "Dn"), count > 5);
            for (uint32_t i = 0; i < std::min(count, 5u); ++i) {
                const uint32_t n = v.first + i;
                const auto text = d.text(video_panel_y(&v) + 40 * (i + 1));
                ASSERT_FALSE(text.empty());
                EXPECT_EQ(text.front(), n < page.count ? page.rows[n].name : "Extended Settings");
                const auto *row = video_panel_row(p, n);
                ASSERT_NE(row, nullptr);
                if (row->values) { // its own, or of the page that it opens
                    const uint32_t own = video_panel_setting(row), setting = own == VIDEO_NOTHING ? video_row_shows(row->setting) : own;
                    ASSERT_EQ(text.size(), 2u);
                    EXPECT_EQ(text.back(), row->values[video_setting_chosen(setting)]);
                } else if (row->setting == VIDEO_NUMBER) {
                    ASSERT_EQ(text.size(), 2u);
                    EXPECT_EQ(text.back(), video_row_grey(VIDEO_NUMBER) ? "---" : "1324");
                } else {
                    EXPECT_EQ(text.size(), 1u);
                }
            }
        }
    }

    void note(uint32_t n, const char *why)
    {
        v.note = n + 1;
        v.focus = n;
        v.first = n < 5 ? 0 : n - 4;
        d.draw(v);
        const int top = video_panel_y(&v) + 40 * (n - v.first + 1);
        const auto text = d.text(top);
        ASSERT_TRUE(text.size() == 1 || text.size() == 2);
        EXPECT_LE(text.front().size(), 40u);
        EXPECT_LE(text.back().size(), 40u);
        EXPECT_EQ(text.size() == 1 ? text[0] : text[0] + " " + text[1], why);
        v.note = 0;
        d.draw(v);
        for (uint32_t i = 0; i < d.count; ++i) {
            const auto &a = d.items[i];
            if (a.kind == LIVE_ITEM_TEXT && a.y >= top && a.y < top + 40) {
                EXPECT_NE(a.colour & LIVE_TEXT_GREY, 0);
            }
        }
    }

    void reasons()
    {
        for (v.page = 0; v.page < PAGES; ++v.page)
            for (uint32_t n = 0; n < video_panel_rows(v.page); ++n) {
                const auto *row = video_panel_row(v.page, n);
                const char *why = video_panel_reason(row);
                if (row->setting < VIDEO_OPENS + VIDEO_ROW_PAGES || VIDEO_KIND(row->setting) == VIDEO_LONG || row->setting == VIDEO_NUMBER || row->setting == VIDEO_RESETS)
                    EXPECT_EQ(why, video_row_grey(row->setting));
                else
                    EXPECT_STREQ(why, "Set this in the menu, before the clip.");
                if (why)
                    note(n, why);
            }
    }
};

TEST_F(PanelLines, every_row_and_every_button_on_both_displays)
{
    for (v.finder = 0; v.finder <= 1; ++v.finder)
        for (v.right = 0; v.right <= 1; ++v.right) {
            v.solid = v.finder || v.right;
            for (uint32_t p = 0; p < PAGES; ++p)
                page(p);
        }
    v.finder = 0;
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_ONE_LINE);
    page(VIDEO_PAGE_WAVEFORM);
}

TEST_F(PanelLines, every_list_with_the_mark_on_the_chosen_value)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, VIDEO_GAIN_FOUR);
    v.solid = 1;
    v.focus = VIDEO_PANEL_HEAD;
    for (v.page = 0; v.page < PAGES; ++v.page) {
        for (v.list = 1; v.list <= video_panel_rows(v.page); ++v.list) {
            const auto *row = video_panel_row(v.page, v.list - 1);
            const uint32_t setting = video_panel_setting(row);
            if (setting == VIDEO_NOTHING || video_setting_values(setting) <= 3)
                continue;
            const uint32_t count = video_setting_values(setting);
            for (uint32_t used = 0; used < count; ++used) {
                video_setting_choose(setting, used);
                for (v.first = 0; v.first + std::min(5u, count) <= count; ++v.first) {
                    ASSERT_EQ(video_panel_count(&v), count);
                    d.draw(v);
                    if (!used)
                        geometry();
                    const auto head = d.text(video_panel_y(&v));
                    ASSERT_GE(head.size(), 2u);
                    EXPECT_EQ(head[0], "Back");
                    EXPECT_EQ(head[1], row->name);
                    for (uint32_t i = 0; i < std::min(5u, count); ++i)
                        EXPECT_EQ(d.text(video_panel_y(&v) + 40 * (i + 1)), std::vector<std::string>{row->values[v.first + i]});
                    unsigned marks = 0;
                    for (uint32_t i = 0; i < d.count; ++i) {
                        const auto &a = d.items[i];
                        if (a.kind == LIVE_ITEM_FIELD) {
                            ++marks;
                            EXPECT_EQ(a.colour, 15);
                            EXPECT_EQ((a.y - video_panel_y(&v)) / 40, used - v.first + 1);
                        }
                    }
                    EXPECT_EQ(marks, used >= v.first && used < v.first + 5 ? 1u : 0u);
                }
            }
        }
    }
}

TEST_F(PanelLines, reasons_fit_in_place)
{
    reasons();
    scopes_state.hindered = SCOPES_PHOTOS;
    v.solid = 1;
    reasons();
    video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, VIDEO_FULLSCREEN);
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
    reasons();
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_NORMAL);
    video_setting_choose(VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR);
    reasons();
    for (uint32_t setting : {VIDEO_OPENS + VIDEO_ROW_PAGES, VIDEO_RESETS + 1u}) {
        const video_row row = {setting, "Other", nullptr};
        EXPECT_STREQ(video_panel_reason(&row), "Set this in the menu, before the clip.");
    }
}
} // namespace
#endif
