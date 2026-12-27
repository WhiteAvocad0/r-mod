// SPDX-License-Identifier: GPL-2.0-or-later
// The numbers beside the lines of the waveform (scopes_lines.c) can be told apart: for each size, gain, first level and kind of picture signal there is a
// free line of the display between two numbers, and none stands beside another.
// Real: scopes_lines.c, scopes_plan.c, scopes_look.c, video_settings.c, video_line.c. The map is one of the test.
// Limits: each size with each gain and each first level, both diagrams with numbers, the number at the upper edge.
#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {

constexpr uint32_t kGuard = 0xA5A5A5A5, kWords = 0x5000;

class ScaleNumbers : public ::testing::Test {
protected:
    struct Number {
        uint32_t line, first, last; // the line of the map, and the lines that its number covers
    };
    scopes_plan plan_ = {};
    std::vector<uint32_t> map_;

    bool drawn(uint32_t x, uint32_t y) const
    {
        const uint32_t bit = (y * plan_.layer[4] + x) * 10, shift = bit % 32;
        const uint64_t two = map_[bit / 32] | static_cast<uint64_t>(map_[bit / 32 + 1]) << 32;
        return two >> shift & 0x3FC;
    }
    void draw(uint32_t scope, uint32_t signal, uint32_t size, uint32_t gain, uint32_t level)
    {
        video_settings_state = {};
        video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, size);
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, gain);
        video_setting_choose(VIDEO_SET_WAVEFORM_LEVEL, level);
        video_settings_use();
        ASSERT_TRUE(scopes_plan_make(scope, 2048, 1080, &plan_));
        scopes_look(&plan_, scope, 0);
        map_.assign(kWords + 1, 0);
        map_[kWords] = kGuard;
        scopes_lines_draw(&plan_, scope, signal, map_.data());
        ASSERT_EQ(map_[kWords], kGuard);
    }
    /* The lines at the right, where no number is, and for each one the rows of its number at the left */
    std::vector<Number> numbers(uint32_t size) const
    {
        const uint32_t high = size ? 7 : 14, columns = (size ? 2 : 4) * 6, lines = plan_.layer[11];
        std::vector<Number> out;
        for (uint32_t y = 0; y < lines; ++y) {
            uint32_t cells = 0;
            for (uint32_t x = plan_.layer[10] - 64; x < plan_.layer[10]; ++x)
                cells += drawn(x, y);
            if (!cells)
                continue;
            const uint32_t top = std::min(y < high / 2 ? 0 : y - high / 2, lines - high);
            Number is = {y, lines, 0};
            for (uint32_t row = top; row < top + high; ++row)
                for (uint32_t x = 2; x < 2 + 3 * columns; ++x)
                    if (drawn(x, row)) {
                        is.first = std::min(is.first, row);
                        is.last = row;
                    }
            EXPECT_EQ(is.first, top);
            EXPECT_EQ(is.last, top + high - 1);
            out.push_back(is);
        }
        return out;
    }
};

TEST_F(ScaleNumbers, stand_in_their_line_and_never_touch)
{
    for (const uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE})
        for (const uint32_t signal : {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ})
            for (const uint32_t size : {0u, 1u, 2u})
                for (const uint32_t gain : {0u, 1u, 2u})
                    for (uint32_t level = 0; level < (gain == 2 ? 7u : gain ? 5u : 1u); ++level) {
                        SCOPED_TRACE(::testing::Message() << "scope " << scope << " signal " << signal << " size " << size << " gain " << gain
                                                          << " level " << level);
                        ASSERT_NO_FATAL_FAILURE(draw(scope, signal, size, gain, level));
                        const std::vector<Number> all = numbers(size);
                        ASSERT_GE(all.size(), 3u);
                        for (size_t i = 0; i < all.size(); ++i) {
                            EXPECT_LE(all[i].first, all[i].line);
                            EXPECT_GE(all[i].last, all[i].line);
                            if (i) {
                                EXPECT_GT(all[i].first, all[i - 1].last + 1) << "no free line between two numbers";
                            }
                        }
                    }
}

/* 100 and 75 percent at Size Normal: the first at the upper edge, the second in the middle of its line */
TEST_F(ScaleNumbers, at_the_upper_edge)
{
    ASSERT_NO_FATAL_FAILURE(draw(SCOPES_WAVEFORM, SCOPES_SIGNAL_NORMAL, 0, 0, 0));
    const std::vector<Number> all = numbers(0);
    ASSERT_EQ(all.size(), 5u);
    EXPECT_EQ(all[0].line, 0u);
    EXPECT_EQ(all[0].last, 13u);
    EXPECT_EQ(all[1].line, 32u);
    EXPECT_EQ(all[1].first, 25u);
}

TEST_F(ScaleNumbers, no_line_goes_through_a_number)
{
    ASSERT_NO_FATAL_FAILURE(draw(SCOPES_WAVEFORM, SCOPES_SIGNAL_NORMAL, 0, 0, 0));
    for (uint32_t x = 2 + 2 * 24 - 4; x < 2 + 2 * 24; ++x) // behind the two digits of 50 a letter ends with a free column, and then the line begins
        EXPECT_FALSE(drawn(x, 64));
    EXPECT_FALSE(drawn(1, 64));
}
} // namespace
