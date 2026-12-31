/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A stop that did not reach the waveform unit, because the worker was not on the core of the unit (scopes.c with waveform_driver.c). Canon's side is
 * the unit of support/canon_unit.h, and everything else around the two files says yes.
 * Real: scopes.c, waveform_driver.c. Limits: one picture and two after the stop, a stop that reaches the unit at once, later or never, a new opening before
 * and in the middle of a tick. */
#define CANON_UNIT_WITH_SCOPES 1
#include "support/canon_unit.h"

namespace {

constexpr uint32_t OPENING = 7u;
uint32_t choice; /* the diagram that the user has chosen */

} // namespace

extern "C" {
uint32_t scopes_view(void) { return SCOPES_MAY_OPEN | SCOPES_VISIBLE; }
uint32_t scopes_signal(void) { return 0u; }
uint32_t video_choice(void) { return choice; }
uint32_t scopes_plan_make(uint32_t, uint32_t, uint32_t, struct scopes_plan *) { return 1u; }
void scopes_lines_draw(const struct scopes_plan *, uint32_t, uint32_t, volatile uint32_t *) {}
void waveform_layer_hide(void) {}
uint32_t waveform_layer_show(uint32_t) { return 0u; }
}

namespace {

class UnitStops : public ::testing::Test {
protected:
    /* A diagram is counted, and Canon's function for the core has no effect from now on. The user switches the diagram off. */
    void SetUp() override
    {
        canon_unit().live_view();
        scopes_state = {};
        scopes_opening = {};
        scopes_opening.asked = scopes_opening.given = scopes_state.opening = OPENING;
        scopes_opening.parameters = CanonUnit::PARAMETERS;
        choice = SCOPES_WAVEFORM;
        scopes_state.state = SCOPES_READY;
        tick();
        ASSERT_EQ(scopes_state.state, SCOPES_COUNTING);
        canon_unit().trace.clear();
        canon_unit().stuck_on = 0u;
        choice = 0u;
        tick();
        ASSERT_EQ(scopes_state.state, SCOPES_STOPPING);
        ASSERT_FALSE(told('x'));
    }
    /* With a new picture, or without one */
    static void tick(bool picture = true)
    {
        uint32_t &place = canon_memory()[CANON_LIVE_UNITS];
        place = picture ? (place + 1u) % 3u : place;
        scopes_step();
    }
    static bool told(char call) { return canon_unit().trace.find(call) != std::string::npos; }
};

/* Until the stop is said the unit writes on, so the pictures before it do not count */
TEST_F(UnitStops, TheTwoPicturesAreWaitedForAfterTheStop)
{
    choice = SCOPES_WAVEFORM;
    for (int i = 0; i < 400; ++i) { /* also over the faults and their pauses */
        tick();
        ASSERT_NE(scopes_state.state, SCOPES_READY);
        ASSERT_NE(scopes_state.state, SCOPES_COUNTING);
    }
    canon_unit().stuck_on = CanonUnit::NEVER;
    tick();
    ASSERT_TRUE(told('x'));
    for (int i = 0; i < 20; ++i)
        tick(false);
    EXPECT_FALSE(told('w')) << "no new picture yet";
    for (int i = 0; i < 700 && !told('w'); ++i)
        tick();
    EXPECT_TRUE(told('w')) << "the diagram comes back";
    EXPECT_EQ(canon_unit().faults, 0);
}

TEST_F(UnitStops, RightAfterwardsItTakesTwoPictures)
{
    for (int i = 0; i < 5; ++i)
        tick();
    canon_unit().stuck_on = CanonUnit::NEVER;
    tick();
    ASSERT_TRUE(told('x'));
    EXPECT_EQ(scopes_state.state, SCOPES_STOPPING);
    tick();
    EXPECT_EQ(scopes_state.state, SCOPES_STOPPING);
    tick();
    EXPECT_EQ(scopes_state.state, SCOPES_READY);
    EXPECT_EQ(canon_unit().trace.find('x'), canon_unit().trace.rfind('x')) << "once is enough";
}

/* A picture can begin at any moment of the tick that says the stop. The unit may still write into that one. */
TEST_F(UnitStops, APictureThatBeginsBeforeTheStopIsNoneOfTheTwo)
{
    for (const bool late : {false, true}) /* the first stop reaches the unit, or a later one */
        for (uint32_t at = 0u; at < 60u; ++at) {
            SCOPED_TRACE(std::to_string(at) + (late ? ", late" : ""));
            SetUp();
            if (!late) {
                scopes_state.state = SCOPES_READY;
                scopes_state.to_stop = 0u;
                canon_unit().stuck_on = CanonUnit::NEVER;
                choice = SCOPES_WAVEFORM;
                tick();
                ASSERT_EQ(scopes_state.state, SCOPES_COUNTING);
                choice = 0u;
            }
            canon_unit().stuck_on = CanonUnit::NEVER;
            canon_unit().trace.clear();
            uint32_t &place = canon_memory()[CANON_LIVE_UNITS];
            const uint32_t from = canon_unit().moment;
            bool begun = false, before = false;
            canon_unit().at_moment = [&] {
                if (!begun && canon_unit().moment - from >= at) {
                    begun = true;
                    before = !told('x');
                    place = (place + 1u) % 3u;
                }
            };
            tick(false);
            canon_unit().at_moment = nullptr;
            ASSERT_TRUE(told('x'));
            tick(false); /* the one from before the stop is seen now at the latest */
            tick();
            if (before) {
                EXPECT_EQ(scopes_state.state, SCOPES_STOPPING) << "only one new picture";
            }
            tick();
            EXPECT_EQ(scopes_state.state, SCOPES_READY);
        }
}

/* Canon waits for the unit of a new opening. A stop would hold up the live view. */
TEST_F(UnitStops, TheUnitOfANewOpeningIsNeverStoppedForTheOldOne)
{
    canon_unit().open_again = true;
    canon_unit().close();
    canon_unit().stuck_on = CanonUnit::NEVER;
    for (int i = 0; i < 50; ++i)
        tick();
    EXPECT_FALSE(told('x'));
    EXPECT_EQ(scopes_state.to_stop, 0u);
}

/* The same at any moment of the tick that would say it */
TEST_F(UnitStops, NorWhenItOpensDuringTheTick)
{
    for (uint32_t at = 0u; at < 60u; ++at) {
        SetUp();
        canon_unit().stuck_on = CanonUnit::NEVER;
        canon_unit().open_again = true;
        canon_unit().close_at = canon_unit().moment + at;
        tick();
        const bool before = told('x');
        const bool opened = scopes_opening.given != OPENING;
        canon_unit().trace.clear();
        for (int i = 0; i < 5; ++i)
            tick();
        EXPECT_FALSE(told('x')) << at;
        EXPECT_TRUE(before || opened) << at;
        EXPECT_EQ(canon_unit().faults, 0) << at;
    }
}

} // namespace
