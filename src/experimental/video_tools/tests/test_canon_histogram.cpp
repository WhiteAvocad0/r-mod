/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's own histogram goes while a diagram of R Mod's is there, and comes back after it (canon_histogram.c, with the real requests of live_dialog.c).
 * Real: both C files. Mocks: Canon's dialog, its live view and its timers, with a small model behind them; the settings of the user and the table of dialogs.
 * Limits: 10 ticks until it comes back and 150 that it waits for a diagram, the addresses of Canon's dialog and window, 8 or 9 and 30 or 31 free timers. */
#include "support/canon_histogram_canon.h"
#include "support/chosen_settings.h"
#include "support/scopes_canon.h"
#include "support/live_dialog_canon.h"

extern "C" {
#include "canon_histogram.h"
#include "scopes.h"
}
struct scopes_state scopes_state;

using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t DIALOG = 0x50000u, OTHER = 0x58000u, WINDOW = CanonsDialog::WINDOW, TAG = CanonsDialog::TAG, FIVE_SECONDS = 250u, LONG = 2000u;
constexpr uint32_t HIDE = VIDEO_HISTOGRAM_HIDE, SHOW = 1u;

class CanonHistogram : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_histogram_state = {};
        chosen = ChosenSettings();
        diagram(0u, 0u);
        CanonMemory &m = canon_memory();
        m[CANON_GUI_TIMERS] = WindowSystem::QUEUE;
        m[CANON_DIALOG_TAG] = TAG;
        m[CANON_LIVE_DIALOGS_SHOWN] = 1u;
        put_dialog(DIALOG);
        m[WINDOW + 4u] = 1u;
        ON_CALL(unit, active).WillByDefault(Return(1u));
    }
    void TearDown() override { EXPECT_TRUE(canon_memory().written.empty()); } /* nothing in Canon's memory is written */

    static void put_dialog(uint32_t at)
    {
        canon_memory()[CANON_HISTOGRAM_DIALOG] = at;
        canon_memory()[at] = TAG;
        canon_memory()[at + 4u] = WINDOW;
    }
    static void diagram(uint32_t shown, uint32_t expected)
    {
        scopes_state.shown = shown;
        scopes_state.expected = expected;
    }
    static bool there() { return canon_memory()[CANON_HISTOGRAM_DIALOG] && canon_memory()[WINDOW + 4u]; }
    /* Canon's menu hides all of the live view, and Canon shows it again after it */
    static void menu(bool on)
    {
        canon_memory()[CANON_LIVE_DIALOGS_SHOWN] = !on;
        canon_memory()[WINDOW + 4u] = !on;
    }
    bool run_timer(bool cancel = false)
    {
        histogram.on_canons_task = true;
        const bool ran = canon.run_timer(cancel);
        histogram.on_canons_task = false;
        return ran;
    }
    /* Canon calls a timer one tick after it was asked for, when it does so at all */
    void tick(uint32_t n = 1u)
    {
        while (n--) {
            if (canon_calls)
                run_timer();
            canon_histogram_step();
        }
    }
    void expect_calls(std::vector<uint32_t> calls)
    {
        ::testing::Mock::VerifyAndClearExpectations(&histogram);
        InSequence order;
        for (uint32_t on : calls)
            EXPECT_CALL(histogram, show(on));
        EXPECT_CALL(histogram, show).Times(0);
    }
    NiceMock<WaveformUnit> unit;
    NiceMock<WindowSystem> canon;
    NiceMock<CanonsDialog> histogram;
    bool canon_calls = true;
};

TEST_F(CanonHistogram, ItGoesWithTheDiagramAndComesBack)
{
    expect_calls({0u, 1u, 0u, 1u, 0u, 1u});
    tick(100u);
    EXPECT_TRUE(there());
    for (int i = 0; i < 3; ++i) {
        diagram(1u, 1u);
        tick(3u);
        EXPECT_FALSE(there());
        tick(500u);
        EXPECT_FALSE(there());
        diagram(0u, 0u);
        tick(CANON_HISTOGRAM_BACK - 1u);
        EXPECT_FALSE(there());
        tick(3u);
        EXPECT_TRUE(there());
        tick(FIVE_SECONDS);
    }
}

TEST_F(CanonHistogram, ItIsAwayBeforeTheDiagramIsThere)
{
    expect_calls({0u});
    diagram(0u, 1u);
    tick(3u);
    EXPECT_FALSE(there());
    tick(35u);
    diagram(1u, 1u);
    tick(100u);
}

TEST_F(CanonHistogram, ADiagramThatBeginsAnewDoesNotLetItFlash)
{
    expect_calls({0u});
    diagram(1u, 1u);
    tick(20u);
    for (uint32_t pause = 1u; pause < CANON_HISTOGRAM_BACK; ++pause) {
        diagram(0u, 0u);
        tick(pause);
        diagram(1u, 1u);
        tick(20u);
    }
}

