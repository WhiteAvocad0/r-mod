/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Attack and Persistence of a diagram (scopes_trace.c): how bright a cell gets, how it fades, and that all else in the map stays as it was.
 * Real: scopes_trace.c. Mocks: a map as the unit writes it (support/diagram_map.h, with words before and behind it that must stay) and Canon's timer.
 * Limits: each of the 256 counts at each place that a cell can have in a word, the first and last cell of the pieces of 128 cells in which the map is
 * worked through, choices above the last one, the timer through 0, and the sum of the times at 0xFFFFFFFF. */
#include "support/diagram_map.h"
#include "support/scopes_canon.h"

#include <random>

extern "C" {
#include "scopes_trace.h"
}

using ::testing::NiceMock;

namespace {

enum { NORMAL, HIGH, MAX };
enum { OFF, SHORT, LONG };
constexpr uint32_t LINE = SCOPES_CELL_SECOND;

class ScopesTrace : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_trace_state = {};
    }
    /* All counts, 256 of each, at each place that a cell has in a word */
    static DiagramMap all_counts()
    {
        DiagramMap map;
        for (uint32_t y = 0u; y < map.lines(); ++y)
            for (uint32_t x = 0u; x < map.cells(); ++x)
                map.set_cell(x, y, ((x / 2u + y) & 255u) << 2 | (x + y) % 4u);
        return map;
    }
    /* The counts that a cell with each count gets. The same count gives the same everywhere, and the lower bits stay */
    static std::vector<uint32_t> shades(uint32_t attack)
    {
        const DiagramMap before = all_counts();
        DiagramMap map = before;
        scopes_trace_run(map.words(), nullptr, attack, OFF, LINE);
        std::vector<uint32_t> shade(256u, 999u);
        for (uint32_t y = 0u; y < map.lines(); ++y)
            for (uint32_t x = 0u; x < map.cells(); ++x) {
                uint32_t &of = shade.at(before.count(x, y));
                of = of == 999u ? map.count(x, y) : of;
                EXPECT_EQ(map.count(x, y), of);
                EXPECT_EQ(map.cell(x, y) & 3u, before.cell(x, y) & 3u);
            }
        return shade;
    }
    /* How many diagrams it takes until nothing is left of each count, when the picture is empty from now on. 0 and those of lines have 1 */
    static std::vector<uint32_t> gone_after(uint32_t persistence)
    {
        DiagramMap shown;
        std::vector<uint32_t> gone(256u, 0u);
        for (uint32_t count = 0u; count < 256u; ++count)
            shown.set_count(count, 3u, count);
        for (uint32_t n = 1u; n < 100u; ++n) {
            DiagramMap map;
            scopes_trace_run(map.words(), shown.words(), NORMAL, persistence, LINE);
            for (uint32_t count = 0u; count < 256u; ++count) {
                if (gone[count])
                    continue;
                if (count) {
                    EXPECT_LT(map.count(count, 3u), shown.count(count, 3u)) << count;
                }
                if (!map.count(count, 3u))
                    gone[count] = n;
            }
            shown = map;
        }
        return gone;
    }
    /* One diagram that takes so many microseconds */
    static void run_for(uint32_t microseconds, uint32_t attack = HIGH, uint32_t persistence = OFF)
    {
        uint32_t &timer = canon_memory()[CANON_MICROSECOND_TIMER];
        timer = 5u; /* so that it runs through 0 */
        int reads = 0;
        canon_memory().before_read = [&](uint32_t) { timer -= reads++ ? microseconds : 0u; };
        DiagramMap map, shown;
        scopes_trace_run(map.words(), shown.words(), attack, persistence, LINE);
        EXPECT_EQ(reads, 2);
        EXPECT_TRUE(map == DiagramMap()) << "nothing was counted, so nothing may be seen";
    }
    NiceMock<WaveformUnit> unit;
};

TEST_F(ScopesTrace, NormalAndOffTouchNothingAndCostNothing)
{
    const DiagramMap before = all_counts();
    DiagramMap map = before, shown = before;
    int reads = 0;
    canon_memory().before_read = [&reads](uint32_t) { ++reads; };
    scopes_trace_run(map.words(), shown.words(), NORMAL, OFF, LINE);
    scopes_trace_run(map.words(), nullptr, NORMAL, LONG, LINE);                               /* nothing was there before */
    scopes_trace_run(map.words(), shown.words(), TRACE_ATTACKS, TRACE_PERSISTENCES, LINE); /* no choices of ours */
    EXPECT_TRUE(map == before);
    EXPECT_EQ(reads, 0);
}

