/* SPDX-License-Identifier: GPL-2.0-or-later */
/* When a diagram of the processor has the maps and the layer, and how a map gets its lines (counted.c).
 * Real: counted.c.
 * Mocks: the measurement and the arithmetic of each diagram, the settings, the view and the layer; memory in support/counted_outside.h.
 * Limits: four ticks for a map, half a second without numbers or a picture, 5 s after a refusal, two pictures after a fault of the unit, however long they
 * take, and the way back after most of the reasons. */
#include "support/counted_outside.h"

extern "C" {
#include "counted_picture.h"
}

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

/* The other files of the image, as counted.c calls them */
class Around {
public:
    MOCK_METHOD(uint32_t, view, ());
    MOCK_METHOD(uint32_t, rgb, ());
    MOCK_METHOD(void, plan, (uint32_t rgb, uint32_t finder));
    MOCK_METHOD(uint32_t, take, (uint32_t rgb));
    MOCK_METHOD(void, line, (uint32_t row, uint32_t scale, volatile uint32_t *line));
    MOCK_METHOD(void, look_place, (uint32_t scope));
    MOCK_METHOD(void, cie_plan, (uint32_t finder));
    MOCK_METHOD(uint32_t, measure, (uint32_t choice, uint32_t shown));
    MOCK_METHOD(uint32_t, image, ());
    MOCK_METHOD(void, unit_plan, (uint32_t finder));
    MOCK_METHOD(void, reset, ());
    MOCK_METHOD(uint32_t, show, (uint32_t map));
    MOCK_METHOD(void, hide, ());
    MOCK_METHOD(void, log, (uint32_t kind, uint32_t why, uint32_t value));
    static inline Around *now = nullptr;
};

uint32_t kind, scale, moved_to, of_unit; /* of_unit: the diagram that the waveform unit would make */
constexpr uint32_t LIVE = SCOPES_MAY_OPEN | SCOPES_VISIBLE, IN_FINDER = LIVE | SCOPES_ON_FINDER;
constexpr uint32_t REAR_READS = 0x00000100u, FINDER_READS = 0x01000000u;
constexpr int TICKS_OF_A_MAP = 4, QUIET = 5, MISSES = 25, PAUSE = 250;

} // namespace

extern "C" {
struct video_settings_state video_settings_state;
const struct counted_api counted_api = {[](uint32_t of, uint32_t why, uint32_t value) { Around::now->log(of, why, value); }};
uint32_t scopes_view(void) { return Around::now->view(); }
uint32_t video_setting_is(uint32_t setting, uint32_t value) { return setting == VIDEO_SET_SCOPE_KIND ? kind == value : scale == value; }
uint32_t counted_histogram_rgb(void) { return Around::now->rgb(); }
void counted_histogram_plan(uint32_t rgb, uint32_t finder) { Around::now->plan(rgb, finder); }
uint32_t counted_histogram_take(uint32_t rgb) { return Around::now->take(rgb); }
void counted_histogram_line(uint32_t row, uint32_t with_scale, volatile uint32_t *line) { Around::now->line(row, with_scale, line); }
void scopes_look_place(struct scopes_plan *plan, uint32_t scope)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    Around::now->look_place(scope);
}
struct counted_measure_state counted_measure_state;
void counted_cie_plan(uint32_t finder) { Around::now->cie_plan(finder); }
uint32_t counted_measure_step(uint32_t choice, uint32_t shown) { return Around::now->measure(choice, shown); }
uint32_t playback_view(void) { return Around::now->image(); }
uint32_t video_choice(void) { return VIDEO_CHOSEN | VIDEO_MARKERS | of_unit; }
void counted_unit_plan(uint32_t finder)
{
    Around::now->unit_plan(finder);
    scopes_state.scope = of_unit;
}
void counted_measure_reset(void) { Around::now->reset(); }
uint32_t video_place(uint32_t vector) { return vector ? moved_to : 0u; }
uint32_t waveform_layer_show(uint32_t map) { return Around::now->show(map); }
void waveform_layer_hide(void) { Around::now->hide(); }
}

namespace {

class Counted : public ::testing::Test {
protected:
    NiceMock<Around> around;

