/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Which finger on the rear screen is ours and which one is Canon's (quick_touch.c). Whoever has the beginning of a contact gets all of it, also when a
 * release is lost, a record of Canon's cannot be read, or more fingers come. And which contact was a tap.
 * Real: quick_touch.c. Mocks: Canon's records of a touch (support/touches.h) and the question whether the live picture is free.
 * Limits: the edges of a field and of the 720 x 480 steps, 28 and 29 steps, 49 and 50 ticks, the codes 0xBE to 0xD0, the numbers of the contacts from 1023
 * to 1, the addresses of Canon's records, four fingers whose number is not known and a fifth one, the ticks through 0. */
#include "support/quick_row_canon.h"
#include "support/touches.h"

static uint32_t live_picture; /* 1: nothing of Canon's lies over the live picture */
extern "C" uint32_t live_dialog_picture(uint32_t display) { return display ? 0u : live_picture; }
extern "C" uint32_t quick_row_wants_keys(void) { return 0u; } /* the keys: test_quick_keys.cpp and test_quick_hold.cpp */

namespace {

using Answers = std::vector<uint32_t>;
constexpr Spot OURS = {140u, 390u}, CANONS = {300u, 200u};
constexpr uint32_t SECOND = 50u, NO_AREA = QUICK_AREAS;

class QuickTouch : public ::testing::Test, protected Touches {
protected:
    void SetUp() override { start(); }
    static void start()
    {
        canon_memory().clear();
        quick_touch_state = {};
        live_picture = 1u;
        quick_touch_state.box[QUICK_AT_ROW] = QUICK_BOX(104u, 368u, 504u, 52u);
    }
    static void ticks(uint32_t n)
    {
        while (n--)
            EXPECT_EQ(quick_touch_tap(), 0u);
    }
    /* The field on which there was a tap since the last tick, NO_AREA: there was none */
    static uint32_t tapped()
    {
        const uint32_t contact = quick_touch_tap();
        return contact ? QUICK_CONTACT_AREA(contact) : NO_AREA;
    }
    /* "want" for each of so many events */
    static Answers all(uint32_t want, size_t count) { return Answers(count, want); }
    static uint32_t other(uint32_t want) { return 1u - want; }
    /* A short touch, each event 1 when it was ours */
    Answers short_touch(Spot at, uint32_t number = 1u) { return {touch(DOWN, at, number), touch(UP, at, number)}; }
};

struct Way {
    Spot first, second;
    uint32_t want; /* 1: the first finger comes down on a field of ours */
};
constexpr Way BOTH_WAYS[] = {{OURS, CANONS, 1u}, {CANONS, OURS, 0u}};

/* ---- one finger ---- */
TEST_F(QuickTouch, AFingerOnAFieldNeverReachesCanonAndEveryOtherOneDoes)
{
    EXPECT_EQ((Answers{touch(DOWN, OURS), touch(MOVED, CANONS), touch(MOVED, {10u, 10u}), touch(UP, {10u, 10u})}), all(1u, 4u)); /* wherever it goes */
    EXPECT_EQ((Answers{touch(DOWN, CANONS), touch(MOVED, OURS), touch(UP, OURS)}), all(0u, 3u));
    EXPECT_EQ(tapped(), +NO_AREA);
}

TEST_F(QuickTouch, AFieldBeginsAndEndsWhereItSays)
{
    const struct {
        Spot at;
        uint32_t want;
    } cases[] = {{{104u, 368u}, 1u}, {{607u, 419u}, 1u}, {{103u, 390u}, 0u}, {{608u, 390u}, 0u}, {{140u, 367u}, 0u}, {{140u, 420u}, 0u}, {{0u, 0u}, 0u}, {{719u, 479u}, 0u}};
    for (const auto &c : cases)
        EXPECT_EQ(short_touch(c.at), all(c.want, 2u)) << c.at.x << "," << c.at.y;
}

/* Canon counts 720 x 480 steps. A place outside of them is no place, even when a field reaches as far */
TEST_F(QuickTouch, AFingerOutsideOfTheScreenIsCanons)
{
    quick_touch_state.box[QUICK_AT_ROW] = QUICK_BOX(0u, 0u, 1020u, 1020u);
    const std::pair<Spot, uint32_t> cases[] = {{{719u, 479u}, 1u}, {{720u, 100u}, 0u}, {{100u, 480u}, 0u}, {{800u, 600u}, 0u}};
    for (const auto &[at, want] : cases)
        EXPECT_EQ(short_touch(at), all(want, 2u)) << at.x << "," << at.y;
}

TEST_F(QuickTouch, TheFirstFieldThatHasTheFingerGetsIt)
{
    quick_touch_state.box[QUICK_AT_DIAGRAM] = QUICK_BOX(0u, 0u, 720u, 480u);
    quick_touch_state.box[QUICK_AT_SYMBOL] = QUICK_BOX(488u, 420u, 72u, 56u);
    quick_touch_state.box[QUICK_AT_UPPER] = QUICK_BOX(536u, 316u, 72u, 52u);
    const std::pair<Spot, uint32_t> cases[] = {{{500u, 440u}, QUICK_AT_SYMBOL}, {OURS, QUICK_AT_ROW}, {{540u, 320u}, QUICK_AT_UPPER}, {CANONS, QUICK_AT_DIAGRAM}};
    for (const auto &c : cases) {
        EXPECT_EQ(short_touch(c.first), all(1u, 2u));
        EXPECT_EQ(tapped(), c.second);
    }
}

TEST_F(QuickTouch, TheContactSaysWhereItBeganAndThePointWhereTheFingerIs)
{
    touch(DOWN, OURS);
    const uint32_t contact = quick_touch_state.contact, number = QUICK_CONTACT_NUMBER(contact);
    EXPECT_EQ(QUICK_CONTACT_AREA(contact), +QUICK_AT_ROW);
    EXPECT_EQ(QUICK_CONTACT_X(contact), OURS.x);
    EXPECT_EQ(QUICK_CONTACT_Y(contact), OURS.y);
    EXPECT_NE(number, 0u);
    EXPECT_EQ(quick_touch_state.point, QUICK_FINGER_DOWN | number << 19 | OURS.y << 10 | OURS.x);
    touch(MOVED, {719u, 479u});
    EXPECT_EQ(quick_touch_state.contact, contact);
    EXPECT_EQ(quick_touch_state.point, QUICK_FINGER_DOWN | number << 19 | 479u << 10 | 719u);
    touch(UP, {5u, 7u});
    EXPECT_EQ(quick_touch_state.point, number << 19 | 7u << 10 | 5u);
    touch(DOWN, CANONS);
    EXPECT_EQ(QUICK_CONTACT_NUMBER(quick_touch_state.contact), number + 1u);
    EXPECT_EQ(quick_touch_state.contact >> 29, 0u) << "Canon's: no area";
    EXPECT_FALSE(quick_touch_state.point & QUICK_FINGER_DOWN);
}

TEST_F(QuickTouch, TheNumberOfAContactIsNeverNothing)
{
    for (uint32_t i = 1u; i <= 2100u; ++i) {
        short_touch(OURS);
        ASSERT_EQ(QUICK_CONTACT_NUMBER(quick_touch_state.contact), (i - 1u) % 1023u + 1u);
        ASSERT_EQ(tapped(), +QUICK_AT_ROW);
    }
}

/* ---- a tap ---- */
TEST_F(QuickTouch, AShortTouchIsATapOnce)
{
    short_touch(OURS);
    EXPECT_EQ(quick_touch_tap(), quick_touch_state.contact);
    ticks(5u);
}

TEST_F(QuickTouch, ATapIsShorterThanASecond)
{
    touch(DOWN, OURS);
    ticks(SECOND - 1u);
    touch(UP, OURS);
    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
    touch(DOWN, OURS);
    ticks(SECOND);
    touch(UP, OURS);
    EXPECT_EQ(tapped(), +NO_AREA);
}

TEST_F(QuickTouch, TheTicksRunThroughZeroInTheMiddleOfATap)
{
    quick_touch_state.ticks = ~0u - 10u;
    touch(DOWN, OURS);
    ticks(SECOND - 1u);
    touch(UP, OURS);
    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
    quick_touch_state.ticks = ~0u - 10u;
    touch(DOWN, OURS);
    ticks(SECOND);
    touch(UP, OURS);
    EXPECT_EQ(tapped(), +NO_AREA);
}

TEST_F(QuickTouch, ATapGoesNowhere)
{
    const std::pair<Spot, uint32_t> cases[] = {{{168u, 390u}, QUICK_AT_ROW}, {{169u, 390u}, NO_AREA}, {{112u, 390u}, QUICK_AT_ROW}, {{111u, 390u}, NO_AREA},
                                               {{140u, 418u}, QUICK_AT_ROW}, {{140u, 419u}, NO_AREA}, {{140u, 368u}, QUICK_AT_ROW}, {{140u, 361u}, NO_AREA}};
    for (const auto &c : cases) {
        EXPECT_EQ((Answers{touch(DOWN, OURS), touch(MOVED, c.first), touch(MOVED, OURS), touch(UP, OURS)}), all(1u, 4u));
        EXPECT_EQ(tapped(), c.second) << "over " << c.first.x << "," << c.first.y; /* one that went away and came back is none either */
    }
}

TEST_F(QuickTouch, ATapEndsOnItsField)
{
    touch(DOWN, {104u, 390u});
    touch(UP, {100u, 390u});
    EXPECT_EQ(tapped(), +NO_AREA);
}

TEST_F(QuickTouch, AFieldThatHasGoneOrChangedMeanwhileIsNotTapped)
{
    for (const uint32_t box : {0u, QUICK_BOX(104u, 368u, 432u, 52u)}) {
        start();
        touch(DOWN, OURS);
        quick_touch_state.box[QUICK_AT_ROW] = box;
        EXPECT_EQ(touch(UP, OURS), 1u) << "but it stays ours";
        EXPECT_EQ(tapped(), +NO_AREA);
    }
}

/* ---- what is Canon's ---- */
TEST_F(QuickTouch, OtherEventsAreCanons)
{
    touch(DOWN, OURS);
    for (const auto &slot : {std::pair<uint32_t, uint32_t>{1u, DOWN}, {0u, 0xBEu}, {0u, 0xD0u}, {0u, 0u}})
        EXPECT_EQ(take(slot.first, slot.second, OUTER, TOUCH_BYTES), 0u);
    EXPECT_EQ(touch(UP, OURS), 1u);
    EXPECT_EQ(tapped(), +QUICK_AT_ROW) << "they changed nothing";
}

TEST_F(QuickTouch, OtherTouchEventsGoTheWayOfTheContact)
{
    for (const Way &way : BOTH_WAYS) {
        EXPECT_EQ(touch(DOWN, way.first), way.want);
        for (const uint32_t code : {0xC2u, 0xC3u, 0xC4u, 0xC5u, 0xC6u})
            EXPECT_EQ(touch(code, way.second), way.want);
        EXPECT_EQ(touch(UP, way.first), way.want);
        EXPECT_EQ(tapped(), way.want ? +QUICK_AT_ROW : +NO_AREA);
        EXPECT_EQ(touch(DOWN, way.first), way.want);
        for (uint32_t code = 0xC9u; code <= 0xCFu; ++code) /* those for two fingers, up to the last one */
            EXPECT_EQ(touch(code), way.want) << std::hex << code;
        EXPECT_EQ(touch(UP, way.first), way.want);
        EXPECT_EQ(tapped(), +NO_AREA);
    }
}

TEST_F(QuickTouch, AScreenOfCanonsBetweenTwoTicks)
{
    live_picture = 0u;
    EXPECT_EQ(short_touch(OURS), all(0u, 2u));
    live_picture = 1u;
    EXPECT_EQ(short_touch(OURS), all(1u, 2u));
}

TEST_F(QuickTouch, ARecordThatIsUsedAgainIsCanons)
{
    constexpr uint32_t RAM_END = 0x40000000u;
    const std::pair<uint32_t, uint32_t> changes[] = {{OUTER, 1u}, {OUTER + 4u, 0u}, {OUTER + 4u, RAM_END}, {OUTER + 4u, RAM_END - 16u}, {OUTER + 4u, RECORD + 2u},
                                                     {RECORD, 5u}, {RECORD + 16u, 390u << 16 | 720u}, {RECORD + 16u, 480u << 16 | 140u}};
    for (const auto &change : changes) {
        start();
        for (int i = 0; i < 5; ++i) { /* wrong for ever */
            write(OUTER, RECORD, 0u, 1u, OURS.y << 16 | OURS.x);
            canon_memory()[change.first] = change.second;
            EXPECT_EQ(take(0u, DOWN, OUTER, TOUCH_BYTES), 0u) << std::hex << change.first << " " << change.second;
            touch(UP, OURS);
        }
        EXPECT_EQ(tapped(), +NO_AREA);
        write(OUTER, RECORD, 0u, 1u, OURS.y << 16 | OURS.x); /* and right again */
        EXPECT_EQ(take(0u, DOWN, OUTER, TOUCH_BYTES), 1u) << std::hex << change.first << " " << change.second;
    }
}

TEST_F(QuickTouch, TheRecordsCanLieAtBothEndsOfTheMemory)
{
    constexpr uint32_t FIRST = 0x1000u, RAM_END = 0x40000000u;
    for (const auto &[outer, record] : {std::pair<uint32_t, uint32_t>{FIRST, FIRST + 12u}, {RAM_END - 12u, RAM_END - 32u}, {OUTER, FIRST}, {OUTER, RAM_END - 20u}}) {
        start();
        write(outer, record, 0u, 1u, OURS.y << 16 | OURS.x);
        EXPECT_EQ(take(0u, DOWN, outer, TOUCH_BYTES), 1u) << std::hex << outer << " " << record;
    }
}

TEST_F(QuickTouch, AnEventThatLeadsNowhereIsCanonsAndNothingIsRead)
{
    write(OUTER, RECORD, 0u, 1u, OURS.y << 16 | OURS.x);
    const std::pair<uint32_t, uint32_t> slots[] = {{OUTER, 11u}, {OUTER, 13u}, {OUTER, 16u}, {0u, 12u}, {0xFFCu, 12u}, {OUTER + 1u, 12u}, {0xE0000000u, 12u}, {0x40000000u - 8u, 12u}};
    canon_memory().before_read = [](uint32_t address) { ADD_FAILURE() << std::hex << address << " is no record"; };
    for (const auto &slot : slots) {
        EXPECT_EQ(take(0u, DOWN, slot.first, slot.second), 0u);
        EXPECT_EQ(take(0u, UP, slot.first, slot.second), 0u);
    }
    canon_memory().before_read = nullptr;
    EXPECT_EQ(short_touch(OURS), all(1u, 2u));
}

/* ---- more fingers ---- */
TEST_F(QuickTouch, ASecondFingerEndsTheTapAndGoesTheWayOfTheFirst)
{
    for (const bool canon_says_two : {false, true}) {
        start();
        const auto second = [&] { return canon_says_two ? touch(TWO_DOWN) : touch(DOWN, CANONS, 2u); };
        const auto its_end = [&] { return canon_says_two ? touch(TWO_UP) : touch(UP, {300u, 210u}, 2u); };
        Answers got;
        got = {touch(DOWN, OURS)};
        got.push_back(second());
        got.push_back(touch(MOVED, {300u, 210u}, 2u));
        got.push_back(touch(TWO_UP));
        got.push_back(touch(UP, OURS));
        EXPECT_EQ(got, all(1u, 5u));
        EXPECT_EQ(tapped(), +NO_AREA);
        got = {touch(DOWN, CANONS)};
        got.push_back(second());
        got.push_back(touch(UP, OURS));
        got.push_back(its_end());
        EXPECT_EQ(got, all(0u, 4u));
    }
    EXPECT_EQ((Answers{touch(TWO_DOWN), touch(TWO_UP)}), all(0u, 2u)); /* that begins with two is Canon's */
    EXPECT_EQ(short_touch(OURS), all(1u, 2u));
    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
}

TEST_F(QuickTouch, WithTwoFingersNothingMovesAnyMore)
{
    for (const uint32_t second : {DOWN, TWO_DOWN, 0xC9u}) {
        start();
        touch(DOWN, OURS);
        const uint32_t point = quick_touch_state.point & ~QUICK_FINGER_DOWN;
        touch(second, CANONS, 2u);
        EXPECT_EQ(quick_touch_state.point, point);
        touch(MOVED, {10u, 10u});
        if (second != 0xC9u) { /* this one brings no new finger */
            EXPECT_EQ(quick_touch_state.point, point);
        }
    }
}

TEST_F(QuickTouch, AsLongAsAFingerIsDownTheOthersGoTheWayOfTheFirst)
{
    for (const Way &way : BOTH_WAYS)
        for (const uint32_t again : {1u, 3u}) { /* Canon can give the number of the finger that went to the next one */
            const Answers got = {touch(DOWN, way.first, 1u),   touch(DOWN, way.second, 2u),    touch(UP, way.first, 1u),     touch(MOVED, way.second, 2u),
                                 touch(DOWN, way.second, again), touch(MOVED, way.second, 2u), touch(UP, way.second, again), touch(UP, way.second, 2u)};
            EXPECT_EQ(got, all(way.want, 8u)) << way.want << " " << again;
            EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u)) << "all were up: a new contact";
        }
}