TEST_F(ScopesTrace, AttackMakesFewPointsBrighterAndNothingDarker)
{
    for (uint32_t attack : {HIGH, MAX}) {
        const std::vector<uint32_t> shade = shades(attack);
        EXPECT_EQ(shade[0], 0u);
        EXPECT_EQ(shade[255], 255u); /* that is a line, or the trace of a spot */
        for (uint32_t count = 1u; count < 256u; ++count) {
            EXPECT_GE(shade[count], count);
            EXPECT_GE(shade[count], shade[count - 1u]) << count; /* more points are never darker than fewer */
        }
    }
    const std::vector<uint32_t> high = shades(HIGH), max = shades(MAX);
    EXPECT_EQ(high[1], 86u);
    EXPECT_EQ(max[1], 129u);
    EXPECT_EQ(high[16], 165u);
    EXPECT_EQ(max[16], 179u);
    for (uint32_t count = 0u; count < 256u; ++count)
        EXPECT_GE(max[count], high[count]);
}

/* One step for each doubling of the count; High begins two steps higher, Max four. The highest step is 179, and a brighter cell keeps its count */
TEST_F(ScopesTrace, EachCountHasTheBrightnessOfItsStep)
{
    const uint32_t steps[8] = {43u, 64u, 86u, 107u, 129u, 150u, 165u, 179u};
    for (uint32_t attack : {HIGH, MAX}) {
        const std::vector<uint32_t> shade = shades(attack);
        for (uint32_t count = 1u, step = 2u * attack; count < 256u; ++count) {
            step += count > 1u && (count & (count - 1u)) == 0u;
            EXPECT_EQ(shade[count], std::max(count, steps[std::min(step, 7u)])) << attack << " " << count;
        }
    }
}

/* The map is worked through in pieces of 40 words, that is 128 cells, and in these in groups of 16. A cell alone in its group is not forgotten */
TEST_F(ScopesTrace, TheFirstAndTheLastCellOfAPieceCount)
{
    const std::vector<uint32_t> cells = {0u, 15u, 16u, 111u, 112u, 127u, 128u, 65407u, 65408u, 65519u, 65520u, 65535u};
    DiagramMap map, want;
    for (uint32_t cell = 0u; cell < 65536u; ++cell) { /* the lower bits alone are no count */
        map.set_cell(cell % 512u, cell / 512u, 3u);
        want.set_cell(cell % 512u, cell / 512u, 3u);
    }
    DiagramMap shown = map, fading = map;
    for (uint32_t cell : cells) {
        map.set_count(cell % 512u, cell / 512u, 1u);
        shown.set_count(cell % 512u, cell / 512u, 172u);
        want.set_count(cell % 512u, cell / 512u, 86u);
    }
    scopes_trace_run(map.words(), nullptr, HIGH, OFF, LINE);
    EXPECT_TRUE(map == want);
    scopes_trace_run(fading.words(), shown.words(), NORMAL, SHORT, LINE); /* the half of 172 */
    EXPECT_TRUE(fading == want);
}

TEST_F(ScopesTrace, OfTheNewAndTheFadedCountTheBrighterOneStays)
{
    const struct {
        uint32_t attack, persistence, was, want;
    } cases[] = {{HIGH, SHORT, 170u, 86u}, {HIGH, SHORT, 172u, 86u}, {HIGH, SHORT, 174u, 87u}, /* 1 gives 86, and 85, 86 or 87 is left */
                 {HIGH, SHORT, 200u, 100u}, {HIGH, LONG, 200u, 175u}, {MAX, SHORT, 200u, 129u}, {MAX, LONG, 200u, 175u}, {MAX, LONG, 1u, 129u}};
    for (const auto &c : cases) {
        DiagramMap map, shown;
        map.set_cell(12u, 0u, 1u << 2 | 2u); /* its count begins at bit 26 of a word, so it goes on in the next one */
        shown.set_cell(12u, 0u, c.was << 2 | 1u);
        scopes_trace_run(map.words(), shown.words(), c.attack, c.persistence, LINE);
        EXPECT_EQ(map.count(12u, 0u), c.want) << c.attack << " " << c.persistence << " " << c.was;
        EXPECT_EQ(map.cell(12u, 0u) & 3u, 2u);
    }
}

