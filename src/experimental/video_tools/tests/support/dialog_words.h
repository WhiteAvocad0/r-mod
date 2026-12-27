/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Reads a description of a dialog as Canon's window system does: a head, then items with a kind, a number, a place and properties of their own length. */
#ifndef VIDEO_TOOLS_DIALOG_WORDS_H
#define VIDEO_TOOLS_DIALOG_WORDS_H
#include <cstdint>
#include <gtest/gtest.h>
#include <map>
#include <string>
#include <vector>

struct DialogProperty {
    uint32_t form = 0u;
    std::vector<uint32_t> words;
    uint32_t value() const { return words.at(0); }
    /* The letters of a word, up to its end */
    std::string text() const
    {
        std::string text;
        for (uint32_t i = 0u; i < 4u * words.size(); ++i) {
            const char c = static_cast<char>(words[i / 4u] >> 8u * (i % 4u));
            if (!c)
                break;
            text += c;
        }
        return text;
    }
};

struct DialogItem {
    uint32_t kind, number;
    int32_t x, y;
    uint32_t w, h;
    std::map<uint32_t, DialogProperty> properties;
    const DialogProperty &at(uint32_t property) const { return properties.at(property); }
};

/* How many bytes a description has that stands at the beginning of a larger memory, by the number of its items */
inline uint32_t dialog_bytes(const uint32_t *words, uint32_t head)
{
    uint32_t at = head;
    for (uint32_t items = words[1] >> 16; items; --items) {
        uint32_t left = words[at] >> 16;
        for (at += 4u; left; --left)
            at += 1u + (words[at] >> 24) / 4u;
    }
    return 4u * at;
}

/* The items of a description with a head of "head" words. All of its words have to belong to an item */
inline std::vector<DialogItem> dialog_items(const uint32_t *words, uint32_t bytes, uint32_t head)
{
    std::vector<DialogItem> items;
    uint32_t properties = 0u;
    const uint32_t *w = words + head, *const end = words + bytes / 4u;
    while (w < end) {
        DialogItem item{w[0] & 0xFFFFu, w[1], static_cast<int16_t>(w[2] & 0xFFFFu), static_cast<int16_t>(w[2] >> 16), w[3] & 0xFFFFu, w[3] >> 16, {}};
        uint32_t left = w[0] >> 16;
        properties += left;
        for (w += 4; left && w < end; --left) {
            const uint32_t property = *w++, length = property >> 24;
            EXPECT_EQ(length % 4u, 0u);
            EXPECT_EQ(property & 0xFFu, 0u);
            EXPECT_EQ(item.properties.count(property >> 8 & 0xFFu), 0u) << "twice the same property";
            item.properties[property >> 8 & 0xFFu] = {property >> 16 & 0xFFu, std::vector<uint32_t>(w, w + length / 4u)};
            w += length / 4u;
        }
        EXPECT_EQ(left, 0u);
        items.push_back(item);
    }
    EXPECT_EQ(w, end);
    EXPECT_EQ(words[1] >> 16, items.size());
    EXPECT_EQ(words[2], properties);
    return items;
}
#endif