    Counted()
    {
        Around::now = &around;
        canon_memory().clear();
        outside() = Outside();
        counted_state = {};
        scopes_state = {};
        video_settings_state = {};
        scopes_state.state = SCOPES_READY;
        scopes_state.last[0] = scopes_state.last[1] = 3u;
        canon_memory()[CANON_REAR_MEMORY_RIGHT] = REAR_READS;
        canon_memory()[CANON_FINDER_MEMORY_RIGHT] = FINDER_READS;
        kind = VIDEO_KIND_HISTOGRAM;
        scale = VIDEO_ON;
        moved_to = of_unit = 0u;
        ON_CALL(around, view()).WillByDefault(Return(LIVE));
        ON_CALL(around, take(_)).WillByDefault(Return(COUNTED_FINE));
        ON_CALL(around, show(_)).WillByDefault([](uint32_t map) { /* as waveform_layer_driver.c */
            scopes_state.last[scopes_state.plan.layer[0]] = map;
            scopes_state.shown = 1u;
            return 0u;
        });
        ON_CALL(around, hide()).WillByDefault([] { scopes_state.shown = 0u; });
        ON_CALL(around, measure(_, _)).WillByDefault(Return(COUNTED_FINE));
    }
    ~Counted() override { Around::now = nullptr; }

    static void ticks(int count)
    {
        while (count--) {
            ++scopes_state.pictures; /* waveform_look() counts them, also while the unit rests */
            counted_step();
        }
    }
    void check() { ::testing::Mock::VerifyAndClearExpectations(&around); }
    void one_map() { ticks(QUIET - 1 + TICKS_OF_A_MAP); }
};

TEST_F(Counted, DoesNothingWhenTheBootChecksRefusedTheMod)
{
    outside().active = 0u;
    EXPECT_CALL(around, view()).Times(0);
    ticks(20);
}

TEST_F(Counted, WritesAllLinesOfAMapInFourTicksAndShowsItThen)
{
    EXPECT_CALL(around, plan(0u, 0u));
    EXPECT_CALL(around, take(0u));
    uint32_t next = 0u;
    EXPECT_CALL(around, line(_, 1u, _)).Times(COUNTED_ROWS).WillRepeatedly([&](uint32_t row, uint32_t, volatile uint32_t *line) {
        EXPECT_EQ(row, next++);
        EXPECT_EQ(line, outside().maps[1].data() + COUNTED_WORDS * row);
    });
    EXPECT_CALL(around, show(_)).Times(0);
    ticks(QUIET - 1 + TICKS_OF_A_MAP - 1);
    EXPECT_EQ(next, 96u);
    InSequence order; /* a finger can have moved it since the last map */
    EXPECT_CALL(around, look_place(uint32_t{SCOPES_WAVEFORM}));
    EXPECT_CALL(around, show(1u)).WillOnce(Return(0u));
    ticks(1);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
    EXPECT_EQ(scopes_state.scope, SCOPES_WAVEFORM); /* a finger moves it as the waveform */
    EXPECT_EQ(scopes_state.expected, 1u);
}

TEST_F(Counted, TheLinesOfTheScaleGoWithTheSettingOfTheWaveform)
{
    scale = VIDEO_OFF;
    EXPECT_CALL(around, line(_, 0u, _)).Times(COUNTED_ROWS);
    one_map();
}

TEST_F(Counted, NeverWritesAMapThatCanBeOnOneOfTheDisplays)
{
    scopes_state.last[0] = 1u;
    scopes_state.last[1] = 2u;
    {
        InSequence order;
        EXPECT_CALL(around, show(3u));
        EXPECT_CALL(around, show(0u)); /* 1 is free again, but 3 was shown just now */
        EXPECT_CALL(around, show(1u));
        EXPECT_CALL(around, show(3u));
    }
    one_map();
    ticks(3 * TICKS_OF_A_MAP);
}

TEST_F(Counted, WaitsUntilTheUnitHasWrittenItsLastPicture)
{
    EXPECT_CALL(around, take(_)).Times(0);
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_BUSY, _));
    scopes_state.state = SCOPES_COUNTING;
    ticks(300);
    scopes_state.state = SCOPES_STOPPING;
    ticks(300);
    scopes_state.state = SCOPES_READY;
    ticks(QUIET - 2); /* the tick in SCOPES_STOPPING was one after the stop too */
    EXPECT_EQ(counted_state.kind, 0u);
    EXPECT_EQ(scopes_state.expected, 0u);
    check();
    EXPECT_CALL(around, take(_)).WillOnce(Return(COUNTED_FINE));
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_FINE, _));
    ticks(TICKS_OF_A_MAP);
}

