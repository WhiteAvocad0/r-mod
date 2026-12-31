/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The framing lines over the live picture (markers.c with the real markers_plan.c): is there a picture that they may stand on, the list that Canon's task
 * draws, and when Canon is asked to draw. Built with a cross and a frame of 2.39:1, alone and in an image with the diagrams, where the menu switches them.
 * Real: both C files. Mocks: Canon's memory and the choice of the menu (support/markers_canon.h).
 * Limits: size, place and ratio of the picture on both displays, the addresses of Canon's records, the ten objects of its table, the counter of the lists.
 * Not here: a list that is written while it is copied. That needs two processors; the counter that says so is tested in both of its states. */
#include "support/camera_pictures.h"
#include "support/markers_canon.h"

#include <array>
#include <optional>

using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t SETTINGS = 0x20000u, PATH = 0x30000u, ROW = PATH + 0x18Cu, MODE = SETTINGS + 0x1F8u, SELECT = SETTINGS + 0x214u;
constexpr uint32_t PHOTO = 3u, MOVIE = 0x14u, YELLOW = 37u;

markers_settings choices;

/* The last two bytes must always be zero. The first two are colour and thickness for a line,
 * zero and fill colour for a rectangle. */
struct Item {
    uint32_t x0, y0, x1, y1, first, second, type = 4u;
    bool operator==(const Item &b) const
    {
        return x0 == b.x0 && y0 == b.y0 && x1 == b.x1 && y1 == b.y1 && first == b.first && second == b.second && type == b.type;
    }
};
void PrintTo(const Item &l, std::ostream *out)
{
    *out << "type " << l.type << " at " << l.x0 << "," << l.y0 << " (" << l.x1 << "," << l.y1 << ") bytes " << l.first << "," << l.second;
}
uint32_t address_of(const void *object) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object)); }

uint32_t slot(uint32_t palette, uint32_t entry)
{
    return CANON_DRAW_FRAME_CANVAS + 8u + 256u * palette + 4u * entry;
}

