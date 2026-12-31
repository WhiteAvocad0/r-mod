/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The arithmetic of the CIE diagram (counted_cie.c), compared with the published formulas in floating point: a colour that is coded as the camera codes
 * it has to end in the cell of its x and y. The window comes from the real files of the vectorscope.
 * Real: counted_cie.c, scopes_plan.c, scopes_look.c, video_line.c.
 * Mocks: the maps, which are plain memory, and the settings.
 * Limits: eight colours in each coding, nine codes from 0 to 1023 for each part of a colour, codings that are not known, the end of a count, black, the first
 * and the last cell of the window. */
#include "support/counted_outside.h"

#include <algorithm>
#include <cmath>

extern "C" {
#include "counted_picture.h"
}

namespace {
uint32_t values[VIDEO_SETTINGS]; /* what the pages in the menu say */
}

extern "C" {
struct video_settings_state video_settings_state;
uint32_t video_setting_used(uint32_t setting) { return values[setting]; }
}

namespace {

constexpr uint32_t POINTS = 1024u * 288u, LINE_LIGHT = 255u;
using Three = std::array<double, 3>;
struct Place {
    double x, y;
};
struct Gamut {
    const char *name;
    Place red, green, blue;
};
constexpr Place WHITE = {0.3127, 0.3290};
const Gamut BT709 = {"BT.709", {0.64, 0.33}, {0.30, 0.60}, {0.15, 0.06}}, BT2020 = {"BT.2020", {0.708, 0.292}, {0.170, 0.797}, {0.131, 0.046}},
            CINEMA = {"Cinema Gamut", {0.74, 0.27}, {0.17, 1.14}, {0.08, -0.10}}, ADOBE = {"Adobe RGB", {0.64, 0.33}, {0.21, 0.71}, {0.15, 0.06}};

/* X, Y, Z of a primary whose Y is still open: (x / y, 1, z / y), and how much of each makes white */
Three xyz(Place p) { return {p.x, p.y, 1.0 - p.x - p.y}; }
double determinant(const Three &a, const Three &b, const Three &c)
{
    return a[0] * (b[1] * c[2] - b[2] * c[1]) - b[0] * (a[1] * c[2] - a[2] * c[1]) + c[0] * (a[1] * b[2] - a[2] * b[1]);
}
Place chromaticity(const Gamut &g, const Three &light)
{
    const Three r = xyz(g.red), gr = xyz(g.green), b = xyz(g.blue), w = {WHITE.x / WHITE.y, 1.0, (1.0 - WHITE.x - WHITE.y) / WHITE.y};
    const double all = determinant(r, gr, b);
    const Three share = {determinant(w, gr, b) / all, determinant(r, w, b) / all, determinant(r, gr, w) / all};
    Three sum{};
    for (int i = 0; i < 3; ++i)
        sum[i] = share[0] * light[0] * r[i] + share[1] * light[1] * gr[i] + share[2] * light[2] * b[i];
    return {sum[0] / (sum[0] + sum[1] + sum[2]), sum[1] / (sum[0] + sum[1] + sum[2])};
}

/* From light to the signal, 0 to 1. Light 1 is a white wall, with PQ 100 nit */
double srgb(double l) { return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1 / 2.4) - 0.055; }
double adobe(double l) { return std::pow(l, 256.0 / 563.0); }
double canon_log(double l) { return 0.45310179 * std::log10(10.1596 * l + 1.0) + 0.12512248; }
double canon_log_3(double l) { return l < 0.014 ? 1.9754798 * l + 0.12512219 : 0.36726845 * std::log10(14.98325 * l + 1.0) + 0.12240537; }
double pq(double l)
{
    const double m = std::pow(l / 100.0, 0.1593017578125);
    return std::pow((0.8359375 + 18.8515625 * m) / (1.0 + 18.6875 * m), 78.84375);
}
struct Curve {
    const char *name;
    uint32_t number;
    double (*signal)(double);
    bool log;
};
const Curve CURVES[] = {{"sRGB", PICTURE_SRGB, srgb, false}, {"Adobe RGB", PICTURE_ADOBE_RGB, adobe, false}, {"Canon Log", PICTURE_CANON_LOG, canon_log, true},
                        {"PQ", PICTURE_PQ, pq, false}, {"Canon Log 3", PICTURE_CANON_LOG_3, canon_log_3, true}};

