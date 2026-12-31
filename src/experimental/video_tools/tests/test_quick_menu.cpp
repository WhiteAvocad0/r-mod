/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The button Menu of the quick row (quick_menu.c): it presses Canon's key MENU, waits until Canon's menu stands, and opens R Mod's page in it on Canon's GUI
 * task. When anything does not come in time, or the user was faster, nothing opens.
 * Real: quick_menu.c, live_dialog.c. Mocks: Canon's keys and window system, and the pages of the menu.
 * Limits: 5 ticks for the key, 14 and 15 until the menu counts as standing, 100 until the button gives up, 8 free timers. */
#include "support/live_dialog_canon.h"
#include "support/quick_row_canon.h"

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

constexpr uint32_t KEY_MENU = 12u, KEY_TICKS = 5u, STEADY = 15u, MOST = 100u, LIVE_DIALOG = 0x45180000u;

class MenuPages {
public:
    MOCK_METHOD(uint32_t, is_open, ());
    MOCK_METHOD(void, open, ());
    MenuPages() { now = this; }
    static inline MenuPages *now = nullptr;
};

class QuickMenu : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        quick_menu_state = {};
        canon_memory()[CANON_GUI_TIMERS] = WindowSystem::QUEUE;
        menu(false);
    }
    static void menu(bool on)
    {
        canon_memory()[CANON_GUI_MODE] = on ? CANON_GUI_MODE_IS_MENU : 0u;
        canon_memory()[CANON_LIVE_VIEW_DIALOG] = on ? 0u : LIVE_DIALOG;
    }
    /* Ticks of the worker; Canon's task has run its timers before each of them */
    void tick(uint32_t count, bool timers = true)
    {
        while (count--) {
            while (timers && windows.run_timer()) {
            }
            quick_menu_step();
        }
    }
    void expect_key()
    {
        EXPECT_CALL(keys, post(0u, KEY_MENU, 0u, 1u));
        EXPECT_CALL(keys, post(0u, KEY_MENU + 1u, 0u, 1u));
    }
    void press()
    {
        expect_key();
        quick_menu_press();
    }
    NiceMock<WindowSystem> windows;
    StrictMock<CanonKeys> keys;
    StrictMock<MenuPages> pages;
};

TEST_F(QuickMenu, ItGoesTheWayOfTheUser)
{
    InSequence order;
    EXPECT_CALL(keys, post(0u, KEY_MENU, 0u, 1u));
    quick_menu_press();
    tick(KEY_TICKS - 1u);
    ::testing::Mock::VerifyAndClearExpectations(&keys); /* the key is still down */
    EXPECT_CALL(keys, post(0u, KEY_MENU + 1u, 0u, 1u));
    EXPECT_CALL(windows, timer(_, _)).WillOnce(Return(0x100u));
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(10u);
    menu(true);
    tick(500u);
}

TEST_F(QuickMenu, TheKeyIsHeldForATenthOfASecond)
{
    EXPECT_CALL(keys, post(0u, KEY_MENU, 0u, 1u));
    quick_menu_press();
    tick(KEY_TICKS - 1u);
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    EXPECT_CALL(keys, post(0u, KEY_MENU + 1u, 0u, 1u));
    tick(1u);
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    tick(MOST); /* once */
}

TEST_F(QuickMenu, CanonsMenuHasToStandWithoutAChange)
{
    press();
    EXPECT_CALL(windows, timer(_, _)).Times(0);
    for (int i = 0; i < 4; ++i) {
        menu(true);
        tick(STEADY - 1u);
        menu(false);
        tick(1u);
    }
    ::testing::Mock::VerifyAndClearExpectations(&windows);
    EXPECT_CALL(windows, timer(_, _)).WillOnce(Return(0x100u));
    menu(true);
    tick(STEADY);
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(1u);
}