TEST_F(CanonHistogram, ItWaitsThreeSecondsForTheDiagramAndNoTickLess)
{
    expect_calls({0u});
    diagram(0u, 1u);
    tick(CANON_HISTOGRAM_WAIT - 1u);
    EXPECT_FALSE(there());
    diagram(1u, 1u); /* it comes at the last moment */
    tick(500u);
    EXPECT_FALSE(there());
}

/* The guess that one comes is wrong for ever: back after three seconds, and away again only when one was seen */
TEST_F(CanonHistogram, ADiagramThatNeverComesDoesNotKeepItAway)
{
    expect_calls({0u, 1u});
    diagram(0u, 1u);
    tick(CANON_HISTOGRAM_WAIT + 3u);
    EXPECT_TRUE(there());
    for (int i = 0; i < 20; ++i) {
        diagram(0u, 0u);
        tick(30u);
        diagram(0u, 1u);
        tick(100u);
    }
    EXPECT_TRUE(there());
    expect_calls({0u, 1u});
    diagram(1u, 1u);
    tick(20u);
    EXPECT_FALSE(there());
    diagram(0u, 1u); /* now the guess counts again */
    tick(100u);
    EXPECT_FALSE(there());
    tick(CANON_HISTOGRAM_WAIT);
    EXPECT_TRUE(there());
}

TEST_F(CanonHistogram, TheUserCanKeepBoth)
{
    diagram(1u, 1u);
    for (uint32_t value : {9u, SHOW, HIDE, SHOW, HIDE}) { /* 9: the settings are not known yet */
        chosen.value[VIDEO_SET_CANON_HISTOGRAM] = value;
        tick(30u);
        EXPECT_EQ(there(), value != HIDE) << value;
    }
}

TEST_F(CanonHistogram, InCanonsMenuNothingIsCalledWhateverTheDiagramDoes)
{
    for (uint32_t after : {0u, 1u}) {
        SetUp();
        expect_calls({0u});
        diagram(1u, 1u);
        tick(20u);
        menu(true);
        diagram(0u, 0u);
        expect_calls({});
        tick(1000u);
        menu(false); /* Canon shows it again itself */
        diagram(after, after);
        expect_calls(after ? std::vector<uint32_t>{0u} : std::vector<uint32_t>{});
        tick(30u);
        EXPECT_EQ(there(), !after);
        expect_calls(after ? std::vector<uint32_t>{1u} : std::vector<uint32_t>{});
        diagram(0u, 0u);
        tick(30u);
        EXPECT_TRUE(there());
    }
}

TEST_F(CanonHistogram, TheTimeUnderAMenuDoesNotCountAsWaiting)
{
    diagram(0u, 1u);
    tick(100u);
    menu(true);
    tick(1000u);
    menu(false);
    tick(20u);
    EXPECT_FALSE(there());
    tick(CANON_HISTOGRAM_WAIT);
    EXPECT_TRUE(there());
}

/* ---- Canon's dialog ---- */

TEST_F(CanonHistogram, WithoutCanonsDialogNothingIsCalled)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {{CANON_HISTOGRAM_DIALOG, 0u}, {CANON_HISTOGRAM_DIALOG, 3u}, {CANON_HISTOGRAM_DIALOG, 0xFFFFFFF0u},
                                                   {CANON_HISTOGRAM_DIALOG, 0xFFCu}, {DIALOG, 0u}, {DIALOG, ~0u}, {DIALOG + 4u, 0u}, {DIALOG + 4u, WINDOW + 1u}};
    for (const auto &[address, value] : wrong) {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " = " << value);
        SetUp();
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        diagram(1u, 1u);
        EXPECT_CALL(canon, timer).Times(0);
        expect_calls({});
        tick(LONG);
        ::testing::Mock::VerifyAndClearExpectations(&canon);
        canon_memory()[address] = good;
        expect_calls({0u});
        tick(20u);
        EXPECT_FALSE(there());
    }
}

TEST_F(CanonHistogram, ADialogIsUsedWhereverItLiesInTheMemory)
{
    for (const auto &[at, right] : {std::pair<uint32_t, bool>{0xFFCu, false}, {0x1000u, true}, {0x1002u, false}, {0x7FFFFFF8u, true}, {0x80000000u, false}}) {
        SCOPED_TRACE(::testing::Message() << std::hex << at);
        SetUp();
        put_dialog(at);
        diagram(1u, 1u);
        expect_calls(right ? std::vector<uint32_t>{0u} : std::vector<uint32_t>{});
        tick(100u);
    }
}

TEST_F(CanonHistogram, ANewLiveViewHasANewDialogThatIsSeen)
{
    expect_calls({0u});
    diagram(1u, 1u);
    tick(20u);
    canon_memory()[CANON_HISTOGRAM_DIALOG] = 0u;
    diagram(0u, 0u);
    tick(200u);
    put_dialog(DIALOG);
    canon_memory()[WINDOW + 4u] = 1u;
    tick(100u);
    EXPECT_TRUE(there());
    expect_calls({0u});
    diagram(1u, 1u);
    tick(5u);
    EXPECT_FALSE(there());
}

