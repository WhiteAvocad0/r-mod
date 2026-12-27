// SPDX-License-Identifier: GPL-2.0-or-later
//
// The numbers of a plan, calculated a second way: every register of the description as it is written there, in its own numbers, and a walk through
// the map with the jumps of the writer.
// Real: single_pass_plan.c, it only calculates.
// Mocks: none.
// Limits: every order, the first and the last byte of each block, each first level of a window from 0 on, sizes that the unit cannot do.
#include "support/single_pass_gtest.h"
#include "support/single_pass_registers.h"

namespace {
using namespace plan_registers;
constexpr U Picture = 0x31000000, Map = 0x32345680;
// Lower edge of a window in per cent of the height, with the first level by the description: a half of the levels, a quarter of the three colours, a
// quarter of the brightness
struct Edge {
    U percent, half, quarter, quarter_grey;
};
constexpr U NoWindow = 0xFFFF;
constexpr Edge Edges[] = {{0, 0, 0, 0}, {15, 152, 152, 150}, {30, 306, 306, 304}, {45, 459, 459, 458}, {50, 511, 511, 510}, {60, NoWindow, 613, 612},
    {75, NoWindow, 767, 766}};

pass_order order_of(unsigned kind, unsigned lines = 360, unsigned copies = 2, unsigned wide = 0, unsigned first = 0, unsigned levels = 1024)
{
    return {uint16_t(lines), uint16_t(copies), uint8_t(wide), uint8_t(kind), uint16_t(first), uint16_t(levels)};
}
U rounded(double factor, double one, U bits)
{
    return U(std::lround(factor * one)) & bits;
}
// R, G, B from Y, Cb, Cr, and Y, Cb, Cr from G, B, R, both by the definition of the standard
void colours_put(Registers &r, double red, double blue)
{
    const double green = 1 - red - blue;
    const double rgb[] = {1, 0, 2 * (1 - red), 1, -2 * blue * (1 - blue) / green, -2 * red * (1 - red) / green, 1, 2 * (1 - blue), 0};
    const double levels[] = {green, blue, red, -green / (2 * (1 - blue)), .5, -red / (2 * (1 - blue)), -green / (2 * (1 - red)), -blue / (2 * (1 - red)), .5};
    for (U i = 0; i < 9; i++) {
        r[0xD273643C + 4 * i] = rounded(rgb[i], 4096, 0x7FFF);
        r[0xD27364BC + 4 * i] = rounded(levels[i], 1024, 0x1FFF);
    }
}
// The first of three factors in each row, the others 0
void matrix_grey_put(Registers &r, U first, U factor)
{
    for (U i = 0; i < 9; i++)
        r[first + 4 * i] = i % 3 ? 0 : factor;
}
void window_grey_put(Registers &r, const pass_order &o)
{
    const bool quarter = o.levels == 256;
    r[0xD2736438] = quarter ? 0x03FF0002 : 0x03FF0004;
    r[0xD27364A8] = (quarter ? o.first_level / 2 : o.first_level) << 16;
    r[0xD27364B0] = quarter ? 0x01000000 : 0x02000000;
    r[0xD2736510] = quarter ? 2 : 1;
    if (quarter)
        matrix_grey_put(r, 0xD273643C, 0x800);
    matrix_grey_put(r, 0xD27364BC, quarter ? 0x800 : 0x400);
}
// The tables of the description, in its own numbers and nothing from our headers. First the counter, then the writer, then the whole
void counter_put(Registers &r, const pass_order &o)
{
    const bool grey = o.kind == PASS_BRIGHTNESS, window = o.levels != 1024, square = o.kind == PASS_VECTORSCOPE;
    r[0xD2736430] = 0x00010001;
    r[0xD2736504] = grey ? 0 : square ? 8 : o.kind == PASS_RGB ? 4 : 2;
    r[0xD27364A4] = 0;
    r[0xD273650C] = r[0xD2736514] = 1;
    row_put(r, 0xD273658C, {0x10, 0x10, 0x20});
    r[0xD2736438] = 0x03FF0000;
    r[0xD27364A8] = 0;
    r[0xD27364B0] = 0x03FF0000;
    r[0xD27364B8] = 0x3FF;
    r[0xD2736510] = window ? U(o.first_level) << 16 | (o.levels == 256 ? 2 : 1) : 0;
    colours_put(r, .2126, .0722);
    if (grey)
        matrix_grey_put(r, 0xD273643C, 0x1000);
    if (grey && window)
        window_grey_put(r, o);
}
void writer_put(Registers &r, const pass_order &o)
{
    const bool grey = o.kind == PASS_BRIGHTNESS, square = o.kind == PASS_VECTORSCOPE;
    const U p = square ? 320 : 640;
    r[0xD2738C18] = 0x510;
    r[0xD2738C1C] = square ? 0x7F : 0x007F007F;
    r[0xD2738C20] = 0x1020007F;
    r[0xD2738C24] = square ? 0xA0 : 0x00A000A0;
    r[0xD2738C28] = 0xA0;
    r[0xD2738C2C] = square ? 0x7F : 0;
    r[0xD2738C30] = 0x7F;
    r[0xD2738C34] = grey ? 3 : square ? 0x101 : 2;
    r[0xD2738C3C] = square ? Map + 128 * p : Map;
    row_put(r, 0xD2738C44, {p - 160, square ? p : p - 160, p - 160});
    r[0xD2738C50] = square ? U(-127 * int(p)) : 0;
    r[0xD2738C58] = U(-127 * int(p));
    r[0xD2738C5C] = square ? 0xFFFEC000 : 0;
    row_put(r, 0xD2738C60, {U(-160), square ? 0 : U(-160), U(-160)});
    r[0xD2738C78] = U(-int(p));
    r[0xD2738C98] = 3;
}
Registers described(const pass_order &o)
{
    const U wide = o.columns_256, w = wide ? 1280 : 640, v = wide ? 2048 : 640, h = U(o.lines) * o.copies / (wide ? 2 : 1);
    const U size_in = (h - 1) << 16 | (w - 1), size_out = (h - 1) << 16 | (v - 1), none = 0xFFFFFFFF;
    Registers r;
    r[0xD2737C10] = 1;
    r[0xD2737C34] = size_in;
    for (U at : {0x58, 0x5C, 0x64, 0x68, 0x88, 0x8C, 0x94, 0x98})
        r[0xD2737C00 + at] = none;
    r[0xD2737C60] = r[0xD2737C90] = w - 1;
    r[0xD2737C6C] = r[0xD2737C9C] = h - 1;
    r[0xD2731960] = size_in;
    r[0xD273196C] = v - 1;
    r[0xD2731A54] = r[0xD2731B1C] = size_out;
    r[0xD2731A60] = (h - 1) << 16;
    row_put(r, 0xD2731B28, {0x10, 0x10, 0x20});
    if (wide)
        row_put(r, 0xD2731900, {0x00080005, 0x01000000, 0x000A0000, 0x000D0001, 0x000E0000, 2});
    else
        row_put(r, 0xD2731900, {0x00010001, 0x08000000, 1, 0, 0, 0});
    row_put(r, 0xD2731A00, {0x00010001, 0x08000000, 1});
    r[0xD273642C] = size_out;
    counter_put(r, o);
    writer_put(r, o);
    r[0xD2466248] = size_in;
    for (U at : {0x20, 0x24, 0x40, 0x44, 0x4C})
        r[0xD2466200 + at] = 0;
    row_put(r, 0xD2466250, {0x10, 0x10, 0x20});
    return r;
}

struct Piece {
    U first, bytes;
};
// The lines of blocks that the writer writes, one after the other
std::vector<Piece> walked(const pass_words &words)
{
    const auto &w = words.writer;
    const U across = (w.blocks & 0xFF) + 1, down = (w.blocks >> 8) + 1;
    std::vector<Piece> pieces;
    U at = w.start;
    for (U row = 0; row < down; row++)
        for (U block = 0; block < across; block++) {
            for (U line = 0; line < 128; line++) {
                pieces.push_back({at, 160});
                at += 160 + (line < 127 ? w.next_line[0] : 0);
            }
            at += w.next_block[block + 1 < across ? 1 : 2];
        }
    return pieces;
}

template <class Check> void every_window(const pass_order &whole, Check check)
{
    check(whole);
    if (whole.kind == PASS_VECTORSCOPE)
        return;                           // it has none
    for (const Edge &edge : Edges) {
        if (edge.half != NoWindow)
            check(order_of(whole.kind, whole.lines, whole.copies, whole.columns_256, edge.half, 512));
        check(order_of(whole.kind, whole.lines, whole.copies, whole.columns_256, whole.kind == PASS_BRIGHTNESS ? edge.quarter_grey : edge.quarter, 256));
    }
}
template <class Check> void every_order(Check check)
{
    for (unsigned kind = 0; kind < PASS_KINDS; kind++)
        for (unsigned lines : {338, 360})
            for (unsigned copies : {1, 2, 4})
                for (unsigned wide : {0, 1})
                    every_window(order_of(kind, lines, copies, wide), check);
}
std::string text_of(const pass_order &o)
{
    return "kind " + std::to_string(o.kind) + " lines " + std::to_string(o.lines) + " x " + std::to_string(o.copies) + " wide " +
           std::to_string(o.columns_256) + " levels " + std::to_string(o.first_level) + " + " + std::to_string(o.levels);
}

TEST(PassPlan, EveryRegisterIsAsDescribed)
{
    every_order([](const pass_order &o) {
        pass_words words{};
        memset(&words, 0xA5, sizeof words);
        ASSERT_EQ(single_pass_plan_fill(&o, Picture, Map, &words), 1) << text_of(o);
        const Registers want = described(o), got = written(words);
        ASSERT_EQ(want.size(), got.size());
        for (const auto &[address, value] : want) {
            ASSERT_TRUE(got.count(address)) << std::hex << address;
            EXPECT_EQ(got.at(address), value) << text_of(o) << std::hex << " register " << address;
        }
    });
}

TEST(PassPlan, TheReaderGetsTheWholePicture)
{
    every_order([](const pass_order &o) {
        pass_words words{};
        ASSERT_EQ(single_pass_plan_fill(&o, Picture, Map, &words), 1);
        EXPECT_EQ(words.reader.address, Picture);
        EXPECT_EQ(words.reader.line_bytes, o.columns_256 ? 2560u : 1280u);
        EXPECT_EQ(words.reader.line_bytes * (words.reader.last_line + 1), 640u * 2 * o.lines * o.copies) << text_of(o);
        EXPECT_EQ(words.reader.colours, o.kind == PASS_BRIGHTNESS ? 1u : 0u) << "colours that count have a sign; another value stops the camera";
    });
}

TEST(PassPlan, TheWriterStaysInTheMapAndWritesEachCellOnce)
{
    every_order([](const pass_order &o) {
        pass_words words{};
        ASSERT_EQ(single_pass_plan_fill(&o, Picture, Map, &words), 1);
        std::vector<int> times(PASS_MAP_BYTES);
        for (const Piece &piece : walked(words)) {
            ASSERT_GE(piece.first, Map) << text_of(o);
            ASSERT_LE(piece.first + piece.bytes, Map + PASS_MAP_BYTES) << text_of(o);
            for (U i = 0; i < piece.bytes; i++)
                times[piece.first - Map + i]++;
        }
        const bool parade = o.kind == PASS_RGB || o.kind == PASS_YPBPR;
        U wrong = 0;
        for (U i = 0; i < PASS_MAP_BYTES; i++)
            wrong += times[i] != (parade && i % 640 >= 480 ? 0 : 1);
        EXPECT_EQ(wrong, 0u) << text_of(o) << ": bytes written twice, not at all, or in the free quarter beside three blocks";
    });
}

TEST(PassPlan, FirstAndLastByteOfEachBlock)
{
    const std::vector<std::vector<U>> starts = {{0, 160, 320, 480}, {0, 160, 320}, {0, 160, 320}, {40960, 41120, 0, 160}};
    for (unsigned kind = 0; kind < PASS_KINDS; kind++) {
        pass_words words{};
        const pass_order o = order_of(kind);
        ASSERT_EQ(single_pass_plan_fill(&o, Picture, Map, &words), 1);
        const auto pieces = walked(words);
        const U line = kind == PASS_VECTORSCOPE ? 320 : 640;
        ASSERT_EQ(pieces.size(), starts[kind].size() * 128);
        for (size_t block = 0; block < starts[kind].size(); block++) {
            EXPECT_EQ(pieces[block * 128].first - Map, starts[kind][block]) << kind << " block " << block;
            EXPECT_EQ(pieces[block * 128 + 127].first + 160 - Map, starts[kind][block] + 127 * line + 160) << kind << " block " << block;
        }
    }
}

TEST(PassPlan, FactorsOfBothStandards)
{
    // BT.601 against the factors that were found in saved pictures of the camera, BT.709 against the shares of the brightness
    pass_colours c{};
    memset(&c, 0xA5, sizeof c);
    single_pass_plan_canon_colours_fill(&c);
    const int bt601[3][3] = {{4096, 0, 5743}, {4096, -1410, -2925}, {4096, 7258, 0}}, brightness[3] = {732, 74, 218};
    for (U row = 0; row < 3; row++)
        for (U i = 0; i < 3; i++)
            EXPECT_EQ(c.to_rgb->factor[row][i], U(bt601[row][i]) & 0x7FFF);
    for (U i = 0; i < 3; i++)
        EXPECT_EQ(c.to_levels->factor[0][i], brightness[i]);
    EXPECT_TRUE(c.limits_in == 0x03FF0000 && c.limits_out == 0x03FF0000 && c.first_level == 0 && c.window == 0);
    Registers bt709, other;
    colours_put(bt709, .2126, .0722);
    colours_put(other, .299, .114);
    EXPECT_NE(bt709[0xD2736444], other[0xD2736444]);
    EXPECT_EQ(other[0xD2736444], c.to_rgb->factor[0][2]);
    for (U row = 1; row < 3; row++)             // grey has no colour
        EXPECT_EQ((U(c.to_levels->factor[row][0]) + c.to_levels->factor[row][1] + c.to_levels->factor[row][2]) & 0x1FFF, 0u);
}

TEST(PassPlan, FirstLevelOfAWindow)
{
    for (const Edge &edge : Edges) {
        for (U kind : {PASS_BRIGHTNESS, PASS_RGB, PASS_YPBPR})
            if (edge.half != NoWindow) {
                EXPECT_EQ(single_pass_plan_first_level_calculate(kind, 512, edge.percent), edge.half) << edge.percent;
            }
        EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_BRIGHTNESS, 256, edge.percent), edge.quarter_grey) << edge.percent;
        EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_RGB, 256, edge.percent), edge.quarter) << edge.percent;
        EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_YPBPR, 256, edge.percent), edge.quarter) << edge.percent;
    }
    for (U percent = 1; percent <= 100; percent++) {
        EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_BRIGHTNESS, 512, percent), U(std::floor(percent * 10.24 + 1e-9)) - 1) << percent;
        EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_BRIGHTNESS, 256, percent), 2 * (U(std::floor(percent * 5.12 + 1e-9)) - 1)) << percent;
    }
    EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_RGB, 256, 0xFFFFFFFF), 1023);
    EXPECT_EQ(single_pass_plan_first_level_calculate(PASS_BRIGHTNESS, 256, 0xFFFFFFFF), 1022);
}

