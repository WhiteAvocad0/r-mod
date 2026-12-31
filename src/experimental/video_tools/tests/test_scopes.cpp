/* SPDX-License-Identifier: GPL-2.0-or-later */
/* From the open unit to the diagram on the screen, and back after a fault (scopes.c). The drivers are mocks, and behind them stands a small unit that
 * finishes maps as the hardware does: a picture that has begun goes on into the old map. So the tests see a map that is shown too early.
 * Built for an image without the menu, for one with it, and with the quick row.
 * Real: scopes.c alone. Limits: two pictures and not one, also when their count runs over; one second (50 ticks) without a picture, 10 ticks without the
 * first map and 5 without the next; pauses of 2, 5 and 10 seconds; the hundredth good map; one second until the menu says why there is no diagram. */
#include "support/scopes_canon.h"

#include <random>

extern "C" {
#include "waveform_driver.h"
#ifdef R5_VIDEO_MENU
#include "scopes_trace.h"
#endif
}
#ifdef R5_VIDEO_MENU
#include "support/chosen_settings.h"
#endif

struct scopes_opening scopes_opening;

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t SECOND = 50u, NO_MAP = SCOPES_MAPS;
constexpr uint32_t SEEN = SCOPES_MAY_OPEN | SCOPES_VISIBLE;

/* The map that was shown last */
uint32_t &last_map()
{
#ifdef R5_VIDEO_MENU
    return scopes_state.last[0];
#else
    return scopes_state.last;
#endif
}

/* The neighbours of scopes.c: the drivers, the look at the camera, and the calculations */
class Neighbours {
public:
    MOCK_METHOD(uint32_t, leave, ());
    MOCK_METHOD(uint32_t, report, ());
    MOCK_METHOD(uint32_t, set_up, ());
    MOCK_METHOD(uint32_t, write_next, ());
    MOCK_METHOD(void, stop, ());
    MOCK_METHOD(void, hide, ());
    MOCK_METHOD(uint32_t, show, (uint32_t map));
    MOCK_METHOD(uint32_t, plan, (uint32_t scope, uint32_t width, uint32_t height));
    MOCK_METHOD(void, look, (uint32_t scope, uint32_t finder));
    MOCK_METHOD(void, place, (uint32_t scope));
    MOCK_METHOD(void, trace, (uint32_t map, uint32_t before, uint32_t attack, uint32_t persistence, uint32_t line));
    MOCK_METHOD(void, lines, (uint32_t scope, uint32_t signal, uint32_t map));

    /* As a unit in good order */
    Neighbours()
    {
        now = this;
        ON_CALL(*this, leave).WillByDefault(Return(1u));
        ON_CALL(*this, report).WillByDefault(Return(1u));
        ON_CALL(*this, set_up).WillByDefault(Return(1u));
        ON_CALL(*this, plan).WillByDefault(Return(1u));
        ON_CALL(*this, write_next).WillByDefault([this] { return take_next(); });
        ON_CALL(*this, stop).WillByDefault([this] { address = NO_MAP; });
        ON_CALL(*this, hide).WillByDefault([] { scopes_state.shown = 0u; });
        ON_CALL(*this, lines).WillByDefault([this](uint32_t, uint32_t, uint32_t map) { expect_finished(map); });
        ON_CALL(*this, show).WillByDefault([this](uint32_t map) {
            expect_finished(map);
            scopes_state.shown = 1u;
            last_map() = map;
            scopes_state.trouble = 0u;
            return 0u;
        });
    }
    /* The next map that is not on the screen, as the driver chooses it */
    uint32_t take_next()
    {
        address = (scopes_state.writing + 1u) % SCOPES_MAPS;
        if (address == last_map())
            address = (address + 1u) % SCOPES_MAPS;
        scopes_state.writing = address;
        return 1u;
    }
    /* The picture at work ends: Canon's interrupt */
    void finish_picture()
    {
        if (address == NO_MAP && at_work == NO_MAP)
            return;
        scopes_state.done = scopes_state.done + 1u;
        at_work = address;
    }
    /* Nobody touches a map that the unit still writes */
    void expect_finished(uint32_t map) const
    {
        EXPECT_LT(map, SCOPES_MAPS);
        EXPECT_NE(map, address);
        EXPECT_NE(map, at_work);
    }
    /* The number of the map with this memory; NO_MAP: none */
    static uint32_t map_at(const volatile uint32_t *words)
    {
        uint32_t n = 0u;
        while (n < SCOPES_MAPS && waveform_maps[n] != words)
            ++n;
        return n;
    }

