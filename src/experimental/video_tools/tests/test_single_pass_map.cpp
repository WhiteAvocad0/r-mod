// SPDX-License-Identifier: GPL-2.0-or-later
//
// From the raw map of a pass to the map for the layer (single_pass_map.c), and the cells that the processor marks in it (single_pass_marks.c). The passes come
// from the invented unit, which counts by the models of the hardware: a mark must lie on a cell in which the unit has counted something.
// Real: single_pass_map.c, single_pass_marks.c, and the files of a count for the raw maps.
// Mocks: the door to the camera with the invented unit (support/single_pass_whole_count.h).
// Limits: each cell of each kind of map, pieces of 1, 3, 8 and 128 rows, those of a spot of 1, 4, 5 and 72 lines, a full line of at least 250, the edges of a
// spot.
#include "support/single_pass_whole_count.h"
#include "support/single_pass_counting_model.h"
extern "C" {
#include "scopes.h"
#include "single_pass_map.h"
}

namespace {
using namespace invented;
constexpr U Cells = 512, Rows = 128;
using Map = std::array<U, PASS_MAP_BYTES / 4>;

U cell(const Map &map, U n)
{
    const U bit = n * 10, at = bit / 32;
    const uint64_t two = map[at] | uint64_t(at + 1 < map.size() ? map[at + 1] : 0) << 32;
    return U(two >> bit % 32) & 0x3FF;
}
U raw_count(const std::vector<uint8_t> &raw, U n)
{
    uint64_t bits = 0;
    for (U i = 0; i < 5; i++)
        bits |= uint64_t(raw[n / 4 * 5 + i]) << 8 * i;
    return U(bits >> 10 * (n % 4) >> 2) & 0xFF;
}

struct Shown {
    Course run;
    single_pass_shape shape{};
    Map map{};

