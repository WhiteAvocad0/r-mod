/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Waveform, parade and vectorscope of an image in playback (counted_unit.c), compared with the published formulas in floating point. The words for the
 * layer come from the real files of the live view; what draws the lines and the trace is a fake that says how it was called.
 * Real: counted_unit.c, scopes_plan.c, scopes_look.c, video_line.c.
 * Mocks: the settings, and what draws the lines and the trace; memory in support/counted_outside.h.
 * Limits: brightness from the lowest to the highest code in steps of 13, each gain with each first level, the smallest and the largest width, the highest
 * light, both codings of the colours. */
#include "support/counted_outside.h"

#include <algorithm>
#include <cmath>

extern "C" {
#include "counted_picture.h"
#include "scopes_trace.h"
#include "video_menu.h"
}

namespace {
uint32_t values[VIDEO_SETTINGS]; /* what the pages in the menu say */
uint32_t chosen;
struct Drawn {
    uint32_t scope, signal, spot;
    volatile uint32_t *map;
    bool ypbpr;
    std::vector<uint32_t> zebra; /* its two levels, and 1 when the scale is drawn too; empty: only the scale is drawn */
};
struct Traced {
    volatile uint32_t *map;
    const volatile uint32_t *before;
    uint32_t attack, persistence, line;
    size_t lines_before; /* how often the lines were drawn already */
};
std::vector<Drawn> drawn;
std::vector<Traced> traced;
} // namespace

extern "C" {
struct video_settings_state video_settings_state;
uint32_t video_setting_used(uint32_t setting) { return values[setting]; }
uint32_t video_setting_is(uint32_t setting, uint32_t value) { return values[setting] == value; }
uint32_t video_choice(void) { return VIDEO_CHOSEN | VIDEO_MARKERS | chosen; }
void scopes_lines_draw(const struct scopes_plan *plan, uint32_t scope, uint32_t signal, volatile uint32_t *map)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    drawn.push_back({scope, signal, plan->spot, map, plan->area[6] == SCOPES_YPBPR, {}});
}
void scopes_zebra(uint32_t percent[2])
{
    percent[0] = 70u;
    percent[1] = 95u;
}
void scopes_lines_zebra(const struct scopes_plan *plan, uint32_t signal, const uint32_t percent[2], uint32_t scale, volatile uint32_t *map)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    drawn.push_back({0u, signal, plan->spot, map, plan->area[6] == SCOPES_YPBPR, {percent[0], percent[1], scale}});
}
void scopes_trace_run(volatile uint32_t *map, const volatile uint32_t *before, uint32_t attack, uint32_t persistence, uint32_t line)
{
    traced.push_back({map, before, attack, persistence, line, drawn.size()});
}
}

