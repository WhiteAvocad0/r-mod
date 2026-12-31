// SPDX-License-Identifier: GPL-2.0-or-later
// The row "Waveform Lines" with Zebra: the levels of Canon's zebra are read (scopes_view.c) and drawn as lines with the names Z1 and Z2 (scopes_lines.c).
// Real: scopes_view.c, scopes_lines.c, scopes_plan.c, scopes_look.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: Canon's memory (support/canon_memory.h) and the map.
// Limits: the first and the last level of Canon's list, two levels side by side and the same one twice, the upper edge, each size, words that are wrong and
// then right again.
#include "support/canon_memory.h"

extern "C" {
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
const struct scopes_api scopes_api = [] {
    struct scopes_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    return api;
}();
}

namespace {

constexpr uint32_t kSettings = 0x40000000, kZebra = kSettings + CANON_SETTING_ZEBRA; // on, patterns, number of level 1, number of level 2
using Percents = std::pair<uint32_t, uint32_t>;

class ZebraLevels : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_memory()[CANON_GUI_SETTINGS] = kSettings;
    }
    static Percents read(uint32_t patterns, uint32_t first, uint32_t second, uint32_t on = 1)
    {
        const uint32_t words[] = {on, patterns, first, second};
        for (uint32_t i = 0; i < 4; ++i)
            canon_memory()[kZebra + 4 * i] = words[i];
        return read();
    }
    static Percents read()
    {
        uint32_t percent[2] = {77, 77};
        scopes_zebra(percent);
        return {percent[0], percent[1]};
    }
};

TEST_F(ZebraLevels, are_those_of_the_patterns_that_are_chosen)
{
    EXPECT_EQ(read(0, 13, 20), Percents(70, 0));
    EXPECT_EQ(read(1, 13, 20), Percents(0, 100));
    EXPECT_EQ(read(2, 13, 20), Percents(70, 100));
    EXPECT_EQ(read(2, 13, 20, 0), Percents(70, 100)) << "also while the stripes are off";
}

TEST_F(ZebraLevels, go_over_all_of_canons_list)
{
    for (uint32_t n = 0; n < 40; ++n)
        EXPECT_EQ(read(2, n, n), Percents(n <= 18 ? 5 * n + 5 : 0, n >= 10 && n <= 20 ? 5 * n : 0)) << n;
}

/* A word that is wrong for ever gives no line, and never another number. When it is right again, so is the line. */
TEST_F(ZebraLevels, a_wrong_word_leaves_out_its_line_until_it_is_right_again)
{
    for (const uint32_t wrong : {3u, 0x100u, 0xFFFFFFFFu})
        EXPECT_EQ(read(wrong, 13, 20), Percents(0, 0));
    for (const uint32_t wrong : {19u, 0x80000000u, 0xFFFFFFFFu})
        EXPECT_EQ(read(2, wrong, 20), Percents(0, 100));
    for (const uint32_t wrong : {0u, 9u, 21u, 0xFFFFFFFFu})
        EXPECT_EQ(read(2, 13, wrong), Percents(70, 0));
    for (const uint32_t wrong : {0u, 0x40000001u, 0xFFFFFFF0u}) {
        canon_memory()[CANON_GUI_SETTINGS] = wrong;
        EXPECT_EQ(read(), Percents(0, 0));
    }
    canon_memory()[CANON_GUI_SETTINGS] = kSettings;
    EXPECT_EQ(read(2, 13, 20), Percents(70, 100));
}

/* ---- the lines ---- */
class ZebraLines : public ::testing::Test {
protected:
    struct Line {
        uint32_t y, end; // of the map, and the first column that is free behind it
        bool operator==(const Line &other) const { return y == other.y && end == other.end; }
        friend std::ostream &operator<<(std::ostream &out, const Line &line) { return out << line.y << " to " << line.end; }
    };
    static constexpr uint32_t kGuard = 0xA5A5A5A5, kWords = 0x5000;
    scopes_plan plan_ = {};
    std::vector<uint32_t> map_;