/* Only the dialog that was taken away because of a diagram is given back */
TEST_F(CanonHistogram, AnotherDialogThatCanonHasHiddenStaysHidden)
{
    diagram(1u, 1u);
    tick(20u);
    canon_memory()[DIALOG] = 0u;
    put_dialog(OTHER);
    expect_calls({});
    diagram(0u, 0u);
    tick(FIVE_SECONDS);
    EXPECT_FALSE(there());
    canon_memory()[WINDOW + 4u] = 1u; /* Canon shows it, and all is as before */
    expect_calls({0u, 1u});
    diagram(1u, 1u);
    tick(20u);
    diagram(0u, 0u);
    tick(30u);
    EXPECT_TRUE(there());
}

/* ---- Canon's timers ---- */

TEST_F(CanonHistogram, WhatChangesRightBeforeCanonsCallCounts)
{
    expect_calls({});
    canon_calls = false;
    diagram(1u, 0u);
    tick(5u);
    diagram(0u, 0u); /* the diagram is gone */
    ASSERT_TRUE(run_timer());
    diagram(1u, 0u);
    tick(10u);
    canon_memory()[CANON_HISTOGRAM_DIALOG] = 0u; /* Canon's dialog is gone */
    ASSERT_TRUE(run_timer());
}

TEST_F(CanonHistogram, WithoutATimerItWaitsAndIsRightLater)
{
    struct { std::function<void()> bad, good; uint32_t why; } const cases[] = {
        {[this] { ON_CALL(canon, timer).WillByDefault(Return(0u)); }, [this] { ON_CALL(canon, timer).WillByDefault(Return(0x100u)); }, LIVE_NO_TIMER},
        {[this] { ON_CALL(canon, timer).WillByDefault(Return(0x17u)); }, [this] { ON_CALL(canon, timer).WillByDefault(Return(0x100u)); }, LIVE_NO_TIMER},
        {[this] { canon.free_timers = 8u; }, [this] { canon.free_timers = 9u; }, LIVE_FEW_TIMERS},
        {[this] { canon.free_timers = 31u; }, [this] { canon.free_timers = 30u; }, LIVE_NO_TIMER},
    };
    for (const auto &c : cases) {
        SetUp();
        uint32_t why = 0u;
        ON_CALL(canon, log).WillByDefault([&why](uint32_t number, uint32_t, uint32_t, uint32_t reason, uint32_t) {
            EXPECT_EQ(number, CANON_HISTOGRAM_ROW);
            why = reason;
        });
        c.bad();
        diagram(1u, 1u);
        tick(LONG);
        EXPECT_TRUE(there());
        EXPECT_EQ(why, c.why);
        c.good();
        tick(FIVE_SECONDS + 5u);
        EXPECT_FALSE(there());
        c.bad(); /* and while it is away */
        diagram(0u, 0u);
        tick(LONG);
        EXPECT_FALSE(there());
        c.good();
        tick(FIVE_SECONDS + 5u);
        EXPECT_TRUE(there());
    }
}

TEST_F(CanonHistogram, ATimerThatComesTooLateDoesNothing)
{
    expect_calls({});
    canon_calls = false;
    diagram(1u, 1u);
    tick(FIVE_SECONDS + 5u);
    EXPECT_EQ(canon_histogram_state.request.refused, static_cast<uint32_t>(LIVE_LOST));
    ASSERT_TRUE(run_timer());
    expect_calls({0u});
    canon_calls = true;
    tick(FIVE_SECONDS + 10u);
    EXPECT_FALSE(there());
}

TEST_F(CanonHistogram, ATimerThatCanonTakesBackIsAskedForAgain)
{
    expect_calls({0u});
    canon_calls = false;
    diagram(1u, 1u);
    tick(3u);
    ASSERT_TRUE(run_timer(true));
    canon_calls = true;
    tick(20u);
    EXPECT_FALSE(there());
}

TEST_F(CanonHistogram, AfterFailedBootChecksNothingIsDone)
{
    EXPECT_CALL(unit, active).WillRepeatedly(Return(0u));
    EXPECT_CALL(canon, timer).Times(0);
    EXPECT_CALL(canon, log).Times(0);
    diagram(1u, 1u);
    tick(100u);
}

TEST_F(CanonHistogram, AHistogramThatIsRightCostsNothing)
{
    diagram(1u, 1u);
    tick(20u);
    EXPECT_CALL(canon, count).Times(0);
    EXPECT_CALL(canon, timer).Times(0);
    EXPECT_CALL(canon, log).Times(0);
    tick(5000u);
}

} // namespace

extern "C" {
uint32_t live_table_ready(void) { return 1u; }
uint32_t live_table_in_use(void) { return 1u; }
uint32_t live_table_number(uint32_t owner) { return owner; }
void live_table_put(uint32_t, const uint32_t *) {}
}
