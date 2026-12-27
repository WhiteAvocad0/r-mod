/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The lines, numbers, boxes and letters in a diagram (scopes_lines.c). The tests read them from the map, and compare the places with those where the unit
 * counts such a brightness or colour. Built for an image without the menu and for one with it.
 * Real: scopes_lines.c, scopes_plan.c and with the menu scopes_look.c. Mock: the settings of the user. The map is one of the test, with words before and
 * behind it that must stay (support/diagram_map.h).
 * Limits: first and last line and column of each diagram, 15 and 16 points in a cell, cells that go over the end of a word, each first level and gain. */
#include "support/letters.h"

#include <cmath>
#include <gmock/gmock.h>
#include <random>

#ifdef R5_VIDEO_MENU
#include "support/chosen_settings.h"
#endif


namespace {

constexpr uint32_t SIGNALS[] = {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ};
constexpr uint32_t FREE_COLUMN = 160u; /* right of all numbers */

scopes_plan plan_for(uint32_t scope)
{
    scopes_plan plan{};
    EXPECT_EQ(scopes_plan_make(scope, 2048u, 1080u, &plan), 1u);
#ifdef R5_VIDEO_MENU
    scopes_look(&plan, scope, 0u);
#endif
    return plan;
}

DiagramMap empty_map(uint32_t scope) { return DiagramMap(scope == SCOPES_VECTORSCOPE ? 256u : 512u); }

DiagramMap drawn(uint32_t scope, uint32_t signal = SCOPES_SIGNAL_NORMAL)
{
    DiagramMap map = empty_map(scope);
    const scopes_plan plan = plan_for(scope);
    scopes_lines_draw(&plan, scope, signal, map.words());
    return map;
}

/* A line of a level: its line of the map, whether it is dashed, and its number */
struct Level {
    uint32_t y;
    bool dashed;
    std::string number;
    bool operator==(const Level &o) const { return y == o.y && dashed == o.dashed && number == o.number; }
};
void PrintTo(const Level &level, std::ostream *out) { *out << level.number << "% at " << level.y << (level.dashed ? " dashed" : ""); }

/* The number of the line y. With the menu it stands in its line, and beside it only at the edge of what is shown; without it on its line, or below it at
 * the top */
std::string number_at(const DiagramMap &map, uint32_t y, uint32_t wide, uint32_t tall)
{
    const uint32_t high = 7u * tall;
#ifdef R5_VIDEO_MENU
    const uint32_t shown = chosen.value[VIDEO_SET_WAVEFORM_GAIN] ? 127u : 128u;
    const uint32_t top = std::min(y < high / 2u ? 0u : y - high / 2u, shown - high);
#else
    const uint32_t top = y < high + 2u ? y + 2u : y - high - 1u;
#endif
    return word_in(map, 2u, top, wide, tall);
}

/* The lines from the lowest to the highest */
std::vector<Level> levels_in(const DiagramMap &map, uint32_t columns, uint32_t wide = 2u, uint32_t tall = 1u)
{
    std::vector<Level> levels;
    for (uint32_t y = map.lines(); y--;) {
        uint32_t cells = 0u, dashes = 0u;
        for (uint32_t x = FREE_COLUMN; x < columns; ++x) {
            cells += map.count(x, y) == 255u;
            dashes += map.count(x, y) == 255u && x % 8u < 4u;
        }
        if (!cells)
            continue;
        const bool dashed = cells == (columns - FREE_COLUMN) / 2u && dashes == cells;
        EXPECT_TRUE(dashed || cells == columns - FREE_COLUMN) << "line " << y << " has holes";
        levels.push_back({y, dashed, number_at(map, y, wide, tall)});
    }
    return levels;
}

bool is_drawn(const DiagramMap &map, double x, double y, uint32_t apart = 1u)
{
    const int32_t column = static_cast<int32_t>(std::lround(x)), line = static_cast<int32_t>(std::lround(y)), n = static_cast<int32_t>(apart);
    for (int32_t dx = -n; dx <= n; ++dx)
        for (int32_t dy = -n; dy <= n; ++dy)
            if (map.count(static_cast<uint32_t>(column + dx), static_cast<uint32_t>(line + dy)) == 255u)
                return true;
    return false;
}

class ScopesLines : public ::testing::Test {
protected:
    void SetUp() override
    {
#ifdef R5_VIDEO_MENU
        chosen = ChosenSettings();
        chosen.value[VIDEO_SET_WAVEFORM_SIZE] = 1u; /* 2x: a cell of the map is a point of the display */
#endif
    }
};

/* ---- waveform and parade ---- */

/* A level L of 0 to 1023 is counted in line 127 - L / 8 */
TEST_F(ScopesLines, TheLinesAreWhereTheUnitCountsTheseLevels)
{
    const std::vector<Level> usual = {{127u, false, "0"}, {96u, true, "25"}, {64u, true, "50"}, {32u, true, "75"}, {0u, false, "100"}};
    EXPECT_EQ(levels_in(drawn(SCOPES_WAVEFORM), 512u), usual);
    EXPECT_EQ(levels_in(drawn(SCOPES_PARADE), 384u), usual);
    EXPECT_EQ(levels_in(drawn(SCOPES_WAVEFORM, SCOPES_SIGNAL_PQ), 512u), usual);
    /* Canon Log has black at 64 and white at 940 */
    EXPECT_EQ(levels_in(drawn(SCOPES_WAVEFORM, SCOPES_SIGNAL_LOG), 512u),
              (std::vector<Level>{{119u, false, "0"}, {92u, true, "25"}, {65u, true, "50"}, {37u, true, "75"}, {10u, false, "100"}}));
}

/* The lines of 0 and 100 % have no gaps: from the first column, or from behind their number, to the last one */
TEST_F(ScopesLines, TheOuterLinesGoFromEdgeToEdge)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE}) {
        const uint32_t columns = scope == SCOPES_PARADE ? 384u : 512u;
#ifdef R5_VIDEO_MENU /* a letter with its gap has 6 points, each 4 cells wide at Size Normal and 2 at the others; the number begins in cell 2 */
        for (uint32_t size : {0u, 1u}) {
            chosen.value[VIDEO_SET_WAVEFORM_SIZE] = size;
            const uint32_t letter = size ? 12u : 24u, black = 2u + letter, white = 2u + 3u * letter; /* "0" and "100" */
#else
        {
            const uint32_t black = 0u, white = 0u;
#endif
            const DiagramMap map = drawn(scope);
            for (const auto &[y, first] : {std::pair<uint32_t, uint32_t>{127u, black}, {0u, white}}) {
                for (uint32_t x = first; x < columns; ++x)
                    ASSERT_EQ(map.count(x, y), 255u) << x << " " << y;
                if (first) {
                    EXPECT_EQ(map.count(first - 1u, y), 0u) << y; /* the gap behind the number */
                }
            }
        }
    }
}

