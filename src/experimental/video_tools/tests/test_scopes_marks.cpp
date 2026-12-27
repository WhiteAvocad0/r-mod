/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The square around the spot and the line of Select Line in the live picture (scopes_marks.c): where they stand, in which order Canon is asked, and that
 * nothing is made, drawn or asked for while one of Canon's words is not as it has to be.
 * Real: scopes_marks.c. Mocks: Canon's functions for the objects of its layer (support/scopes_marks_canon.h), its memory, and the check of a pointer.
 * Limits: size, place and ratio of the picture, the two displays, first and last line, the table of Canon's objects, 10 requests, 0.1 and 5 seconds. */
#include "support/scopes_canon.h"
#include "support/scopes_marks_canon.h"

extern "C" {
#include "scopes_marks.h"
#include "video_settings.h"

struct scopes_state scopes_state;
struct video_settings_state video_settings_state;
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return bytes == 0x1BCu && pointer >= 0x1000u; }
}

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

constexpr uint32_t LINE_KIND = 4u, SQUARE_KIND = 5u, OF_CANON = 8u, NO_PLACE = 7u, RECORD = 0x50000u, ROW = RECORD + 0x18Cu, FIVE_SECONDS = 250u;
uint32_t place(uint32_t n) { return CANON_DRAW_FRAME_OBJECTS + 12u * n; }
const uint32_t SQUARE = place(OF_CANON), LINE = place(OF_CANON + 1u);

struct Picture {
    uint32_t wide, high, x, y, w, h;
};
const Picture movie = {1024u, 682u, 0u, 71u, 1024u, 540u}, narrow = {1024u, 682u, 0u, 53u, 1024u, 576u};
const Picture finder_movie = {1600u, 1200u, 96u, 229u, 1408u, 742u}, finder_narrow = {1600u, 1200u, 96u, 204u, 1408u, 792u};

class ScopesMarks : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_marks_state = {};
        video_settings_state = {};
        scopes_state = {};
        scopes_state.shown = 1u;
        scopes_state.plan.spot = SCOPES_SPOT_ON;
        CanonMemory &m = canon_memory();
        m[CANON_LIVE_VIEW_PATH] = RECORD;
        m[CANON_DRAW_FRAME_SHOWN] = 1u;
        m[CANON_DRAW_FRAME_LAST] = place(OF_CANON - 1u);
        for (uint32_t n = 0u; n < OF_CANON; ++n)
            put_object(n, 4u);
        put_picture(movie);
        ON_CALL(unit, active).WillByDefault(Return(1u));
        ON_CALL(canon, make).WillByDefault([](uint32_t kind) {
            put_object(kind == SQUARE_KIND ? OF_CANON : OF_CANON + 1u, kind);
            return kind == SQUARE_KIND ? SQUARE : LINE;
        });
        calls_checked();
    }
    /* All calls that were expected have come. The object that is not wanted is hidden with each change, and no case waits for that */
    void calls_checked()
    {
        ::testing::Mock::VerifyAndClearExpectations(&canon);
        EXPECT_CALL(canon, show(LINE, 0u)).Times(::testing::AnyNumber());
    }
    static void put_object(uint32_t n, uint32_t kind)
    {
        canon_memory()[place(n)] = kind;
        canon_memory()[place(n) + 4u] = 0x60000u + 0x40u * n;
    }
    static void put_picture(const Picture &p)
    {
        CanonMemory &m = canon_memory();
        m[CANON_DRAW_FRAME_CANVAS] = m[ROW] = p.wide;
        m[CANON_DRAW_FRAME_CANVAS + 4u] = m[ROW + 4u] = p.high;
        m[ROW + 0x18u] = p.w;
        m[ROW + 0x1Cu] = p.h;
        m[ROW + 0x28u] = p.x;
        m[ROW + 0x2Cu] = p.y;
    }
    static void steps(uint32_t n)
    {
        while (n--)
            scopes_marks_step();
    }
    /* Corner, width and height of the square that Canon was told last; everything else of it is checked here */
    std::vector<uint32_t> square_after_two_looks(uint32_t thick)
    {
        std::vector<uint32_t> square;
        InSequence order;
        for (uint32_t property = 62u; property < 66u; ++property)
            EXPECT_CALL(canon, set(SQUARE, property, _)).WillOnce([&square](uint32_t, uint32_t, uint32_t value) { square.push_back(value); });
        EXPECT_CALL(canon, set(SQUARE, 66u, 1u)); /* empty */
        EXPECT_CALL(canon, set(SQUARE, 67u, 0u));
        EXPECT_CALL(canon, set(SQUARE, 68u, 38u)); /* orange */
        EXPECT_CALL(canon, set(SQUARE, 69u, thick));
        EXPECT_CALL(canon, show(SQUARE, 1u)); /* seen only when all is set */
        steps(2u);
        calls_checked();
        return square;
    }
    void expect_shown() { EXPECT_CALL(canon, show(SQUARE, 1u)); }
    static uint32_t requests() { return static_cast<uint32_t>(canon_memory().written.size()); }

    NiceMock<WaveformUnit> unit;
    NiceMock<FrameObjects> canon;
};