    waveform_live live{0u, 0u, 0u, 1u, 2048u, 1080u};
    uint32_t signal = SCOPES_SIGNAL_LOG;
    uint32_t view = SEEN, choice = VIDEO_CHOSEN | SCOPES_WAVEFORM;
    bool pictures_run = true, maps_run = true, joins_after_leaving = false;
    uint32_t address = NO_MAP, at_work = NO_MAP; /* where the next picture goes, and where the one that has begun goes */
    static inline Neighbours *now = nullptr;
};

class Scopes : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_state = {};
        scopes_opening = {};
#ifdef R5_VIDEO_MENU
        chosen = ChosenSettings();
        video_settings_state = {};
#endif
        ON_CALL(unit, active).WillByDefault(Return(1u));
    }
    /* Canon opens the unit with a new live view */
    void open()
    {
        scopes_opening.asked = scopes_opening.asked + 1u;
        scopes_opening.given = scopes_opening.asked;
        scopes_opening.answered = scopes_opening.asked;
        camera.live.open = 1u;
    }
    void close()
    {
        camera.live.open = 0u;
        camera.address = camera.at_work = NO_MAP;
    }
    /* A tick of 20 ms; every other one a picture ends */
    void tick(uint32_t n = 1u)
    {
        while (n--) {
            if (++ticks % 2u && camera.maps_run)
                camera.finish_picture();
            scopes_step();
            if (scopes_state.state == SCOPES_LOST) {
                EXPECT_EQ(scopes_state.shown, 0u);
            }
        }
    }
    /* How many ticks until this is so, at most a thousand */
    uint32_t ticks_until(const std::function<bool()> &so)
    {
        uint32_t n = 0u;
        for (; n < 1000u && !so(); ++n)
            tick();
        EXPECT_TRUE(so()) << "state " << scopes_state.state << " why " << scopes_state.why;
        return n;
    }
    uint32_t ticks_until(uint32_t state)
    {
        return ticks_until([state] { return scopes_state.state == state; });
    }
    uint32_t ticks_until_shown()
    {
        return ticks_until([] { return scopes_state.shown == 1u; });
    }
    NiceMock<WaveformUnit> unit;
    NiceMock<Neighbours> camera;
    uint32_t ticks = 0u;
};

/* ---- the way to the diagram ---- */

TEST_F(Scopes, EachStepComesOnceAndInItsOrder)
{
    {
        InSequence order;
        EXPECT_CALL(camera, leave);
        EXPECT_CALL(camera, report);
        EXPECT_CALL(camera, plan(SCOPES_WAVEFORM, 2048u, 1080u));
#ifdef R5_VIDEO_MENU
        EXPECT_CALL(camera, look(SCOPES_WAVEFORM, 0u));
#endif
        EXPECT_CALL(camera, set_up);
        EXPECT_CALL(camera, write_next).Times(2);
        EXPECT_CALL(camera, lines(SCOPES_WAVEFORM, SCOPES_SIGNAL_LOG, 1u));
        EXPECT_CALL(camera, show(1u));
    }
    tick(5u);
    EXPECT_EQ(scopes_state.state, SCOPES_CLOSED);
    open();
    EXPECT_LE(ticks_until_shown(), 25u); /* half a second */
}

/* One picture may have begun before the step, so a second one has to pass too, however slowly they come */
TEST_F(Scopes, EachStepWaitsForTwoWholePictures)
{
    camera.pictures_run = false;
    const auto after_two_pictures = [this](uint32_t state) {
        for (int i = 0; i < 2; ++i) {
            tick(10u);
            EXPECT_EQ(scopes_state.state, state) << "after " << i << " pictures";
            scopes_state.pictures = scopes_state.pictures + 1u;
        }
        tick();
        EXPECT_NE(scopes_state.state, state);
    };
    open();
    tick();
    after_two_pictures(SCOPES_SETTLING);
    after_two_pictures(SCOPES_LEAVING);
    ticks_until(SCOPES_COUNTING);
    camera.choice = VIDEO_CHOSEN | SCOPES_PARADE;
    ticks_until(SCOPES_STOPPING);
    after_two_pictures(SCOPES_STOPPING);
}

/* Canon waits for the unit once more, or opens its input, after one of the two pictures: the waiting begins anew. Behind the leaving it is a fault */
TEST_F(Scopes, WhenCanonUsesTheUnitInBetweenTheTwoPicturesCountAnew)
{
    camera.pictures_run = false;
    const auto picture = [this] {
        scopes_state.pictures = scopes_state.pictures + 1u;
        tick();
    };
    for (uint32_t *word : {&camera.live.joined, &camera.live.input})
        for (uint32_t value : {1u, ~0u}) {
            open();
            tick(2u);
            picture();
            *word = value;
            tick();
            *word = 0u;
            picture();
            EXPECT_EQ(scopes_state.state, SCOPES_SETTLING);
            picture();
            ASSERT_EQ(scopes_state.state, SCOPES_LEAVING);
            picture();
            *word = value;
            EXPECT_CALL(camera, report).Times(0);
            tick();
            EXPECT_EQ(scopes_state.why, SCOPES_JOINED_AGAIN);
            ::testing::Mock::VerifyAndClearExpectations(&camera);
            *word = 0u;
            close();
            tick();
        }
}