TEST_F(QuickTouch, WhenTwoFingersBecomeOneThatOneGoesOnTheSameWay)
{
    for (const Way &way : BOTH_WAYS) {
        const Answers got = {touch(DOWN, way.first), touch(TWO_DOWN), touch(TWO_UP), touch(DOWN, way.second, 2u), touch(TWO_UP), touch(UP, way.first)};
        EXPECT_EQ(got, all(way.want, 6u));
        EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u));
    }
}

TEST_F(QuickTouch, EachNumberOfAFingerHasItsPlaceAndSoHaveFourThatNobodyKnows)
{
    for (const auto &[number, bit] : {std::pair<uint32_t, uint32_t>{0u, 1u}, {1u, 2u}, {15u, 0x8000u}}) {
        touch(DOWN, OURS, number);
        EXPECT_EQ(quick_touch_state.down, bit);
        touch(UP, OURS, number);
        EXPECT_EQ(quick_touch_state.down, 0u);
    }
    touch(DOWN, OURS, 1u);
    for (const uint32_t unknown : {0x10000u, 0x30000u, 0x70000u, 0xF0000u, 0xF0000u}) {
        touch(DOWN, CANONS, 2u, false);
        EXPECT_EQ(quick_touch_state.down, unknown | 2u);
    }
}