TEST_F(ScopesLines, NothingIsDrawnBesideTheParade)
{
    const DiagramMap map = drawn(SCOPES_PARADE);
    for (uint32_t y = 0u; y < map.lines(); ++y)
        for (uint32_t x = 384u; x < map.cells(); ++x)
            ASSERT_EQ(map.cell(x, y), 0u) << x << " " << y;
}

/* ---- the trace ---- */

/* A cell with 16 points of the picture or more belongs to the trace. The two lower bits of a cell are the unit's in any case */
void expect_below_the_trace(uint32_t scope, uint32_t signal, uint32_t line)
{
    std::mt19937 random(scope * 8u + signal);
    DiagramMap before = empty_map(scope);
    for (uint32_t y = 0u; y < before.lines(); ++y)
        for (uint32_t x = 0u; x < before.cells(); ++x)
            before.set_cell(x, y, random() % 2u ? random() & 0x3FFu : random() & 0x7Fu);
    DiagramMap map = before, lines = empty_map(scope);
    const scopes_plan plan = plan_for(scope);
    scopes_lines_draw(&plan, scope, signal, map.words());
    scopes_lines_draw(&plan, scope, signal, lines.words());
    for (uint32_t y = 0u; y < map.lines(); ++y)
        for (uint32_t x = 0u; x < map.cells(); ++x) {
            const bool under = lines.count(x, y) != 0u && before.count(x, y) < 16u;
            ASSERT_EQ(map.count(x, y), under ? line : before.count(x, y)) << x << " " << y;
            ASSERT_EQ(map.cell(x, y) & 3u, before.cell(x, y) & 3u) << x << " " << y;
        }
    DiagramMap again = map;
    scopes_lines_draw(&plan, scope, signal, again.words());
    EXPECT_TRUE(again == map);
}

TEST_F(ScopesLines, TheTraceStandsOverTheLines)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE})
        for (uint32_t signal : SIGNALS)
            expect_below_the_trace(scope, signal, SCOPES_CELL_SECOND);
}