    uint32_t cell(uint32_t x, uint32_t y) const
    {
        const uint32_t bit = (y * plan_.layer[4] + x) * 10;
        return static_cast<uint32_t>((map_[bit / 32] | static_cast<uint64_t>(map_[bit / 32 + 1]) << 32) >> bit % 32 & 0x3FF) >> 2;
    }
    std::vector<Line> draw(uint32_t signal, uint32_t first, uint32_t second, uint32_t type = VIDEO_TYPE_LINE, uint32_t size = 0, uint32_t gain = 0,
                           uint32_t level = 0, uint32_t fill = 0, uint32_t scale = 0)
    {
        video_settings_state = {};
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, type);
        video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, size);
        video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, gain);
        video_setting_choose(VIDEO_SET_WAVEFORM_LEVEL, level);
        video_settings_use();
        const uint32_t scope = type >= VIDEO_TYPE_RGB ? SCOPES_PARADE : SCOPES_WAVEFORM, percent[2] = {first, second};
        EXPECT_TRUE(scopes_plan_make(scope, 2048, 1080, &plan_));
        scopes_look(&plan_, scope, 0);
        map_.assign(kWords + 1, fill);
        map_[kWords] = kGuard;
        scopes_lines_zebra(&plan_, signal, percent, scale, map_.data());
        EXPECT_EQ(map_[kWords], kGuard);
        std::vector<Line> lines;
        for (uint32_t y = 0; y < plan_.layer[11]; ++y) {
            uint32_t x = 0;
            while (x < plan_.layer[10] && cell(x, y))
                ++x;
            if (x)
                lines.push_back({y, x});
        }
        return lines;
    }
    /* The names, by the lowest row of their letters: Z has it filled, 1 its middle, and 2 all of it */
    std::vector<uint32_t> lit(uint32_t from, uint32_t to) const
    {
        std::vector<uint32_t> rows;
        for (uint32_t y = 0; y < plan_.layer[11]; ++y)
            for (uint32_t x = from; x < to; ++x)
                if (cell(x, y)) {
                    rows.push_back(y);
                    break;
                }
        return rows;
    }
};

TEST_F(ZebraLines, stand_at_the_code_of_their_percent)
{
    // A letter is 24 cells wide at Size Normal, so a name is 48. The line ends 2 before it. 70 % of 1023 is 716, and 716 / 8 = 89.
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 70, 0), (std::vector<Line>{{127 - 89, 512 - 48 - 2}}));
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 0, 100), (std::vector<Line>{{0, 462}}));
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 70, 100), (std::vector<Line>{{0, 462}, {38, 462}}));
    EXPECT_EQ(draw(SCOPES_SIGNAL_LOG, 70, 0), (std::vector<Line>{{127 - ((64 + 876 * 70 / 100) >> 3), 462}})) << "Canon Log has 0 to 100 % at 64 to 940";
    EXPECT_EQ(draw(SCOPES_SIGNAL_PQ, 70, 0), draw(SCOPES_SIGNAL_NORMAL, 70, 0));
    EXPECT_TRUE(draw(SCOPES_SIGNAL_NORMAL, 0, 0).empty());
}

TEST_F(ZebraLines, go_with_the_gain)
{
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 40, 90, VIDEO_TYPE_LINE, 0, 1, 0), (std::vector<Line>{{127 - (409 >> 2), 462}})) << "90 % is above the diagram";
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 40, 90, VIDEO_TYPE_LINE, 0, 1, 4), (std::vector<Line>{{127 - ((920 - 511) >> 2), 462}})) << "40 % is below it";
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 80, 90, VIDEO_TYPE_LINE, 0, 2, 6), (std::vector<Line>{{127 - ((920 - 767) >> 1), 462}, {127 - ((818 - 767) >> 1), 462}}));
}

TEST_F(ZebraLines, names_of_close_lines_stand_side_by_side)
{
    draw(SCOPES_SIGNAL_NORMAL, 70, 75);
    EXPECT_FALSE(lit(512 - 96, 512 - 48).empty()) << "Z2 to the left of Z1";
    EXPECT_EQ(lit(512 - 48, 512).back(), lit(512 - 48, 512).front() + 13) << "one name of 14 lines";
    EXPECT_EQ(lit(512 - 96, 512 - 48).back(), lit(512 - 96, 512 - 48).front() + 13);
    const std::vector<Line> same = draw(SCOPES_SIGNAL_NORMAL, 60, 60);
    EXPECT_EQ(same, (std::vector<Line>{{127 - (613 >> 3), 512 - 96 - 2}})) << "one line with both names";
    EXPECT_FALSE(lit(512 - 96, 512 - 48).empty());
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 70, 90).front().end, 462u) << "far enough from each other";
}

TEST_F(ZebraLines, of_ypbpr_only_the_brightness_has_them)
{
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 70, 0, VIDEO_TYPE_RGB), (std::vector<Line>{{38, 384 - 48 - 2}}));
    EXPECT_EQ(draw(SCOPES_SIGNAL_NORMAL, 70, 0, VIDEO_TYPE_YPBPR), (std::vector<Line>{{38, 128 - 48 - 2}}));
    EXPECT_TRUE(lit(128, 384).empty());
}

TEST_F(ZebraLines, at_the_upper_edge_no_name_covers_the_other)
{
    draw(SCOPES_SIGNAL_NORMAL, 85, 100); // lines 19 and 0, names in rows 12 to 25 and 0 to 13
    EXPECT_FALSE(lit(512 - 96, 512 - 48).empty());
}