struct Codes {
    uint32_t y, cb, cr;
};
/* The camera's coding of a colour, in 10 bits */
Codes coded(const counted_picture &p, const Curve &curve, const Three &light)
{
    static const double shares[4][2] = {{0.2126, 0.0722}, {0.299, 0.114}, {0.2627, 0.0593}, {0.2126, 0.0722}}; /* red and blue in Y */
    const double kr = shares[p.matrix][0], kb = shares[p.matrix][1], r = curve.signal(light[0]), g = curve.signal(light[1]), b = curve.signal(light[2]);
    const double y = kr * r + (1.0 - kr - kb) * g + kb * b, u = (b - y) / (2.0 * (1.0 - kb)), v = (r - y) / (2.0 * (1.0 - kr));
    const bool narrow = !curve.log && p.range != PICTURE_0_255 && p.range != PICTURE_0_1023;
    const double levels = narrow ? 876.0 : 1023.0, colours = curve.log ? 1023.0 * 896.0 / 876.0 : narrow ? 896.0 : 1023.0;
    const auto code = [](double value) { return uint32_t(std::clamp(std::lround(value), 0l, 1023l)); };
    return {code((narrow ? 64.0 : 0.0) + levels * y), code(512.0 + colours * u), code(512.0 + colours * v)};
}

class Cie : public ::testing::Test {
protected:
    Cie()
    {
        outside() = Outside();
        scopes_state = {};
        counted_cie_state = {};
        std::fill(std::begin(values), std::end(values), 0u);
    }
    static counted_picture picture(uint32_t matrix, uint32_t range, uint32_t curve)
    {
        counted_picture p = {};
        p.matrix = matrix;
        p.range = range;
        p.curve = curve;
        return p;
    }
    static volatile uint16_t *const *half()
    {
        static volatile uint16_t *halves[2];
        halves[0] = reinterpret_cast<volatile uint16_t *>(outside().maps[1].data());
        halves[1] = reinterpret_cast<volatile uint16_t *>(outside().maps[2].data());
        return halves;
    }
    static volatile uint16_t &count(uint32_t column, uint32_t line)
    {
        const uint32_t at = line * 256u + column;
        return half()[at / COUNTS_HALF][at % COUNTS_HALF];
    }
    /* Cb, Y, Cr, Y */
    static void put(std::vector<uint8_t> &line, Codes c, uint32_t other_y)
    {
        const uint64_t bits = c.cb | uint64_t(c.y) << 10 | uint64_t(c.cr) << 20 | uint64_t(other_y) << 30;
        for (int i = 0; i < 5; ++i)
            line.push_back(uint8_t(bits >> 8 * i));
    }
    static uint32_t light(uint32_t column, uint32_t line)
    {
        uint32_t row[COUNTED_WORDS + 1u] = {};
        counted_cie_row(line / 2u, half(), row);
        EXPECT_EQ(row[COUNTED_WORDS], 0u);
        return cell(row, line % 2u * 256u + column).light;
    }
};

TEST_F(Cie, EachColourStandsAtItsPlaceInEachCoding)
{
    int codings = 0;
    for (const Curve &curve : CURVES)
        for (uint32_t matrix = 0u; matrix < PICTURE_MATRICES; ++matrix)
            for (uint32_t range = 0u; range < PICTURE_RANGES; ++range) {
                const counted_picture p = picture(matrix, range, curve.number);
                const Gamut &gamut = curve.number == PICTURE_ADOBE_RGB ? ADOBE : matrix == PICTURE_2020 ? BT2020 : matrix == PICTURE_CINEMA_GAMUT ? CINEMA : BT709;
                ASSERT_EQ(counted_cie_begin(&p, POINTS), 1u);
                ++codings;
                for (const Three &colour : {Three{0.6, 0.6, 0.6}, Three{0.6, 0.0, 0.0}, Three{0.0, 0.6, 0.0}, Three{0.0, 0.0, 0.6}, Three{0.5, 0.3, 0.2},
                                            Three{0.1, 0.4, 0.5}, Three{0.4, 0.1, 0.4}, Three{0.05, 0.05, 0.04}}) {
                    const Place right = chromaticity(gamut, colour);
                    const double column = 8.0 + 280.0 * right.x, line = 247.0 - 280.0 * right.y;
                    const Codes c = coded(p, curve, colour);
                    const uint32_t found = counted_cie_cell(c.y, c.cb, c.cr);
                    SCOPED_TRACE(::testing::Message() << curve.name << ", " << gamut.name << ", matrix " << matrix << ", range " << range << ", colour "
                                                      << colour[0] << " " << colour[1] << " " << colour[2]);
                    if (column < 0.0 || line < 0.0 || column > 255.0 || line > 255.0) {
                        EXPECT_EQ(found, COUNTED_NO_CELL);
                        continue;
                    }
                    ASSERT_NE(found, COUNTED_NO_CELL);
                    EXPECT_NEAR(found % 256u, column, 2.0);
                    EXPECT_NEAR(found / 256u, line, 2.0);
                }
            }
    EXPECT_EQ(codings, 5 * 4 * 6);
}

