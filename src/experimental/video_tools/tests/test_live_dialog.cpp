/* SPDX-License-Identifier: GPL-2.0-or-later */
/* When a dialog of R Mod is made and removed (live_dialog.c): the order of Canon's calls on its own task, each refusal with its pause, and a dialog that is
 * no longer ours, which must never be deleted, because Canon then stops the camera.
 * Real: live_dialog.c. Mocks: Canon's window system (support/live_dialog_canon.h), the part that wants the dialog, and the table of dialogs.
 * Limits: 8 or 9 free timers and 30 or 31, the pauses of 5, 25 and 250 ticks, a call that comes in the last tick before it is given up and one that comes
 * later, answers of Canon's that are 0 or odd. */
#include "support/live_dialog_canon.h"

using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t OWNER = LIVE_KEY_OF_FALSE_COLOR, NUMBER = 622u, TAG = 0x44494C47u, DIALOG = 0x50000u, OTHER = 0x51000u;
constexpr uint32_t PASS_ON = 1u, FEW_PAUSE = 25u, FIVE_SECONDS = 250u;
constexpr uint32_t EVENT_END = 0x804u, EVENT_DELETE = 0x805u;

/* What a part of R Mod says that wants a dialog, and the table of dialogs */
class Owner {
public:
    MOCK_METHOD(uint32_t, write, (std::vector<uint32_t> view));
    MOCK_METHOD(void, put, (uint32_t owner, const uint32_t *resource));
    Owner()
    {
        now = this;
        ON_CALL(*this, write).WillByDefault(Return(1u));
    }
    bool wanted = true, table_ready = true, table_in_use = true;
    std::vector<uint32_t> view = {0u, 7u, 8u, 9u};
    static inline Owner *now = nullptr;
};

live_dialog dialog;
uint32_t resource[4];
void apply(uint32_t time, uint32_t request);
void cancelled(uint32_t time, uint32_t request);
uint32_t on_event(uint32_t of, uint32_t context, uint32_t event, uint32_t value, uint32_t argument);
uint32_t wanted(uint32_t view[LIVE_VIEW_WORDS])
{
    std::copy(Owner::now->view.begin(), Owner::now->view.end(), view);
    return Owner::now->wanted;
}
uint32_t write_it(const uint32_t view[LIVE_VIEW_WORDS]) { return Owner::now->write(std::vector<uint32_t>(view, view + LIVE_VIEW_WORDS)); }
const live_dialog_owner owner = {OWNER, resource, wanted, write_it, apply, cancelled, on_event};
void apply(uint32_t, uint32_t request) { live_dialog_apply(&dialog, &owner, request); }
void cancelled(uint32_t, uint32_t request) { live_dialog_cancelled(&dialog, request); }
uint32_t on_event(uint32_t of, uint32_t, uint32_t event, uint32_t, uint32_t argument) { return live_dialog_event(&dialog, &owner, of, event, argument); }

class LiveDialog : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_memory()[CANON_GUI_TIMERS] = WindowSystem::QUEUE;
        canon_memory()[CANON_DIALOG_TAG] = TAG;
        dialog = {};
        ON_CALL(canon, create).WillByDefault([](uint32_t, uint32_t, live_dialog_handler event, uint32_t number, uint32_t) {
            put_dialog(DIALOG, number, event);
            return DIALOG;
        });
        ON_CALL(canon, destroy).WillByDefault([](uint32_t which) {
            EXPECT_EQ(canon_memory()[which], TAG) << "Canon stops the camera: no dialog is there";
            EXPECT_TRUE(is_ours(which)) << "a dialog of Canon's was deleted";
            canon_memory()[which] = 0u;
        });
    }
    static void put_dialog(uint32_t at, uint32_t number, live_dialog_handler event)
    {
        canon_memory()[at] = TAG;
        canon_memory()[at + LIVE_DIALOG_NUMBER] = number;
        canon_memory()[at + 0x54u] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(event));
    }
    static bool is_ours(uint32_t at) { return canon_memory()[at + 0x54u] == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(on_event)); }
    /* So many ticks of the worker; Canon calls a timer right after the tick, when it does so at all */
    void tick(uint32_t n = 1u)
    {
        while (n--) {
            const uint32_t pause = dialog.pause;
            live_dialog_step(&dialog, &owner);
            tried += dialog.pause > pause; /* each refusal sets a new one */
            if (canon_calls)
                canon.run_timer();
        }
    }
    void open()
    {
        tick(10u);
        ASSERT_EQ(dialog.dialog, DIALOG);
    }
    /* In how many ticks from now the next request comes */
    uint32_t ticks_to_request()
    {
        const uint32_t before = dialog.posted;
        uint32_t n = 0u;
        for (; n < 1000u && dialog.posted == before; ++n)
            tick();
        return n;
    }
    NiceMock<WindowSystem> canon;
    NiceMock<Owner> part;
    bool canon_calls = true;
    uint32_t tried = 0u;
};