TEST_F(Scopes, TheLinesAreThoseOfTheSignalNow)
{
    open();
    ticks_until_shown();
    for (uint32_t signal : {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ}) {
        camera.signal = signal;
        EXPECT_CALL(camera, lines(SCOPES_WAVEFORM, signal, _)).Times(::testing::AtLeast(1));
        tick(8u);
        ::testing::Mock::VerifyAndClearExpectations(&camera);
    }
}

TEST_F(Scopes, OneMapAfterTheOtherIsShown)
{
    open();
    ticks_until_shown();
    std::vector<uint32_t> maps;
    EXPECT_CALL(camera, show).WillRepeatedly([&](uint32_t map) {
        camera.expect_finished(map);
        last_map() = map;
        maps.push_back(map);
        return 0u;
    });
    tick(400u);
    EXPECT_GE(maps.size(), 90u);
    for (size_t i = 1u; i < maps.size(); ++i)
        EXPECT_NE(maps[i], maps[i - 1u]);
    for (uint32_t map = 0u; map < SCOPES_MAPS; ++map)
        EXPECT_THAT(maps, ::testing::Contains(map));
}

/* Whenever the interrupt comes, also right before or after the next address, no map is shown that the unit still writes */
TEST_F(Scopes, AMapIsNeverShownTooEarlyWhateverTheTiming)
{
    std::mt19937 random(1u);
    camera.maps_run = false;
    ON_CALL(camera, write_next).WillByDefault([&] {
        if (random() % 3u == 0u)
            camera.finish_picture();
        camera.take_next();
        if (random() % 3u == 0u)
            camera.finish_picture();
        return 1u;
    });
    EXPECT_CALL(camera, show).Times(::testing::AtLeast(500));
    open();
    for (int i = 0; i < 5000; ++i) {
        if (i % 3 == 0 || random() % 2u)
            camera.finish_picture();
        tick();
    }
}

TEST_F(Scopes, TheCountOfTheMapsMayRunOver)
{
    scopes_state.done = UINT32_MAX - 3u;
    open();
    ticks_until_shown();
    tick(100u);
    EXPECT_LT(scopes_state.done, 100u);
    EXPECT_EQ(scopes_state.state, SCOPES_COUNTING);
}

TEST_F(Scopes, TheCountOfThePicturesMayRunOver)
{
    for (uint32_t before = 0u; before < 16u; ++before) { /* in each step on the way to the diagram */
        SCOPED_TRACE(before);
        SetUp();
        scopes_state.pictures = UINT32_MAX - before;
        open();
        EXPECT_LE(ticks_until_shown(), 25u);
        EXPECT_EQ(scopes_state.tries, 0u);
        close();
        tick();
    }
}

TEST_F(Scopes, NothingHappensAfterFailedBootChecks)
{
    EXPECT_CALL(unit, active).WillRepeatedly(Return(0u));
    EXPECT_CALL(camera, leave).Times(0);
    open();
    tick(100u);
    EXPECT_EQ(scopes_opening.wanted, 0u);
}

TEST_F(Scopes, TheHookLearnsWhetherTheUnitMayOpen)
{
    tick();
    EXPECT_EQ(scopes_opening.wanted, 1u);
    camera.view = 0u;
    tick();
    EXPECT_EQ(scopes_opening.wanted, 0u);
}

/* ---- faults: none of them is the end ---- */

struct Fault {
    const char *name;
    uint32_t why;
    std::function<void(Neighbours &camera)> breaks, repaired;
    bool running; /* it comes while the diagram is there */
};
void PrintTo(const Fault &fault, std::ostream *out) { *out << fault.name; }

class ScopesFaults : public Scopes, public ::testing::WithParamInterface<Fault> {};