/* After a fault scopes.c is in SCOPES_LOST at once, but the picture at work still goes into its map. Here no picture ends for a minute */
TEST_F(Counted, AfterAFaultOfTheUnitItWaitsForTwoPicturesHoweverLongTheyTake)
{
    const auto without_pictures = [](int count) {
        while (count--)
            counted_step();
    };
    EXPECT_CALL(around, take(_)).Times(0);
    scopes_state.state = SCOPES_COUNTING;
    ticks(10);
    ++scopes_state.pictures; /* it ended just before the stop, so it is none of the two */
    scopes_state.state = SCOPES_LOST;
    without_pictures(3000);
    ++scopes_state.pictures;
    without_pictures(3000);
    check();
    EXPECT_CALL(around, take(_)).Times(1);
    ++scopes_state.pictures;
    without_pictures(TICKS_OF_A_MAP);
}

/* scopes.c has waited for the two pictures already. When the live picture stands still after them, nobody waits for two more */
TEST_F(Counted, ThePicturesThatHavePassedSinceANormalStopCount)
{
    EXPECT_CALL(around, take(_)).Times(0);
    scopes_state.state = SCOPES_COUNTING;
    ticks(10);
    scopes_state.state = SCOPES_STOPPING;
    scopes_state.wait = scopes_state.pictures;
    ticks(2);
    check();
    scopes_state.state = SCOPES_READY;
    EXPECT_CALL(around, take(_)).Times(1);
    for (int n = 0; n < QUIET; ++n)
        counted_step();
}

TEST_F(Counted, AStopThatHasNotReachedTheUnitDoesNotCount)
{
    EXPECT_CALL(around, take(_)).Times(0);
    scopes_state.state = SCOPES_LOST;
    scopes_state.to_stop = 1u;
    ticks(3000);
    scopes_state.to_stop = 0u;
    ticks(QUIET - 1);
    check();
    EXPECT_CALL(around, take(_)).Times(1);
    ticks(1);
}

TEST_F(Counted, AClosedUnitWritesNothingAndNeedsNoPictures)
{
    scopes_state.state = SCOPES_COUNTING;
    ticks(1);
    scopes_state.state = SCOPES_CLOSED;
    EXPECT_CALL(around, take(_)).Times(1);
    for (int n = 0; n < QUIET; ++n)
        counted_step();
}

/* It is open again a tick later, and no picture comes: the wait for the last picture of the old opening does not come back */
TEST_F(Counted, AUnitThatWasClosedAndIsOpenAgainNeedsNoPictures)
{
    EXPECT_CALL(around, take(_)).Times(0);
    scopes_state.state = SCOPES_COUNTING;
    ticks(10);
    scopes_state.state = SCOPES_LOST;
    for (int n = 0; n < 3000; ++n)
        counted_step();
    check();
    scopes_state.state = SCOPES_CLOSED;
    EXPECT_CALL(around, take(_)).Times(1);
    counted_step();
    scopes_state.state = SCOPES_SETTLING;
    for (int n = 1; n < TICKS_OF_A_MAP; ++n)
        counted_step();
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

TEST_F(Counted, GivesMapsAndLayerBackAsSoonAsSomethingElseIsChosen)
{
    one_map();
    EXPECT_CALL(around, hide()).Times(1);
    EXPECT_CALL(around, log(COUNTED_NONE, COUNTED_FINE, _));
    kind = VIDEO_KIND_VECTOR;
    ticks(1);
    EXPECT_EQ(counted_state.kind, 0u);
    ticks(100);
}

TEST_F(Counted, GoesWithTheLivePictureAndComesBackWithIt)
{
    one_map();
    EXPECT_CALL(around, hide()).Times(1);
    ON_CALL(around, view()).WillByDefault(Return(uint32_t{SCOPES_MAY_OPEN})); /* a menu */
    ticks(500);
    check();
    ON_CALL(around, view()).WillByDefault(Return(LIVE));
    EXPECT_CALL(around, show(_)).Times(1);
    ticks(TICKS_OF_A_MAP);
}

TEST_F(Counted, BeginsAnewForAnotherDisplayTypeOrSetting)
{
    one_map();
    ticks(2); /* in the middle of a map */
    EXPECT_CALL(around, hide()).Times(3);
    {
        InSequence order;
        EXPECT_CALL(around, plan(0u, 1u));
        EXPECT_CALL(around, plan(1u, 1u));
        EXPECT_CALL(around, plan(1u, 1u));
    }
    ON_CALL(around, view()).WillByDefault(Return(IN_FINDER));
    ticks(1);
    EXPECT_EQ(counted_state.row, 32u);
    ON_CALL(around, rgb()).WillByDefault(Return(1u));
    ticks(1);
    ++video_settings_state.changes;
    ticks(1);
}

/* Canon's numbers are not whole at one moment: nobody sees it. For ever: the old diagram goes, and it comes back when they are right again */
TEST_F(Counted, AnOldDiagramStaysForHalfASecondAndTheNextOneComesWithTheNextNumbers)
{
    one_map();
    EXPECT_CALL(around, hide()).Times(0);
    ON_CALL(around, take(_)).WillByDefault(Return(COUNTED_NO_NUMBERS));
    ticks(MISSES);
    check();
    EXPECT_CALL(around, hide()).Times(1);
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_NO_NUMBERS, _)).Times(1);
    ticks(1);
    EXPECT_EQ(scopes_state.expected, 0u);
    ticks(5000);
    check();
    ON_CALL(around, take(_)).WillByDefault(Return(COUNTED_FINE));
    EXPECT_CALL(around, plan(_, _)).Times(1);
    EXPECT_CALL(around, show(_)).Times(1);
    ticks(TICKS_OF_A_MAP);
}