/* ---- vectorscope ---- */

struct Colour {
    double red, green, blue;
    const char *name;
    int32_t text; /* from the middle of the box to that of the letters */
};
const Colour bar[] = {{1, 0, 0, "R", 15}, {1, 0, 1, "Mg", 15}, {0, 0, 1, "B", 15}, {0, 1, 1, "Cy", -15}, {0, 1, 0, "G", -15}, {1, 1, 0, "Yl", -15}};

/* The box stands where the unit counts this colour, or one cell beside */
void expect_box(const DiagramMap &map, const Colour &c, double x, double y)
{
    int boxes = 0;
    for (int32_t bx = static_cast<int32_t>(x) - 1; bx <= static_cast<int32_t>(x) + 2; ++bx)
        for (int32_t by = static_cast<int32_t>(y) - 1; by <= static_cast<int32_t>(y) + 2; ++by) {
            bool whole = true;
            for (int32_t i = -5; i <= 5 && whole; ++i)
                for (int32_t side : {-5, 5})
                    whole = whole && map.count(static_cast<uint32_t>(bx + i), static_cast<uint32_t>(by + side)) == 255u
                            && map.count(static_cast<uint32_t>(bx + side), static_cast<uint32_t>(by + i)) == 255u;
            if (!whole)
                continue;
            ++boxes;
            const uint32_t wide = c.name[1] ? 22u : 10u;
            EXPECT_EQ(word_in(map, static_cast<uint32_t>(bx) - wide / 2u, static_cast<uint32_t>(by + c.text - 7), 2u, 2u), c.name);
        }
    EXPECT_EQ(boxes, 1) << c.name << " " << x << " " << y;
}

/* The colours of a bar of 75 % by the published factors for red and blue. A colour difference of 4 is one cell */
TEST_F(ScopesLines, EachColourOfTheBarHasItsBoxWithItsLetters)
{
    for (uint32_t signal : SIGNALS) {
        const double red = signal == SCOPES_SIGNAL_NORMAL ? 0.2126 : 0.2627, blue = signal == SCOPES_SIGNAL_NORMAL ? 0.0722 : 0.0593;
        const double full = signal == SCOPES_SIGNAL_LOG ? 896.0 : 1023.0;
        const DiagramMap map = drawn(SCOPES_VECTORSCOPE, signal);
        for (const Colour &c : bar) {
            const double y = red * c.red + (1.0 - red - blue) * c.green + blue * c.blue;
            expect_box(map, c, 128.0 + 0.75 * full * (c.blue - y) / (2.0 - 2.0 * blue) / 4.0, 127.0 - 0.75 * full * (c.red - y) / (2.0 - 2.0 * red) / 4.0);
        }
    }
}

TEST_F(ScopesLines, TheLettersOfABoxTouchNeitherTheCrossNorTheCircleNorTheBox)
{
    for (uint32_t signal : SIGNALS) {
        const DiagramMap map = drawn(SCOPES_VECTORSCOPE, signal);
        uint32_t found = 0u;
        for (uint32_t y = 1u; y + 15u < 256u; ++y)
            for (uint32_t x = 1u; x + 11u < 256u; ++x) {
                const std::string word = word_in(map, x, y, 2u, 2u);
                for (const Colour &c : bar) {
                    const uint32_t wide = c.name[1] ? 22u : 10u;
                    if (word != c.name || x + wide + 1u >= 256u)
                        continue;
                    ++found;
                    for (uint32_t i = 0u; i < wide + 2u; ++i) { /* the cells around the word are free */
                        EXPECT_EQ(map.count(x - 1u + i, y - 1u), 0u) << c.name;
                        EXPECT_EQ(map.count(x - 1u + i, y + 14u), 0u) << c.name;
                    }
                    for (uint32_t i = 0u; i < 14u; ++i) {
                        EXPECT_EQ(map.count(x - 1u, y + i), 0u) << c.name;
                        EXPECT_EQ(map.count(x + wide, y + i), 0u) << c.name;
                    }
                }
            }
        EXPECT_EQ(found, 6u);
    }
}

