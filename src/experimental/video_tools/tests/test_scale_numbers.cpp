// SPDX-License-Identifier: GPL-2.0-or-later
// The numbers beside the lines of the waveform (scopes_lines.c) can be told apart: for each size, gain, first level and kind of picture signal there is a
// free line of the display between two numbers, and none stands beside another.
// Real: scopes_lines.c, scopes_plan.c, scopes_look.c, video_settings.c, video_line.c. The map is one of the test.
// Limits: each size with each gain and each first level, both diagrams with numbers, the number at the upper edge.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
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
/* The digits 0 to 9: seven rows of five points, the first one in the highest bit */
constexpr uint64_t rows(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g)
{
    return a << 30 | b << 25 | c << 20 | d << 15 | e << 10 | f << 5 | g;
}
constexpr uint64_t kDigits[] = {
    rows(0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E), rows(0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E), rows(0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F),
    rows(0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E), rows(0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02), rows(0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E),
    rows(0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E), rows(0x1F, 0x01, 0x02, 0x04, 0x04, 0x08, 0x08), rows(0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E),
    rows(0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C),
};
/* SMPTE ST 2084: the code of a brightness, 0 to 1 for 0 to 10,000 nits */
double pq(double nits)
{
    const double power = std::pow(nits / 10000., 2610. / 16384.);
    return std::pow((3424. / 4096. + 2413. / 128. * power) / (1. + 2392. / 128. * power), 2523. / 32.);
}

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
    /* The digits of the number at this line, Size Normal: a point of a letter is four cells wide and two lines high */
    std::string digits(const Number &number) const
    {
        std::string text;
        for (uint32_t x = 2;; x += 24) {
            uint64_t points = 0;
            for (uint32_t row = 0; row < 7; ++row)
                for (uint32_t column = 0; column < 5; ++column)
                    points = points << 1 | (drawn(x + 4 * column, number.first + 2 * row) ? 1 : 0);
            const auto found = std::find(std::begin(kDigits), std::end(kDigits), points);
            if (found == std::end(kDigits))
                return text;
            text += static_cast<char>('0' + (found - std::begin(kDigits)));
        }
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
        for (const uint32_t signal : {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ, SCOPES_SIGNAL_PQ_NITS})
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

/* The lines of HDR PQ in nits stand where the standard has these brightnesses, and each one says which it is */
TEST_F(ScaleNumbers, nits_stand_where_the_standard_has_them)
{
    const std::vector<uint32_t> all[3] = {{0, 10, 100, 1000, 10000},
                                          {0, 1, 5, 20, 100, 400, 1000, 4000, 10000},
                                          {0, 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000}};
    const uint32_t percents[] = {0, 15, 30, 45, 50, 60, 75};
    for (uint32_t gain = 0; gain < 3; ++gain)
        for (uint32_t level = 0; level < (gain == 2 ? 7u : gain ? 5u : 1u); ++level) {
            SCOPED_TRACE(::testing::Message() << "gain " << gain << " level " << level);
            ASSERT_NO_FATAL_FAILURE(draw(SCOPES_WAVEFORM, SCOPES_SIGNAL_PQ_NITS, 0, gain, level));
            const int first = percents[level] ? static_cast<int>(percents[level]) * 1024 / 100 - 1 : 0;
            std::vector<std::pair<uint32_t, std::string>> want, got;
            for (auto nits = all[gain].rbegin(); nits != all[gain].rend(); ++nits) {
                const int code = static_cast<int>(std::lround(1023 * pq(*nits)));
                const int y = 127 - ((code - first) >> (3 - gain));
                if (code >= first && y >= 0 && y < (gain ? 127 : 128)) // with a gain the lowest line is not shown
                    want.emplace_back(y, std::to_string(*nits));
            }
            for (const Number &number : numbers(0))
                got.emplace_back(number.line, digits(number));
            EXPECT_EQ(got, want);
        }
}

/* Percents say so as before, for a picture in HDR PQ too */
TEST_F(ScaleNumbers, percents_of_a_picture_in_pq)
{
    ASSERT_NO_FATAL_FAILURE(draw(SCOPES_WAVEFORM, SCOPES_SIGNAL_PQ, 0, 0, 0));
    std::vector<std::string> got;
    for (const Number &number : numbers(0))
        got.push_back(digits(number));
    EXPECT_EQ(got, (std::vector<std::string>{"100", "75", "50", "25", "0"}));
}

/* Of Y, Pb and Pr only Y is a brightness: the other two keep one line, that of no colour in their middle */
TEST_F(ScaleNumbers, nits_only_for_the_brightness_of_ypbpr)
{
    video_settings_state = {};
    ASSERT_TRUE(scopes_plan_make(SCOPES_PARADE, 2048, 1080, &plan_));
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_YPBPR);
    video_settings_use();
    scopes_look(&plan_, SCOPES_PARADE, 0);
    map_.assign(kWords, 0);
    scopes_lines_draw(&plan_, SCOPES_PARADE, SCOPES_SIGNAL_PQ_NITS, map_.data());
    const uint32_t third = plan_.layer[10] / 3;
    std::vector<uint32_t> in_y, in_the_others;
    for (uint32_t y = 0; y < plan_.layer[11]; ++y) {
        uint32_t left = 0, right = 0;
        for (uint32_t x = third - 8; x < third; ++x)
            left += drawn(x, y);
        for (uint32_t x = third; x < plan_.layer[10]; ++x)
            right += drawn(x, y);
        if (left)
            in_y.push_back(y);
        if (right)
            in_the_others.push_back(y);
    }
    EXPECT_EQ(in_y, (std::vector<uint32_t>{0, 31, 62, 89, 127}));
    EXPECT_EQ(in_the_others, (std::vector<uint32_t>{63}));
}

/* The row "Vertical Scale for HDR" counts for a picture in HDR PQ and for no other, and a value that the list does not have counts as IRE */
TEST_F(ScaleNumbers, the_choice_counts_for_hdr_pq_only)
{
    video_settings_state = {};
    for (const uint32_t signal : {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ})
        EXPECT_EQ(scopes_look_signal(signal), signal);
    video_setting_choose(VIDEO_SET_WAVEFORM_HDR_SCALE, VIDEO_SCALE_NITS);
    video_settings_use();
    EXPECT_EQ(scopes_look_signal(SCOPES_SIGNAL_NORMAL), static_cast<uint32_t>(SCOPES_SIGNAL_NORMAL));
    EXPECT_EQ(scopes_look_signal(SCOPES_SIGNAL_LOG), static_cast<uint32_t>(SCOPES_SIGNAL_LOG));
    EXPECT_EQ(scopes_look_signal(SCOPES_SIGNAL_PQ), static_cast<uint32_t>(SCOPES_SIGNAL_PQ_NITS));
    video_settings_state.menu[VIDEO_SET_WAVEFORM_HDR_SCALE] = 3;
    video_settings_use();
    EXPECT_EQ(scopes_look_signal(SCOPES_SIGNAL_PQ), static_cast<uint32_t>(SCOPES_SIGNAL_PQ));
}
} // namespace
