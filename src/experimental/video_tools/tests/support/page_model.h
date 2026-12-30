/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A page of a menu in the form in which Canon keeps its own: a head, two rows with a list, two without. The numbers in it are made up; only the form is the
 * one that video_page_form.c looks for. */
#ifndef VIDEO_TOOLS_PAGE_MODEL_H
#define VIDEO_TOOLS_PAGE_MODEL_H
#include <cstdint>
#include <utility>
#include <vector>

#include "support/canon_memory.h"

extern "C" {
#include "live_dialog.h"
}

struct PageModel {
    static constexpr uint32_t NUMBER = 272u, PLACE = 0x5000u;                   /* in the table of dialogs, and the way from there to the page */
    static constexpr uint32_t VALUE_X = 300u, LIST_X = 290u, LIST_WIDTH = 400u; /* columns, which R Mod's pages have elsewhere */
    static constexpr uint32_t PLAIN_VALUE_X = 310u, RIGHT_SPACE = 30u;
    using Words = std::vector<uint32_t>;
    Words head = {1u, 1u | 4u << 16, 44u, 0x70u, 0x71u, 0x72u, 0x73u, 52u | 9u << 16, 0x80u, 0x81u, 0x82u, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u, 0x88u, 0x89u, 0x8Au};
    Words list = row(7u, 2u,
                     {{1u, {0x101u}}, {2u, {0x102u}}, {3u, {0x103u}}, {4u, {0x104u}}, {5u, {0x105u}}, {0x1Fu, {VALUE_X, 0u}}, {0x23u, {LIST_X, 0u}},
                      {0x24u, {LIST_WIDTH, 0u}}, {6u, {0x106u}}, {7u, {0x107u}}, {8u, {0x108u}}, {9u, {0x109u}}, {10u, {0x10Au}}, {11u, {0x10Bu}},
                      {12u, {0x10Cu}}, {0x26u, {RIGHT_SPACE}}});
    Words plain = row(23u, 4u, {{1u, {0x101u}}, {2u, {0x102u}}, {0x0Fu, {PLAIN_VALUE_X, 0u}}, {0x10u, {0x110u}}, {0x11u, {0x111u}}, {0x12u, {0x112u}}});

    /* Puts it into the camera's ROM */
    void store() const
    {
        CanonMemory &memory = canon_memory();
        memory[CANON_DIALOGS + 4u * NUMBER] = PLACE;
        uint32_t at = CANON_DIALOGS + PLACE;
        for (const Words &part : {head, list, Words(list.size(), 0xEEEEEEEEu), plain}) /* nobody reads the second row with a list */
            for (const uint32_t word : part) {
                memory[at] = word;
                at += 4u;
            }
    }

private:
    static Words row(uint32_t kind, uint32_t item, const std::vector<std::pair<uint32_t, Words>> &properties)
    {
        Words words = {kind | static_cast<uint32_t>(properties.size()) << 16, item, (92u + 52u * (item - 2u)) << 16, 720u | 52u << 16};
        for (const auto &[number, values] : properties) {
            words.push_back(number << 8 | static_cast<uint32_t>(4u * values.size()) << 24);
            words.insert(words.end(), values.begin(), values.end());
        }
        return words;
    }
};
#endif