/* ---- made and removed ---- */

TEST_F(LiveDialog, ADialogIsMadeInCanonsOrder)
{
    InSequence order;
    EXPECT_CALL(canon, timer(10u, 1u));
    EXPECT_CALL(part, write(std::vector<uint32_t>{0u, 7u, 8u, 9u}));
    EXPECT_CALL(part, put(OWNER, resource));
    EXPECT_CALL(canon, create(0u, 0u, &on_event, NUMBER, 0u));
    EXPECT_CALL(canon, pass_keys(DIALOG, 0u)); /* or it would swallow the cross keys */
    EXPECT_CALL(canon, place(DIALOG, 0u));
    EXPECT_CALL(canon, show(DIALOG));
    EXPECT_CALL(canon, draw(DIALOG));
    EXPECT_CALL(canon, destroy).Times(0);
    tick(1000u); /* and only once */
    EXPECT_EQ(dialog.made, 1u);
}

TEST_F(LiveDialog, AnotherViewIsAnotherDialogAndTheOldOneGoesFirst)
{
    open();
    part.view = {1u, 7u, 8u, 9u};
    InSequence order;
    EXPECT_CALL(canon, destroy(DIALOG));
    EXPECT_CALL(part, write(part.view)); /* nobody reads the old one any more */
    EXPECT_CALL(canon, create);
    EXPECT_CALL(canon, place(DIALOG, 1u));
    tick(20u);
    EXPECT_EQ(dialog.made, 2u);
}

TEST_F(LiveDialog, EachWordOfTheViewCounts)
{
    open();
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i) {
        ++part.view[i];
        const uint32_t made = dialog.made;
        tick(20u);
        EXPECT_EQ(dialog.made, made + 1u) << i;
    }
}

TEST_F(LiveDialog, WhatIsNotWantedAnyMoreGoesWithoutAPause)
{
    open();
    part.wanted = false;
    EXPECT_CALL(canon, destroy(DIALOG));
    EXPECT_LE(ticks_to_request(), 2u);
    tick(100u);
    EXPECT_EQ(dialog.dialog, 0u);
}

TEST_F(LiveDialog, WithoutAWishCanonHearsNothing)
{
    part.wanted = false;
    EXPECT_CALL(canon, timer).Times(0);
    EXPECT_CALL(canon, count).Times(0);
    EXPECT_CALL(canon, log).Times(0);
    tick(1000u);
}

/* ---- the picture has changed since the request ---- */

TEST_F(LiveDialog, WhatChangesBetweenTheRequestAndTheCallCounts)
{
    canon_calls = false;
    tick();
    part.view[2] = 99u;
    EXPECT_CALL(canon, create).Times(0);
    canon.run_timer();
    EXPECT_EQ(dialog.why, static_cast<uint32_t>(LIVE_NOT_WANTED));
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    canon_calls = true;
    tick(10u); /* that is no refusal: the next request comes soon */
    EXPECT_EQ(dialog.dialog, DIALOG);
    EXPECT_EQ(dialog.drawn[2], 99u);
    canon_calls = false;
    ++part.view[2];
    ticks_to_request();
    part.wanted = false;
    canon.run_timer(); /* the old one goes, and no new one comes */
    EXPECT_EQ(dialog.dialog, 0u);
}

TEST_F(LiveDialog, ATimerThatCanonTakesBackIsAskedForAgain)
{
    canon_calls = false;
    tick();
    EXPECT_CALL(canon, create).Times(0);
    ASSERT_TRUE(canon.run_timer(true));
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    canon_calls = true;
    open();
}

/* ---- refusals: each is asked again after a pause, for ever ---- */

struct Refusal {
    const char *name;
    uint32_t why, pause;
    std::function<void(NiceMock<WindowSystem> &, NiceMock<Owner> &)> breaks, repaired;
};
void PrintTo(const Refusal &refusal, std::ostream *out) { *out << refusal.name; }

class LiveDialogRefusals : public LiveDialog, public ::testing::WithParamInterface<Refusal> {};