/* ---- where it stands ---- */

/* The same part of the picture that the unit counts: 916 to 1132 of 2048 columns, 432 to 648 of 1080 lines */
TEST_F(ScopesMarks, TheSquareStandsWhereTheUnitCounts)
{
    for (const Picture &p : {movie, narrow, finder_movie, finder_narrow}) {
        SetUp();
        const bool finder = p.wide == 1600u;
        scopes_state.plan.layer[0] = finder;
        put_picture(p);
        const std::vector<uint32_t> s = square_after_two_looks(finder ? 4u : 3u);
        ASSERT_EQ(s.size(), 4u);
        EXPECT_NEAR(s[0], p.x + p.w * 916.0 / 2048.0, 1.0);
        EXPECT_NEAR(s[0] + s[2], p.x + p.w * 1132.0 / 2048.0, 1.0);
        EXPECT_NEAR(s[1], p.y + p.h * 432.0 / 1080.0, 1.0);
        EXPECT_NEAR(s[1] + s[3], p.y + p.h * 648.0 / 1080.0, 1.0);
    }
}

/* From the first to the last column, at the line that the unit counts: 65536 parts are the whole height */
TEST_F(ScopesMarks, TheLineOfSelectLineCrossesThePicture)
{
    for (const Picture &p : {movie, narrow, finder_movie, finder_narrow})
        for (uint32_t part : {0u, 1u, 16384u, 32768u, 65534u, 65535u}) {
            SetUp();
            const bool finder = p.wide == 1600u;
            scopes_state.plan.spot = 0u;
            scopes_state.plan.area[6] = SCOPES_ONE_LINE;
            scopes_state.plan.layer[0] = finder;
            video_settings_state.line_used = part;
            put_picture(p);
            const uint32_t y = p.y + static_cast<uint32_t>(p.h * (part / 65536.0));
            EXPECT_LT(y, p.y + p.h);
            {
                InSequence order;
                EXPECT_CALL(canon, set(LINE, 56u, p.x));
                EXPECT_CALL(canon, set(LINE, 57u, y));
                EXPECT_CALL(canon, set(LINE, 58u, p.x + p.w - 1u));
                EXPECT_CALL(canon, set(LINE, 59u, y));
                EXPECT_CALL(canon, set(LINE, 60u, 38u)); /* orange */
                EXPECT_CALL(canon, set(LINE, 61u, finder ? 4u : 3u));
                EXPECT_CALL(canon, show(SQUARE, 0u));
                EXPECT_CALL(canon, show(LINE, 1u)); /* seen only when all is set */
            }
            steps(2u);
            calls_checked();
        }
}