class Markers : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        markers_state = {};
        choices = markers_start;
        requests.clear();
        shades.clear();
        ticks = 0u;
        CanonMemory &m = canon_memory();
        m[CANON_GUI_SETTINGS] = SETTINGS;
        m[CANON_LIVE_VIEW_PATH] = PATH;
        m[CANON_DRAW_FRAME_SHOWN] = 1u;
        for (uint32_t i = 0u; i < 3u * MARKERS_CANON_ENTRIES; ++i) /* Canon's ten objects, each word another number */
            m[CANON_DRAW_FRAME_OBJECTS + 4u * i] = 0x1000u + i;
        m[MODE] = PHOTO;
        show(camera_pictures[0]);
    }
    /* Canon's record of the live view, for a photo or for a movie as the mode says */
    static void show(const CameraPicture &picture)
    {
        const markers_picture &p = picture.place;
        const bool movie = canon_memory()[MODE] == MOVIE && picture.movie;
        const uint32_t whole_w = movie ? p.w : p.canvas_w, whole_h = movie ? p.h : p.canvas_w * 2u / 3u;
        canon_memory()[CANON_DRAW_FRAME_CANVAS] = p.canvas_w;
        canon_memory()[CANON_DRAW_FRAME_CANVAS + 4u] = p.canvas_h;
        const uint32_t row[12] = {p.canvas_w, p.canvas_h, 0u, 0u, whole_w, whole_h, p.w, p.h, (whole_w - p.w) / 2u, (whole_h - p.h) / 2u, p.x, p.y};
        for (uint32_t i = 0u; i < 12u; ++i)
            canon_memory()[ROW + 4u * i] = row[i];
    }
    void tick(uint32_t n = 2u)
    {
        while (n--) {
            const size_t before = canon_memory().written.size();
            markers_step();
            ++ticks;
            for (size_t i = before; i < canon_memory().written.size(); ++i) {
                const auto &[address, value] = canon_memory().written[i];
                if (address == CANON_DRAW_FRAME_REQUEST) {
                    EXPECT_EQ(value, 1u);
                    requests.push_back(ticks);
                } else {
                    shades.emplace_back(address, value);
                }
            }
        }
    }
    /* Canon's task draws its layer. The lines that come before Canon's ten objects, or nothing: Canon's table stays as it is */
    static std::optional<std::vector<Item>> draw(uint32_t entries = CANON_DRAW_FRAME_OBJECTS, uint32_t count = MARKERS_CANON_ENTRIES)
    {
        markers_table table = {entries, count};
        markers_draw(&table);
        if (table.entries == entries && table.count == count)
            return std::nullopt;
        EXPECT_EQ(table.entries, address_of(markers_state.entries));
        const uint32_t lines = table.count - MARKERS_CANON_ENTRIES;
        if (!lines || lines > MARKERS_BOXES) {
            ADD_FAILURE() << "unexpected object count " << table.count;
            return std::nullopt;
        }
        std::vector<Item> drawn;
        for (uint32_t i = 0u; i < lines; ++i) {
            const markers_entry &entry = markers_state.entries[i];
            const markers_item &item = markers_state.drawn.item[i];
            EXPECT_EQ(entry.item, address_of(&item));
            EXPECT_EQ(entry.visible, 1u);
            EXPECT_EQ(item.look[2], 0u);
            EXPECT_EQ(item.look[3], 0u);
            drawn.push_back({item.place[0], item.place[1], item.place[2], item.place[3], item.look[0], item.look[1], entry.type});
        }
        for (uint32_t i = 0u; i < MARKERS_CANON_ENTRIES; ++i) { /* unchanged, and on top of the lines */
            const markers_entry &entry = markers_state.entries[lines + i];
            EXPECT_EQ(entry.type, 0x1000u + 3u * i);
            EXPECT_EQ(entry.item, 0x1001u + 3u * i);
            EXPECT_EQ(entry.visible, 0x1002u + 3u * i);
        }
        return drawn;
    }
    void expect_fill(uint32_t colour)
    {
        const auto mask = draw();
        ASSERT_TRUE(mask);
        EXPECT_EQ(mask->front().type, 5u);
        EXPECT_EQ(mask->front().second, colour);
    }
    std::vector<std::pair<uint32_t, uint32_t>> shades;
    NiceMock<Camera> camera;
    uint32_t ticks = 0u;
    std::vector<uint32_t> requests; /* at which ticks Canon was asked to draw */
};

TEST_F(Markers, TheLinesComeAfterTwoEqualLooksInFrontOfCanonsObjects)
{
    tick(1u);
    EXPECT_FALSE(draw());
    tick(1u);
    ASSERT_TRUE(draw());
    EXPECT_EQ(*draw(), (std::vector<Item>{{0u, 126u, 1023u, 126u, YELLOW, 2u}, {0u, 554u, 1023u, 554u, YELLOW, 2u},
                                          {493u, 340u, 530u, 340u, YELLOW, 2u}, {511u, 322u, 511u, 359u, YELLOW, 2u}}));
}

TEST_F(Markers, EachPictureOfTheCameraHasItsLines)
{
    for (const CameraPicture &picture : camera_pictures)
        for (bool movie : {false, true}) {
            SCOPED_TRACE(::testing::Message() << picture.name << (movie ? " movie" : " photo"));
            SetUp();
            canon_memory()[MODE] = movie ? MOVIE : PHOTO;
            show(picture);
            tick();
            EXPECT_EQ(draw().has_value(), movie ? picture.movie : picture.photo);
        }
}

TEST_F(Markers, MoviesCanBeChosenByTheSwitchToo)
{
    show(camera_pictures[4]);
    tick();
    EXPECT_FALSE(draw()); /* 17:9 is no photo */
    canon_memory()[SELECT] = 1u;
    tick();
    EXPECT_TRUE(draw());
}

TEST_F(Markers, AMovieThatIsTooWideOrTooHighHasNoLines)
{
    canon_memory()[MODE] = MOVIE;
    show(camera_pictures[1]);
    for (uint32_t height : {500u, 610u}) {
        canon_memory()[ROW + 0x1Cu] = height;
        tick();
        EXPECT_FALSE(draw()) << height;
    }
}

