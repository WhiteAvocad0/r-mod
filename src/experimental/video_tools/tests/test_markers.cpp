/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The framing lines over the live picture (markers.c with the real markers_plan.c): is there a picture that they may stand on, the list that Canon's task
 * draws, and when Canon is asked to draw. Built with a cross and a frame of 2.39:1, alone and in an image with the diagrams, where the menu switches them. */
#include "support/camera_pictures.h"
#include "support/markers_canon.h"

#include <optional>

using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t SETTINGS = 0x20000u, PATH = 0x30000u, ROW = PATH + 0x18Cu, MODE = SETTINGS + 0x1F8u, SELECT = SETTINGS + 0x214u;
constexpr uint32_t PHOTO = 3u, MOVIE = 0x14u, YELLOW = 37u;

struct Line {
    uint32_t x0, y0, x1, y1, colour, thickness;
    bool operator==(const Line &b) const
    {
        return x0 == b.x0 && y0 == b.y0 && x1 == b.x1 && y1 == b.y1 && colour == b.colour && thickness == b.thickness;
    }
};
void PrintTo(const Line &l, std::ostream *out)
{
    *out << l.x0 << "," << l.y0 << " to " << l.x1 << "," << l.y1 << " colour " << l.colour << " thickness " << l.thickness;
}
uint32_t address_of(const void *object) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object)); }

class Markers : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        markers_state = {};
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
            if (canon_memory().written.size() > before)
                requests.push_back(ticks);
        }
    }
    /* Canon's task draws its layer. The lines that come before Canon's ten objects, or nothing: Canon's table stays as it is */
    static std::optional<std::vector<Line>> draw(uint32_t entries = CANON_DRAW_FRAME_OBJECTS, uint32_t count = MARKERS_CANON_ENTRIES)
    {
        markers_table table = {entries, count};
        markers_draw(&table);
        if (table.entries == entries && table.count == count)
            return std::nullopt;
        EXPECT_EQ(table.entries, address_of(markers_state.entries));
        const uint32_t lines = table.count - MARKERS_CANON_ENTRIES;
        std::vector<Line> drawn;
        for (uint32_t i = 0u; i < lines; ++i) {
            const markers_entry &entry = markers_state.entries[i];
            const markers_line &line = markers_state.drawn.line[i];
            EXPECT_EQ(entry.type, 4u);
            EXPECT_EQ(entry.item, address_of(&line));
            EXPECT_EQ(entry.visible, 1u);
            drawn.push_back({line.x0, line.y0, line.x1, line.y1, line.colour, line.thickness});
        }
        for (uint32_t i = 0u; i < MARKERS_CANON_ENTRIES; ++i) { /* unchanged, and on top of the lines */
            const markers_entry &entry = markers_state.entries[lines + i];
            EXPECT_EQ(entry.type, 0x1000u + 3u * i);
            EXPECT_EQ(entry.item, 0x1001u + 3u * i);
            EXPECT_EQ(entry.visible, 0x1002u + 3u * i);
        }
        return drawn;
    }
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
    EXPECT_EQ(*draw(), (std::vector<Line>{{0u, 126u, 1023u, 126u, YELLOW, 2u}, {0u, 554u, 1023u, 554u, YELLOW, 2u},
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
        EXPECT_TRUE(canon_memory().written.empty()); /* Canon's layer as it is */
        canon_memory()[address] = good;
        tick();
        EXPECT_TRUE(draw());
        canon_memory()[address] = value;
        tick();
        EXPECT_FALSE(draw());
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

TEST_F(Markers, EachNumberOfThePlaceCounts)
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
}

TEST_F(Markers, AMagnifiedMovieKeepsItsLines)
{
    canon_memory()[MODE] = MOVIE;
    show(camera_pictures[1]);
    canon_memory()[CANON_LIVE_VIEW_MAGNIFY_1] = 1u;
    tick();
    EXPECT_TRUE(draw()); /* only a photo keeps the record of the whole picture */
}

/* ---- the list between the two tasks ---- */

TEST_F(Markers, AListThatIsJustBeingWrittenIsNotDrawn)
{
    tick();
    ++markers_state.turn;
    EXPECT_FALSE(draw());
    ++markers_state.turn;
    EXPECT_TRUE(draw());
}

TEST_F(Markers, OnlyCanonsOwnTableWithItsTenObjectsGetsTheLines)
{
    tick();
    EXPECT_FALSE(draw(CANON_DRAW_FRAME_OBJECTS + 12u));
    EXPECT_FALSE(draw(CANON_DRAW_FRAME_OBJECTS, 9u));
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
    for (const Line &line : *drawn)
        EXPECT_EQ(line.thickness, 4u);
}

/* ---- asking Canon to draw ---- */

TEST_F(Markers, CanonIsAskedTenTimesAndThenEveryFiveSeconds)
{
    tick(1000u);
    for (const auto &[address, value] : canon_memory().written) { /* the only word of Canon's that is written */
        EXPECT_EQ(address, CANON_DRAW_FRAME_REQUEST);
        EXPECT_EQ(value, 1u);
    }
    std::vector<uint32_t> expected;
    for (uint32_t i = 0u; i < 10u; ++i)
        expected.push_back(2u + 5u * i);
    while (expected.back() + 250u <= 1000u)
        expected.push_back(expected.back() + 250u);
    EXPECT_EQ(requests, expected);
}

TEST_F(Markers, AHiddenLayerIsNotAskedForUntilItIsShown)
{
    canon_memory()[CANON_DRAW_FRAME_SHOWN] = 0u;
    tick(600u);
    EXPECT_TRUE(requests.empty());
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
    EXPECT_TRUE(requests.empty());
    EXPECT_EQ(markers_state.turn, 0u);
}

#ifdef R5_SCOPES
TEST_F(Markers, TheMenuSwitchesThem)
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
#ifdef R5_SCOPES
uint32_t video_choice(void);
uint32_t video_choice(void) { return Camera::now->choice(); }
#endif
}