TEST_F(ScopesMarks, AnotherTypeChangesTheMark)
{
    square_after_two_looks(3u);
    scopes_state.plan.spot = 0u;
    scopes_state.plan.area[6] = SCOPES_ONE_LINE;
    EXPECT_CALL(canon, make).Times(0); /* both are there since the first mark */
    EXPECT_CALL(canon, show(SQUARE, 0u));
    EXPECT_CALL(canon, show(LINE, 1u));
    steps(5u);
    calls_checked();
    video_settings_state.line_used = 40000u; /* another line */
    EXPECT_CALL(canon, show(SQUARE, 0u));
    EXPECT_CALL(canon, show(LINE, 1u));
    steps(5u);
    calls_checked();
    scopes_state.plan.area[6] = 0u;
    scopes_state.plan.spot = SCOPES_SPOT_ON;
    square_after_two_looks(3u);
}

TEST_F(ScopesMarks, ItMovesWithThePictureOnceTheNewPlaceIsCertain)
{
    square_after_two_looks(3u);
    for (Picture p : {Picture{1024u, 682u, 24u, 71u, 1000u, 540u}, {1024u, 682u, 24u, 81u, 1000u, 540u}, {1024u, 682u, 24u, 81u, 1000u, 530u},
                      {1024u, 682u, 24u, 81u, 960u, 530u}, {1024u, 682u, 4u, 81u, 960u, 530u}}) {
        put_picture(p);
        const std::vector<uint32_t> s = square_after_two_looks(3u);
        ASSERT_EQ(s.size(), 4u);
        EXPECT_NEAR(s[0], p.x + p.w * 916.0 / 2048.0, 1.0);
        EXPECT_NEAR(s[1], p.y + p.h * 432.0 / 1080.0, 1.0);
        EXPECT_NEAR(s[2], p.w * 216.0 / 2048.0, 1.0);
        EXPECT_NEAR(s[3], p.h * 216.0 / 1080.0, 1.0);
    }
    EXPECT_CALL(canon, show).Times(0); /* a place that is another one at each look is never believed */
    for (uint32_t i = 0u; i < 100u; ++i) {
        put_picture({1024u, 682u, i % 2u * 30u + 34u, 71u, 960u, 540u});
        steps(1u);
    }
}

TEST_F(ScopesMarks, ItGoesAtOnceWithTheDiagramOrTheSpot)
{
    for (uint32_t *word : {&scopes_state.shown, &scopes_state.plan.spot}) {
        SetUp();
        square_after_two_looks(3u);
        *word = 0u;
        EXPECT_CALL(canon, show(SQUARE, 0u));
        EXPECT_CALL(canon, set).Times(0);
        steps(1u); /* without a second look */
        calls_checked();
        EXPECT_CALL(canon, show).Times(0);
        steps(20u);
        calls_checked();
        *word = 1u;
        square_after_two_looks(3u);
    }
}

/* Each word that says where the picture is, with values that cannot be */
TEST_F(ScopesMarks, ThePlaceIsNotGuessedFromWordsThatDoNotFit)
{
    const struct {
        uint32_t address, value;
    } wrong[] = {
        {CANON_DRAW_FRAME_CANVAS, 1600u}, {CANON_LIVE_VIEW_PATH, 0u}, {ROW, 1600u}, {ROW + 4u, 681u}, {ROW + 0x18u, 1025u}, {ROW + 0x1Cu, 683u},
        {ROW + 0x28u, 1u}, {ROW + 0x2Cu, 143u}, {ROW + 0x18u, 900u}, {ROW + 0x1Cu, 511u}, {ROW + 0x1Cu, 0u},
    };
    square_after_two_looks(3u);
    for (const auto &w : wrong) {
        SCOPED_TRACE(::testing::Message() << std::hex << w.address << " " << w.value);
        uint32_t &word = canon_memory()[w.address];
        const uint32_t good = word;
        word = w.value;
        {
            InSequence order;
            EXPECT_CALL(canon, show(SQUARE, 0u));
            EXPECT_CALL(canon, show(SQUARE, 1u));
        }
        steps(1000u);
        word = good;
        steps(2u);
        calls_checked();
    }
    canon_memory()[CANON_DRAW_FRAME_CANVAS + 4u] = canon_memory()[ROW + 4u] = 1025u; /* higher than wide */
    EXPECT_CALL(canon, show(SQUARE, 0u));
    steps(10u);
}