TEST_F(Markers, AWrongValueTakesTheLinesAwayForAsLongAsItIsWrong)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {
        {CANON_GUI_SETTINGS, 0u}, {CANON_GUI_SETTINGS, 3u}, {CANON_LIVE_VIEW_PATH, 0u}, {CANON_LIVE_VIEW_PATH, 0x7FFFFFF0u},
        {CANON_LIVE_VIEW_PATH, 0xE0000000u}, {CANON_LIVE_VIEW_MAGNIFY_1, 1u}, {CANON_LIVE_VIEW_MAGNIFY_2, 1u}, {CANON_DRAW_FRAME_CANVAS, 1920u},
        {CANON_DRAW_FRAME_CANVAS + 4u, 1025u}, {ROW, 1600u}, {ROW + 4u, 0u}, {ROW + 0x10u, 1025u}, {ROW + 0x14u, 576u}, {ROW + 0x14u, 1100u},
        {ROW + 0x18u, 0u}, {ROW + 0x18u, 0xFFFFFFFFu}, {ROW + 0x18u, 300u}, {ROW + 0x1Cu, 0u}, {ROW + 0x1Cu, 683u}, {ROW + 0x20u, 1u}, {ROW + 0x24u, 9u},
        {ROW + 0x28u, 1u}, {ROW + 0x2Cu, 1u}};
    for (const auto &[address, value] : wrong) {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " = " << value);
        SetUp();
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        tick(600u);
        EXPECT_FALSE(draw());
        EXPECT_TRUE(requests.empty());
        canon_memory()[address] = good;
        tick();
        EXPECT_TRUE(draw());
        canon_memory()[address] = value;
        tick();
        EXPECT_FALSE(draw());
    }
}

/* ---- around each limit ---- */

/* Canon's record: display, 2 words, whole picture, part of it that is recorded, where this part lies in the whole, and its place on the display */
struct RowLimit {
    const char *name;
    uint32_t mode, by_switch;
    std::array<uint32_t, 12> row;
    bool lines;
};
void PrintTo(const RowLimit &limit, std::ostream *out) { *out << limit.name; }
class RowLimits : public Markers, public ::testing::WithParamInterface<RowLimit> {};
TEST_P(RowLimits, OnlyAPictureThatCanBeHasLines)
{
    const RowLimit &limit = GetParam();
    CanonMemory &m = canon_memory();
    m[MODE] = limit.mode;
    m[SELECT] = limit.by_switch;
    for (uint32_t i = 0u; i < 12u; ++i)
        m[ROW + 4u * i] = limit.row[i];
    m[CANON_DRAW_FRAME_CANVAS] = limit.row[0];
    m[CANON_DRAW_FRAME_CANVAS + 4u] = limit.row[1];
    tick(100u);
    EXPECT_EQ(draw().has_value(), limit.lines);
}
constexpr RowLimit a_photo(const char *name, uint32_t whole_w, uint32_t whole_h, uint32_t w, uint32_t h, bool lines, uint32_t in_x = 0u, uint32_t in_y = 0u)
{
    return {name, PHOTO, 0u, {1024u, 682u, 0u, 0u, whole_w, whole_h, w, h, in_x, in_y, 0u, 0u}, lines};
}
constexpr RowLimit a_movie(const char *name, uint32_t x, uint32_t y, uint32_t w, uint32_t h, bool lines, uint32_t wide = 1024u, uint32_t high = 682u,
                           uint32_t mode = MOVIE, uint32_t by_switch = 0u)
{
    return {name, mode, by_switch, {wide, high, 0u, 0u, w, h, w, h, 0u, 0u, x, y}, lines};
}
/* All of a photo is 3:2, and its part 3:2, 16:9, 4:3 or 1:1, each within 2 %: of 600 that is 588 to 612, of 300 it is 294 to 306, of 400 it is 392 to 408 */
INSTANTIATE_TEST_SUITE_P(
    Photos, RowLimits,
    ::testing::Values(a_photo("all of it 587", 587u, 400u, 400u, 400u, false), a_photo("all of it 588", 588u, 400u, 400u, 400u, true),
                      a_photo("all of it 612", 612u, 400u, 400u, 400u, true), a_photo("all of it 613", 613u, 400u, 400u, 400u, false),
                      a_photo("as wide as the display", 1024u, 682u, 682u, 682u, true), a_photo("wider than the display", 1025u, 682u, 682u, 682u, false),
                      a_photo("3:2, 293", 900u, 600u, 293u, 200u, false), a_photo("3:2, 294", 900u, 600u, 294u, 200u, true),
                      a_photo("3:2, 306", 900u, 600u, 306u, 200u, true), a_photo("3:2, 307", 900u, 600u, 307u, 200u, false),
                      a_photo("16:9, 391", 900u, 600u, 391u, 225u, false), a_photo("16:9, 392", 900u, 600u, 392u, 225u, true),
                      a_photo("16:9, 408", 900u, 600u, 408u, 225u, true), a_photo("16:9, 409", 900u, 600u, 409u, 225u, false),
                      a_photo("4:3, 391", 900u, 600u, 391u, 300u, false), a_photo("4:3, 392", 900u, 600u, 392u, 300u, true),
                      a_photo("4:3, 408", 900u, 600u, 408u, 300u, true), a_photo("4:3, 409", 900u, 600u, 409u, 300u, false),
                      a_photo("1:1, 391", 900u, 600u, 391u, 400u, false), a_photo("1:1, 392", 900u, 600u, 392u, 400u, true),
                      a_photo("1:1, 408", 900u, 600u, 408u, 400u, true), a_photo("1:1, 409", 900u, 600u, 409u, 400u, false),
                      a_photo("at the right edge of it", 900u, 600u, 600u, 400u, true, 300u, 0u), a_photo("one beyond it", 900u, 600u, 600u, 400u, false, 301u, 0u),
                      a_photo("at its lower edge", 900u, 600u, 600u, 400u, true, 0u, 200u), a_photo("one below it", 900u, 600u, 600u, 400u, false, 0u, 201u),
                      a_photo("the highest place in it", 900u, 600u, 600u, 400u, false, ~0u, ~0u), a_photo("a single point", 3u, 2u, 1u, 1u, true),
                      a_photo("no width", 900u, 600u, 0u, 1u, false), a_photo("no height", 900u, 600u, 1u, 0u, false), a_photo("the highest size", 900u, 600u, ~0u, ~0u, false)));