TEST_F(Counted, WithoutAnyNumbersNothingIsTouched)
{
    ON_CALL(around, take(_)).WillByDefault(Return(COUNTED_OLD));
    EXPECT_CALL(around, plan(_, _)).Times(0);
    EXPECT_CALL(around, hide()).Times(0);
    EXPECT_CALL(around, log(_, _, _)).Times(::testing::AnyNumber());
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_OLD, _)).Times(1);
    ticks(1000);
}

TEST_F(Counted, TriesAgainFiveSecondsAfterCanonRefusedTheLayerWithoutAnEnd)
{
    ON_CALL(around, show(_)).WillByDefault(Return(1u));
    EXPECT_CALL(around, show(_)).Times(1);
    EXPECT_CALL(around, hide()).Times(1);
    one_map();
    ticks(PAUSE - 1);
    check();
    for (int n = 0; n < 3; ++n) { /* refused for ever */
        EXPECT_CALL(around, show(_)).Times(1).WillOnce(Return(1u));
        ticks(n ? PAUSE - 1 + TICKS_OF_A_MAP : TICKS_OF_A_MAP);
        check();
    }
    EXPECT_CALL(around, show(_)).WillRepeatedly(Return(0u)); /* and then not any more */
    ticks(PAUSE - 1 + TICKS_OF_A_MAP);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

TEST_F(Counted, AnotherSettingIsTriedAtOnceAfterARefusal)
{
    EXPECT_CALL(around, show(_)).WillOnce(Return(1u)).WillOnce(Return(0u));
    one_map();
    ++video_settings_state.changes;
    ticks(TICKS_OF_A_MAP);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
}

/* Each display has a right of its own, and the other one's does not count */
TEST_F(Counted, IsAwayWhileTheDisplayMayNotReadTheMaps)
{
    for (const bool finder : {false, true}) {
        const uint32_t right = finder ? CANON_FINDER_MEMORY_RIGHT : CANON_REAR_MEMORY_RIGHT, value = finder ? FINDER_READS : REAR_READS;
        ON_CALL(around, view()).WillByDefault(Return(finder ? IN_FINDER : LIVE));
        one_map();
        ASSERT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
        for (const uint32_t wrong : {~value, value * 2u, 0u}) {
            canon_memory()[right] = wrong;
            ticks(400);
            ASSERT_EQ(counted_state.kind, 0u) << wrong;
        }
        canon_memory()[right] = value;
        ticks(1);
        ASSERT_EQ(counted_state.kind, uint32_t{COUNTED_HISTOGRAM});
    }
}

TEST_F(Counted, TheLogHasARowForEachChangeOnlyWithTheWordBehindIt)
{
    canon_memory()[CANON_HISTOGRAM_COUNT] = 0x123450u;
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_BUSY, 0x123450u)).Times(1);
    EXPECT_CALL(around, log(COUNTED_HISTOGRAM, COUNTED_FINE, 0x123450u)).Times(1);
    ticks(1000);
}