TEST_F(ScopesTrace, ADiagramFadesInItsTime)
{
    const std::vector<uint32_t> shorts = gone_after(SHORT), longs = gone_after(LONG);
    for (uint32_t count = 1u; count < 255u; ++count) {
        EXPECT_TRUE(shorts[count] >= 1u && shorts[count] <= 8u) << count;
        EXPECT_TRUE(longs[count] >= 1u && longs[count] <= 31u) << count;
    }
    EXPECT_EQ(shorts[254], 8u);
    EXPECT_GE(longs[100], 20u);
    EXPECT_EQ(longs[254], 31u);
}

TEST_F(ScopesTrace, TheBrighterOneOfNewAndOldIsSeen)
{
    std::mt19937 random(5u);
    DiagramMap map, shown;
    for (uint32_t y = 0u; y < map.lines(); ++y)
        for (uint32_t x = 0u; x < map.cells(); ++x) {
            map.set_cell(x, y, random() & 0x3FFu);
            shown.set_cell(x, y, random() & 0x3FFu);
        }
    for (uint32_t line : {SCOPES_CELL_SECOND, SCOPES_CELL_WEAK})
        for (uint32_t persistence : {SHORT, LONG}) {
            DiagramMap now = map;
            scopes_trace_run(now.words(), shown.words(), NORMAL, persistence, line);
            for (uint32_t y = 0u; y < map.lines(); ++y)
                for (uint32_t x = 0u; x < map.cells(); ++x) {
                    const uint32_t was = shown.count(x, y);
                    const uint32_t left = was == 255u || was == line ? 0u : persistence == SHORT ? was / 2u : was * 7u / 8u;
                    const uint32_t bright = std::max(map.count(x, y), left);
                    ASSERT_EQ(now.count(x, y), bright == SCOPES_CELL_WEAK && line == SCOPES_CELL_WEAK ? bright + 1u : bright) << x << " " << y;
                    ASSERT_EQ(now.cell(x, y) & 3u, map.cell(x, y) & 3u);
                }
        }
}

/* The lines are drawn into each map anew; a faded one would be a shadow of a line that has moved */
TEST_F(ScopesTrace, LinesAndTheTraceOfASpotLeaveNoShadow)
{
    DiagramMap map, shown;
    shown.set_count(1u, 1u, SCOPES_CELL_SECOND);
    shown.set_count(2u, 1u, SCOPES_CELL_WEAK);
    scopes_trace_run(map.words(), shown.words(), NORMAL, LONG, SCOPES_CELL_WEAK);
    EXPECT_TRUE(map == DiagramMap());
}

/* With a spot the lines are cells with 0x60. A trace with just this count, new or on its way down, fades like its neighbours all the same */
TEST_F(ScopesTrace, ATraceWithTheCountOfALineFadesToo)
{
    constexpr uint32_t WEAK = SCOPES_CELL_WEAK;
    for (const auto &[persistence, falls_to] : {std::make_pair(uint32_t(SHORT), 192u), std::make_pair(uint32_t(LONG), 110u)}) { /* 192 / 2 and 110 * 7 / 8 are 0x60 */
        DiagramMap shown, first;
        first.set_count(0u, 5u, WEAK - 1u);
        first.set_count(1u, 5u, WEAK);
        first.set_count(2u, 5u, WEAK + 1u);
        shown.set_count(3u, 5u, falls_to);
        scopes_trace_run(first.words(), shown.words(), NORMAL, persistence, WEAK);
        EXPECT_EQ(first.count(0u, 5u), WEAK - 1u);
        EXPECT_EQ(first.count(1u, 5u), WEAK + 1u);
        EXPECT_EQ(first.count(2u, 5u), WEAK + 1u);
        EXPECT_EQ(first.count(3u, 5u), WEAK + 1u);
        DiagramMap second;
        scopes_trace_run(second.words(), first.words(), NORMAL, persistence, WEAK);
        for (uint32_t x = 0u; x < 4u; ++x)
            EXPECT_EQ(second.count(x, 5u), persistence == SHORT ? first.count(x, 5u) / 2u : first.count(x, 5u) * 7u / 8u) << x;
    }
}