TEST_P(LiveDialogRefusals, ItIsAskedAgainAfterAPauseAndForEver)
{
    const Refusal &refusal = GetParam();
    refusal.breaks(canon, part);
    tick(20u * FIVE_SECONDS);
    EXPECT_EQ(dialog.dialog, 0u);
    EXPECT_EQ(dialog.refused ? dialog.refused : dialog.why, refusal.why);
    tried = 0u;
    tick(10u * FIVE_SECONDS);
    EXPECT_GE(tried, 10u * FIVE_SECONDS / (refusal.pause + 5u));
    EXPECT_LE(tried, 10u * FIVE_SECONDS / refusal.pause + 1u);
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    ::testing::Mock::VerifyAndClearExpectations(&part);
    refusal.repaired(canon, part);
    tick(FIVE_SECONDS + 5u);
    EXPECT_EQ(dialog.dialog, DIALOG);
    EXPECT_EQ(dialog.refused, static_cast<uint32_t>(LIVE_FINE));
}

const Refusal refusals[] = {
    {"NoForm", LIVE_NO_FORM, FIVE_SECONDS, [](auto &, auto &p) { ON_CALL(p, write).WillByDefault(Return(0u)); },
     [](auto &, auto &p) { ON_CALL(p, write).WillByDefault(Return(1u)); }},
    {"NoTable", LIVE_NO_TABLE, FIVE_SECONDS, [](auto &, auto &p) { p.table_ready = false; }, [](auto &, auto &p) { p.table_ready = true; }},
    {"AnotherTableRightBefore", LIVE_NO_TABLE, FIVE_SECONDS, [](auto &, auto &p) { p.table_in_use = false; }, [](auto &, auto &p) { p.table_in_use = true; }},
    {"NoDialog", LIVE_REFUSED, FIVE_SECONDS, [](auto &c, auto &) { EXPECT_CALL(c, create).WillRepeatedly(Return(0u)); }, [](auto &, auto &) {}},
    {"AnOddDialog", LIVE_REFUSED, FIVE_SECONDS, [](auto &c, auto &) { EXPECT_CALL(c, create).WillRepeatedly(Return(7u)); }, [](auto &, auto &) {}},
    {"NoTimer", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &c, auto &) { EXPECT_CALL(c, timer).WillRepeatedly(Return(0u)); }, [](auto &, auto &) {}},
    {"AnOddTimer", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &c, auto &) { EXPECT_CALL(c, timer).WillRepeatedly(Return(7u)); }, [](auto &, auto &) {}},
    {"NoCountOfTheTimers", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &c, auto &) { EXPECT_CALL(c, count).WillRepeatedly(Return(1u)); }, [](auto &, auto &) {}},
    {"NoQueueYet", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &, auto &) { canon_memory()[CANON_GUI_TIMERS] = 0u; },
     [](auto &, auto &) { canon_memory()[CANON_GUI_TIMERS] = WindowSystem::QUEUE; }},
    {"AnOddQueue", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &, auto &) { canon_memory()[CANON_GUI_TIMERS] = 0x30001u; },
     [](auto &, auto &) { canon_memory()[CANON_GUI_TIMERS] = WindowSystem::QUEUE; }},
    {"MoreTimersThanThereAre", LIVE_NO_TIMER, FIVE_SECONDS, [](auto &c, auto &) { c.free_timers = 31u; }, [](auto &c, auto &) { c.free_timers = 30u; }},
    {"TooFewTimers", LIVE_FEW_TIMERS, FEW_PAUSE, [](auto &c, auto &) { c.free_timers = 8u; }, [](auto &c, auto &) { c.free_timers = 9u; }},
};
INSTANTIATE_TEST_SUITE_P(Each, LiveDialogRefusals, ::testing::ValuesIn(refusals), [](const auto &info) { return std::string(info.param.name); });

/* A dialog that does not say it is ours would stay for ever, so it goes before anybody has seen it */
TEST_F(LiveDialog, ANewDialogThatDoesNotSayThatItIsOursGoesAtOnce)
{
    const std::function<void()> others[] = {
        [] { canon_memory()[DIALOG] = 0u; },
        [] { canon_memory()[DIALOG + LIVE_DIALOG_NUMBER] = 66u; },
        [] { canon_memory()[DIALOG + 0x54u] = 0u; },
    };
    for (const auto &other : others) {
        EXPECT_CALL(canon, create).WillRepeatedly([&other](uint32_t, uint32_t, live_dialog_handler event, uint32_t number, uint32_t) {
            put_dialog(DIALOG, number, event);
            other();
            return DIALOG;
        });
        int made = 0, gone = 0;
        EXPECT_CALL(part, write).WillRepeatedly([&made] {
            ++made;
            return 1u;
        });
        EXPECT_CALL(canon, destroy(DIALOG)).WillRepeatedly([&gone](uint32_t) { ++gone; });
        EXPECT_CALL(canon, show).Times(0);
        tick(3u * FIVE_SECONDS);
        EXPECT_GE(made, 2);
        EXPECT_EQ(gone, made);
        EXPECT_EQ(dialog.why, static_cast<uint32_t>(LIVE_UNKNOWN));
        ::testing::Mock::VerifyAndClearExpectations(&canon);
        ::testing::Mock::VerifyAndClearExpectations(&part);
    }
    tick(FIVE_SECONDS + 5u);
    EXPECT_EQ(dialog.dialog, DIALOG);
}