/* ---- the CIE diagram: one measurement, and then its map stands ---- */

class Cie : public Counted {
protected:
    Cie()
    {
        kind = VIDEO_KIND_CIE;
        counted_measure_state = {};
    }
    /* The next step has this map ready */
    void ready(uint32_t map)
    {
        counted_measure_state.map = map;
        EXPECT_CALL(around, measure(_, _)).WillOnce(Return(COUNTED_READY)).WillRepeatedly(Return(COUNTED_FINE));
    }
    void standing(uint32_t map = 0u)
    {
        ready(map);
        ticks(QUIET);
        check();
        ASSERT_EQ(scopes_state.shown, 1u);
    }
};

TEST_F(Cie, TheMapIsShownOnceWhenItIsReady)
{
    EXPECT_CALL(around, cie_plan(0u)).Times(1);
    EXPECT_CALL(around, measure(COUNTED_CIE | COUNTED_DETAIL, 3u)).Times(20); /* 3: the map that was on this display last */
    EXPECT_CALL(around, show(_)).Times(0);
    ticks(QUIET - 1 + 20);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_CIE});
    EXPECT_EQ(scopes_state.scope, SCOPES_VECTORSCOPE); /* a finger moves it as the vectorscope */
    check();
    ready(0u);
    EXPECT_CALL(around, log(COUNTED_CIE, COUNTED_FINE, _));
    EXPECT_CALL(around, show(0u)).Times(1);
    ticks(500);
}

/* Measured again: the old map stays until the new one is shown in its place */
TEST_F(Cie, TheNextMapTakesThePlaceOfTheOldOne)
{
    standing(0u);
    EXPECT_CALL(around, hide()).Times(0);
    ready(3u);
    EXPECT_CALL(around, show(3u)).Times(1);
    ticks(10);
}

/* Size, side and opacity: the same map with another plan, and no new measurement */
TEST_F(Cie, AnotherSettingShowsTheSameMapAnew)
{
    standing(3u);
    ++video_settings_state.changes;
    {
        InSequence order;
        EXPECT_CALL(around, hide());
        EXPECT_CALL(around, cie_plan(0u));
        EXPECT_CALL(around, show(3u));
    }
    EXPECT_CALL(around, reset()).Times(0);
    ticks(50);
}

TEST_F(Cie, AFingerMovesItWithoutHidingIt)
{
    standing();
    EXPECT_CALL(around, hide()).Times(0);
    EXPECT_CALL(around, show(0u)).Times(3);
    for (const uint32_t place : {0x5040u, 0x5041u, 0u}) {
        moved_to = place;
        ticks(5);
    }
}

/* Canon goes to the other display just when the next measurement is to take the place of a diagram that is there. The driver shows nothing, and that is no
 * refusal: the new map is asked for again until it is there, and until then the old one is known as the one on the screen */
TEST_F(Cie, ANewMapThatWasNotShownInPlaceOfTheOldOneIsNotForgotten)
{
    standing(0u);
    ready(3u);
    EXPECT_CALL(around, show(3u)).Times(50).WillRepeatedly(Return(0u));
    ticks(50);
    EXPECT_EQ(scopes_state.last[0], 0u);
    check();
    EXPECT_CALL(around, show(3u)).Times(1);
    ticks(50);
    EXPECT_EQ(scopes_state.last[0], 3u);
}

/* Another movie mode or other colours: what is on the screen says nothing about them */
TEST_F(Cie, TheDiagramGoesWhenItsPictureIsAnotherOne)
{
    standing();
    EXPECT_CALL(around, measure(_, _)).WillOnce(Return(COUNTED_OTHER)).WillRepeatedly(Return(COUNTED_FINE));
    EXPECT_CALL(around, hide()).Times(1);
    EXPECT_CALL(around, show(_)).Times(0);
    ticks(100);
    EXPECT_EQ(scopes_state.shown, 0u);
    check();
    ready(3u);
    EXPECT_CALL(around, show(3u));
    ticks(10);
}

/* Canon went to the other display at this moment: the driver has shown nothing, and that is no refusal */
TEST_F(Cie, AMapThatWasNotShownIsShownAtTheNextTick)
{
    EXPECT_CALL(around, show(0u)).WillOnce(Return(0u)).WillOnce(Return(0u)).WillOnce(::testing::DoDefault());
    ready(0u);
    ticks(QUIET + 20);
    EXPECT_EQ(scopes_state.shown, 1u);
}