TEST_F(ScopesTrace, AnotherAttackCountsFromTheNextDiagramOn)
{
    const uint32_t want[3] = {1u, 86u, 129u};
    for (uint32_t attack : {MAX, HIGH, NORMAL, MAX, NORMAL, HIGH}) {
        DiagramMap map, shown;
        map.set_count(0u, 0u, 1u);
        scopes_trace_run(map.words(), shown.words(), attack, SHORT, LINE); /* with Persistence, or Normal would do nothing at all */
        EXPECT_EQ(map.count(0u, 0u), want[attack]);
    }
}

TEST_F(ScopesTrace, TheTimeIsMeasuredForEachChoice)
{
    for (uint32_t took : {100u, 300u, 200u})
        run_for(took);
    EXPECT_EQ(scopes_trace_state.runs, 3u);
    EXPECT_EQ(scopes_trace_state.total, 600u);
    EXPECT_EQ(scopes_trace_state.longest, 300u);
    run_for(50u, MAX);
    EXPECT_EQ(scopes_trace_state.runs, 1u);
    EXPECT_EQ(scopes_trace_state.total, 50u);
    EXPECT_EQ(scopes_trace_state.longest, 50u);
    for (uint32_t took : {0u, 1u, 50u, 51u, 50u})
        run_for(took, MAX);
    EXPECT_EQ(scopes_trace_state.runs, 6u);
    EXPECT_EQ(scopes_trace_state.total, 202u);
    EXPECT_EQ(scopes_trace_state.longest, 51u);
    run_for(10u, MAX, SHORT); /* another Persistence is another choice too */
    EXPECT_EQ(scopes_trace_state.runs, 1u);
    EXPECT_EQ(scopes_trace_state.total, 10u);
    run_for(20u, MAX, LONG);
    EXPECT_EQ(scopes_trace_state.runs, 1u);
    EXPECT_EQ(scopes_trace_state.longest, 20u);
}

/* The sum is one word. When the next time does not fit, sum and number are halved; when it does not fit then either, it is left out */
TEST_F(ScopesTrace, TheSumOfTheTimesAtItsLastValue)
{
    const struct {
        uint32_t total, runs, took, want_total, want_runs;
    } cases[] = {{0xFFFFFFF0u, 5u, 14u, 0xFFFFFFFEu, 6u}, {0xFFFFFFF0u, 5u, 15u, 0xFFFFFFFFu, 6u}, {0xFFFFFFF0u, 5u, 16u, 0x80000008u, 3u},
                 {0xFFFFFFFEu, 4u, 0x7FFFFFFFu, 0xFFFFFFFEu, 3u}, {0xFFFFFFFEu, 4u, 0x80000000u, 0xFFFFFFFFu, 3u}, {0xFFFFFFFEu, 4u, 0x80000001u, 0x7FFFFFFFu, 2u},
                 {0u, 0u, 0xFFFFFFFFu, 0xFFFFFFFFu, 1u}};
    for (const auto &c : cases) {
        run_for(1u); /* so that the choice is known */
        scopes_trace_state.total = c.total;
        scopes_trace_state.runs = c.runs;
        run_for(c.took);
        EXPECT_EQ(scopes_trace_state.total, c.want_total) << std::hex << c.took;
        EXPECT_EQ(scopes_trace_state.runs, c.want_runs) << std::hex << c.took;
    }
}

TEST_F(ScopesTrace, TheSumOfTheTimesNeverRunsOver)
{
    for (int i = 0; i < 4; ++i)
        run_for(0x30000000u);
    run_for(0x50000000u); /* halves what was there: 2 and 0x60000000 */
    EXPECT_EQ(scopes_trace_state.runs, 3u);
    EXPECT_EQ(scopes_trace_state.total, 0xB0000000u);
    run_for(0xF0000000u); /* the timer was set anew: this one is left out */
    EXPECT_EQ(scopes_trace_state.longest, 0x50000000u);
    EXPECT_EQ(scopes_trace_state.total / scopes_trace_state.runs, 0x58000000u);
}

} // namespace