/* A movie is 1.7 to 2.0 times as wide as high. 960 x 540 has 64 columns and 142 lines free on the rear screen */
INSTANTIATE_TEST_SUITE_P(
    Movies, RowLimits,
    ::testing::Values(a_movie("1.698", 0u, 0u, 849u, 500u, false), a_movie("1.7", 0u, 0u, 850u, 500u, true), a_movie("2.0", 0u, 0u, 1000u, 500u, true),
                      a_movie("2.002", 0u, 0u, 1001u, 500u, false), a_movie("in the last corner", 64u, 142u, 960u, 540u, true),
                      a_movie("a column too far", 65u, 142u, 960u, 540u, false), a_movie("a line too far", 64u, 143u, 960u, 540u, false),
                      a_movie("the highest x", ~0u, 0u, 960u, 540u, false), a_movie("the highest y", 0u, ~0u, 960u, 540u, false),
                      a_movie("no size", 0u, 0u, 0u, 0u, false), a_movie("the highest size", 0u, 0u, ~0u, ~0u, false),
                      a_movie("a display of 1023", 0u, 0u, 960u, 540u, false, 1023u), a_movie("a display of 1025", 0u, 0u, 960u, 540u, false, 1025u),
                      a_movie("a finder of 1599", 0u, 0u, 960u, 540u, false, 1599u, 1200u), a_movie("a finder of 1600", 0u, 0u, 960u, 540u, true, 1600u, 1200u),
                      a_movie("a finder of 1601", 0u, 0u, 960u, 540u, false, 1601u, 1200u), a_movie("a square display", 0u, 0u, 960u, 540u, true, 1024u, 1024u),
                      a_movie("a display higher than wide", 0u, 0u, 960u, 540u, false, 1024u, 1025u), a_movie("mode 0x13", 0u, 0u, 960u, 500u, false, 1024u, 682u, 0x13u),
                      a_movie("mode 0x14", 0u, 0u, 960u, 500u, true, 1024u, 682u, 0x14u), a_movie("mode 0x15", 0u, 0u, 960u, 500u, false, 1024u, 682u, 0x15u),
                      a_movie("by the switch", 0u, 0u, 960u, 500u, true, 1024u, 682u, PHOTO, 1u), a_movie("another switch", 0u, 0u, 960u, 500u, false, 1024u, 682u, PHOTO, 2u),
                      a_movie("the highest switch", 0u, 0u, 960u, 500u, false, 1024u, 682u, PHOTO, ~0u)));