/* With or without the horseshoe is another map, and so is the other display */
TEST_F(Cie, AnotherDisplayOrScaleIsMeasuredAnew)
{
    standing();
    EXPECT_CALL(around, reset()).Times(2);
    EXPECT_CALL(around, hide()).Times(2);
    EXPECT_CALL(around, measure(uint32_t{COUNTED_CIE}, _));
    scale = VIDEO_OFF;
    ticks(1);
    EXPECT_CALL(around, cie_plan(1u));
    EXPECT_CALL(around, measure(COUNTED_CIE | SCOPES_ON_FINDER, _));
    ON_CALL(around, view()).WillByDefault(Return(IN_FINDER));
    ticks(1);
    EXPECT_EQ(scopes_state.shown, 0u);
}

TEST_F(Cie, AfterAMenuItIsMeasuredAnew)
{
    standing();
    EXPECT_CALL(around, reset()).Times(1);
    ON_CALL(around, view()).WillByDefault(Return(uint32_t{SCOPES_MAY_OPEN}));
    ticks(100);
    EXPECT_EQ(counted_state.kind, 0u);
    check();
    ON_CALL(around, view()).WillByDefault(Return(LIVE));
    EXPECT_CALL(around, show(_)).Times(0); /* the old map is another scene */
    ticks(100);
    check();
    EXPECT_CALL(around, show(3u));
    ready(3u);
    ticks(1);
}

TEST_F(Cie, APictureThatIsAwayForAMomentIsNoReason)
{
    standing();
    EXPECT_CALL(around, hide()).Times(0);
    EXPECT_CALL(around, measure(_, _)).WillRepeatedly(Return(COUNTED_NO_PICTURE));
    ticks(MISSES);
    check();
    EXPECT_CALL(around, log(COUNTED_CIE, COUNTED_NO_PICTURE, _)).Times(1);
    EXPECT_CALL(around, measure(_, _)).WillRepeatedly(Return(COUNTED_NO_PICTURE));
    ticks(1);
    EXPECT_EQ(scopes_state.shown, 0u);
    ticks(1000);
    check();
    standing(); /* and it comes back by itself */
}

/* HLG, or Canon's copy unit refuses: asked again each five seconds, with one row in the log */
TEST_F(Cie, TriesAgainAfterAPauseWithoutAnEnd)
{
    for (const uint32_t why : {uint32_t{COUNTED_CODING}, uint32_t{COUNTED_NO_COPY}}) {
        counted_state = {};
        EXPECT_CALL(around, log(COUNTED_CIE, _, _)).Times(::testing::AnyNumber());
        EXPECT_CALL(around, log(COUNTED_CIE, why, _)).Times(1);
        EXPECT_CALL(around, measure(_, _)).Times(4).WillRepeatedly(Return(why));
        ticks(QUIET - 1 + 4 * PAUSE);
        EXPECT_EQ(scopes_state.expected, 0u);
        check();
        ready(0u);
        ticks(PAUSE);
        EXPECT_EQ(scopes_state.shown, 1u);
        check();
    }
}

TEST_F(Cie, ARefusedLayerIsTriedAgainAfterAPause)
{
    EXPECT_CALL(around, show(_)).WillOnce(Return(1u)).WillRepeatedly(::testing::DoDefault());
    ready(0u);
    EXPECT_CALL(around, hide()).Times(1);
    ticks(QUIET + PAUSE - 1);
    check();
    ready(0u);
    ticks(1);
    EXPECT_EQ(scopes_state.shown, 1u);
}

/* ---- over an image in playback ---- */

class Image : public Cie {
protected:
    Image()
    {
        kind = 0u;
        of_unit = SCOPES_PARADE;
        ON_CALL(around, view()).WillByDefault(Return(0u));
        ON_CALL(around, image()).WillByDefault(Return(uint32_t{SCOPES_VISIBLE}));
    }
};

TEST_F(Image, TheDiagramsOfTheUnitAreMeasuredToo)
{
    EXPECT_CALL(around, unit_plan(0u)).Times(1);
    EXPECT_CALL(around, measure(COUNTED_OF_UNIT | COUNTED_PLAYBACK, _)).WillOnce(Return(COUNTED_FINE)).WillOnce(Return(COUNTED_READY)).WillRepeatedly(Return(COUNTED_FINE));
    EXPECT_CALL(around, look_place(uint32_t{SCOPES_PARADE}));
    EXPECT_CALL(around, show(0u)).Times(1);
    ticks(QUIET + 100);
    EXPECT_EQ(counted_state.kind, uint32_t{COUNTED_OF_UNIT});
    EXPECT_EQ(scopes_state.expected, 0u); /* Canon's own histogram is another page there, and stays */
}

