// SPDX-License-Identifier: GPL-2.0-or-later
// The numbers that are set digit by digit, and the way from a line of the picture to its place and back (video_line.c).
// Real: video_line.c alone, it only calculates. A line is kept as one of 65536 parts of the height, so that it stays where it is in another movie size.
// Limits: every line of each movie size there and back, the first and the last part, each digit at 0 and 9 with its carry, numbers of one to four digits.
#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>

extern "C" {
#include "video_line.h"
}

namespace {

constexpr uint32_t kHeights[] = {576, 720, 1080, 2160, 4320};

uint32_t last_line(uint32_t lines)
{
    return lines < 2160 ? lines - 1 : lines - 2;
}

TEST(Line, comes_back_after_it_was_kept_as_a_part_of_the_height)
{
    for (const uint32_t lines : kHeights)
        for (uint32_t line = 0; line <= last_line(lines); line += lines < 2160 ? 1 : 2) {
            const uint32_t part = video_line_part(line, lines);
            ASSERT_LT(part, VIDEO_LINE_PARTS);
            ASSERT_EQ(video_line_number(part, lines), line) << "of " << lines;
        }
}

TEST(Line, is_kept_as_the_nearest_part)
{
    for (const uint32_t lines : kHeights)
        for (uint32_t line = 0; line <= last_line(lines); ++line)
            ASSERT_NEAR(video_line_part(line, lines), 65536.0 * line / lines, 0.5) << line << " of " << lines;
}

TEST(Line, stays_in_the_same_place_when_the_height_changes)
{
    for (const uint32_t from : kHeights)
        for (const uint32_t to : kHeights)
            for (uint32_t line = 0; line <= last_line(from); line += 34) {
                const double got = video_line_number(video_line_part(line, from), to), want = static_cast<double>(line) * to / from;
                ASSERT_LE(std::abs(got - want), to < 2160 ? 1.0 : 2.0) << line << " of " << from << " in " << to;
            }
}

TEST(Line, begins_at_0_and_ends_with_the_last_one_that_the_unit_takes)
{
    for (const uint32_t lines : kHeights) {
        EXPECT_EQ(video_line_number(0, lines), 0u);
        EXPECT_EQ(video_line_number(VIDEO_LINE_MIDDLE, lines), lines / 2);
        EXPECT_EQ(video_line_number(VIDEO_LINE_PARTS - 1, lines), last_line(lines));
    }
}

/* A part lies between two lines at the middle between them. For 4K and 8K these are the even ones, so a step is twice as large */
TEST(Line, changes_at_the_middle_between_two)
{
    const struct {
        uint32_t lines, first, step, last; // the first part of line 1 (of 2), and of the last line: 65536 x 718.5 / 720 = 65399.5
    } cases[] = {{720, 46, 1, 65400}, {1080, 31, 1, 65445}, {2160, 31, 2, 65445}, {4320, 16, 2, 65491}};
    for (const auto &c : cases) {
        EXPECT_EQ(video_line_number(1, c.lines), 0u);
        EXPECT_EQ(video_line_number(c.first - 1, c.lines), 0u) << c.lines;
        EXPECT_EQ(video_line_number(c.first, c.lines), c.step) << c.lines;
        EXPECT_EQ(video_line_number(c.first + 1, c.lines), c.step) << c.lines;
        EXPECT_EQ(video_line_number(c.last - 1, c.lines), last_line(c.lines) - c.step) << c.lines;
        EXPECT_EQ(video_line_number(c.last, c.lines), last_line(c.lines)) << c.lines;
        EXPECT_EQ(video_line_number(VIDEO_LINE_PARTS - 2, c.lines), last_line(c.lines));
    }
}

TEST(Line, is_even_from_2160_lines_on)
{
    for (const uint32_t lines : {2160u, 4320u})
        for (uint32_t part = 0; part < VIDEO_LINE_PARTS; ++part)
            ASSERT_EQ(video_line_number(part, lines) & 1, 0u);
}

TEST(Number, has_its_four_digits_and_its_text)
{
    for (uint32_t number = 0; number < 10000; ++number) {
        uint32_t got = 0;
        for (uint32_t digit = 0; digit < VIDEO_DIGITS; ++digit)
            got = 10 * got + video_number_digit(number, digit);
        ASSERT_EQ(got, number);
        char text[VIDEO_DIGITS + 1];
        ASSERT_EQ(video_number_text(number, text), std::to_string(number).size());
        ASSERT_EQ(text, std::to_string(number));
    }
}

/* With a minus sign, and hundredths with a point */
TEST(Number, has_its_sign_or_its_point)
{
    for (int32_t number = -1024; number <= 2048; ++number) {
        char text[VIDEO_NUMBER_BYTES];
        ASSERT_EQ(video_number_words(number, 0, text), std::to_string(number).size());
        ASSERT_EQ(text, std::to_string(number));
        if (number < 0)
            continue;
        char want[16];
        std::snprintf(want, sizeof want, "%d.%02d", number / 100, number % 100);
        ASSERT_EQ(video_number_words(number, 1, text), std::string(want).size());
        ASSERT_EQ(text, std::string(want));
    }
}

struct Step {
    int32_t number;
    uint32_t digit, up; // digit 0 is that of the thousands
    int32_t want;
    video_number of = {0, 1079, 1, 0};
};
class OneStep : public ::testing::TestWithParam<Step> {};
TEST_P(OneStep, carries_and_ends)
{
    const Step &step = GetParam();
    EXPECT_EQ(video_number_step(&step.of, step.number, step.digit, step.up), step.want)
        << step.number << (step.up ? " up" : " down") << " in digit " << step.digit;
}
INSTANTIATE_TEST_SUITE_P(FullHd, OneStep,
                         ::testing::Values(Step{100, 0, 1, 1079}, Step{1000, 0, 1, 1000}, Step{1050, 0, 0, 50}, Step{1000, 0, 0, 0}, Step{5, 0, 0, 5}, // thousands
                                           Step{999, 1, 1, 1079}, Step{1000, 1, 1, 1000}, Step{100, 1, 0, 0}, Step{99, 1, 0, 99}, Step{1050, 1, 0, 950},
                                           Step{1069, 2, 1, 1079}, Step{1070, 2, 1, 1070}, Step{9, 2, 0, 9}, Step{95, 2, 1, 105}, Step{105, 2, 0, 95},
                                           Step{999, 3, 1, 1000}, Step{1079, 3, 1, 1079}, Step{0, 3, 0, 0}, Step{1000, 3, 0, 999}));
// one below, at and above the worth of a digit downwards; upwards the numbers around the end, where a step gets shorter and then is none
INSTANTIATE_TEST_SUITE_P(FullHdLimits, OneStep,
                         ::testing::Values(Step{0, 3, 0, 0}, Step{1, 3, 0, 0}, Step{2, 3, 0, 1}, Step{9, 2, 0, 9}, Step{10, 2, 0, 0}, Step{11, 2, 0, 1},
                                           Step{99, 1, 0, 99}, Step{100, 1, 0, 0}, Step{101, 1, 0, 1}, Step{999, 0, 0, 999}, Step{1000, 0, 0, 0},
                                           Step{1001, 0, 0, 1}, Step{1077, 3, 1, 1078}, Step{1078, 3, 1, 1079}, Step{978, 1, 1, 1078},
                                           Step{979, 1, 1, 1079}, Step{980, 1, 1, 1079}, Step{998, 1, 1, 1079}, Step{1000, 1, 1, 1000}));
constexpr video_number kHd = {0, 719, 1, 0}, k4k = {0, 2158, 2, 0}, k8k = {0, 4318, 2, 0}; // the highest line, and the step of its last digit
INSTANTIATE_TEST_SUITE_P(OtherHeights, OneStep,
                         ::testing::Values(Step{699, 1, 1, 719, kHd}, Step{700, 1, 1, 700, kHd}, Step{719, 3, 1, 719, kHd}, Step{718, 3, 1, 719, kHd},
                                           Step{500, 0, 1, 500, kHd}, Step{719, 0, 0, 719, kHd}, // an HD number has no thousands
                                           Step{2154, 3, 1, 2156, k4k}, Step{2156, 3, 1, 2158, k4k}, Step{2158, 3, 1, 2158, k4k}, Step{2148, 2, 1, 2158, k4k},
                                           Step{2150, 2, 1, 2150, k4k}, Step{0, 3, 0, 0, k4k}, Step{2, 3, 0, 0, k4k}, Step{4, 3, 0, 2, k4k},
                                           Step{4314, 3, 1, 4316, k8k}, Step{4316, 3, 1, 4318, k8k}, Step{4318, 3, 1, 4318, k8k}, Step{4308, 2, 1, 4318, k8k},
                                           Step{4310, 2, 1, 4310, k8k}, Step{3998, 0, 1, 4318, k8k}, Step{4000, 0, 1, 4000, k8k}, Step{998, 0, 0, 998, k8k},
                                           Step{1002, 0, 0, 2, k8k}));

TEST(Number, in_steps_of_two_never_leaves_the_even_numbers)
{
    for (const uint32_t highest : {2158u, 4318u}) {
        const video_number of = {0, static_cast<int32_t>(highest), 2, 0};
        for (uint32_t number = 0; number <= highest; number += 2)
            for (uint32_t digit = 0; digit < VIDEO_DIGITS; ++digit) {
                const uint32_t up = video_number_step(&of, number, digit, 1), down = video_number_step(&of, number, digit, 0);
                ASSERT_TRUE(!(up & 1) && up >= number && up <= highest) << number << " up in digit " << digit << ": " << up;
                ASSERT_TRUE(!(down & 1) && down <= number) << number << " down in digit " << digit << ": " << down;
            }
        EXPECT_EQ(video_number_step(&of, 0, 3, 1), 2);
        EXPECT_EQ(video_number_step(&of, of.highest, 3, 0), of.highest - 2);
    }
}

/* The last step before each end and the one that would go beyond it, for each kind of number on the pages. A higher digit that is at its end already stays */
TEST(Number, ends_exactly_at_its_limits)
{
    const video_number hd = {0, 719, 1, 0}, ratio = {1, 999, 1, 1}, percent = {50, 150, 1, 0}, wide = {2, 2048, 2, 0}, high = {2, 1080, 2, 0}, y = {-540, 540, 1, 0},
                       left = {0, 2048, 1, 0}, eight_k = {0, 4318, 2, 0};
    for (const video_number *of : {&hd, &ratio, &percent, &wide, &high, &y, &left, &eight_k}) {
        const int32_t step = of->step;
        EXPECT_EQ(video_number_step(of, of->highest - step, 3, 1), of->highest);
        EXPECT_EQ(video_number_step(of, of->highest, 3, 1), of->highest);
        EXPECT_EQ(video_number_step(of, of->lowest + step, 3, 0), of->lowest);
        EXPECT_EQ(video_number_step(of, of->lowest, 3, 0), of->lowest);
    }
    const struct { const video_number *of; int32_t number; uint32_t digit, up; int32_t want; } steps[] = {
        {&hd, 699, 1, 1, 719},     {&hd, 700, 1, 1, 700},     {&y, 499, 1, 1, 540},         {&y, 500, 1, 1, 500},         {&y, -499, 1, 0, -540},
        {&y, -500, 1, 0, -500},    {&percent, 149, 2, 1, 150}, {&eight_k, 3998, 0, 1, 4318}, {&eight_k, 4000, 0, 1, 4000}, {&ratio, 500, 0, 1, 500},
        {&ratio, 500, 0, 0, 500},
    };
    for (const auto &one : steps)
        EXPECT_EQ(video_number_step(one.of, one.number, one.digit, one.up), one.want) << one.number << (one.up ? " up in " : " down in ") << one.digit;
}

/* Below 0 and with a lowest number of their own: up and down are mirrors of each other, and nothing leaves the range */
TEST(Number, goes_up_and_down_on_both_sides_of_0)
{
    const video_number place = {-1024, 1024, 1, 0}, percent = {50, 150, 1, 0}, size = {2, 2048, 2, 0};
    const struct { const video_number *of; int32_t number; uint32_t digit, up; int32_t want; } steps[] = {
        {&place, 0, 1, 0, -100},    {&place, -50, 1, 1, 50},     {&place, 50, 1, 0, -50},     {&place, -999, 1, 0, -1024}, {&place, -1000, 1, 0, -1000},
        {&place, -1024, 3, 0, -1024}, {&place, -1024, 0, 1, -24}, {&place, -24, 0, 0, -1024},  {&place, 5, 0, 1, 1005},     {&percent, 95, 2, 1, 105},
        {&percent, 95, 1, 1, 150},  {&percent, 105, 1, 0, 50},   {&percent, 50, 3, 0, 50},    {&percent, 55, 2, 0, 55},    {&percent, 95, 0, 1, 95},
        {&size, 10, 2, 0, 2},       {&size, 2, 3, 0, 2},         {&size, 2, 3, 1, 4},
    };
    for (const auto &step : steps)
        EXPECT_EQ(video_number_step(step.of, step.number, step.digit, step.up), step.want) << step.number << (step.up ? " up in " : " down in ") << step.digit;
    for (int32_t number = -1024; number <= 1024; ++number)
        for (uint32_t digit = 0; digit < VIDEO_DIGITS; ++digit) {
            const int32_t up = video_number_step(&place, number, digit, 1);
            ASSERT_TRUE(up >= number && up <= 1024) << number << " in " << digit;
            ASSERT_EQ(up, -video_number_step(&place, -number, digit, 0)) << number << " in " << digit;
        }
}

} // namespace
