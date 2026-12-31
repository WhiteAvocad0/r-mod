/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A map of the waveform unit for a test: cells of 10 bits, packed without gaps, in lines of "cells" cells. The upper 8 bits of a cell are its count, the
 * lower 2 stay as the unit wrote them. The words before and behind the map must never change. */
#ifndef VIDEO_TOOLS_DIAGRAM_MAP_H
#define VIDEO_TOOLS_DIAGRAM_MAP_H
#include <cstdint>
#include <gtest/gtest.h>
#include <string>
#include <vector>

extern "C" {
#include "scopes.h"
}

class DiagramMap {
public:
    explicit DiagramMap(uint32_t cells = 512u) : cells_(cells), words_(WORDS + 2u * GUARD, 0u)
    {
        for (uint32_t i = 0u; i < GUARD; ++i)
            words_[i] = words_[GUARD + WORDS + i] = 0xDEADBEEFu;
    }
    ~DiagramMap()
    {
        for (uint32_t i = 0u; i < GUARD; ++i)
            if (words_[i] != 0xDEADBEEFu || words_[GUARD + WORDS + i] != 0xDEADBEEFu)
                ADD_FAILURE() << "written outside of the map";
    }
    volatile uint32_t *words() { return words_.data() + GUARD; }
    uint32_t cells() const { return cells_; }
    uint32_t lines() const { return WORDS * 32u / 10u / cells_; }
    uint32_t cell(uint32_t x, uint32_t y) const
    {
        const uint64_t bit = (static_cast<uint64_t>(y) * cells_ + x) * 10u;
        const uint32_t *w = words_.data() + GUARD + bit / 32u;
        const uint64_t two = w[0] | static_cast<uint64_t>(w[1]) << 32;
        return static_cast<uint32_t>(two >> bit % 32u) & 0x3FFu;
    }
    void set_cell(uint32_t x, uint32_t y, uint32_t value)
    {
        const uint64_t bit = (static_cast<uint64_t>(y) * cells_ + x) * 10u;
        uint32_t *w = words_.data() + GUARD + bit / 32u;
        uint64_t two = w[0] | static_cast<uint64_t>(w[1]) << 32;
        two = (two & ~(0x3FFull << bit % 32u)) | static_cast<uint64_t>(value) << bit % 32u;
        w[0] = static_cast<uint32_t>(two);
        w[1] = static_cast<uint32_t>(two >> 32);
    }
    uint32_t count(uint32_t x, uint32_t y) const { return cell(x, y) >> 2; }
    void set_count(uint32_t x, uint32_t y, uint32_t count) { set_cell(x, y, count << 2 | (cell(x, y) & 3u)); }
    bool operator==(const DiagramMap &other) const { return words_ == other.words_; }

private:
    static constexpr uint32_t WORDS = SCOPES_MAP_BYTES / 4u, GUARD = 1000u;
    uint32_t cells_;
    std::vector<uint32_t> words_;
};
#endif