/* The settings are read up to byte 0x218 and the record up to byte 0x1BC, and the memory ends at 0x80000000 */
TEST_F(Markers, ARecordAtTheEdgeOfTheMemoryIsReadOnlyWhenAllOfItLiesInIt)
{
    const struct {
        uint32_t address, bytes;
    } records[] = {{CANON_GUI_SETTINGS, 0x218u}, {CANON_LIVE_VIEW_PATH, 0x1BCu}};
    for (const auto &r : records) {
        const uint32_t last = 0x80000000u - r.bytes;
        const std::pair<uint32_t, bool> places[] = {{0xFFCu, false}, {0x1000u, true}, {0x1001u, false}, {last - 4u, true}, {last, true}, {last + 1u, false},
                                                    {last + 4u, false}, {~0u, false}};
        for (const auto &[at, right] : places) {
            SCOPED_TRACE(::testing::Message() << std::hex << r.address << " = " << at);
            SetUp();
            CanonMemory &m = canon_memory();
            for (uint32_t i = 0u; i < r.bytes; i += 4u)
                m[at + i] = m.read(m[r.address] + i);
            m[r.address] = at;
            m.close(at, right ? 0u : r.bytes);
            tick(100u);
            EXPECT_EQ(draw().has_value(), right);
        }
    }
}

/* After a change from movies to photos the record of the movie is there for a moment: a part that is larger than the whole */
TEST_F(Markers, APartOutsideOfThePhotoHasNoLines)
{
    canon_memory()[ROW + 0x10u] = 900u;
    canon_memory()[ROW + 0x14u] = 600u;
    tick();
    EXPECT_FALSE(draw());
    canon_memory()[ROW + 0x18u] = 900u; /* now only its height is too large */
    tick();
    EXPECT_FALSE(draw());
}

TEST_F(Markers, APlaceThatChangesAtEachLookIsNotUsed)
{
    for (uint32_t i = 0u; i < 50u; ++i) {
        show(camera_pictures[i & 1u]);
        tick(1u);
    }
    EXPECT_EQ(markers_state.turn, 0u);
    EXPECT_FALSE(draw());
}

TEST_F(Markers, TheLinesFollowChangesToEitherCornerOrSize)
{
    canon_memory()[MODE] = MOVIE;
    show(camera_pictures[1]);
    tick();
    const std::pair<uint32_t, uint32_t> moved[] = {{ROW + 0x2Cu, 60u}, {ROW + 0x1Cu, 570u}, {ROW + 0x18u, 1000u}, {ROW + 0x28u, 10u}};
    for (const auto &[address, value] : moved) {
        const auto before = draw();
        ASSERT_TRUE(before);
        canon_memory()[address] = value;
        tick();
        ASSERT_TRUE(draw());
        EXPECT_FALSE(*draw() == *before) << std::hex << address;
    }
    canon_memory()[ROW + 4u] = canon_memory()[CANON_DRAW_FRAME_CANVAS + 4u] = 683u; /* only the display is another one */
    tick(1u);
    EXPECT_FALSE(draw());
    tick(1u);
    EXPECT_TRUE(draw());
}

TEST_F(Markers, AMagnifiedMovieKeepsItsLines)
{
    canon_memory()[MODE] = MOVIE;
    show(camera_pictures[1]);
    for (uint32_t address : {CANON_LIVE_VIEW_MAGNIFY_1, CANON_LIVE_VIEW_MAGNIFY_2}) {
        canon_memory()[address] = ~0u;
        tick(20u);
        EXPECT_TRUE(draw()); /* only a photo keeps the record of the whole picture */
    }
}