/* A display that shows less of the map: what lies outside is left out, and the rest is as it was */
TEST_F(ScopesLines, NothingIsDrawnOutsideOfWhatTheDisplayShows)
{
    constexpr uint32_t COLUMNS = 200u, LINES = 180u;
    const DiagramMap whole = drawn(SCOPES_VECTORSCOPE);
    DiagramMap part = empty_map(SCOPES_VECTORSCOPE);
    scopes_plan plan = plan_for(SCOPES_VECTORSCOPE);
    plan.layer[10] = COLUMNS;
    plan.layer[11] = LINES;
    scopes_lines_draw(&plan, SCOPES_VECTORSCOPE, SCOPES_SIGNAL_NORMAL, part.words());
    for (uint32_t y = 0u; y < 256u; ++y)
        for (uint32_t x = 0u; x < 256u; ++x)
            ASSERT_EQ(part.count(x, y), x < COLUMNS && y < LINES ? whole.count(x, y) : 0u) << x << " " << y;
}

TEST_F(ScopesLines, TheCircleTheCrossAndTheLineOfSkinTonesAreWhole)
{
    const DiagramMap map = drawn(SCOPES_VECTORSCOPE);
    const double degree = std::acos(-1.0) / 180.0;
    for (int angle = 0; angle < 360; ++angle)
        EXPECT_TRUE(is_drawn(map, 128.0 + 125.0 * std::cos(angle * degree), 127.0 - 125.0 * std::sin(angle * degree))) << angle;
    for (uint32_t i = 3u; i <= 252u; ++i) {
        EXPECT_EQ(map.count(i, 127u), 255u) << i;
        EXPECT_EQ(map.count(128u, i), 255u) << i;
    }
    for (const auto &[x, y] : {std::pair<uint32_t, uint32_t>{3u, 127u}, {253u, 127u}, {128u, 2u}, {128u, 252u}}) /* 125 cells from the middle, 128 and 127 */
        EXPECT_EQ(map.count(x, y), 255u) << x << " " << y;
    for (const auto &[x, y] : {std::pair<uint32_t, uint32_t>{2u, 127u}, {254u, 127u}, {128u, 1u}, {128u, 253u}})
        EXPECT_EQ(map.count(x, y), 0u) << x << " " << y;
    for (int length = 0; length <= 116; ++length)
        EXPECT_TRUE(is_drawn(map, 128.0 - length * std::sin(33.0 * degree), 127.0 - length * std::cos(33.0 * degree))) << length;
    for (uint32_t y = 0u; y < 256u; ++y)
        for (uint32_t x = 0u; x < 256u; ++x)
            if (std::hypot(x - 128.0, y - 127.0) > 126.0) {
                ASSERT_EQ(map.count(x, y), 0u) << x << " " << y;
            }
}

#ifdef R5_VIDEO_MENU
/* ---- as chosen in the menu ---- */

/* The levels that the diagram shows, from the lowest to the highest, for a normal picture */
std::vector<Level> expected_levels(uint32_t signal, uint32_t gain, uint32_t first_percent)
{
    const uint32_t steps[3] = {25u, 10u, 5u}, black = signal == SCOPES_SIGNAL_LOG ? 64u : 0u, range = signal == SCOPES_SIGNAL_LOG ? 876u : 1023u;
    const int32_t first = first_percent ? static_cast<int32_t>(first_percent * 1024u / 100u) - 1 : 0;
    std::vector<Level> levels;
    for (uint32_t percent = 0u; percent <= 100u; percent += steps[gain]) {
        const int32_t above = static_cast<int32_t>(black + range * percent / 100u) - first, y = 127 - above / (8 >> gain);
        if (above >= 0 && y >= 0 && y < (gain ? 127 : 128)) /* with a gain the lowest line of the map is not shown */
            levels.push_back({static_cast<uint32_t>(y), percent != 0u && percent != 100u, std::to_string(percent)});
    }
    return levels;
}

TEST_F(ScopesLines, WithAGainTheLinesAreCloserTogetherAndEachHasItsNumber)
{
    const uint32_t percents[7] = {0u, 15u, 30u, 45u, 50u, 60u, 75u};
    for (uint32_t size = 0u; size < 2u; ++size)
        for (uint32_t signal : SIGNALS)
            for (uint32_t gain = 0u; gain < 3u; ++gain)
                for (uint32_t level = 0u; level < (gain == 2u ? 7u : gain == 1u ? 5u : 1u); ++level) {
                    SCOPED_TRACE(::testing::Message() << "size " << size << " signal " << signal << " gain " << gain << " from " << percents[level]);
                    chosen.value[VIDEO_SET_WAVEFORM_SIZE] = size;
                    chosen.value[VIDEO_SET_WAVEFORM_GAIN] = gain;
                    chosen.value[VIDEO_SET_WAVEFORM_LEVEL] = level;
                    const std::vector<Level> want = expected_levels(signal, gain, percents[level]);
                    /* Normal: the display shows two cells as one point, so the letters are twice as large in the map */
                    EXPECT_EQ(levels_in(drawn(SCOPES_WAVEFORM, signal), 512u, size ? 2u : 4u, size ? 1u : 2u), want);
                    EXPECT_GE(want.size(), 4u);
                }
}