TEST_P(ScopesFaults, ItGoesOnTryingAndTheDiagramComesBack)
{
    const Fault &fault = GetParam();
    open();
    if (fault.running)
        ticks_until_shown();
    fault.breaks(camera);
    std::vector<uint32_t> pauses;
    for (int i = 0; i < 5; ++i) {
        EXPECT_LE(ticks_until(SCOPES_LOST), 120u);
        EXPECT_EQ(scopes_state.why, fault.why);
        EXPECT_EQ(scopes_state.trouble, static_cast<uint32_t>(SCOPES_FAULTY));
        EXPECT_EQ(camera.address, NO_MAP); /* the unit is off while the worker waits */
        pauses.push_back(ticks_until(SCOPES_SETTLING));
        EXPECT_EQ(scopes_state.why, static_cast<uint32_t>(SCOPES_FINE));
    }
    EXPECT_EQ(pauses, (std::vector<uint32_t>{2u * SECOND, 5u * SECOND, 10u * SECOND, 10u * SECOND, 10u * SECOND}));
    ::testing::Mock::VerifyAndClearExpectations(&camera);
    fault.repaired(camera);
    ticks_until_shown();
    EXPECT_EQ(scopes_state.trouble, 0u);
    tick(6u * SECOND); /* after four good seconds the next fault is the first one again */
    EXPECT_EQ(scopes_state.tries, 0u);
    EXPECT_EQ(scopes_state.state, SCOPES_COUNTING);
}

TEST_F(Scopes, OnlyTheHundredthGoodMapMakesTheNextFaultAFirstOne)
{
    camera.maps_run = false;
    open();
    ticks_until(SCOPES_LOST);
    camera.maps_run = true;
    ticks_until([] { return scopes_state.maps == 99u; });
    EXPECT_EQ(scopes_state.tries, 1u);
    ticks_until([] { return scopes_state.maps == 100u; });
    EXPECT_EQ(scopes_state.tries, 0u);
}

const auto nothing = [](Neighbours &) {};
const Fault faults[] = {
    {"CanonGoesOnWaitingForTheUnit", SCOPES_NO_SETTING, [](Neighbours &c) { c.live.joined = 1u; }, [](Neighbours &c) { c.live.joined = 0u; }, false},
    {"TheInputStaysOpen", SCOPES_NO_SETTING, [](Neighbours &c) { c.live.input = 1u; }, [](Neighbours &c) { c.live.input = 0u; }, false},
    {"OtherParameters", SCOPES_OTHER_PARAMETERS, [](Neighbours &c) { EXPECT_CALL(c, leave).WillRepeatedly(Return(0u)); }, nothing, false},
    {"CanonJoinsTheUnitAgain", SCOPES_JOINED_AGAIN, [](Neighbours &c) { c.joins_after_leaving = true; }, [](Neighbours &c) { c.joins_after_leaving = false; }, false},
    {"NoRightToWrite", SCOPES_NO_RIGHT, [](Neighbours &c) { c.live.right = 0u; }, [](Neighbours &c) { c.live.right = 1u; }, false},
    {"TheRightGoesAway", SCOPES_NO_RIGHT, [](Neighbours &c) { c.live.right = 0u; }, [](Neighbours &c) { c.live.right = 1u; }, true},
    {"NoAddressIsTaken", SCOPES_NO_RIGHT, [](Neighbours &c) { EXPECT_CALL(c, write_next).WillRepeatedly(Return(0u)); }, nothing, false},
    {"NoNextAddressIsTaken", SCOPES_NO_RIGHT, [](Neighbours &c) { EXPECT_CALL(c, write_next).WillRepeatedly(Return(0u)); }, nothing, true},
    {"ASizeThatTheUnitCannotTake", SCOPES_SIZE, [](Neighbours &c) { EXPECT_CALL(c, plan).WillRepeatedly(Return(0u)); }, nothing, false},
    {"NoMapIsFinished", SCOPES_NO_MAP, [](Neighbours &c) { c.maps_run = false; }, [](Neighbours &c) { c.maps_run = true; }, false},
    {"NoFurtherMapIsFinished", SCOPES_NO_MAP, [](Neighbours &c) { c.maps_run = false; }, [](Neighbours &c) { c.maps_run = true; }, true},
    {"TheLayerRefusesTheMap", SCOPES_NO_LAYER, [](Neighbours &c) { EXPECT_CALL(c, show).WillRepeatedly(Return(1u)); }, nothing, false},
};
INSTANTIATE_TEST_SUITE_P(Each, ScopesFaults, ::testing::ValuesIn(faults), [](const auto &info) { return std::string(info.param.name); });