/* Around each limit of size and place. 960 x 540 has 64 columns and 142 lines free on the rear screen; a movie is 1.7 to 2.0 times as wide as high */
struct PictureLimit {
    const char *name;
    Picture picture;
    bool marked;
};
void PrintTo(const PictureLimit &limit, std::ostream *out) { *out << limit.name; }
class PictureLimits : public ScopesMarks, public ::testing::WithParamInterface<PictureLimit> {};
TEST_P(PictureLimits, OnlyAPictureThatCanBeIsMarked)
{
    const PictureLimit &limit = GetParam();
    for (const bool one_line : {false, true}) {
        SetUp();
        scopes_state.plan.layer[0] = limit.picture.wide > 1500u;
        scopes_state.plan.spot = !one_line;
        scopes_state.plan.area[6] = one_line ? SCOPES_ONE_LINE : 0u;
        put_picture(limit.picture);
        const uint32_t object = one_line ? LINE : SQUARE, other = one_line ? SQUARE : LINE;
        EXPECT_CALL(canon, show(other, 0u)).Times(::testing::AnyNumber());
        EXPECT_CALL(canon, show(object, 1u)).Times(limit.marked);
        steps(1000u);
        calls_checked();
        if (limit.marked)
            continue;
        scopes_state.plan.layer[0] = 0u;
        put_picture(movie); /* and with a right picture it comes */
        EXPECT_CALL(canon, show(other, 0u)).Times(::testing::AnyNumber());
        EXPECT_CALL(canon, show(object, 1u));
        steps(2u);
        calls_checked();
    }
}
INSTANTIATE_TEST_SUITE_P(
    Limits, PictureLimits,
    ::testing::Values(
        PictureLimit{"in the last corner", {1024u, 682u, 64u, 142u, 960u, 540u}, true}, PictureLimit{"a column too far", {1024u, 682u, 65u, 142u, 960u, 540u}, false},
        PictureLimit{"a line too far", {1024u, 682u, 64u, 143u, 960u, 540u}, false}, PictureLimit{"the highest x", {1024u, 682u, ~0u, 0u, 960u, 540u}, false},
        PictureLimit{"the highest y", {1024u, 682u, 0u, ~0u, 960u, 540u}, false}, PictureLimit{"the highest width", {1024u, 682u, 0u, 0u, ~0u, 540u}, false},
        PictureLimit{"the highest height", {1024u, 682u, 0u, 0u, 960u, ~0u}, false}, PictureLimit{"below 1.7", {1024u, 682u, 0u, 0u, 849u, 500u}, false},
        PictureLimit{"1.7", {1024u, 682u, 0u, 0u, 850u, 500u}, true}, PictureLimit{"2.0", {1024u, 682u, 0u, 0u, 1000u, 500u}, true},
        PictureLimit{"above 2.0", {1024u, 682u, 0u, 0u, 1001u, 500u}, false}, PictureLimit{"no size at all", {1024u, 682u, 0u, 0u, 0u, 0u}, false},
        PictureLimit{"2 x 1", {1024u, 682u, 0u, 0u, 2u, 1u}, false}, PictureLimit{"99 lines", {1024u, 682u, 0u, 0u, 176u, 99u}, false},
        PictureLimit{"100 lines", {1024u, 682u, 0u, 0u, 178u, 100u}, true}, PictureLimit{"a display of 1023", {1023u, 682u, 0u, 71u, 960u, 540u}, false},
        PictureLimit{"a display of 1025", {1025u, 682u, 0u, 71u, 960u, 540u}, false}, PictureLimit{"a finder of 1599", {1599u, 1200u, 96u, 229u, 1408u, 742u}, false},
        PictureLimit{"a finder of 1600", {1600u, 1200u, 96u, 229u, 1408u, 742u}, true}, PictureLimit{"a finder of 1601", {1601u, 1200u, 96u, 229u, 1408u, 742u}, false},
        PictureLimit{"a square display", {1024u, 1024u, 0u, 71u, 1024u, 540u}, true}, PictureLimit{"higher than wide", {1024u, 1025u, 0u, 71u, 1024u, 540u}, false}));