TEST_F(Cie, BlackHasNoColour)
{
    for (const Curve &curve : CURVES) {
        const counted_picture p = picture(PICTURE_709, PICTURE_64_940, curve.number);
        ASSERT_EQ(counted_cie_begin(&p, POINTS), 1u);
        const Codes black = coded(p, curve, {0.0, 0.0, 0.0}), dim = coded(p, curve, {0.05, 0.05, 0.05});
        EXPECT_EQ(counted_cie_cell(black.y, black.cb + 1u, black.cr), COUNTED_NO_CELL) << curve.name;
        EXPECT_NE(counted_cie_cell(dim.y, dim.cb, dim.cr), COUNTED_NO_CELL) << curve.name;
        EXPECT_EQ(counted_cie_cell(0u, 512u, 512u), COUNTED_NO_CELL) << curve.name; /* darker than black */
    }
}

/* No code of the 10 bits may lead outside the counts, whatever the coding: 8 values of each are enough to pass every branch */
TEST_F(Cie, NoCodeLeavesTheChart)
{
    for (const Curve &curve : CURVES)
        for (uint32_t matrix = 0u; matrix < PICTURE_MATRICES; ++matrix) {
            const counted_picture p = picture(matrix, PICTURE_64_940, curve.number);
            ASSERT_EQ(counted_cie_begin(&p, POINTS), 1u);
            for (uint32_t i = 0u; i < 9u * 9u * 9u; ++i) {
                const auto code = [](uint32_t n) { return n * 1023u / 8u; };
                const uint32_t found = counted_cie_cell(code(i % 9u), code(i / 9u % 9u), code(i / 81u));
                EXPECT_TRUE(found == COUNTED_NO_CELL || found < 2u * COUNTS_HALF);
            }
        }
}

TEST_F(Cie, RefusesWhatItDoesNotKnow)
{
    counted_picture p = picture(PICTURE_709, PICTURE_64_940, PICTURE_HLG);
    EXPECT_EQ(counted_cie_begin(&p, POINTS), 0u);
    for (uint32_t counted_picture::*const word : {&counted_picture::matrix, &counted_picture::range, &counted_picture::curve})
        for (const uint32_t wrong : {6u, 0xFFFFFFFFu}) {
            p = picture(PICTURE_709, PICTURE_64_940, PICTURE_SRGB);
            p.*word = wrong;
            EXPECT_EQ(counted_cie_begin(&p, POINTS), 0u) << wrong;
        }
    p = picture(PICTURE_709, PICTURE_64_940, PICTURE_SRGB);
    EXPECT_EQ(counted_cie_begin(&p, 32767u), 0u); /* too few points for the scale of the light */
    EXPECT_EQ(counted_cie_begin(&p, 32768u), 1u);
}

/* The two points have one colour and the mean of their brightness. A count stops before it reaches the bit of the lines */
TEST_F(Cie, CountsTwoForEachPairAndStopsAtTheMost)
{
    const counted_picture p = picture(PICTURE_2020, PICTURE_0_1023, PICTURE_PQ);
    ASSERT_EQ(counted_cie_begin(&p, POINTS), 1u);
    const Codes c = coded(p, CURVES[3], {0.5, 0.3, 0.2});
    std::vector<uint8_t> line;
    put(line, {c.y - 40u, c.cb, c.cr}, c.y + 40u);
    put(line, {0u, 512u, 512u}, 0u); /* black: not counted */
    put(line, c, c.y);
    counted_cie_points(line.data(), 3u, half());
    const uint32_t found = counted_cie_cell(c.y, c.cb, c.cr);
    ASSERT_NE(found, COUNTED_NO_CELL);
    EXPECT_EQ(count(found % 256u, found / 256u), 4u);
    uint32_t all = 0u;
    for (uint32_t i = 0u; i < 65536u; ++i)
        all += count(i % 256u, i / 256u);
    EXPECT_EQ(all, 4u);
    count(found % 256u, found / 256u) = 0x7FFCu;
    for (int n = 0; n < 5; ++n)
        counted_cie_points(line.data(), 3u, half());
    EXPECT_EQ(count(found % 256u, found / 256u), 0x7FFEu);
}