TEST_F(Markers, LinesAreOnlyOnTheChosenDisplays)
{
    for (choices.show = 0; choices.show <= 3; ++choices.show) {
        show(camera_pictures[0]);
        tick();
        EXPECT_EQ(draw().has_value(), bool(choices.show & MARKERS_PANEL));
        show(camera_pictures[5]);
        tick();
        EXPECT_EQ(draw().has_value(), bool(choices.show & MARKERS_FINDER));
    }
}

TEST_F(Markers, AChangeOfColourTakesTwoLooksAndChangesTheListOnce)
{
    tick();
    const auto original = draw();
    ASSERT_TRUE(original);
    choices.center = MARKERS_RED;
    tick(1u);
    EXPECT_EQ(draw(), original);
    choices.center = MARKERS_BLUE;
    tick(1u);
    EXPECT_EQ(draw(), original);
    tick(1u);
    const auto blue = draw();
    ASSERT_TRUE(blue);
    EXPECT_EQ(blue->back().first, 34u);
    tick(600u);
    EXPECT_EQ(markers_state.turn, 4u);
}

TEST_F(Markers, BadChoicesRestoreTheYellowCrossWithoutAnExtraRedraw)
{
    tick();
    const auto original = draw();
    choices.center = MARKERS_MASK_25;
    choices.show = 4u;
    choices.ratio.choice = 999u;
    choices.user[2].top = -1;
    tick();
    EXPECT_EQ(draw(), original);
    EXPECT_EQ(markers_state.turn, 2u);
}

TEST_F(Markers, EachColourDrawsTheCrossWithTwoThinLines)
{
    choices.aspect = MARKERS_OFF;
    const std::array<uint32_t, 8> entries = {0, 37, 34, 33, 38, 35, 39, 32};
    for (choices.center = MARKERS_YELLOW; choices.center <= MARKERS_WHITE; ++choices.center) {
        tick();
        const auto cross = draw();
        ASSERT_TRUE(cross);
        const auto c = entries[choices.center];
        EXPECT_EQ(*cross, (std::vector<Item>{{493, 340, 530, 340, c, 2}, {511, 322, 511, 359, c, 2}}));
    }
    choices.center = MARKERS_OFF;
    tick();
    EXPECT_FALSE(draw());
}

TEST_F(Markers, AllFourMasksFillTheOutsideOfTheFrameWithoutAnOutline)
{
    show(camera_pictures[1]);
    choices.center = MARKERS_OFF;
    const std::array<uint32_t, 4> fills = {35, 40, 36, 41};
    for (choices.aspect = MARKERS_MASK_100; choices.aspect <= MARKERS_MASK_25; ++choices.aspect) {
        tick();
        const auto mask = draw();
        ASSERT_TRUE(mask);
        const auto c = fills[choices.aspect - MARKERS_MASK_100];
        EXPECT_EQ(*mask, (std::vector<Item>{{0, 53, 1024, 75, 0, c, 5}, {0, 554, 1024, 75, 0, c, 5}}));
    }
}

#ifdef R5_VIDEO_MENU
TEST_F(Markers, BothShadesAreReadyEvenBeforeTheFirstMask)
{
    tick(1u);
    std::vector<std::pair<uint32_t, uint32_t>> expected;
    for (uint32_t i = 0; i < 4; ++i) {
        expected.emplace_back(slot(i, 40), 0xC0u);
        expected.emplace_back(slot(i, 41), 0x40u);
    }
    EXPECT_EQ(shades, expected);
    tick(600u);
    EXPECT_EQ(shades, expected);
    choices.safe = MARKERS_MASK_25;
    choices.aspect = MARKERS_MASK_75;
    tick();
    const auto both = draw();
    ASSERT_TRUE(both);
    ASSERT_EQ(both->size(), 8u);
    EXPECT_EQ((*both)[0].second, 40u);
    EXPECT_EQ((*both)[2].second, 41u);
    EXPECT_EQ(both->back().type, 4u);
    EXPECT_EQ(shades, expected);
}