/* ---- the object ---- */

TEST_F(ScopesMarks, BothAreMadeOnceAndUsedAgain)
{
    {
        InSequence order;
        EXPECT_CALL(canon, make(SQUARE_KIND)); /* Canon's function takes the first free place */
        EXPECT_CALL(canon, make(LINE_KIND));
    }
    EXPECT_CALL(canon, show(SQUARE, _)).Times(::testing::AnyNumber());
    steps(10u);
    for (int i = 0; i < 3; ++i) {
        scopes_state.shown = 0u;
        steps(10u);
        scopes_state.shown = 1u;
        steps(10u);
    }
}

TEST_F(ScopesMarks, WithoutASpotCanonHearsNothing)
{
    scopes_state.plan.spot = 0u;
    StrictMock<FrameObjects> silent;
    steps(1000u);
    EXPECT_EQ(requests(), 0u);
    scopes_marks_state = {};
    scopes_state.plan.spot = SCOPES_SPOT_ON;
    EXPECT_CALL(unit, active).WillRepeatedly(Return(0u)); /* the boot checks refused the mod */
    steps(1000u);
    EXPECT_EQ(requests(), 0u);
}

TEST_F(ScopesMarks, NothingIsMadeBeforeCanonHasAllItsObjects)
{
    const std::pair<uint32_t, uint32_t> words[] = {{CANON_DRAW_FRAME_LAST, NO_PLACE}, {CANON_DRAW_FRAME_LAST, 0u}, {CANON_DRAW_FRAME_LAST, place(6u)},
                                                   {CANON_DRAW_FRAME_LAST, place(8u)}, {place(0u) + 4u, 0u}, {place(1u) + 4u, 0u}, {place(2u) + 4u, 0u},
                                                   {place(3u) + 4u, 0u}, {place(4u) + 4u, 0u}, {place(5u) + 4u, 0u}, {place(6u) + 4u, 0u}, {place(7u) + 4u, 0u}};
    for (const auto &[address, wrong] : words) {
        SetUp();
        uint32_t &word = canon_memory()[address];
        const uint32_t good = word;
        word = wrong;
        EXPECT_CALL(canon, make).Times(0);
        EXPECT_CALL(canon, show).Times(0);
        steps(2000u);
        EXPECT_EQ(requests(), 0u);
        calls_checked();
        word = good;
        EXPECT_CALL(canon, make(SQUARE_KIND));
        EXPECT_CALL(canon, make(LINE_KIND));
        expect_shown();
        steps(FIVE_SECONDS + 1u);
        calls_checked();
    }
}

TEST_F(ScopesMarks, APlaceOfSomebodyElseIsNotOurs)
{
    put_object(OF_CANON, 4u);
    EXPECT_CALL(canon, make).Times(0);
    EXPECT_CALL(canon, set).Times(0);
    EXPECT_CALL(canon, show).Times(0);
    steps(1000u);
    calls_checked();
    SetUp();
    put_object(OF_CANON + 1u, 5u); /* the second one */
    EXPECT_CALL(canon, make(SQUARE_KIND));
    EXPECT_CALL(canon, set).Times(0);
    EXPECT_CALL(canon, show).Times(0);
    steps(1000u);
}

TEST_F(ScopesMarks, AnObjectInAnotherPlaceThanOursIsNotUsed)
{
    for (const uint32_t given : {0u, place(7u), place(9u), ~0u}) {
        SetUp();
        EXPECT_CALL(canon, make(SQUARE_KIND)).WillRepeatedly(Return(given));
        EXPECT_CALL(canon, set).Times(0);
        EXPECT_CALL(canon, show).Times(0);
        steps(1000u);
        calls_checked();
    }
}