/* Every cell outside: right of the diagram or of its Y, and below its last line, also where a gain hides the lowest one */
TEST_F(ZebraLines, stay_inside_the_diagram_at_each_size)
{
    for (const uint32_t type : {VIDEO_TYPE_LINE, VIDEO_TYPE_RGB, VIDEO_TYPE_YPBPR})
        for (const uint32_t size : {0u, 1u, 2u})
            for (const uint32_t gain : {0u, 1u})
                for (uint32_t first = 5; first <= 95; first += 5)
                    for (uint32_t second = 50; second <= 100; second += 25) {
                        SCOPED_TRACE(::testing::Message() << type << " " << size << " " << gain << " " << first << " " << second);
                        const std::vector<Line> lines = draw(SCOPES_SIGNAL_NORMAL, first, second, type, size, gain);
                        if (!gain) {
                            ASSERT_EQ(lines.size(), first == second ? 1u : 2u);
                        }
                        const uint32_t columns = type == VIDEO_TYPE_YPBPR ? plan_.layer[10] / 3 : plan_.layer[10];
                        for (uint32_t y = 0; y < 128; ++y)
                            for (uint32_t x = y < plan_.layer[11] ? columns : 0; x < plan_.layer[4]; ++x)
                                ASSERT_EQ(cell(x, y), 0u) << x << ", " << y;
                        for (uint32_t word = 128 * plan_.layer[4] * 10 / 32; word < kWords; ++word)
                            ASSERT_EQ(map_[word], 0u) << word;
                    }
}

/* ---- together with the scale, on one map ---- */
class ZebraAndScale : public ZebraLines {
protected:
    struct Letters {
        uint32_t left, right, top; // columns and first row; 14 rows at Size Normal
    };
    /* 1: these letters look the same as without the other lines: nothing else is lit between and beside their points */
    void expect_same(const Letters &at, const std::vector<uint32_t> &alone) const
    {
        for (uint32_t y = at.top; y < at.top + 14; ++y)
            for (uint32_t x = at.left; x < at.right; ++x)
                ASSERT_EQ(cell(x, y), bits(alone, x, y)) << x << ", " << y;
    }
    uint32_t bits(const std::vector<uint32_t> &map, uint32_t x, uint32_t y) const
    {
        const uint32_t bit = (y * plan_.layer[4] + x) * 10;
        return static_cast<uint32_t>((map[bit / 32] | static_cast<uint64_t>(map[bit / 32 + 1]) << 32) >> bit % 32 & 0x3FF) >> 2;
    }
    static uint32_t top(uint32_t line) { return std::min(line < 7 ? 0 : line - 7, 128u - 14); }
};

TEST_F(ZebraAndScale, no_line_goes_through_a_number_or_a_name)
{
    const struct { uint32_t percent, line; } numbers[] = {{25, 96}, {50, 64}, {75, 32}, {100, 0}};
    for (const auto &number : numbers) {
        for (int near = -10; near <= 0; near += 5) {
            SCOPED_TRACE(::testing::Message() << number.percent << " " << near);
            const uint32_t first = number.percent + near, second = number.percent > 60 ? number.percent : 0;
            draw(SCOPES_SIGNAL_NORMAL, first == 100 ? 95 : first, second);
            const std::vector<uint32_t> names = map_;
            draw(SCOPES_SIGNAL_NORMAL, 0, 0, VIDEO_TYPE_LINE, 0, 0, 0, 0, 1);
            const std::vector<uint32_t> scale = map_;
            draw(SCOPES_SIGNAL_NORMAL, first == 100 ? 95 : first, second, VIDEO_TYPE_LINE, 0, 0, 0, 0, 1);
            expect_same({0, 2 + 48, top(number.line)}, scale);
            for (const uint32_t percent : {first == 100 ? 95 : first, second})
                if (percent)
                    expect_same({512 - 48, 512, top(127 - (percent * 1023 / 100 >> 3))}, names);
        }
    }
}

TEST_F(ZebraAndScale, a_number_that_reaches_into_the_names_is_left_out)
{
    draw(SCOPES_SIGNAL_NORMAL, 0, 100, VIDEO_TYPE_YPBPR);
    const std::vector<uint32_t> names = map_;
    draw(SCOPES_SIGNAL_PQ_NITS, 0, 100, VIDEO_TYPE_YPBPR, 0, 0, 0, 0, 1); // 10000 needs 122 of the 128 columns
    expect_same({80, 128, 0}, names);
    EXPECT_EQ(cell(0, 0), cell(77, 0)) << "the line of the zebra from the edge on";
    EXPECT_NE(cell(0, 0), 0u);
    EXPECT_EQ(cell(3, 9), 0u) << "no digit";
}


/* The trace is what the diagram is for: no line covers it */
TEST_F(ZebraLines, leave_the_trace_as_it_is)
{
    draw(SCOPES_SIGNAL_NORMAL, 70, 100, VIDEO_TYPE_LINE, 0, 0, 0, 0xFFFFFFFF);
    EXPECT_TRUE(std::all_of(map_.begin(), map_.end() - 1, [](uint32_t word) { return word == 0xFFFFFFFF; }));
}
} // namespace