TEST_F(Scopes, PicturesThatStopAreAFaultInEachStateThatWaitsForThem)
{
    const std::pair<uint32_t, uint32_t> waiting[] = {
        {SCOPES_SETTLING, SCOPES_NO_SETTING}, {SCOPES_LEAVING, SCOPES_NO_PICTURES}, {SCOPES_STOPPING, SCOPES_NO_PICTURES}};
    for (const auto &[state, why] : waiting) {
        close();
        tick();
        open();
        if (state == SCOPES_STOPPING) {
            ticks_until_shown();
            camera.choice = VIDEO_CHOSEN | SCOPES_PARADE;
        }
        ticks_until(state);
        camera.pictures_run = false;
        EXPECT_EQ(ticks_until(SCOPES_LOST), SECOND + 1u); /* a whole second is still good */
        EXPECT_EQ(scopes_state.why, why);
        camera.pictures_run = true;
        ticks_until_shown();
    }
}

TEST_F(Scopes, TheFirstMapGetsMoreTimeThanTheNextOnes)
{
    camera.maps_run = false;
    open();
    ticks_until(SCOPES_COUNTING);
    EXPECT_EQ(ticks_until(SCOPES_LOST), 10u); /* it also waits for the next picture to begin */
    camera.maps_run = true;
    ticks_until_shown();
    camera.maps_run = false;
    const uint32_t next = ticks_until(SCOPES_LOST);
    EXPECT_GE(next, 4u); /* the slowest movie has a picture every 42 ms */
    EXPECT_LE(next, 6u);
}

/* What fails because Canon has just closed the unit is no fault */
TEST_F(Scopes, AUnitThatCanonHasClosedIsNoFault)
{
    EXPECT_CALL(camera, leave).WillOnce([this] {
        close();
        return 0u;
    });
    open();
    ticks_until(SCOPES_SETTLING);
    tick(10u);
    EXPECT_EQ(scopes_state.state, SCOPES_CLOSED);
    EXPECT_EQ(scopes_state.why, 0u);
    EXPECT_EQ(scopes_state.tries, 0u);
    EXPECT_EQ(scopes_state.trouble, 0u);
}

TEST_F(Scopes, ARefusedReceiverOrSettingIsTriedAgainAtTheNextTick)
{
    EXPECT_CALL(camera, report).WillOnce(Return(0u)).WillOnce(Return(0u)).WillRepeatedly(Return(1u));
    EXPECT_CALL(camera, set_up).WillOnce(Return(0u)).WillOnce(Return(0u)).WillRepeatedly(Return(1u));
    open();
    EXPECT_LE(ticks_until_shown(), 30u);
    EXPECT_EQ(scopes_state.tries, 0u);
}

/* ---- other choices, other pictures ---- */

TEST_F(Scopes, AnotherDiagramOrSizeBeginsAnewAfterTwoPictures)
{
    const std::function<void()> changes[] = {
        [this] { camera.choice = VIDEO_CHOSEN | SCOPES_VECTORSCOPE; },
        [this] { camera.live.width = 4096u; },
        [this] { camera.live.height = 2160u; },
    };
    open();
    ticks_until_shown();
    for (const auto &change : changes) {
        change();
        const uint32_t pictures = scopes_state.pictures;
        {
            InSequence order;
            EXPECT_CALL(camera, stop);
            EXPECT_CALL(camera, hide);
            EXPECT_CALL(camera, plan(camera.choice & VIDEO_SCOPE, camera.live.width, camera.live.height)).WillOnce([pictures] {
                EXPECT_GE(scopes_state.pictures - pictures, 2u); /* the picture at work has ended */
                return 1u;
            });
            EXPECT_CALL(camera, show);
        }
        tick();
        EXPECT_EQ(scopes_state.shown, 0u);
        ticks_until_shown();
        ::testing::Mock::VerifyAndClearExpectations(&camera);
    }
}

TEST_F(Scopes, WithoutThePlainPictureTheDiagramIsAwayAndTheUnitRests)
{
    open();
    ticks_until_shown();
    camera.view = SCOPES_MAY_OPEN;
    tick();
    EXPECT_EQ(scopes_state.shown, 0u);
    EXPECT_LE(ticks_until(SCOPES_READY), 5u);
    EXPECT_CALL(camera, plan).Times(0);
    EXPECT_CALL(camera, leave).Times(0);
    tick(2000u);
    ::testing::Mock::VerifyAndClearExpectations(&camera);
    const uint32_t on_screen = last_map();
    camera.view = SEEN;
    EXPECT_CALL(camera, write_next).WillOnce([&] { /* the map that can still be on the screen is not written */
        EXPECT_EQ(scopes_state.writing, on_screen);
        return camera.take_next();
    }).WillRepeatedly([this] { return camera.take_next(); });
    EXPECT_LE(ticks_until_shown(), 15u);
}