// Each first level from 0 on: which windows can the unit do?
TEST(PassPlan, HowFarUpAWindowMayBegin)
{
    const auto taken = [](unsigned kind, unsigned first, unsigned levels) {
        pass_words words{};
        const pass_order o = order_of(kind, 338, 4, 1, first, levels);
        return single_pass_plan_fill(&o, Picture, Map, &words) != 0;
    };
    for (unsigned first = 0; first < 1100; first++) {
        for (unsigned kind : {PASS_BRIGHTNESS, PASS_RGB, PASS_YPBPR})
            EXPECT_EQ(taken(kind, first, 512), first <= 512) << kind << " " << first;
        EXPECT_EQ(taken(PASS_BRIGHTNESS, first, 256), first <= 766 && first % 2 == 0) << first;
        EXPECT_EQ(taken(PASS_RGB, first, 256), first <= 767) << first;
        EXPECT_EQ(taken(PASS_YPBPR, first, 256), first <= 767) << first;
        EXPECT_FALSE(taken(PASS_VECTORSCOPE, first, 512) || taken(PASS_VECTORSCOPE, first, 256)) << first;
    }
}

TEST(PassPlan, HowMuchOfAMapIsWritten)
{
    EXPECT_EQ(single_pass_plan_map_new_bytes_find(PASS_BRIGHTNESS), 640u);
    EXPECT_EQ(single_pass_plan_map_new_bytes_find(PASS_RGB), 480u);
    EXPECT_EQ(single_pass_plan_map_new_bytes_find(PASS_YPBPR), 480u);
    EXPECT_EQ(single_pass_plan_map_new_bytes_find(PASS_VECTORSCOPE), 640u);
}