    Shown(U kind, U layout, U lines = 360, U gain = 0, U first = 0)
    {
        shape = {kind, layout, lines, gain, first};
        run.camera.picture.resize(size_t(640) * 2 * lines);
        const U copies = layout == SINGLE_PASS_ONE_COPY ? 1 : 4;
        run.order.count = {uint16_t(lines), uint16_t(copies), uint8_t(layout == SINGLE_PASS_COLUMNS_256), uint8_t(kind), uint16_t(first), uint16_t(1024 >> gain)};
        run.order.lines = single_pass_spot_lines_find(lines);
    }
    void count(U rows_in_a_piece = 8)
    {
        run.good_again();
        const U piece = 640 * rows_in_a_piece;
        for (U at = 0; at < PASS_MAP_BYTES; at += piece)
            single_pass_map_rows_write(map.data(), at, run.map.data() + at, std::min(piece, PASS_MAP_BYTES - at), &shape);
    }
    void mark(U lines_in_a_piece)
    {
        const U all = run.order.lines.number;
        ASSERT_EQ(run.lines.size(), size_t(all) * PASS_PICTURE_LINE_BYTES);
        single_pass_spot_begin();
        for (U at = 0; at < all; at += lines_in_a_piece)
            single_pass_spot_lines_take(map.data(), run.lines.data() + size_t(at) * PASS_PICTURE_LINE_BYTES, std::min(lines_in_a_piece, all - at), &shape);
        single_pass_spot_end(map.data(), &shape);
    }
};

/* ---- the rows ---- */

// Each cell calculated once more from the raw map, by the words of the header
TEST(PassMap, EachCellOfEachLayout)
{
    for (U kind = 0; kind < PASS_KINDS; kind++)
        for (U layout : {SINGLE_PASS_ONE_COPY, SINGLE_PASS_COLUMNS_256, SINGLE_PASS_FOUR_COPIES}) {
            if (kind == PASS_VECTORSCOPE && layout != SINGLE_PASS_ONE_COPY)
                continue;
            SCOPED_TRACE(::testing::Message() << "kind " << kind << " layout " << layout);
            Shown it(kind, layout);
            it.count();
            U wrong = 0;
            for (U n = 0; n < Cells * Rows; n++) {
                const U x = n % Cells, block = x / 128, c = x % 128;
                U want, tag = block;
                if (kind == PASS_VECTORSCOPE) {
                    want = std::min(raw_count(it.run.map, n) * 77 / 8, 254u);
                    tag = block % 2;
                } else {
                    const bool parts = kind != PASS_BRIGHTNESS;
                    const U columns = layout == SINGLE_PASS_COLUMNS_256 ? 64 : 40, left = n - x + block * (parts ? 128 : columns) + c * columns / 128;
                    const U first = raw_count(it.run.map, left), second = raw_count(it.run.map, left + (parts ? 64 : 256));
                    want = layout == SINGLE_PASS_ONE_COPY ? first * 3 : layout == SINGLE_PASS_COLUMNS_256 ? ((first + second) * 3 + 3) / 4 : first == 254 ? 254 : (first * 3 + 3) / 4;
                    want = parts && block == 3 ? 0 : std::min(want, 254u);
                }
                wrong += cell(it.map, n) != (want << 2 | tag);
            }
            EXPECT_EQ(wrong, 0u);
        }
}

TEST(PassMap, APieceOfAnySizeGivesTheSameMap)
{
    Shown whole(PASS_BRIGHTNESS, SINGLE_PASS_COLUMNS_256);
    whole.count(128);
    for (U rows : {1u, 3u, 8u}) {
        Shown parts(PASS_BRIGHTNESS, SINGLE_PASS_COLUMNS_256);
        parts.count(rows);
        EXPECT_TRUE(parts.map == whole.map) << rows;
    }
    Map rest{};
    const std::vector<uint8_t> raw(1000, 0xFF);
    single_pass_map_rows_write(rest.data(), 0, raw.data(), 1000, &whole.shape);
    EXPECT_NE(rest[159], 0u);
    EXPECT_EQ(rest[160], 0u) << "a row that is not whole is left out";
}

// A picture of one level fills one row from the left to the right, as bright as Canon's unit shows it in Full HD: 4320 samples of 16
TEST(PassMap, AGreyPictureIsOneFullLine)
{
    for (U layout : {SINGLE_PASS_ONE_COPY, SINGLE_PASS_COLUMNS_256, SINGLE_PASS_FOUR_COPIES})
        for (U lines : {360u, 338u}) {
            Shown it(PASS_BRIGHTNESS, layout, lines);
            for (size_t i = 0; i < it.run.camera.picture.size(); i++)
                it.run.camera.picture[i] = i % 2 ? 100 : 0;
            it.count();
            for (U n = 0; n < Cells * Rows; n++) {
                const U count = cell(it.map, n) >> 2;
                if (n / Cells != 127 - 50)
                    ASSERT_EQ(count, 0u) << n;
                else
                    ASSERT_GE(count, 250u) << n;
            }
        }
}

/* ---- the spot ---- */

TEST(PassSpot, IsThePartThatTheFrameShows)
{
    for (U lines : {360u, 338u}) {
        const pass_lines spot = single_pass_spot_lines_find(lines);
        EXPECT_NEAR(spot.first, lines * 0.4, 1);
        EXPECT_NEAR(spot.first + spot.number, lines * 0.6, 1);
    }
}

// The spot has levels that the rest of the picture does not have. So the unit's cells for these levels are those of the spot, and the marks have to be them
void compare_marks_with_the_unit(U kind, U layout, U lines, U gain, U first)
{
    SCOPED_TRACE(::testing::Message() << "kind " << kind << " layout " << layout << " lines " << lines << " gain " << gain << " first " << first);
    Shown it(kind, layout, lines, gain, first);
    const pass_lines spot = it.run.order.lines;
    auto &picture = it.run.camera.picture;
    for (U y = 0; y < lines; y++)
        for (U x = 0; x < 640; x++) {
            const bool in = y >= spot.first && y < U(spot.first) + spot.number && x >= 286 && x < 354;
            // Four pixels beside each other have one level, so that the filter of the scaler makes few new ones
            picture[(size_t(y) * 640 + x) * 2 + 1] = in ? uint8_t(first / 4 + 40 + x / 4 % 3 * 8) : 0;
            picture[(size_t(y) * 640 + x) * 2] = in ? uint8_t(x % 2 ? 20 : -30) : 0;
        }
    it.count();
    std::set<U> counted, marked;
    const U dark = kind == PASS_VECTORSCOPE ? Never : 125 * Cells; // the unit takes a level below 4 as 4, so with a gain that is not the last row // the rest of the picture: the lowest row
    for (U n = 0; n < Cells * Rows; n++)
        if (cell(it.map, n) >> 2 && n < dark)
            counted.insert(n);
    it.mark(4);
    U others = 0;
    for (U n = 0; n < Cells * Rows; n++) {
        const U count = cell(it.map, n) >> 2;
        others += count == 255 && !counted.count(n);
        if (count == 255)
            marked.insert(n);
        EXPECT_EQ(cell(it.map, n) & 3, kind == PASS_VECTORSCOPE ? n % 512 / 128 % 2 : n % 512 / 128) << "the block below the count stays";
    }
    ASSERT_FALSE(counted.empty());
    if (kind == PASS_VECTORSCOPE) {
        EXPECT_EQ(others, 0u) << "a mark beside the cells of the unit";
        return;
    }
    // At its two edges the filter mixes the spot with what is beside it, and there a cell can have too few samples to be shown
    for (U n : counted) {
        EXPECT_TRUE(marked.count(n) || n % Cells < 232 || n % Cells > 280) << n % Cells << " row " << n / Cells;
    }
    EXPECT_LE(others, layout == SINGLE_PASS_COLUMNS_256 ? marked.size() / 3 : marked.size() / 5);
    EXPECT_GE(*std::min_element(marked.begin(), marked.end(), [](U a, U b) { return a % Cells < b % Cells; }) % Cells, 224u);
    EXPECT_LE(*std::max_element(marked.begin(), marked.end(), [](U a, U b) { return a % Cells < b % Cells; }) % Cells, 288u);
}

TEST(PassSpot, TheMarksAreTheCellsOfTheUnit)
{
    for (U lines : {360u, 338u}) {
        for (U layout : {SINGLE_PASS_COLUMNS_256, SINGLE_PASS_FOUR_COPIES, SINGLE_PASS_ONE_COPY})
            for (U gain : {0u, 1u, 2u})
                for (U percent : {0u, 30u, 50u})
                    if (gain || !percent)
                        compare_marks_with_the_unit(PASS_BRIGHTNESS, layout, lines, gain, single_pass_plan_first_level_calculate(PASS_BRIGHTNESS, 1024 >> gain, percent));
        compare_marks_with_the_unit(PASS_VECTORSCOPE, SINGLE_PASS_ONE_COPY, lines, 0, 0);
    }
}

TEST(PassSpot, APieceOfAnySizeGivesTheSameMarks)
{
    std::set<Map> maps;
    for (U lines : {1u, 4u, 5u, 72u}) {
        Shown it(PASS_BRIGHTNESS, SINGLE_PASS_COLUMNS_256);
        it.count();
        it.mark(lines);
        maps.insert(it.map);
    }
    EXPECT_EQ(maps.size(), 1u);
}

/* ---- one line ---- */

// A ramp: each column has its one or two pixels, in the row of their level, and the window moves and enlarges it
TEST(PassLine, EachColumnShowsItsPixels)
{
    std::vector<uint8_t> line(1280);
    for (U x = 0; x < 640; x++)
        line[2 * x + 1] = uint8_t(x * 255 / 639);
    for (U gain : {0u, 1u, 2u})
        for (U first : {0u, 306u, 510u}) {
            const single_pass_shape shape = {PASS_BRIGHTNESS, SINGLE_PASS_ONE_COPY, 360, gain, gain ? first : 0};
            Map map{};
            single_pass_line_write(map.data(), line.data(), &shape);
            for (U x = 0; x < Cells; x++) {
                std::map<U, U> want;
                std::vector<U> pixels;
                for (U pixel = 0; pixel < 640; pixel++)
                    if (pixel * 512 / 640 == x)
                        pixels.push_back(pixel);
                ASSERT_FALSE(pixels.empty() || pixels.size() > 2);
                for (U i = 0; i < 2; i++) {
                    const int level = 4 * line[2 * pixels[i % pixels.size()] + 1], over = level - int(shape.first);
                    const int row = gain ? std::clamp(over, 0, 1024 >> gain) * 2 >> (4 - gain) : level >> 3;
                    if (row < 128)
                        want[127 - U(row)] += 127;
                }
                for (U row = 0; row < Rows; row++) {
                    const U n = cell(map, row * Cells + x), count = want.count(row) ? want[row] : 0;
                    // Levels below 4 count as 4, so the rows at the very bottom are left out here
                    if (row < 125) {
                        ASSERT_EQ(n, count << 2 | x / 128) << "gain " << gain << " first " << first << " column " << x << " row " << row;
                    }
                }
            }
        }
}
} // namespace