TEST_F(Scopes, BehindAMenuNothingIsTakenOver)
{
    camera.view = SCOPES_MAY_OPEN;
    open();
    EXPECT_CALL(camera, leave).Times(0);
    tick(500u);
    ::testing::Mock::VerifyAndClearExpectations(&camera);
    EXPECT_EQ(scopes_state.why, 0u);
    camera.view = SEEN;
    EXPECT_LE(ticks_until_shown(), 30u);
}

TEST_F(Scopes, SwitchedOffTheUnitIsReadyAndSwitchedOnItCounts)
{
    camera.choice = VIDEO_CHOSEN;
    open();
    EXPECT_CALL(camera, plan).Times(0);
    tick(500u);
    EXPECT_EQ(scopes_state.state, SCOPES_READY);
    ::testing::Mock::VerifyAndClearExpectations(&camera);
    for (uint32_t *word : {&camera.live.joined, &camera.live.input}) { /* Canon uses the unit again: wait until it is free */
        *word = 1u;
        camera.choice = VIDEO_CHOSEN | SCOPES_WAVEFORM;
        tick();
        EXPECT_EQ(scopes_state.state, SCOPES_SETTLING);
        *word = 0u;
        EXPECT_LE(ticks_until_shown(), 30u);
        camera.choice = VIDEO_CHOSEN;
        ticks_until(SCOPES_READY);
    }
}

TEST_F(Scopes, AClosedUnitOrANewOpeningEndsAllThatWas)
{
    for (bool opened_again : {false, true}) {
        open();
        ticks_until_shown();
        close();
        if (opened_again) /* both between two ticks */
            open();
        EXPECT_CALL(camera, hide);
        EXPECT_CALL(camera, stop).Times(0); /* a call for a closed unit stops the camera */
        tick();
        EXPECT_EQ(scopes_state.state, SCOPES_CLOSED);
        ::testing::Mock::VerifyAndClearExpectations(&camera);
    }
    EXPECT_LE(ticks_until_shown(), 30u);
}

/* ---- the unit that Canon does not open ---- */

TEST_F(Scopes, AfterASecondWithoutTheUnitTheMenuSaysWhy)
{
    const std::pair<uint32_t, uint32_t> whys[] = {{0u, SCOPES_FAULTY}, {1u, SCOPES_FAULTY}, {2u, SCOPES_WIDE}, {3u, SCOPES_WIDE},
                                                  {4u, SCOPES_FAULTY}, {5u, SCOPES_FAULTY}, {~0u, SCOPES_FAULTY}};
    for (const auto &[path, why] : whys) {
        canon_memory()[CANON_LIVE_PATH] = path;
        tick(SECOND - 1u);
        EXPECT_EQ(scopes_state.trouble, 0u);
#ifdef R5_VIDEO_MENU
        EXPECT_EQ(scopes_state.expected, 1u);
#endif
        tick();
        EXPECT_EQ(scopes_state.trouble, why) << path;
#ifdef R5_VIDEO_MENU
        EXPECT_EQ(scopes_state.expected, 0u); /* so Canon's histogram may come back */
#endif
        tick(1000u);
        EXPECT_EQ(scopes_state.trouble, why);
        open();
        ticks_until_shown();
        EXPECT_EQ(scopes_state.trouble, 0u);
        close();
    }
}

TEST_F(Scopes, NobodyWaitsForADiagramThatIsOffOrBehindAMenu)
{
    for (int i = 0; i < 10; ++i) { /* each new look at the picture has a second of its own */
        camera.view = SEEN;
        tick(SECOND - 1u);
        camera.view = SCOPES_MAY_OPEN;
        tick();
    }
    camera.view = SEEN;
    camera.choice = VIDEO_CHOSEN;
    tick(10u * SECOND);
    EXPECT_EQ(scopes_state.trouble, 0u);
}

/* ---- rows in Canon's log ---- */

class ScopesLog : public Scopes {
protected:
    void SetUp() override
    {
        Scopes::SetUp();
        ON_CALL(unit, log).WillByDefault([this](const Words &row) { rows.emplace_back(ticks, row); });
    }
    std::vector<std::pair<uint32_t, Words>> rows;
};

TEST_F(ScopesLog, ThereIsOneRowASecondAtMostAndTheLastOneIsTrue)
{
    tick(100u);
    EXPECT_TRUE(rows.empty()); /* nothing has changed */
    open();
    ticks_until_shown();
    tick(200u);
    ASSERT_GE(rows.size(), 2u);
    for (size_t i = 1u; i < rows.size(); ++i)
        EXPECT_GT(rows[i].first - rows[i - 1u].first, SECOND);
    EXPECT_EQ(rows.back().second, (Words{SCOPES_COUNTING, 0u, 0u, 0u, 1u, 1u, 0u, 0u}));
    const size_t before = rows.size();
    tick(1000u);
    EXPECT_EQ(rows.size(), before);
}