TEST_F(Markers, OneOccupiedEntryLeavesEveryPaletteAloneAndBothMasksVisibleAtHalfStrength)
{
    for (uint32_t i = 0; i < 4; ++i)
        for (uint32_t entry : {40u, 41u}) {
            SetUp();
            canon_memory()[slot(i, entry)] = 0x55u;
            choices.aspect = MARKERS_MASK_25;
            choices.safe = MARKERS_MASK_75;
            tick(600u);
            EXPECT_TRUE(shades.empty());
            EXPECT_EQ(markers_state.turn, 2u);
            const auto both = draw();
            ASSERT_TRUE(both);
            ASSERT_EQ(both->size(), 8u);
            for (unsigned j = 0; j < 6; ++j) {
                EXPECT_EQ((*both)[j].type, 5u);
                EXPECT_EQ((*both)[j].second, 36u);
            }
            EXPECT_EQ(both->back().first, YELLOW);
        }
}

TEST_F(Markers, TheChosenShadeReturnsWhenTheEntryIsFreeAgain)
{
    choices.center = MARKERS_OFF;
    choices.aspect = MARKERS_OFF;
    choices.safe = MARKERS_MASK_25;
    auto &entry = canon_memory()[slot(3, 41)];
    entry = 1u;
    tick();
    expect_fill(36u);
    entry = 0u;
    tick();
    EXPECT_EQ(entry, 0x40u);
    expect_fill(41u);
    EXPECT_EQ(markers_state.turn, 4u);
    entry = 9u; /* taken after a successful start */
    tick();
    expect_fill(36u);
    EXPECT_EQ(entry, 9u);
    entry = 0x40u;
    tick();
    expect_fill(41u);
    EXPECT_EQ(markers_state.turn, 8u);
    EXPECT_EQ(shades.size(), 8u);
}

TEST_F(Markers, AShadeTakenBetweenLooksDoesNotDelayTheFirstMask)
{
    choices.aspect = MARKERS_MASK_75;
    tick(1u);
    canon_memory()[slot(0, 40)] = 9u;
    tick(1u);
    expect_fill(36u);
    EXPECT_EQ(markers_state.turn, 2u);
    canon_memory()[slot(0, 40)] = 0xC0u;
    tick(1u);
    canon_memory()[slot(0, 40)] = 9u;
    tick();
    EXPECT_EQ(markers_state.turn, 2u);
    expect_fill(36u);
}

TEST_F(Markers, AFailedPaletteWriteStillLeavesTheMaskVisible)
{
    choices.aspect = MARKERS_MASK_75;
    choices.safe = MARKERS_MASK_100;
    const auto at = slot(2, 40);
    canon_memory().before_read = [at](uint32_t address) {
        if (address == at)
            canon_memory()[at] = 0u;
    };
    tick();
    expect_fill(36u);
    const auto mask = draw();
    ASSERT_TRUE(mask);
    ASSERT_GE(mask->size(), 3u);
    EXPECT_EQ((*mask)[2].second, 35u);
    canon_memory().before_read = nullptr;
    tick();
    expect_fill(40u);
}

TEST_F(Markers, AResetPaletteComesBackWithoutRepeatingTheList)
{
    choices.aspect = MARKERS_MASK_75;
    tick();
    canon_memory()[slot(1, 40)] = 0u;
    tick();
    EXPECT_EQ(canon_memory()[slot(1, 40)], 0xC0u);
    EXPECT_EQ(markers_state.turn, 2u);
    expect_fill(40u);
}
#else
TEST_F(Markers, WithoutTheMenuTheColoursOfCanonsLayerStayAsTheyAre)
{
    canon_memory().before_read = [](uint32_t address) {
        for (uint32_t i = 0; i < 4; ++i)
            EXPECT_TRUE(address != slot(i, 40) && address != slot(i, 41)) << std::hex << address;
    };
    tick(600u);
    EXPECT_TRUE(draw());
    EXPECT_TRUE(shades.empty());
}
#endif

/* ---- the list between the two tasks ---- */

TEST_F(Markers, AListThatIsJustBeingWrittenIsNotDrawn)
{
    tick();
    ++markers_state.turn;
    EXPECT_FALSE(draw());
    ++markers_state.turn;
    EXPECT_TRUE(draw());
}