TEST_F(QuickTouch, AFifthFingerThatCannotBeReadIsNotCounted)
{
    touch(DOWN, OURS);
    for (int i = 0; i < 6; ++i)
        EXPECT_EQ(touch(DOWN, CANONS, 2u, false), 1u);
    EXPECT_EQ(touch(UP, OURS), 1u);
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(touch(UP, CANONS, 2u, false), 1u);
    EXPECT_EQ(short_touch(CANONS), all(0u, 2u));
}

/* ---- a release that is lost ---- */
TEST_F(QuickTouch, AFingerWhoseReleaseNeverComesIsSoonForgotten)
{
    touch(DOWN, CANONS, 1u); /* Canon's, and nothing is heard of it any more */
    EXPECT_EQ(short_touch(OURS, 2u), all(0u, 2u));
    EXPECT_EQ(short_touch(OURS, 2u), all(0u, 2u));
    EXPECT_EQ(short_touch(OURS, 2u), all(1u, 2u));
}

TEST_F(QuickTouch, AReleaseThatIsLostCostsOneTouch)
{
    for (const Way &way : BOTH_WAYS) {
        EXPECT_EQ(touch(DOWN, way.first), way.want);
        EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u));
    }
    EXPECT_EQ(tapped(), +QUICK_AT_ROW) << "the last one was a tap";
}