/* A menu, no live picture under it, and no recording: each of them alone is not enough */
TEST_F(QuickMenu, WithoutCanonsMenuNothingOpens)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {{CANON_GUI_MODE, 0x2001u}, {CANON_LIVE_VIEW_DIALOG, LIVE_DIALOG}, {CANON_RECORDING_STATE, 1u}};
    EXPECT_CALL(windows, timer(_, _)).Times(0);
    for (const auto &word : wrong) {
        press();
        menu(true);
        canon_memory()[word.first] = word.second; /* wrong for ever */
        tick(MOST);
        canon_memory()[CANON_RECORDING_STATE] = 0u;
        menu(true); /* right again, but too late */
        tick(3u * MOST);
        ::testing::Mock::VerifyAndClearExpectations(&keys);
    }
}

TEST_F(QuickMenu, ASecondPressAtWorkDoesNothingAndALaterOneDoes)
{
    press();
    quick_menu_press();
    menu(true);
    tick(STEADY, false); /* asked for, and Canon's timer does not come yet */
    quick_menu_press();
    EXPECT_CALL(pages, is_open()).Times(2).WillRepeatedly(Return(0u));
    EXPECT_CALL(pages, open()).Times(2);
    tick(2u);
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    press();
    tick(STEADY + 2u);
}

TEST_F(QuickMenu, APageThatTheUserOpenedIsLeftAlone)
{
    press();
    EXPECT_CALL(pages, is_open()).WillOnce(Return(1u));
    menu(true);
    tick(3u * MOST);
}

TEST_F(QuickMenu, TheMenuIsGoneWhenCanonsTimerComes)
{
    press();
    menu(true);
    tick(STEADY, false);
    ASSERT_EQ(windows.timers.size(), 1u);
    menu(false);
    tick(3u * MOST);
}

TEST_F(QuickMenu, ATimerThatComesTooLateOpensNothing)
{
    press();
    menu(true);
    tick(MOST, false);
    ASSERT_EQ(windows.timers.size(), 1u);
    quick_menu_press(); /* the last request is still open, so this press does nothing */
    tick(5u);           /* the timer comes now */
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    press(); /* and the button works again */
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(STEADY + 2u);
}

TEST_F(QuickMenu, ATimerThatCanonGivesUpOpensNothing)
{
    press();
    menu(true);
    tick(STEADY, false);
    ASSERT_TRUE(windows.run_timer(true));
    tick(3u * MOST);
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    press();
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(3u * MOST);
}

/* A timer that never comes is given up, and the button is not lost with it */
TEST_F(QuickMenu, ATimerThatNeverComesEndsByItself)
{
    press();
    menu(true);
    tick(STEADY, false);
    tick(2000u, false);
    ASSERT_EQ(windows.timers.size(), 1u);
    windows.run_timer(); /* it comes after all, long after it was given up */
    tick(2u);
    ::testing::Mock::VerifyAndClearExpectations(&keys);
    press();
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(MOST);
}

TEST_F(QuickMenu, WithTooFewTimersCanonsMenuIsAll)
{
    press();
    windows.free_timers = 8u;
    menu(true);
    tick(2u * MOST);
    windows.free_timers = 20u;
    tick(MOST);
    EXPECT_TRUE(windows.timers.empty());
}

/* Canon gives no timer: the row asks again within the two seconds */
TEST_F(QuickMenu, ATimerThatCanonRefusesIsAskedForAgain)
{
    press();
    menu(true);
    EXPECT_CALL(windows, timer(_, _)).WillOnce(Return(0u)).WillOnce(Return(0x100u));
    EXPECT_CALL(pages, is_open()).WillOnce(Return(0u));
    EXPECT_CALL(pages, open());
    tick(MOST);
}

TEST_F(QuickMenu, WithoutAPressNothingIsDone)
{
    menu(true);
    tick(3u * MOST);
}

} // namespace

extern "C" {
uint32_t live_table_ready(void) { return 1u; }
uint32_t live_table_in_use(void) { return 1u; }
uint32_t live_table_number(uint32_t owner) { return owner; }
void live_table_put(uint32_t, const uint32_t *) {}
uint32_t video_page_open(void) { return MenuPages::now->is_open(); }
void video_page_from_row(void) { MenuPages::now->open(); }
}