// All bytes, the gaps between the fields too: "untouched" means every one of them
const unsigned char *bytes_of(const pass_words &words) { return reinterpret_cast<const unsigned char *>(&words); }

TEST(PassPlan, NoToWhatTheUnitCannotDo)
{
    const pass_order wrong[] = {
        order_of(PASS_KINDS), order_of(255), order_of(0, 0), order_of(0, 1), order_of(0, 337), order_of(0, 361), order_of(0, 720), order_of(0, 360, 0),
        order_of(0, 360, 3), order_of(0, 360, 5), order_of(0, 360, 8), order_of(0, 360, 2, 2), order_of(0, 360, 2, 0, 1, 1024),
        order_of(0, 360, 2, 0, 0, 0), order_of(0, 360, 2, 0, 0, 128), order_of(0, 360, 2, 0, 0, 1023), order_of(0, 360, 2, 0, 0, 511),
        order_of(0, 360, 2, 0, 0, 255), order_of(0, 360, 2, 0, 0, 257), order_of(0, 360, 2, 0, 151, 256), order_of(0, 360, 2, 0, 768, 256),
        order_of(PASS_RGB, 360, 2, 0, 768, 256), order_of(PASS_VECTORSCOPE, 360, 2, 0, 0, 256),
        order_of(0, 360, 2, 0, 513, 512), order_of(PASS_RGB, 360, 2, 0, 1023, 512), order_of(PASS_VECTORSCOPE, 360, 2, 0, 0, 512)
    };
    for (const pass_order &o : wrong) {
        pass_words words{}, before{};
        memset(&words, 0xA5, sizeof words);
        memcpy(&before, &words, sizeof words);
        EXPECT_EQ(single_pass_plan_fill(&o, Picture, Map, &words), 0) << text_of(o);
        EXPECT_TRUE(std::equal(bytes_of(before), bytes_of(before) + sizeof before, bytes_of(words))) << text_of(o);
    }
}
} // namespace