TEST_F(QuickTouch, AReleaseWithoutABeginningDoesNothing)
{
    EXPECT_EQ((Answers{touch(UP, OURS), touch(MOVED, OURS), touch(TWO_UP), touch(UP, OURS, 1u, false)}), all(0u, 4u));
    EXPECT_EQ(short_touch(OURS), all(1u, 2u));
    EXPECT_EQ(tapped(), +QUICK_AT_ROW);
    EXPECT_EQ(touch(MOVED, CANONS), 1u) << "what comes after the end of a contact goes its way";
}

/* ---- fingers that cannot be read ---- */
TEST_F(QuickTouch, AFingerThatIsKnownOnlyWhenItMoves)
{
    for (const Way &way : BOTH_WAYS) {
        Answers got = {touch(DOWN, way.first), touch(DOWN, way.second, 2u, false), touch(UP, way.first), touch(MOVED, way.second, 2u)};
        for (int i = 0; i < 3; ++i) { /* it stays down, so the others go its way */
            got.push_back(touch(DOWN, way.second, 3u));
            got.push_back(touch(UP, way.second, 3u));
            got.push_back(touch(MOVED, way.second, 2u));
        }
        got.push_back(touch(UP, way.second, 2u));
        EXPECT_EQ(got, all(way.want, 14u));
        EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u)) << "all were up";
    }
    start(); /* and when nothing is heard of it any more it is forgotten */
    EXPECT_EQ((Answers{touch(DOWN, CANONS, 1u, false), touch(MOVED, CANONS, 2u)}), all(0u, 2u));
    EXPECT_EQ(short_touch(OURS, 3u), all(0u, 2u));
    EXPECT_EQ(short_touch(OURS, 3u), all(0u, 2u));
    EXPECT_EQ(short_touch(OURS, 3u), all(1u, 2u));
}