/* The user has changed nothing, so nobody asks for another mark: it has to come back by itself */
TEST_F(ScopesMarks, TheSameMarkIsShownAgainAfterCanonHasMadeItsTableAnew)
{
    square_after_two_looks(3u);
    for (uint32_t word = 0u; word < 6u; ++word)
        canon_memory()[SQUARE + 4u * word] = 0u;
    EXPECT_CALL(canon, make(SQUARE_KIND)).WillOnce(Return(NO_PLACE)); /* not yet */
    EXPECT_CALL(canon, show).Times(0);
    steps(FIVE_SECONDS);
    calls_checked();
    EXPECT_CALL(canon, make(SQUARE_KIND));
    EXPECT_CALL(canon, make(LINE_KIND));
    square_after_two_looks(3u);
}

TEST_F(ScopesMarks, TheOneThatIsLeftOfTheTwoIsHiddenToo)
{
    square_after_two_looks(3u);
    canon_memory()[LINE] = canon_memory()[LINE + 4u] = 0u;
    scopes_state.shown = 0u;
    EXPECT_CALL(canon, show(SQUARE, 0u));
    EXPECT_CALL(canon, show(LINE, _)).Times(0); /* Canon's function would write to an object that is not there */
    steps(100u);
}

/* Canon has emptied its table: there is nothing of ours to hide any more, and with the next spot the square is made again */
TEST_F(ScopesMarks, AfterCanonHasMadeItsTableAnewTheMarkIsMadeAgain)
{
    square_after_two_looks(3u);
    for (uint32_t word = 0u; word < 3u; ++word)
        canon_memory()[SQUARE + 4u * word] = 0u;
    scopes_state.plan.spot = 0u;
    EXPECT_CALL(canon, show(SQUARE, _)).Times(0);
    EXPECT_CALL(canon, set).Times(0);
    steps(5u);
    calls_checked();
    scopes_state.plan.spot = SCOPES_SPOT_ON;
    EXPECT_CALL(canon, make(SQUARE_KIND));
    square_after_two_looks(3u);
}

TEST_F(ScopesMarks, ARefusalIsAskedAgainEveryFiveSeconds)
{
    EXPECT_CALL(canon, show).Times(0);
    EXPECT_CALL(canon, make(SQUARE_KIND)).Times(4).WillRepeatedly(Return(NO_PLACE));
    steps(2u + 3u * (FIVE_SECONDS + 1u));
    calls_checked();
    EXPECT_CALL(canon, make(SQUARE_KIND));
    EXPECT_CALL(canon, make(LINE_KIND)).WillOnce(Return(NO_PLACE)); /* half of it: the square stays, and is not seen yet */
    EXPECT_CALL(canon, show).Times(0);
    steps(FIVE_SECONDS + 1u);
    calls_checked();
    EXPECT_CALL(canon, make(LINE_KIND));
    expect_shown();
    steps(FIVE_SECONDS + 1u);
}

/* ---- Canon draws again ---- */

TEST_F(ScopesMarks, CanonIsAskedTenTimesToDrawAndThenEveryFiveSeconds)
{
    expect_shown();
    std::vector<uint32_t> ticks;
    uint32_t tick = 0u;
    canon_memory().before_write = [&](uint32_t address, uint32_t value) {
        EXPECT_EQ(address, CANON_DRAW_FRAME_REQUEST);
        EXPECT_EQ(value, 1u);
        ticks.push_back(tick);
    };
    for (; tick < 1000u; ++tick)
        steps(1u);
    ASSERT_GE(ticks.size(), 13u);
    EXPECT_EQ(ticks[0], 1u); /* at once with the square */
    for (size_t i = 1u; i < ticks.size(); ++i)
        EXPECT_EQ(ticks[i] - ticks[i - 1u], i < 10u ? 5u : FIVE_SECONDS) << i;
}

TEST_F(ScopesMarks, NobodyIsAskedToDrawALayerThatIsNotShown)
{
    for (uint32_t other : {0u, 2u, ~0u}) {
        SetUp();
        canon_memory()[CANON_DRAW_FRAME_SHOWN] = other;
        expect_shown();
        steps(1000u);
        EXPECT_EQ(requests(), 0u);
        canon_memory()[CANON_DRAW_FRAME_SHOWN] = 1u;
        steps(1u);
        EXPECT_EQ(requests(), 1u);
    }
}

} // namespace