/* A thousandth of the points in one cell is about its full light, however large the picture is */
TEST_F(Cie, TheLightGoesWithTheShareOfThePicture)
{
    const counted_picture p = picture(PICTURE_709, PICTURE_64_940, PICTURE_SRGB);
    for (const uint32_t points : {32768u, POINTS, 1600u * 900u}) {
        ASSERT_EQ(counted_cie_begin(&p, points), 1u);
        for (const uint32_t n : {0u, 2u, 40u, points / 2000u & ~1u, points / 500u & ~1u, 0x7FFEu}) {
            count(100u, 101u) = uint16_t(n);
            EXPECT_NEAR(light(100u, 101u), std::min(254.0, n * 138240.0 / points), 1.0) << points << " " << n;
        }
        count(100u, 101u) = 0u;
    }
}

TEST_F(Cie, TheLinesAreTheHorseshoeAndBothTriangles)
{
    const counted_picture p = picture(PICTURE_709, PICTURE_64_940, PICTURE_SRGB);
    for (const uint32_t points : {32768u, POINTS, 1600u * 900u}) {
        outside() = Outside();
        ASSERT_EQ(counted_cie_begin(&p, points), 1u);
        count(187u, 155u) = 0x7000u; /* much of the picture has the red of BT.709 */
        counted_cie_lines(half());
        EXPECT_EQ(light(187u, 155u), 254u);
        for (const Gamut &gamut : {BT709, BT2020})
            for (const Place &corner : {gamut.red, gamut.green, gamut.blue}) {
                const uint32_t x = uint32_t(std::lround(8.0 + 280.0 * corner.x)), y = uint32_t(std::lround(247.0 - 280.0 * corner.y));
                const uint32_t right = x == 187u && y == 155u ? 254u : LINE_LIGHT;
                EXPECT_EQ(light(x, y), right) << gamut.name << " " << corner.x;
            }
        uint32_t lines = 0u, rainbow = 0u;
        for (uint32_t i = 0u; i < 65536u; ++i) {
            const uint32_t seen = light(i % 256u, i / 256u);
            lines += seen == LINE_LIGHT;
            rainbow += seen >= 64u && seen <= 68u; /* weak, but it can be seen */
            EXPECT_TRUE((i % 256u >= 8u && i / 256u <= 247u) || !seen) << i; /* nothing below or left of 0 */
        }
        EXPECT_GT(lines, 400u);
        EXPECT_GT(rainbow, 400u);
    }
    const uint32_t before = count(187u, 155u);
    counted_cie_lines(half()); /* once more: nothing gets more */
    EXPECT_EQ(count(187u, 155u), before);
}

/* The whole chart in the window of the vectorscope: no gain, no spot, its own colour for the lines */
TEST_F(Cie, ItsWindowIsThatOfTheVectorscopeWithoutGainAndSpot)
{
    struct scopes_plan plain = {};
    ASSERT_EQ(scopes_plan_make(SCOPES_VECTORSCOPE, 2048u, 1080u, &plain), 1u);
    for (const uint32_t finder : {0u, 1u})
        for (uint32_t n = 0u; n < 9u; ++n) {
            const uint32_t larger = n / 3u;
            values[VIDEO_SET_VECTOR_SIZE] = larger;
            values[VIDEO_SET_VECTOR_GAIN] = n % 3u;
            values[VIDEO_SET_VECTOR_TYPE] = VIDEO_VECTOR_SPOT;
            counted_cie_plan(finder);
            const struct scopes_plan &plan = scopes_state.plan;
            EXPECT_EQ(plan.layer[0], finder);
            EXPECT_THAT(plan.layer + 6, WordsAre(words({0u, 0u})));
            EXPECT_THAT(plan.layer + 10, WordsAre(words({256u, 256u, larger ? 3u : 0u})));
            EXPECT_EQ(plan.spot, 0u);
            EXPECT_THAT(plan.colour + 5, WordsAre(words({plain.colour[5], plain.colour[6], plain.colour[7]})));
            const uint32_t size = larger ? 512u : 256u, left = plan.layer[8], top = plan.layer[9];
            EXPECT_EQ(left + size, larger == VIDEO_FULLSCREEN ? (finder ? 1056u : 768u) : (finder ? 1480u : 900u));
            EXPECT_EQ(top + size / 2u, finder ? 600u : 341u);
        }
}

} // namespace