TEST_F(ScopesLog, AReasonIsWrittenAlsoWhenItIsOverByThen)
{
    const auto answer = [](uint32_t number, uint32_t refused, uint32_t value) { /* a live view without the unit, or 0: with nothing to say */
        scopes_opening.refused = refused;
        scopes_opening.value = value;
        scopes_opening.asked = scopes_opening.answered = number;
    };
    answer(1u, 5u, 77u);
    tick();
    answer(2u, 9u, 78u);
    tick();
    answer(3u, 0u, 0u);
    tick(3u * SECOND);
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0].second, (Words{0u, 0u, 5u, 77u, 1u, 0u, 0u, 0u}));
    EXPECT_EQ(rows[1].second, (Words{0u, 0u, 9u, 78u, 2u, 0u, 0u, 0u}));
    EXPECT_EQ(rows[2].second, (Words{0u, 0u, 0u, 0u, 3u, 0u, 0u, 0u}));
}

TEST_F(ScopesLog, TheRowSaysWhetherTheWorkerMissedTheCoreOfTheUnitAndTheLongestTimeWithoutInterrupts)
{
    scopes_state.elsewhere = 300u;
    scopes_state.longest = 17u;
    tick();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].second, (Words{0u, 0u, 0u, 0u, 0u, 0u, 1u, 17u}));
}

TEST_F(ScopesLog, WordsOfAHookAtWorkAreNotTaken)
{
    scopes_opening.asked = 1u; /* the hook has begun, */
    scopes_opening.refused = 5u;
    tick(200u);
    EXPECT_TRUE(rows.empty());
    scopes_opening.answered = 1u; /* and is ready */
    tick();
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].second, (Words{0u, 0u, 5u, 0u, 1u, 0u, 0u, 0u}));
}

TEST_F(ScopesLog, AValueThatChangesAllTheTimeFillsNoLog)
{
    scopes_opening.refused = 5u;
    for (uint32_t i = 0u; i < 20u * SECOND; ++i) {
        scopes_opening.value = i;
        tick();
    }
    EXPECT_GE(rows.size(), 18u);
    EXPECT_LE(rows.size(), 20u);
}

#ifdef R5_VIDEO_MENU
/* ---- as chosen in the menu ---- */

TEST_F(Scopes, EachNewChoiceAndTheOtherDisplayBeginAnew)
{
    open();
    ticks_until_shown();
    ++video_settings_state.changes;
    EXPECT_CALL(camera, look(SCOPES_WAVEFORM, 0u));
    tick();
    EXPECT_EQ(scopes_state.shown, 0u);
    ticks_until_shown();
    ::testing::Mock::VerifyAndClearExpectations(&camera);
    camera.view = SEEN | SCOPES_ON_FINDER;
    EXPECT_CALL(camera, look(SCOPES_WAVEFORM, 1u));
    tick();
    EXPECT_EQ(scopes_state.shown, 0u);
    ticks_until_shown();
}

TEST_F(Scopes, TheTraceFadesFromTheMapOnTheScreenAndNotFromAnotherDiagram)
{
    chosen.value[VIDEO_SET_TRACE_ATTACK] = 2u;
    chosen.value[VIDEO_SET_TRACE_PERSISTENCE] = 1u;
    open();
    for (int again = 0; again < 2; ++again) {
        {
            InSequence order;
            EXPECT_CALL(camera, trace(_, NO_MAP, 2u, 1u, SCOPES_CELL_SECOND)); /* nothing is there before the first one */
            EXPECT_CALL(camera, lines);
            EXPECT_CALL(camera, show);
        }
        ticks_until_shown();
        ::testing::Mock::VerifyAndClearExpectations(&camera);
        const uint32_t shown = last_map();
        EXPECT_CALL(camera, trace(::testing::Ne(shown), shown, 2u, 1u, SCOPES_CELL_SECOND));
        ticks_until([shown] { return last_map() != shown; });
        ::testing::Mock::VerifyAndClearExpectations(&camera);
        ++video_settings_state.changes;
        tick();
    }
}

TEST_F(Scopes, TheLinesOfEachDiagramCanBeSwitchedOff)
{
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE}) {
        const uint32_t own = scope == SCOPES_VECTORSCOPE ? VIDEO_SET_VECTOR_SCALE : VIDEO_SET_WAVEFORM_SCALE;
        const uint32_t other = scope == SCOPES_VECTORSCOPE ? VIDEO_SET_WAVEFORM_SCALE : VIDEO_SET_VECTOR_SCALE;
        for (uint32_t off = 0u; off < 2u; ++off) {
            camera.choice = VIDEO_CHOSEN | scope;
            chosen.value[own] = off;
            chosen.value[other] = 1u - off;
            open();
            tick();
            EXPECT_CALL(camera, lines(scope, _, _)).Times(off ? ::testing::Exactly(0) : ::testing::AtLeast(1));
            ticks_until_shown();
            ::testing::Mock::VerifyAndClearExpectations(&camera);
            close();
            tick();
        }
    }
}

