// SPDX-License-Identifier: GPL-2.0-or-later
// Dialogs made from a window with no items. All lengths in the dialog are in bytes.
// Real: live_dialog_items.c.
// Mocks: Canon's dialog whose head is copied.
// Limits: every length of a word, with its zero and what fills up to a whole word.
#include <gtest/gtest.h>
#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

extern "C" {
#include "live_dialog.h"
}

namespace {
constexpr uint32_t table = 0xE0010000u, offset = 0x1000u;
constexpr uint32_t window[] = {1, 1, 0, 0, 0, 0, 0, 52, 720u << 16, 480, 0, 0, 0, 0, 0, 0, 0, 0, 0};
}

extern "C" {
const struct live_dialog_api live_dialog_api = [] {
    struct live_dialog_api api = {};
    api.read = [](uint32_t address) {
        if (address == table + 4 * LIVE_DIALOG_MODEL)
            return offset;
        return window[(address - table - offset) / 4];
    };
    return api;
}();
}

namespace {
using Words = std::vector<uint32_t>;
constexpr uint32_t untouched = 0xCCCCCCCC;

// Check the room before the first write, then the end of the last item.
void check(const std::vector<live_dialog_item> &items, const Words &expected)
{
    Words out(expected.size() + 1, untouched);
    const uint32_t bytes = 4 * expected.size();
    EXPECT_EQ(live_dialog_write(table, items.data(), items.size(), out.data(), bytes - 1), 0u);
    EXPECT_EQ(out, Words(out.size(), untouched));
    EXPECT_EQ(live_dialog_write(table, items.data(), items.size(), out.data(), bytes), bytes);
    EXPECT_EQ(out.back(), untouched);
    out.pop_back();
    EXPECT_EQ(out, expected);
}

TEST(LiveText, old_items_keep_every_word)
{
    std::vector<live_dialog_item> items(5);
    items[0].kind = LIVE_ITEM_FIELD;
    items[0].colour = 15;
    items[1].kind = LIVE_ITEM_WORD;
    items[1].points = 16;
    std::copy_n("1234567", 8, items[1].word);
    items[2].kind = LIVE_ITEM_BUTTON;
    items[2].colour = LIVE_BUTTON_SOLID;
    items[3].kind = LIVE_ITEM_PICTURE;
    items[3].colour = 0x750;
    items[4].kind = LIVE_ITEM_GROUND;
    for (auto &item : items) {
        item.x = 2;
        item.y = 3;
        item.w = item.h = 30;
    }

    check(items, {
        1, 0x50001, 40, 0, 0, 0, 0, 52, 720u << 16, 480, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x7000A, 2, 0x30002, 0x1E001E, 0x04000300, 0, 0x04000400, 0,
        0x04000900, 1, 0x04010B00, 1, 0x04031000, 0x4000000F, 0x04031100, 0x40000001, 0x04031200, 0x40000001,
        0x9000E, 3, 0x30002, 0x1E001E, 0x04000300, 0, 0x04000400, 0,
        0x04030800, 0x40000001, 0x08020900, 0x34333231, 0x373635, 0x04010D00, 1,
        0x040A0F00, 3, 0x04031500, 0x40000002, 0x04001600, 1, 0x040A1700, 16,
        0x8000A, 4, 0x30002, 0x1E001E, 0x04000300, 0, 0x04000400, 0,
        0x04000900, 1, 0x04000D00, 1, 0x04040F00, 0x4000000B, 0x04031000, 0x40000002, 0x04031100, 0x40000077, 0x04031200, 0x40000077,
        0x90001, 5, 0x30002, 0x1E001E, 0x04000300, 0, 0x04000400, 0,
        0x04040E00, 0x40000750, 0x04030F00, 0x40000001, 0x04001400, 1, 0x04091500, 2, 0x04031600, 0x40000086, 0x04091900, 30, 0x04091A00, 30,
        0x7000A, 6, 0x30002, 0x1E001E, 0x04000300, 0, 0x04000400, 0,
        0x04000900, 1, 0x04010B00, 1, 0x04031000, 0x40000002, 0x04031100, 0x40000002, 0x04031200, 0x40000002,
    });
}

TEST(LiveText, every_length_including_the_zero_and_the_padding)
{
    const std::string alphabet = "abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (size_t n = 0; n <= alphabet.size(); ++n) {
        SCOPED_TRACE(n);
        const std::string line = alphabet.substr(0, n);
        std::string packed = line.substr(0, 47);
        do {
            packed += '\0';
        } while (packed.size() % 4);
        std::vector<live_dialog_item> items;
        Words want(std::begin(window), std::end(window));
        for (const auto align : {LIVE_TEXT_LEFT, LIVE_TEXT_MIDDLE, LIVE_TEXT_RIGHT}) {
            for (const bool grey : {false, true}) {
                live_dialog_item item = {};
                item.kind = LIVE_ITEM_TEXT;
                item.colour = align | (grey ? uint32_t(LIVE_TEXT_GREY) : 0u);
                item.points = 14;
                item.text = line.c_str();
                items.push_back(item);
                want.insert(want.end(), {
                    0x9000E, 1u + uint32_t(items.size()), 0, 0, 0x04000300, 0, 0x04000400, 0,
                    0x04030800, grey ? 0x40000034u : 0x40000001u, 0x020900u | uint32_t(packed.size()) << 24,
                });
                for (size_t i = 0; i < packed.size(); i += 4)
                    want.push_back(packed[i] | packed[i + 1] << 8 | packed[i + 2] << 16 | packed[i + 3] << 24);
                want.insert(want.end(), {0x04010D00, uint32_t(align), 0x040A0F00, 3, 0x04031500, 0x40000002, 0x04001600, 1, 0x040A1700, 14});
            }
        }
        want[1] = 0x60001;
        want[2] = 54;
        check(items, want);
    }
}
} // namespace