/* With 2x a line of the map has four of the 1024 levels, with 4x two. Line 127 begins with the chosen level and is not shown, so with 2x from 50 % on
 * (level 511) 90 %, that is 920, stands 409 / 4 = 102 lines higher: in line 25 */
TEST_F(ScopesLines, SomeLinesCalculatedByHand)
{
    const struct {
        uint32_t signal, gain, level;
        std::vector<std::pair<uint32_t, std::string>> lines; /* from the lowest to the highest */
    } cases[] = {
        {SCOPES_SIGNAL_NORMAL, 1u, 4u, {{102u, "60"}, {76u, "70"}, {51u, "80"}, {25u, "90"}}}, /* 100 % is one line above the picture */
        {SCOPES_SIGNAL_NORMAL, 2u, 4u, {{102u, "55"}, {76u, "60"}, {51u, "65"}, {25u, "70"}}},
        {SCOPES_SIGNAL_NORMAL, 2u, 5u, {{102u, "65"}, {76u, "70"}, {50u, "75"}, {25u, "80"}}}, /* from 613 on */
        {SCOPES_SIGNAL_NORMAL, 2u, 6u, {{102u, "80"}, {76u, "85"}, {51u, "90"}, {25u, "95"}}}, /* from 767 on */
        {SCOPES_SIGNAL_LOG, 1u, 4u, {{108u, "60"}, {86u, "70"}, {64u, "80"}, {42u, "90"}, {20u, "100"}}}, /* Canon Log: 0 to 100 % is 64 to 940 */
        {SCOPES_SIGNAL_LOG, 2u, 6u, {{107u, "85"}, {85u, "90"}, {63u, "95"}, {41u, "100"}}},
    };
    for (const auto &c : cases) {
        SCOPED_TRACE(::testing::Message() << c.signal << " " << c.gain << " " << c.level);
        chosen.value[VIDEO_SET_WAVEFORM_GAIN] = c.gain;
        chosen.value[VIDEO_SET_WAVEFORM_LEVEL] = c.level;
        const DiagramMap map = drawn(SCOPES_PARADE, c.signal);
        std::vector<std::pair<uint32_t, std::string>> lines;
        for (const Level &level : levels_in(map, 384u))
            lines.emplace_back(level.y, level.number);
        EXPECT_EQ(lines, c.lines);
        for (uint32_t x = 0u; x < map.cells(); ++x)
            EXPECT_EQ(map.count(x, 127u), 0u) << "this line is not shown";
    }
}

TEST_F(ScopesLines, WithASpotTheLinesHaveTheColourOfTheTraceAndAreWeaker)
{
    chosen.value[VIDEO_SET_WAVEFORM_TYPE] = VIDEO_TYPE_SPOT;
    chosen.value[VIDEO_SET_VECTOR_TYPE] = VIDEO_VECTOR_SPOT;
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_VECTORSCOPE})
        expect_below_the_trace(scope, SCOPES_SIGNAL_NORMAL, 0x60u);
}

TEST_F(ScopesLines, OfAnEnlargedVectorscopeOnlyWhatIsSeenIsDrawn)
{
    const DiagramMap whole = drawn(SCOPES_VECTORSCOPE);
    for (uint32_t gain : {1u, 2u}) {
        chosen.value[VIDEO_SET_VECTOR_GAIN] = gain;
        const DiagramMap map = drawn(SCOPES_VECTORSCOPE);
        const uint32_t half = 128u >> gain;
        for (uint32_t y = 0u; y < 256u; ++y)
            for (uint32_t x = 0u; x < 256u; ++x) {
                if (x >= 128u + half || y >= 128u + half) {
                    ASSERT_EQ(map.count(x, y), 0u);
                } else if (x >= 128u - half && y >= 128u - half) {
                    ASSERT_EQ(map.count(x, y), whole.count(x, y));
                }
            }
    }
}
#endif

} // namespace