TEST_F(LiveDialog, ATimerThatIsNeverCalledIsGivenUpAndALateCallDoesNothing)
{
    canon_calls = false;
    tick();
    EXPECT_CALL(canon, timer).Times(0);
    tick(FIVE_SECONDS - 1u);
    EXPECT_EQ(dialog.refused, static_cast<uint32_t>(LIVE_FINE));
    tick();
    EXPECT_EQ(dialog.refused, static_cast<uint32_t>(LIVE_LOST));
    tick(FIVE_SECONDS - 5u);
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    EXPECT_CALL(part, write).Times(0);
    ASSERT_TRUE(canon.run_timer()); /* the first one comes after all */
    ::testing::Mock::VerifyAndClearExpectations(&part);
    EXPECT_EQ(dialog.dialog, 0u);
    EXPECT_EQ(dialog.begun, 0u);
    canon_calls = true;
    tick(20u);
    EXPECT_EQ(dialog.dialog, DIALOG);
}

TEST_F(LiveDialog, ACallInTheLastTickBeforeItIsGivenUpCounts)
{
    canon_calls = false;
    tick(FIVE_SECONDS);
    ASSERT_TRUE(canon.run_timer());
    tick(FIVE_SECONDS);
    EXPECT_EQ(dialog.dialog, DIALOG);
    EXPECT_EQ(dialog.made, 1u);
    EXPECT_EQ(dialog.refused, static_cast<uint32_t>(LIVE_FINE));
}

TEST_F(LiveDialog, TheNumberOfTheRequestsRunsThroughZero)
{
    dialog.posted = dialog.served = dialog.seen = ~0u;
    open();
    EXPECT_EQ(dialog.posted, 0u);
    part.wanted = false;
    tick(10u);
    EXPECT_EQ(dialog.dialog, 0u);
    EXPECT_EQ(dialog.served, 1u);
}

TEST_F(LiveDialog, ACallThatHasBegunIsNeverGivenUp)
{
    canon_calls = false;
    tick();
    dialog.begun = dialog.posted; /* Canon's task is in the middle of it */
    tick(10u * FIVE_SECONDS);
    EXPECT_EQ(dialog.posted, 1u);
    EXPECT_EQ(dialog.refused, 0u);
    canon_calls = true;
    tick(10u);
    EXPECT_EQ(dialog.dialog, DIALOG);
}

/* ---- the table ---- */

TEST_F(LiveDialog, WhileADialogIsOpenItsTableIsWatched)
{
    open();
    part.table_in_use = part.table_ready = false; /* a table that is neither Canon's nor ours */
    EXPECT_CALL(canon, destroy(DIALOG));
    EXPECT_LE(ticks_to_request(), 2u);
    tick(FIVE_SECONDS);
    EXPECT_EQ(dialog.dialog, 0u);
    part.table_in_use = part.table_ready = true;
    tick(FIVE_SECONDS + 5u);
    EXPECT_EQ(dialog.dialog, DIALOG);
}

/* ---- the end of a dialog, from Canon ---- */

TEST_F(LiveDialog, TheLiveViewEndsAndCanonDeletesTheDialogItself)
{
    open();
    EXPECT_CALL(canon, destroy).Times(0);
    EXPECT_EQ(on_event(DIALOG, 0u, EVENT_END, 0u, 0u), PASS_ON);
    EXPECT_EQ(dialog.dialog, 0u);
}

TEST_F(LiveDialog, CanonAsksForTheEndOfADialog)
{
    open();
    EXPECT_CALL(canon, destroy(DIALOG));
    EXPECT_EQ(on_event(DIALOG, 0u, EVENT_DELETE, 0u, DIALOG), 0u); /* done */
    EXPECT_EQ(dialog.dialog, 0u);
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    tick(20u);
    ASSERT_EQ(dialog.dialog, DIALOG);
    EXPECT_EQ(on_event(DIALOG, 0u, EVENT_DELETE, 0u, OTHER), PASS_ON); /* that one is somebody else's */
}