TEST_F(Image, HistogramAndCieDiagramAreMeasuredFromTheImage)
{
    EXPECT_CALL(around, take(_)).Times(0);
    EXPECT_CALL(around, line(_, _, _)).Times(0);
    kind = VIDEO_KIND_HISTOGRAM;
    ON_CALL(around, rgb()).WillByDefault(Return(1u));
    ON_CALL(around, image()).WillByDefault(Return(SCOPES_VISIBLE | SCOPES_ON_FINDER));
    EXPECT_CALL(around, plan(1u, 1u));
    EXPECT_CALL(around, measure(COUNTED_HISTOGRAM | COUNTED_DETAIL | COUNTED_PLAYBACK | SCOPES_ON_FINDER, _)).Times(10);
    ticks(QUIET - 1 + 10);
    EXPECT_EQ(scopes_state.scope, SCOPES_WAVEFORM);
    kind = VIDEO_KIND_CIE;
    ON_CALL(around, image()).WillByDefault(Return(uint32_t{SCOPES_VISIBLE}));
    EXPECT_CALL(around, cie_plan(0u));
    EXPECT_CALL(around, measure(COUNTED_CIE | COUNTED_DETAIL | COUNTED_PLAYBACK, _)).Times(10);
    ticks(10);
    EXPECT_EQ(scopes_state.scope, SCOPES_VECTORSCOPE);
}

TEST_F(Image, WithoutADiagramNothingIsMeasured)
{
    of_unit = 0u;
    EXPECT_CALL(around, measure(_, _)).Times(0);
    ticks(100);
    EXPECT_EQ(counted_state.kind, 0u);
    of_unit = SCOPES_WAVEFORM;
    ON_CALL(around, image()).WillByDefault(Return(0u)); /* the index, a menu */
    ticks(100);
    check();
    ON_CALL(around, view()).WillByDefault(Return(LIVE)); /* and the live picture belongs to the unit */
    EXPECT_CALL(around, measure(_, _)).Times(0);
    ticks(100);
}

/* The old diagram never stands over the next image */
TEST_F(Image, TheDiagramGoesWithItsImage)
{
    standing();
    EXPECT_CALL(around, measure(_, _)).WillOnce(Return(COUNTED_OTHER)).WillRepeatedly(Return(COUNTED_FINE));
    EXPECT_CALL(around, hide()).Times(1);
    EXPECT_CALL(around, show(_)).Times(0);
    ticks(100);
    EXPECT_EQ(scopes_state.shown, 0u);
    check();
    ready(3u);
    EXPECT_CALL(around, show(3u));
    ticks(10);
}

/* Each setting can change what is counted there: gain, type, the line */
TEST_F(Image, AnotherSettingIsMeasuredAnew)
{
    standing();
    ++video_settings_state.changes;
    EXPECT_CALL(around, hide()).Times(1);
    EXPECT_CALL(around, reset()).Times(1);
    EXPECT_CALL(around, measure(COUNTED_OF_UNIT | COUNTED_PLAYBACK | 1u << COUNTED_CHANGES_AT, _));
    ticks(1);
}

/* One image is coded in a way that is not known, the next one perhaps not: asked again after a fifth of a second, a refusal of Canon's after five */
TEST_F(Image, TheNextImageDoesNotWaitForThePauseOfTheOldOne)
{
    EXPECT_CALL(around, measure(_, _)).Times(5).WillRepeatedly(Return(COUNTED_CODING));
    EXPECT_CALL(around, log(COUNTED_OF_UNIT, _, _)).Times(::testing::AnyNumber());
    EXPECT_CALL(around, log(COUNTED_OF_UNIT, COUNTED_CODING, _)).Times(1);
    ticks(QUIET - 1 + 5 * 10);
    check();
    counted_state = {};
    EXPECT_CALL(around, measure(_, _)).Times(2).WillRepeatedly(Return(COUNTED_NO_COPY));
    ticks(QUIET - 1 + 2 * PAUSE);
}

} // namespace