namespace {

constexpr uint32_t FULL = 254u, LINE = 255u, WIDTH = 1024u, HEIGHT = 576u;
struct Codes {
    uint32_t y, cb, cr;
};

class Unit : public ::testing::Test {
protected:
    Unit()
    {
        outside() = Outside();
        scopes_state = {};
        counted_unit_state = {};
        video_settings_state = {};
        std::fill(std::begin(values), std::end(values), 0u);
        drawn.clear();
        traced.clear();
        begin(SCOPES_WAVEFORM, 0u);
    }
    void begin(uint32_t scope, uint32_t type, uint32_t width = WIDTH, uint32_t height = HEIGHT, uint32_t points = WIDTH * HEIGHT / 2u)
    {
        chosen = scope;
        values[scope == SCOPES_VECTORSCOPE ? VIDEO_SET_VECTOR_TYPE : VIDEO_SET_WAVEFORM_TYPE] = type;
        picture.width = width;
        picture.height = height;
        counted_unit_plan(0u);
        counted_unit_begin(&picture, points);
        outside().maps[1].fill(0u);
        outside().maps[2].fill(0u);
    }
    static volatile uint16_t *const *half()
    {
        static volatile uint16_t *halves[2];
        halves[0] = reinterpret_cast<volatile uint16_t *>(outside().maps[1].data());
        halves[1] = reinterpret_cast<volatile uint16_t *>(outside().maps[2].data());
        return halves;
    }
    static uint32_t count(uint32_t cell) { return half()[cell / COUNTS_HALF][cell % COUNTS_HALF]; }
    static std::vector<uint32_t> counted()
    {
        std::vector<uint32_t> cells;
        for (uint32_t cell = 0u; cell < 2u * COUNTS_HALF; ++cell)
            if (count(cell))
                cells.push_back(cell);
        return cells;
    }
    /* Pairs of points that look alike */
    static void line(Codes one, uint32_t other_y, uint32_t pairs)
    {
        std::vector<uint8_t> bytes;
        const uint64_t bits = one.cb | uint64_t(one.y) << 10 | uint64_t(one.cr) << 20 | uint64_t(other_y) << 30;
        for (uint32_t i = 0u; i < 5u * pairs; ++i)
            bytes.push_back(uint8_t(bits >> 8u * (i % 5u)));
        counted_unit_points(bytes.data(), pairs, half());
    }
    static void line(uint32_t y, uint32_t pairs) { line({y, 512u, 512u}, y, pairs); }
    static std::vector<Cell> row(uint32_t number, uint32_t cells = 512u)
    {
        uint32_t words[COUNTED_WORDS + 1u] = {};
        counted_unit_row(number, half(), words);
        EXPECT_EQ(words[COUNTED_WORDS], 0u);
        std::vector<Cell> found;
        for (uint32_t x = 0u; x < cells; ++x)
            found.push_back(cell(words, x));
        return found;
    }
    struct counted_picture picture = {0x01000000u, 2u, 2560u, 0u, 0u, WIDTH, HEIGHT, PICTURE_709, PICTURE_0_1023, PICTURE_SRGB, 7u, 0u};
};

/* ---- the waveform ---- */

TEST_F(Unit, EachBrightnessHasItsLine)
{
    for (uint32_t y = 0u; y < 1024u; y += y < 32u || y > 990u ? 1u : 13u) {
        begin(SCOPES_WAVEFORM, 0u);
        line(y, 1u);
        ASSERT_EQ(counted(), std::vector<uint32_t>{(127u - y / 8u) * 512u}) << y;
        EXPECT_EQ(count((127u - y / 8u) * 512u), 2u);
    }
    begin(SCOPES_WAVEFORM, 0u);
    line({100u, 0u, 1023u}, 300u, 1u); /* the mean of the two, and colour does not matter */
    EXPECT_EQ(counted(), std::vector<uint32_t>{(127u - 25u) * 512u});
}

TEST_F(Unit, TheWidthOfThePictureIsTheWidthOfTheDiagram)
{
    for (const uint32_t width : {256u, 600u, 1024u, 1600u}) {
        begin(SCOPES_WAVEFORM, 0u, width, HEIGHT, 4u * width);
        std::vector<uint8_t> bytes(width / 2u * 5u, 0u); /* black, */
        for (uint32_t i = 0u; i < 5u; ++i)
            bytes[(width / 2u - 1u) * 5u + i] = 0xFFu; /* but for the last pair */
        counted_unit_points(bytes.data(), width / 2u, half());
        const std::vector<Cell> top = row(0u), bottom = row(127u);
        const uint32_t columns = std::min(width / 2u, 512u), last = 512u - (512u + columns - 1u) / columns;
        for (uint32_t x = 0u; x < 512u; ++x) {
            EXPECT_EQ(top[x].quarter, x / 128u);
            EXPECT_EQ(top[x].light != 0u, x > last || (x == last && x * columns / 512u == columns - 1u)) << width << " " << x;
            if (x < last) {
                EXPECT_NE(bottom[x].light, 0u) << width << " " << x;
            }
        }
        EXPECT_NE(top[511].light, 0u);
    }
}

/* As with the unit, whose light is 1 for each 16 points of 2048 x 1080: the same part of a picture has the same light, whatever its size is */
TEST_F(Unit, TheLightDoesNotDependOnTheSizeOfThePicture)
{
    for (const uint32_t width : {512u, 1024u, 1600u})
        for (const uint32_t lines : {128u, 288u, 300u}) {
            begin(SCOPES_WAVEFORM, 0u, width, HEIGHT, width * lines);
            for (uint32_t n = 0u; n < lines; ++n) /* one of 32 lines is bright, the others are black */
                line(n % 32u ? 0u : 1023u, width / 2u);
            const double want = std::ceil(lines / 32.0) / lines * 1080.0 * 4.0 / 16.0; /* 4 points of each line stand in a column */
            uint32_t sum = 0u;
            for (const Cell &c : row(0u))
                sum += c.light;
            EXPECT_NEAR(sum / 512.0, want, 1.0) << width << " " << lines;
            EXPECT_EQ(row(127u)[0].light, FULL);
        }
}

/* Each gain with each first level, compared with where scopes_lines.c draws the numbers */
TEST_F(Unit, GainShowsAPartOfTheLevels)
{
    const uint32_t percents[] = {0u, 15u, 30u, 45u, 50u, 60u, 75u};
    for (const uint32_t gain : {1u, 2u})
        for (uint32_t step = 0u; step < (gain == 1u ? 5u : 7u); ++step) {
            values[VIDEO_SET_WAVEFORM_GAIN] = gain;
            values[VIDEO_SET_WAVEFORM_LEVEL] = step;
            const double first = step ? percents[step] * 1024u / 100u - 1u : 0u, per_line = 8.0 / (1u << gain);
            for (uint32_t y = 0u; y < 1024u; y += 9u) {
                begin(SCOPES_WAVEFORM, 0u);
                line(y, 1u);
                const std::vector<uint32_t> cells = counted();
                const double up = (y - first) / per_line;
                if (up >= 128.5) {
                    EXPECT_TRUE(cells.empty()) << y;
                } else if (up < 127.5) {
                    ASSERT_EQ(cells.size(), 1u) << y;
                    EXPECT_NEAR(127.0 - cells[0] / 512u, std::max(up - 0.5, 0.0), 1.0) << gain << " " << step << " " << y;
                }
            }
        }
}

TEST_F(Unit, LightEndsAtItsHighestValue)
{
    begin(SCOPES_WAVEFORM, 0u, WIDTH, HEIGHT, 32768u);
    for (uint32_t n = 0u; n < 20000u; ++n)
        line(1023u, 1u);
    EXPECT_EQ(count(0u), COUNTS_MOST);
    EXPECT_EQ(row(0u)[0].light, FULL);
}

/* ---- a spot, one line ---- */

/* Nothing on the image could show which part it is. So with these types of the live view the whole image is counted, and all of it has the colours of the
 * diagram: 255 is the colour of the lines */
TEST_F(Unit, SpotAndSelectLineCountTheWholeImage)
{
    const struct { uint32_t scope, type; } all[] = {{SCOPES_WAVEFORM, VIDEO_TYPE_SPOT}, {SCOPES_WAVEFORM, VIDEO_TYPE_ONE_LINE}, {SCOPES_VECTORSCOPE, VIDEO_VECTOR_SPOT}};
    for (const auto &one : all) {
        std::vector<uint16_t> counts[2];
        std::vector<uint32_t> colours[2];
        for (const uint32_t apart : {0u, 1u}) {
            begin(one.scope, apart ? one.type : 0u);
            for (uint32_t n = 0u; n < HEIGHT; n += 2u)
                line({n, 700u, 300u}, n, WIDTH / 2u);
            for (uint32_t cell = 0u; cell < 2u * COUNTS_HALF; ++cell)
                counts[apart].push_back(uint16_t(count(cell)));
            for (uint32_t y = 0u; y < COUNTED_ROWS; ++y)
                for (const Cell &c : row(y))
                    EXPECT_NE(c.light, LINE);
            colours[apart].assign(std::begin(scopes_state.plan.colour), std::end(scopes_state.plan.colour));
        }
        EXPECT_TRUE(counts[0] == counts[1]);
        EXPECT_EQ(colours[0], colours[1]);
    }
}

/* ---- the colours ---- */

/* The camera's coding of a colour, 0 to 1 each, by the shares of red and blue in Y */
Codes coded(double r, double g, double b, bool old)
{
    const double kr = old ? 0.299 : 0.2126, kb = old ? 0.114 : 0.0722, y = kr * r + (1.0 - kr - kb) * g + kb * b;
    const auto code = [](double value) { return uint32_t(std::clamp(std::lround(value), 0l, 1023l)); };
    return {code(1023.0 * y), code(512.0 + 1023.0 * (b - y) / (2.0 * (1.0 - kb))), code(512.0 + 1023.0 * (r - y) / (2.0 * (1.0 - kr)))};
}
const double COLOURS[][3] = {{0, 0, 0}, {1, 1, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.75, 0.75, 0}, {0, 0.75, 0.75}, {0.6, 0.3, 0.2}, {0.18, 0.18, 0.18}};

TEST_F(Unit, RedGreenAndBlueComeBackFromBothCodings)
{
    for (const bool old : {false, true})
        for (const auto &c : COLOURS) {
            const Codes codes = coded(c[0], c[1], c[2], old);
            const struct counted_pair pair = {{codes.y, 0u}, codes.cb, codes.cr};
            uint32_t rgb[2][3];
            counted_unit_rgb(&pair, old, rgb);
            for (int i = 0; i < 3; ++i) {
                EXPECT_NEAR(rgb[0][i], 1023.0 * c[i], 3.0) << old << " " << i;
                EXPECT_LE(rgb[1][i], 1023u); /* a colour that cannot be: it ends at 0 and at 1023 */
            }
        }
}

TEST_F(Unit, TheParadeHasThreePartsSideBySide)
{
    for (const uint32_t matrix : {uint32_t{PICTURE_709}, uint32_t{PICTURE_601}})
        for (const auto &c : COLOURS) {
            picture.matrix = matrix;
            begin(SCOPES_PARADE, VIDEO_TYPE_RGB);
            const Codes codes = coded(c[0], c[1], c[2], matrix == PICTURE_601);
            line(codes, codes.y, WIDTH / 2u);
            for (uint32_t y = 0u; y < COUNTED_ROWS; ++y) {
                const std::vector<Cell> cells = row(y);
                for (const uint32_t x : {0u, 127u, 128u, 255u, 256u, 383u, 384u, 511u}) {
                    EXPECT_EQ(cells[x].quarter, x / 128u);
                    if (x >= 384u) {
                        EXPECT_EQ(cells[x].light, 0u);
                    } else if (cells[x].light) {
                        EXPECT_NEAR(127.0 - y, 1023.0 * c[x / 128u] / 8.0, 1.0) << matrix << " " << x;
                    }
                }
            }
            EXPECT_EQ(counted().size(), 384u);
        }
}

/* The same picture in both codings is the same colour, so it stands in the same place, and that is the one of BT.709 */
TEST_F(Unit, YPbPrAndTheVectorscopeAreThoseOfBt709)
{
    for (const uint32_t matrix : {uint32_t{PICTURE_709}, uint32_t{PICTURE_601}})
        for (const auto &c : COLOURS) {
            picture.matrix = matrix;
            const Codes codes = coded(c[0], c[1], c[2], matrix == PICTURE_601), want = coded(c[0], c[1], c[2], false);
            begin(SCOPES_PARADE, VIDEO_TYPE_YPBPR);
            line(codes, codes.y, 1u);
            std::vector<uint32_t> cells = counted();
            ASSERT_EQ(cells.size(), 3u);
            for (const uint32_t cell : cells) {
                const uint32_t part = cell % 512u / 128u, level = part == 0u ? want.y : part == 1u ? want.cb : want.cr;
                EXPECT_NEAR(127.0 - cell / 512u, level / 8.0, 1.2) << matrix << " " << part;
            }
            begin(SCOPES_VECTORSCOPE, 0u);
            line({codes.y, codes.cb, codes.cr}, codes.y, 1u);
            cells = counted();
            ASSERT_EQ(cells.size(), 1u);
            EXPECT_NEAR(cells[0] % 256u, want.cb / 4.0, 1.5);
            EXPECT_NEAR(255.0 - cells[0] / 256u, want.cr / 4.0, 1.5);
        }
}

/* An image that is coded by BT.2020 keeps its own Y, Cb and Cr, for which scopes_lines.c draws the boxes. Weak colours, which have a place in BT.709 too */
TEST_F(Unit, TheVectorscopeOfABt2020ImageHasItsOwnCodes)
{
    const double kr = 0.2627, kb = 0.0593, l = 0.4;
    picture.matrix = PICTURE_2020;
    for (int bar = 1; bar < 7; ++bar) {
        const double r = bar & 1 ? l : 0.2, g = bar & 2 ? l : 0.2, b = bar & 4 ? l : 0.2, y = kr * r + (1.0 - kr - kb) * g + kb * b;
        const Codes codes = {uint32_t(1023.0 * y), uint32_t(512.0 + 1023.0 * (b - y) / (2.0 * (1.0 - kb))), uint32_t(512.0 + 1023.0 * (r - y) / (2.0 * (1.0 - kr)))};
        begin(SCOPES_VECTORSCOPE, 0u);
        line(codes, codes.y, 1u);
        ASSERT_EQ(counted().size(), 1u);
        EXPECT_NEAR(counted()[0] % 256u, codes.cb / 4.0, 1.2) << bar;
        EXPECT_NEAR(255.0 - counted()[0] / 256u, codes.cr / 4.0, 1.2) << bar;
    }
}

/* A line of the map holds two lines of the vectorscope, and the number of the quarter begins anew in each */
TEST_F(Unit, TheMapOfTheVectorscope)
{
    begin(SCOPES_VECTORSCOPE, 0u, WIDTH, HEIGHT, 32768u);
    for (int n = 0; n < 400; ++n)
        line({512u, 512u, 512u}, 512u, 1u); /* gray: in the middle */
    ASSERT_EQ(counted(), std::vector<uint32_t>{127u * 256u + 128u});
    const std::vector<Cell> cells = row(63u);
    for (uint32_t x = 0u; x < 512u; ++x) {
        EXPECT_EQ(cells[x].quarter, x / 128u % 2u);
        EXPECT_EQ(cells[x].light, x == 256u + 128u ? FULL : 0u);
    }
}

/* ---- the words for the layer, and the lines ---- */

TEST_F(Unit, TheWindowIsThatOfTheLiveView)
{
    for (const uint32_t finder : {0u, 1u})
        for (const uint32_t scope : {uint32_t{SCOPES_WAVEFORM}, uint32_t{SCOPES_PARADE}, uint32_t{SCOPES_VECTORSCOPE}})
            for (uint32_t type = 0u; type <= VIDEO_TYPE_YPBPR; ++type) {
                chosen = scope;
                values[VIDEO_SET_WAVEFORM_TYPE] = type;
                values[VIDEO_SET_VECTOR_TYPE] = type % 2u;
                values[VIDEO_SET_WAVEFORM_SIDE] = finder;
                struct scopes_plan live = {};
                ASSERT_EQ(scopes_plan_make(scope, 2048u, 1080u, &live), 1u);
                scopes_look(&live, scope, finder);
                counted_unit_plan(finder);
                const struct scopes_plan &plan = scopes_state.plan;
                EXPECT_THAT(plan.layer, ::testing::ElementsAreArray(live.layer));
                if (!live.spot) {
                    EXPECT_THAT(plan.colour, ::testing::ElementsAreArray(live.colour));
                }
                EXPECT_EQ(plan.opacity, live.opacity);
                EXPECT_EQ(scopes_state.scope, scope);
                /* scopes_marks.c shows nothing for this plan */
                EXPECT_EQ(plan.spot, 0u);
                EXPECT_EQ(plan.line, 0u);
                EXPECT_NE(plan.area[6], SCOPES_ONE_LINE);
            }
}

TEST_F(Unit, TheLinesComeAfterTheTraceAndGoWithTheSettingOfTheDiagram)
{
    volatile uint32_t *const map = outside().maps[0].data();
    values[VIDEO_SET_TRACE_ATTACK] = 2u;
    values[VIDEO_SET_TRACE_PERSISTENCE] = 1u;
    values[VIDEO_SET_VECTOR_SCALE] = VIDEO_OFF;
    begin(SCOPES_WAVEFORM, VIDEO_TYPE_SPOT);
    counted_unit_finish(map);
    ASSERT_EQ(traced.size(), 1u);
    EXPECT_EQ(traced[0].map, map);
    EXPECT_EQ(traced[0].before, nullptr); /* nothing fades from one image into the next */
    EXPECT_EQ(traced[0].attack, 2u);
    EXPECT_EQ(traced[0].persistence, 1u);
    EXPECT_EQ(traced[0].line, SCOPES_CELL_SECOND);
    EXPECT_EQ(traced[0].lines_before, 0u);
    ASSERT_EQ(drawn.size(), 1u);
    EXPECT_EQ(drawn[0].map, map);
    EXPECT_EQ(drawn[0].scope, uint32_t{SCOPES_WAVEFORM});
    EXPECT_EQ(drawn[0].spot, 0u); /* it is not counted apart */
    begin(SCOPES_VECTORSCOPE, 0u);
    counted_unit_finish(map);
    EXPECT_EQ(traced.back().line, SCOPES_CELL_SECOND);
    EXPECT_EQ(drawn.size(), 1u); /* off */
    values[VIDEO_SET_WAVEFORM_SCALE] = VIDEO_OFF;
    values[VIDEO_SET_VECTOR_SCALE] = VIDEO_ON;
    counted_unit_finish(map);
    ASSERT_EQ(drawn.size(), 2u);
    EXPECT_EQ(drawn[1].scope, uint32_t{SCOPES_VECTORSCOPE});
    EXPECT_EQ(drawn[1].spot, 0u);
    begin(SCOPES_PARADE, VIDEO_TYPE_RGB);
    counted_unit_finish(map);
    EXPECT_EQ(drawn.size(), 2u);
}

TEST_F(Unit, TheNumbersAtTheLinesGoWithTheCurveOfTheImage)
{
    const struct { uint32_t curve, signal; } all[] = {
        {PICTURE_SRGB, SCOPES_SIGNAL_NORMAL}, {PICTURE_ADOBE_RGB, SCOPES_SIGNAL_NORMAL}, {PICTURE_CANON_LOG, SCOPES_SIGNAL_LOG},
        {PICTURE_PQ, SCOPES_SIGNAL_PQ}, {PICTURE_HLG, SCOPES_SIGNAL_NORMAL}, {PICTURE_CANON_LOG_3, SCOPES_SIGNAL_LOG}, {99u, SCOPES_SIGNAL_NORMAL},
    };
    for (const auto &one : all) {
        picture.curve = one.curve;
        begin(SCOPES_WAVEFORM, 0u);
        counted_unit_finish(outside().maps[0].data());
        EXPECT_EQ(drawn.back().signal, one.signal) << one.curve;
    }
}

/* Vertical Scale for HDR, as in the live view: only an image in HDR PQ has lines at brightnesses, and for Y, Pb and Pr scopes_lines.c has to know that only
 * the first third is a brightness */
TEST_F(Unit, TheScaleForHdrCountsForAnImageInPqOnly)
{
    values[VIDEO_SET_WAVEFORM_HDR_SCALE] = VIDEO_SCALE_NITS;
    for (uint32_t curve = 0u; curve <= PICTURE_CANON_LOG_3 + 1u; ++curve)
        for (uint32_t type = 0u; type <= VIDEO_TYPE_YPBPR; ++type) {
            picture.curve = curve;
            begin(type < VIDEO_TYPE_RGB ? SCOPES_WAVEFORM : SCOPES_PARADE, type);
            counted_unit_finish(outside().maps[0].data());
            EXPECT_EQ(drawn.back().signal == SCOPES_SIGNAL_PQ_NITS, curve == PICTURE_PQ) << curve << " " << type;
            EXPECT_EQ(drawn.back().ypbpr, type == VIDEO_TYPE_YPBPR) << curve << " " << type;
        }
}

/* The levels of Canon's zebra, as over the live picture: with the scale or without it, at the brightnesses of the scale, and never in the vectorscope */
TEST_F(Unit, TheLinesOfTheZebraAreThere)
{
    volatile uint32_t *const map = outside().maps[0].data();
    values[VIDEO_SET_WAVEFORM_LINES] = VIDEO_LINES_ZEBRA;
    values[VIDEO_SET_WAVEFORM_HDR_SCALE] = VIDEO_SCALE_NITS;
    picture.curve = PICTURE_PQ;
    for (const uint32_t scale : {VIDEO_ON, VIDEO_OFF})
        for (uint32_t type = 0u; type <= VIDEO_TYPE_YPBPR; ++type) {
            values[VIDEO_SET_WAVEFORM_SCALE] = scale;
            begin(type < VIDEO_TYPE_RGB ? SCOPES_WAVEFORM : SCOPES_PARADE, type);
            drawn.clear();
            counted_unit_finish(map);
            ASSERT_EQ(drawn.size(), 1u) << type;
            EXPECT_EQ(drawn[0].zebra, (std::vector<uint32_t>{70u, 95u, scale == VIDEO_ON})) << type;
            EXPECT_EQ(drawn[0].signal, uint32_t{SCOPES_SIGNAL_PQ_NITS}) << type;
            EXPECT_EQ(drawn[0].ypbpr, type == VIDEO_TYPE_YPBPR);
            EXPECT_EQ(drawn[0].map, map);
        }
    values[VIDEO_SET_VECTOR_SCALE] = VIDEO_ON;
    begin(SCOPES_VECTORSCOPE, 0u);
    drawn.clear();
    counted_unit_finish(map);
    ASSERT_EQ(drawn.size(), 1u);
    EXPECT_TRUE(drawn[0].zebra.empty());
}

} // namespace