TEST_F(LiveDialog, OtherEventsAndOtherDialogsAreLeftToCanon)
{
    open();
    EXPECT_CALL(canon, destroy).Times(0);
    for (uint32_t event : {0u, 1u, 0x803u, 0x806u, 0x5000u})
        EXPECT_EQ(on_event(DIALOG, 0u, event, 0u, DIALOG), PASS_ON);
    EXPECT_EQ(on_event(OTHER, 0u, EVENT_DELETE, 0u, OTHER), PASS_ON);
    EXPECT_EQ(on_event(0u, 0u, EVENT_DELETE, 0u, 0u), PASS_ON);
    EXPECT_EQ(dialog.dialog, DIALOG);
}

/* Canon has deleted it without telling. At the same address there can be nothing, or one of Canon's own */
TEST_F(LiveDialog, ADialogThatIsNoLongerOursIsForgottenAndNotDeleted)
{
    const std::function<void()> there_now[] = {
        [] { canon_memory()[DIALOG] = 0u; },
        [] { put_dialog(DIALOG, 66u, nullptr); },
        [] { put_dialog(DIALOG, NUMBER, nullptr); },
        [] { canon_memory()[DIALOG + LIVE_DIALOG_NUMBER] = 66u; },
    };
    for (const auto &now : there_now) {
        SetUp();
        open();
        now();
        EXPECT_CALL(canon, destroy).Times(0);
        tick();
        EXPECT_EQ(dialog.refused, static_cast<uint32_t>(LIVE_GONE));
        const uint32_t pause = ticks_to_request();
        EXPECT_GE(pause, FIVE_SECONDS - 2u); /* it does not come and go ten times a second */
        tick(2u);
        EXPECT_EQ(dialog.made, 2u);
        ::testing::Mock::VerifyAndClearExpectations(&canon);
        SetUp();
    }
}

/* ---- the live picture, and the log ---- */

TEST_F(LiveDialog, ThePlainPictureOfADisplay)
{
    CanonMemory &m = canon_memory();
    m[CANON_LIVE_VIEW_DIALOG] = 0x1234u;
    EXPECT_EQ(live_dialog_picture(0u), 1u);
    EXPECT_EQ(live_dialog_picture(1u), 0u);
    m[CANON_GUI_DISPLAY] = 1u;
    EXPECT_EQ(live_dialog_picture(1u), 1u);
    m[CANON_GUI_DISPLAY] = 0u;
    for (uint32_t over : {2u, 4u, 60u, 62u, ~0u}) { /* 3 is Quick Control, 61 a message */
        m[CANON_LIVE_VIEW_OVER] = over;
        EXPECT_EQ(live_dialog_picture(0u), 1u) << over;
    }
    m[CANON_LIVE_VIEW_OVER] = 0u;
    const std::pair<uint32_t, uint32_t> wrong[] = {{CANON_GUI_MODE, 1u}, {CANON_LIVE_VIEW_DIALOG, 0u}, {CANON_LIVE_VIEW_OVER, 3u}, {CANON_LIVE_VIEW_OVER, 61u},
                                                   {CANON_GUI_DISPLAY, 2u}, {CANON_GUI_DISPLAY, ~0u}, {CANON_GUI_MODE, ~0u}};
    for (const auto &[address, value] : wrong) {
        const uint32_t good = m[address];
        m[address] = value;
        EXPECT_EQ(live_dialog_picture(0u), 0u) << std::hex << address;
        m[address] = good;
        EXPECT_EQ(live_dialog_picture(0u), 1u);
    }
}

TEST_F(LiveDialog, ARowIsWrittenOnlyWhenSomethingHasChanged)
{
    {
        InSequence order;
        EXPECT_CALL(canon, log(OWNER, 1u, 0u, LIVE_FINE, 0u)); /* asked for */
        EXPECT_CALL(canon, log(OWNER, 1u, 1u, LIVE_FINE, 1u)); /* there */
        EXPECT_CALL(canon, log(OWNER, 0u, 1u, LIVE_FINE, 1u)); /* to go */
        EXPECT_CALL(canon, log(OWNER, 0u, 0u, LIVE_FINE, 1u)); /* gone */
    }
    tick(100u);
    part.wanted = false;
    tick(100u);
}

} // namespace

extern "C" {
uint32_t live_table_ready(void) { return Owner::now->table_ready; }
uint32_t live_table_in_use(void) { return Owner::now->table_in_use; }
uint32_t live_table_number(uint32_t number) { return NUMBER + number; }
void live_table_put(uint32_t number, const uint32_t *where) { Owner::now->put(number, where); }
}