TEST_F(QuickTouch, TwoFingersThatCannotBeReadAreTwo)
{
    for (const Way &way : BOTH_WAYS) {
        const Answers got = {touch(DOWN, way.first),       touch(DOWN, way.second, 2u, false), touch(DOWN, way.second, 3u, false), touch(UP, way.first),
                             touch(MOVED, way.second, 2u), touch(DOWN, way.second, 4u),        touch(UP, way.second, 4u),          touch(UP, way.second, 2u),
                             touch(UP, way.second, 3u)};
        EXPECT_EQ(got, all(way.want, 9u));
        EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u));
    }
    start();
    EXPECT_EQ((Answers{touch(DOWN, OURS), touch(DOWN, CANONS, 2u, false), touch(DOWN, CANONS, 3u, false), touch(UP, CANONS, 2u), touch(DOWN, CANONS, 2u)}), all(1u, 5u));
}

TEST_F(QuickTouch, ASecondFingerThatCannotBeReadCountsAllTheSame)
{
    for (const Way &way : BOTH_WAYS) {
        const Answers got = {touch(DOWN, way.first),      touch(DOWN, way.second, 2u, false), touch(UP, way.first),
                             touch(DOWN, way.second, 3u), touch(UP, way.second, 3u),          touch(UP, way.second, 2u)};
        EXPECT_EQ(got, all(way.want, 6u));
        EXPECT_EQ(short_touch(way.second), all(other(way.want), 2u));
    }
}

} // namespace