TEST_F(Scopes, WithASpotTheTraceKnowsTheWeakLines)
{
    ON_CALL(camera, look).WillByDefault([] { scopes_state.plan.spot = SCOPES_SPOT_ON; });
    EXPECT_CALL(camera, trace(_, _, _, _, SCOPES_CELL_WEAK)).Times(::testing::AtLeast(2));
    open();
    ticks_until_shown();
    tick(10u);
}
#endif

#ifdef R5_QUICK_ROW
/* A finger can have moved the diagram since the last map */
TEST_F(Scopes, EachMapIsShownWhereTheDiagramIsNow)
{
    camera.choice = VIDEO_CHOSEN | SCOPES_VECTORSCOPE;
    open();
    ticks_until(SCOPES_COUNTING);
    for (int maps = 0; maps < 3; ++maps) {
        bool shown = false;
        InSequence order;
        EXPECT_CALL(camera, place(SCOPES_VECTORSCOPE));
        EXPECT_CALL(camera, show).WillOnce([&](uint32_t map) {
            shown = true;
            scopes_state.shown = 1u;
            last_map() = map;
            return 0u;
        });
        ticks_until([&] { return shown; });
        ::testing::Mock::VerifyAndClearExpectations(&camera);
    }
}
#endif

} // namespace

extern "C" {
void waveform_look(struct waveform_live *live)
{
    const Neighbours &camera = *Neighbours::now;
    if (camera.pictures_run)
        ++scopes_state.pictures;
    *live = camera.live;
    if (camera.joins_after_leaving)
        live->joined = scopes_state.state == SCOPES_LEAVING;
}
uint32_t waveform_last_opening(void) { return scopes_opening.given; }
uint32_t waveform_ours(void) { return Neighbours::now->live.open && scopes_opening.given == scopes_state.opening; }
uint32_t waveform_leave(void) { return Neighbours::now->leave(); }
uint32_t waveform_report(void) { return Neighbours::now->report(); }
uint32_t waveform_set_up(void) { return Neighbours::now->set_up(); }
uint32_t waveform_write_next(void) { return Neighbours::now->write_next(); }
void waveform_stop(void) { Neighbours::now->stop(); }
void waveform_layer_hide(void) { Neighbours::now->hide(); }
uint32_t waveform_layer_show(uint32_t map) { return Neighbours::now->show(map); }
uint32_t scopes_view(void) { return Neighbours::now->view; }
uint32_t scopes_signal(void) { return Neighbours::now->signal; }
uint32_t video_choice(void) { return Neighbours::now->choice; }
uint32_t scopes_plan_make(uint32_t scope, uint32_t width, uint32_t height, struct scopes_plan *plan)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    return Neighbours::now->plan(scope, width, height);
}
void scopes_lines_draw(const struct scopes_plan *plan, uint32_t scope, uint32_t signal, volatile uint32_t *map)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    Neighbours::now->lines(scope, signal, Neighbours::map_at(map));
}
#ifdef R5_VIDEO_MENU
/* The brightness scale and the lines of the zebra have tests of their own (test_lines_of_a_map.cpp); here nobody has chosen them */
uint32_t scopes_look_signal(uint32_t signal) { return signal; }
void scopes_zebra(uint32_t *) { ADD_FAILURE() << "the zebra is not chosen"; }
void scopes_lines_zebra(const struct scopes_plan *, uint32_t, const uint32_t *, uint32_t, volatile uint32_t *) { ADD_FAILURE() << "the zebra is not chosen"; }
void scopes_look(struct scopes_plan *plan, uint32_t scope, uint32_t finder)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    Neighbours::now->look(scope, finder);
}
void scopes_trace_run(volatile uint32_t *map, const volatile uint32_t *before, uint32_t attack, uint32_t persistence, uint32_t line)
{
    Neighbours::now->trace(Neighbours::map_at(map), Neighbours::map_at(before), attack, persistence, line);
}
#endif
#ifdef R5_QUICK_ROW
void scopes_look_place(struct scopes_plan *plan, uint32_t scope)
{
    EXPECT_EQ(plan, &scopes_state.plan);
    Neighbours::now->place(scope);
}
#endif
}