/* The counter of the lists is even when a list is whole, also when it runs through 0 */
TEST_F(Markers, TheCounterOfTheListsRunsThroughZero)
{
    markers_state.turn = 0xFFFFFFFEu;
    tick();
    EXPECT_EQ(markers_state.turn, 0u);
    EXPECT_TRUE(draw());
}

TEST_F(Markers, OnlyCanonsOwnTableWithItsTenObjectsGetsTheLines)
{
    tick();
    for (uint32_t entries : {0u, CANON_DRAW_FRAME_OBJECTS - 12u, CANON_DRAW_FRAME_OBJECTS + 12u, ~0u})
        EXPECT_FALSE(draw(entries));
    for (uint32_t count : {0u, 9u, 11u, ~0u})
        EXPECT_FALSE(draw(CANON_DRAW_FRAME_OBJECTS, count));
    EXPECT_TRUE(draw());
}

TEST_F(Markers, AListForTheOtherDisplayIsNotDrawn)
{
    tick();
    canon_memory()[CANON_DRAW_FRAME_CANVAS + 4u] = 1200u;
    EXPECT_FALSE(draw());
    canon_memory()[CANON_DRAW_FRAME_CANVAS] = 1600u;
    EXPECT_FALSE(draw());
    show(camera_pictures[5]);
    tick();
    const auto drawn = draw();
    ASSERT_TRUE(drawn);
    for (const Item &line : *drawn)
        EXPECT_EQ(line.second, 4u);
}

/* ---- asking Canon to draw ---- */

TEST_F(Markers, CanonIsAskedTenTimesAndThenEveryFiveSeconds)
{
    choices.aspect = MARKERS_MASK_75;
    tick(1000u);
    EXPECT_EQ(markers_state.turn, 2u);
    std::vector<uint32_t> expected;
    for (uint32_t i = 0u; i < 10u; ++i)
        expected.push_back(2u + 5u * i);
    while (expected.back() + 250u <= 1000u)
        expected.push_back(expected.back() + 250u);
    EXPECT_EQ(requests, expected);
}

TEST_F(Markers, AHiddenLayerIsNotAskedForUntilItIsShown)
{
    for (uint32_t other : {0u, 2u, ~0u}) {
        canon_memory()[CANON_DRAW_FRAME_SHOWN] = other;
        tick(600u);
        EXPECT_TRUE(requests.empty());
    }
    canon_memory()[CANON_DRAW_FRAME_SHOWN] = 1u;
    tick(1u);
    EXPECT_EQ(requests.size(), 1u);
}

TEST_F(Markers, LinesThatGoAwayAreWiped)
{
    tick(100u);
    requests.clear();
    canon_memory()[CANON_LIVE_VIEW_MAGNIFY_1] = 1u;
    tick(50u);
    EXPECT_FALSE(draw());
    EXPECT_EQ(requests.size(), 10u);
}

TEST_F(Markers, AfterFailedBootChecksNotEvenAWordIsRead)
{
    EXPECT_CALL(camera, active).WillRepeatedly(Return(0u));
    canon_memory().before_read = [](uint32_t address) { ADD_FAILURE() << std::hex << address; };
    tick(600u);
    EXPECT_TRUE(canon_memory().written.empty());
    EXPECT_EQ(markers_state.turn, 0u);
}

#ifdef R5_SCOPES
TEST_F(Markers, TheMenuShowsAndHidesAllLinesTogether)
{
    const std::pair<uint32_t, bool> words[] = {{0u, false}, {0x111u, true}, {0x101u, false}, {0x110u, true}, {0x103u, false}}; /* 0: not known yet */
    for (const auto &[word, shown] : words) {
        ON_CALL(camera, choice).WillByDefault(Return(word));
        requests.clear();
        tick(20u);
        EXPECT_EQ(draw().has_value(), shown) << std::hex << word;
        EXPECT_EQ(requests.empty(), word == 0u);
    }
}
#endif

} // namespace

extern "C" {
void markers_choices(markers_settings *settings) { *settings = choices; }
#ifdef R5_SCOPES
uint32_t video_choice(void);
uint32_t video_choice(void) { return Camera::now->choice(); }
#endif
}
