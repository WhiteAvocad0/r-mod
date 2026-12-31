/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A call must never meet a closed waveform unit (waveform_driver.c): that stops the camera. Canon closes the unit at any moment that the driver does not rule out.
 * Real: waveform_driver.c. Mock: a unit that Canon can close before and after each single step (support/canon_unit.h). Built with and without the pages.
 * Limits: every moment of every function, the wrong core for ever and only once, the highest number of an opening and the 0 after it, times of 0 and above. */
#include "support/canon_unit.h"

namespace {

constexpr uint32_t OPENING = 7u;

/* Everything in the driver that calls the unit or writes into Canon's parameters */
const std::vector<std::pair<const char *, uint32_t (*)()>> functions = {
    {"report", waveform_report},
    {"set up", waveform_set_up},
    {"write next", waveform_write_next},
    {"stop", [] { waveform_stop(); return 1u; }},
    {"leave", waveform_leave},
};

class UnitCloses : public ::testing::Test {
protected:
    void SetUp() override { begin(); }
    static void begin()
    {
        canon_unit().live_view();
        scopes_state = {};
        scopes_opening = {};
        scopes_opening.asked = scopes_opening.given = scopes_state.opening = OPENING;
        scopes_opening.parameters = CanonUnit::PARAMETERS;
    }
    /* Back on core 0 with the interrupts on, whatever has happened */
    static void expect_home()
    {
        EXPECT_EQ(canon_unit().core, 0u);
        EXPECT_FALSE(canon_unit().quiet);
    }
    static uint32_t moments(uint32_t (*function)())
    {
        begin();
        function();
        return canon_unit().moment;
    }
};

TEST_F(UnitCloses, AtNoMomentOfAnyFunctionACallMeetsAClosedUnit)
{
    for (const bool again : {false, true})
        for (const auto &[name, function] : functions) {
            const uint32_t all = moments(function);
            ASSERT_GT(all, 3u);
            for (uint32_t at = 0u; at <= all; ++at) {
                SCOPED_TRACE(std::string(name) + (again ? ", opened again" : "") + ", moment " + std::to_string(at));
                begin();
                canon_unit().open_again = again;
                canon_unit().close_at = at;
                function();
                EXPECT_EQ(canon_unit().faults, 0);
                expect_home();
            }
        }
}

/* Proof that the test above can fail: the question alone, right before the call */
TEST_F(UnitCloses, AQuestionOnTheOtherCoreWouldNotBeEnough)
{
    int faults = 0;
    for (uint32_t at = 0u; at < 8u; ++at) {
        begin();
        canon_unit().close_at = at;
        if (waveform_ours())
            scopes_api.area(scopes_state.plan.area);
        faults += canon_unit().faults;
    }
    EXPECT_GT(faults, 0);
}

TEST_F(UnitCloses, OneCallAtATimeWithoutInterruptsOnCoreOne)
{
    const std::vector<std::string> traces = {">(d)<", ">(a)(v)(m)(s)(l)<", ">(w)<", ">(x)<", ">()<"};
    for (size_t i = 0u; i < functions.size(); ++i) {
        begin();
        EXPECT_EQ(functions[i].second(), 1u);
        EXPECT_EQ(canon_unit().trace, traces[i]);
        expect_home();
    }
}

TEST_F(UnitCloses, AClosedUnitGetsNothing)
{
    for (const auto &[name, function] : functions) {
        begin();
        canon_unit().close();
        function();
        EXPECT_EQ(canon_unit().trace, ">()<") << name;
        expect_home();
    }
}

TEST_F(UnitCloses, AfterACloseBetweenTwoSettingsTheRestIsLeftOut)
{
    const std::string calls = "avmsl";
    const uint32_t all = moments(waveform_set_up);
    std::string seen;
    for (uint32_t at = 0u; at <= all; ++at) {
        begin();
        canon_unit().close_at = at;
        const uint32_t told = waveform_set_up();
        std::string done;
        for (const char c : canon_unit().trace)
            if (calls.find(c) != std::string::npos)
                done += c;
        EXPECT_EQ(done, calls.substr(0u, done.size()));
        EXPECT_EQ(told, done.size() == calls.size());
        if (done.size() != seen.size() || seen.empty())
            seen = done;
    }
    EXPECT_EQ(seen, calls);
}

TEST_F(UnitCloses, TheSettingsOfOneOpeningNeverReachTheNext)
{
    canon_unit().open_again = true;
    canon_unit().close();
    for (const auto &[name, function] : functions) {
        canon_unit().trace.clear();
        function();
        EXPECT_EQ(canon_unit().trace, ">()<") << name;
    }
    EXPECT_EQ(canon_memory()[CanonUnit::ENABLED], 1u) << "Canon waits for the unit of the new opening";
    EXPECT_EQ(scopes_state.to_stop, 0u) << "the new opening has no address of ours";
    scopes_state.opening = scopes_opening.given; /* as scopes.c does at the next tick */
    EXPECT_EQ(waveform_set_up(), 1u);
}

/* ---- on the wrong core ---- */

TEST_F(UnitCloses, OnTheWrongCoreForEverNothingIsCalled)
{
    canon_unit().stuck_on = 0u;
    for (uint32_t tick = 1u; tick <= 1000u; ++tick) {
        EXPECT_EQ(waveform_report() | waveform_set_up() | waveform_write_next() | waveform_leave(), 0u);
        EXPECT_EQ(scopes_state.elsewhere, 4u * tick) << "one for each refused call";
    }
    EXPECT_EQ(canon_unit().trace.find_first_of("davmslwx"), std::string::npos);
    EXPECT_TRUE(canon_memory().written.empty());
    EXPECT_FALSE(canon_unit().quiet);
}

TEST_F(UnitCloses, OnTheRightCoreAgainEverythingWorks)
{
    canon_unit().stuck_on = 0u;
    for (int tick = 0; tick < 50; ++tick)
        EXPECT_EQ(waveform_set_up(), 0u);
    canon_unit().stuck_on = CanonUnit::NEVER;
    for (const auto &[name, function] : functions)
        EXPECT_EQ(function(), 1u) << name;
}

TEST_F(UnitCloses, AStopThatCouldNotBeSaidIsNoted)
{
    ASSERT_EQ(waveform_write_next(), 1u);
    canon_unit().stuck_on = 0u;
    waveform_stop();
    EXPECT_NE(canon_unit().map[2], 0u);
    EXPECT_EQ(scopes_state.to_stop, 1u) << "scopes.c says it again at each tick";
    canon_unit().stuck_on = CanonUnit::NEVER;
    waveform_stop();
    EXPECT_EQ(canon_unit().map, std::vector<uint32_t>(6u, 0u));
    EXPECT_EQ(scopes_state.to_stop, 0u);
    canon_unit().close();
    waveform_stop();
    EXPECT_EQ(scopes_state.to_stop, 0u) << "a closed unit has no address";
}

TEST_F(UnitCloses, TheWorkerThatDoesNotGetBackTriesAgainAtEachLook)
{
    waveform_live live{};
    canon_unit().stuck_on = canon_unit().core = 1u;
    EXPECT_EQ(waveform_set_up(), 1u);
    for (int tick = 0; tick < 100; ++tick)
        waveform_look(&live);
    EXPECT_EQ(canon_unit().core, 1u);
    canon_unit().stuck_on = CanonUnit::NEVER;
    waveform_look(&live);
    expect_home();
    canon_unit().trace.clear();
    waveform_look(&live);
    EXPECT_EQ(canon_unit().trace, "") << "once is enough";
}

/* ---- the other values that are asked ---- */

TEST_F(UnitCloses, WithoutTheRightToWriteNoAddressAndWithItAgainOne)
{
    for (const uint32_t wrong : {0u, 0x300u, 0xFFFF00FFu}) {
        canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = wrong;
        for (int tick = 0; tick < 100; ++tick)
            EXPECT_EQ(waveform_write_next(), 0u);
    }
    EXPECT_EQ(scopes_state.writing, 0u);
    canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = CanonUnit::RIGHT;
    canon_memory()[CANON_MEMORY_CONFIG] = 2u;
    EXPECT_EQ(waveform_write_next(), 0u);
    canon_memory()[CANON_MEMORY_CONFIG] = 1u;
    EXPECT_EQ(waveform_write_next(), 1u);
    expect_home();
}

#ifdef R5_VIDEO_MENU
TEST_F(UnitCloses, AMapThatIsOnOneOfTheScreensIsNotWritten)
{
    scopes_state.last[0] = 1u;
    scopes_state.last[1] = 2u;
    EXPECT_EQ(waveform_write_next(), 1u);
    EXPECT_EQ(scopes_state.writing, 3u);
}

TEST_F(UnitCloses, TheEdgesGoWithASpotOnly)
{
    for (const uint32_t spot : {SCOPES_SPOT_ON, 0u}) {
        scopes_state.plan.spot = spot;
        EXPECT_EQ(waveform_set_up(), 1u);
        EXPECT_EQ(canon_unit().spot, std::make_pair(spot, static_cast<const uint32_t *>(spot ? scopes_state.plan.edges : nullptr)));
    }
}
#endif

TEST_F(UnitCloses, StoppingNeedsNoRightToWrite)
{
    canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = 0u;
    waveform_stop();
    EXPECT_EQ(canon_unit().trace, ">(x)<");
}

TEST_F(UnitCloses, OpenAgainAfterLongIsUsedAgain)
{
    canon_unit().close();
    for (int tick = 0; tick < 100; ++tick)
        EXPECT_EQ(waveform_set_up(), 0u);
    canon_unit().open();
    scopes_state.opening = scopes_opening.given;
    EXPECT_EQ(waveform_set_up(), 1u);
}

/* Canon's 1 of a new opening stays: without it the live view would not wait for the unit that Canon opens for it */
TEST_F(UnitCloses, TheZeroIsNeverWrittenOverTheOneOfANewOpening)
{
    const uint32_t all = moments(waveform_leave);
    for (uint32_t at = 0u; at <= all; ++at) {
        begin();
        canon_unit().open_again = true;
        canon_unit().close_at = at;
        waveform_leave();
        if (scopes_opening.given != OPENING) {
            EXPECT_EQ(canon_memory()[CanonUnit::ENABLED], 1u) << at;
        }
    }
}

/* ---- how long Canon's interrupts wait ---- */

TEST_F(UnitCloses, TheLongestTimeIsKept)
{
    uint32_t took = 0u, now = 100u; /* the timer counts down, and passes 0 */
    canon_memory().before_read = [&](uint32_t address) {
        if (address == CANON_MICROSECOND_TIMER) {
            canon_memory()[CANON_MICROSECOND_TIMER] = now;
            now -= took;
        }
    };
    for (const uint32_t time : {5u, 90u, 60u, 0u, 24u}) {
        took = time;
        ASSERT_EQ(waveform_write_next(), 1u);
    }
    EXPECT_EQ(scopes_state.longest, 90u);
}

TEST_F(UnitCloses, ParametersThatAreNotThoseOfThisOpeningAreNeverWritten)
{
    canon_memory()[CANON_LIVE_PARAMETERS] = CanonUnit::PARAMETERS + 0x100u;
    EXPECT_EQ(waveform_leave(), 0u);
    canon_memory()[CANON_LIVE_PARAMETERS] = CanonUnit::PARAMETERS;
    canon_memory()[CanonUnit::ENABLED] = 2u;
    EXPECT_EQ(waveform_leave(), 0u);
    EXPECT_TRUE(canon_memory().written.empty());
    canon_memory()[CanonUnit::ENABLED] = 1u;
    EXPECT_EQ(waveform_leave(), 1u);
    EXPECT_EQ(waveform_leave(), 1u);
    EXPECT_EQ(canon_memory().written.size(), 1u) << "only once";
}

TEST_F(UnitCloses, AnotherSizeIsAnotherPicture)
{
    canon_memory()[CANON_LIVE_PICTURE_SIZE + 8u] = scopes_state.width = 2048u;
    canon_memory()[CANON_LIVE_PICTURE_SIZE + 24u] = scopes_state.height = 1080u;
    EXPECT_EQ(waveform_same_picture(), 1u);
    canon_memory()[CANON_LIVE_PICTURE_SIZE + 12u] = 3u; /* in strips now: first, each between, last, number of the last */
    canon_memory()[CANON_LIVE_PICTURE_SIZE] = canon_memory()[CANON_LIVE_PICTURE_SIZE + 4u] = 1024u;
    EXPECT_EQ(waveform_same_picture(), 0u);
}

TEST_F(UnitCloses, TheEndOfEachMapIsCounted)
{
    ASSERT_EQ(waveform_report(), 1u);
    canon_unit().done(0u);
    canon_unit().done(0u);
    EXPECT_EQ(scopes_state.done, 2u);
}

} // namespace
