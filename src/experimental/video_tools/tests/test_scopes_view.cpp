/* SPDX-License-Identifier: GPL-2.0-or-later */
/* May the waveform unit be open, and is the plain live picture on a display that shows the diagram (scopes_view.c)? Each answer ends as soon as its reason is
 * over. Built for images without the menu, with it, and with the quick row.
 * Real: scopes_view.c. Mocks: Canon's memory and the settings of the user (support/chosen_settings.h).
 * Limits: each word of Canon's that has to have one value, with its neighbours and the highest one; the addresses of four records at the edges of the
 * memory; the pages 0 to 3 of INFO; 75 % of the buffer of the recorder; the numbers of the curves, which are one byte. */
#include "support/scopes_canon.h"

#include <gtest/gtest-spi.h>
#ifdef R5_VIDEO_MENU
#include "support/chosen_settings.h"
#endif

struct scopes_state scopes_state;

using ::testing::NiceMock;

namespace {

constexpr uint32_t SETTINGS = 0x20000u, MODE = SETTINGS + 0x1F8u, MOVIE = 0x14u, BASIC = 0x32u, SELECT = SETTINGS + 0x214u, ALWAYS_BASIC = SETTINGS + 0x1088u;
constexpr uint32_t RECORDER = 0x30000u, MAIN = 0x34000u, BUFFER = MAIN + 0x2304u, CONTROL = 0x40000u;
constexpr uint32_t SEEN = SCOPES_MAY_OPEN | SCOPES_VISIBLE, REAR = 0u, FINDER = 1u;

class ScopesView : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_state = {};
        CanonMemory &m = canon_memory();
        m[CANON_GUI_SETTINGS] = SETTINGS;
        m[MODE] = MOVIE;
        m[CANON_LIVE_VIEW_MAGNIFICATION] = 1u;
        m[CANON_MOVIE_RECORDER] = RECORDER;
        m[RECORDER + 0x28u] = MAIN;
        m[CANON_DVCTRL] = CONTROL;
        info_page(0u, 1u, 5u);
#ifdef R5_VIDEO_MENU
        chosen = ChosenSettings();
#endif
    }
    void TearDown() override { EXPECT_TRUE(canon_memory().written.empty()); } /* it only reads */

    /* The page that INFO shows: is it in use, and which displays are on */
    static void info_page(uint32_t page, uint32_t used, uint32_t displays)
    {
        canon_memory()[CANON_INFO_PAGE] = page;
        canon_memory()[CANON_INFO_PAGES + 8u * page] = used;
        canon_memory()[CANON_INFO_PAGES + 8u * page + 4u] = displays;
    }
    /* A wrong word gives this answer for as long as it is wrong */
    static void expect_while(uint32_t address, uint32_t value, uint32_t view, uint32_t hindered = SCOPES_NOTHING)
    {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " = " << value);
        uint32_t &word = canon_memory()[address];
        const uint32_t good = word;
        EXPECT_EQ(scopes_view(), SEEN);
        word = value;
        for (int i = 0; i < 10; ++i)
            EXPECT_EQ(scopes_view(), view);
        EXPECT_EQ(scopes_state.hindered, hindered);
        word = good;
        EXPECT_EQ(scopes_view(), SEEN);
        EXPECT_EQ(scopes_state.hindered, static_cast<uint32_t>(SCOPES_NOTHING));
    }
    NiceMock<WaveformUnit> unit;
};

TEST_F(ScopesView, TheStateOfTheCameraCanRuleTheUnitOut)
{
    expect_while(CANON_CAMERA_HEAT, 1u, 0u, SCOPES_HOT);
    expect_while(CANON_DISPLAY_OUTPUT, 2u, 0u, SCOPES_CABLE);
    expect_while(CANON_DISPLAY_OUTPUT, 1u, SEEN);
    expect_while(CANON_DISPLAY_MEMORY_USE, 4u, 0u, SCOPES_CABLE);
    expect_while(CANON_DISPLAY_MEMORY_USE, ~4u, SEEN);
    expect_while(MODE, 3u, 0u, SCOPES_PHOTOS);
    expect_while(CANON_GUI_SETTINGS, 0u, 0u, SCOPES_PHOTOS);
    expect_while(CANON_ERROR_NUMBER, 70u, 0u);
}

TEST_F(ScopesView, MoviesCanBeChosenByTheSwitchToo)
{
    canon_memory()[MODE] = 3u;
    EXPECT_EQ(scopes_view(), 0u);
    canon_memory()[SELECT] = 1u;
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[SELECT] = 2u;
    EXPECT_EQ(scopes_view(), 0u);
}

TEST_F(ScopesView, OverSomethingElseThanThePlainPictureTheUnitMayOpenButNothingIsShown)
{
    expect_while(CANON_GUI_MODE, 1u, SCOPES_MAY_OPEN);
    expect_while(CANON_LIVE_VIEW_OVER, 3u, SCOPES_MAY_OPEN);  /* Quick Control */
    expect_while(CANON_LIVE_VIEW_OVER, 61u, SCOPES_MAY_OPEN); /* a message */
    expect_while(CANON_LIVE_VIEW_OVER, 5u, SEEN);
    expect_while(CANON_LIVE_VIEW_MAGNIFICATION, 5u, SCOPES_MAY_OPEN);
    expect_while(CANON_LIVE_VIEW_MAGNIFICATION, 0u, SCOPES_MAY_OPEN);
    expect_while(CANON_DISPLAY_DEVICE, 2u, SCOPES_MAY_OPEN);
#ifndef R5_VIDEO_MENU
    expect_while(CANON_DISPLAY_DEVICE, FINDER, SCOPES_MAY_OPEN);
#endif
}

TEST_F(ScopesView, TheInfoPageWithoutDisplaysShowsNothing)
{
    expect_while(CANON_INFO_PAGES + 4u, 0u, SCOPES_MAY_OPEN);
    for (uint32_t page = 0u; page < 4u; ++page) {
        info_page(page, 1u, 0u);
        EXPECT_EQ(scopes_view(), SCOPES_MAY_OPEN) << page;
        info_page(page, 0u, 0u); /* INFO does not go through this page */
        EXPECT_EQ(scopes_view(), SEEN) << page;
        info_page(page, 1u, 2u);
        EXPECT_EQ(scopes_view(), SEEN) << page;
    }
    info_page(4u, 1u, 0u); /* no page of ours to know */
    EXPECT_EQ(scopes_view(), SEEN);
    info_page(2u, 1u, 0u);
    canon_memory()[ALWAYS_BASIC] = 1u; /* here Canon shows its basic displays on every page */
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[ALWAYS_BASIC] = 0u;
    canon_memory()[MODE] = BASIC;
    canon_memory()[SELECT] = 1u;
    EXPECT_EQ(scopes_view(), SEEN);
}

TEST_F(ScopesView, TheMenuSaysTheTroubleOfTheUnitWhenNothingElseIsInTheWay)
{
    scopes_state.trouble = SCOPES_WIDE;
    EXPECT_EQ(scopes_view(), SEEN);
    EXPECT_EQ(scopes_state.hindered, static_cast<uint32_t>(SCOPES_WIDE));
    canon_memory()[CANON_CAMERA_HEAT] = 1u;
    scopes_view();
    EXPECT_EQ(scopes_state.hindered, static_cast<uint32_t>(SCOPES_HOT));
}

/* ---- the values beside the right ones ---- */

TEST_F(ScopesView, OnlyTheRightValueOfAWordCounts)
{
    for (uint32_t value : {1u, ~0u}) {
        expect_while(CANON_GUI_MODE, value, SCOPES_MAY_OPEN);
        expect_while(CANON_ERROR_NUMBER, value, 0u);
        expect_while(CANON_CAMERA_HEAT, value, 0u, SCOPES_HOT);
    }
    for (uint32_t over : {2u, 4u, 60u, 62u, ~0u})
        expect_while(CANON_LIVE_VIEW_OVER, over, SEEN);
    for (uint32_t magnified : {2u, ~0u})
        expect_while(CANON_LIVE_VIEW_MAGNIFICATION, magnified, SCOPES_MAY_OPEN);
    for (uint32_t mode : {0u, 0x13u, 0x15u, ~0u})
        expect_while(MODE, mode, 0u, SCOPES_PHOTOS);
    expect_while(CANON_DISPLAY_DEVICE, ~0u, SCOPES_MAY_OPEN);
    expect_while(CANON_DISPLAY_OUTPUT, ~0u, 0u, SCOPES_CABLE);
    expect_while(CANON_DISPLAY_MEMORY_USE, 3u, SEEN);
    expect_while(CANON_DISPLAY_MEMORY_USE, 5u, 0u, SCOPES_CABLE);
    expect_while(CANON_DISPLAY_MEMORY_USE, ~0u, 0u, SCOPES_CABLE);
    canon_memory()[MODE] = 3u;
    canon_memory()[SELECT] = ~0u;
    EXPECT_EQ(scopes_view(), 0u);
}

TEST_F(ScopesView, OfSeveralReasonsTheMenuSaysTheMostImportantOne)
{
    canon_memory()[CANON_CAMERA_HEAT] = ~0u;
    canon_memory()[CANON_DISPLAY_OUTPUT] = 2u;
    canon_memory()[MODE] = 3u;
    scopes_state.trouble = SCOPES_FAULTY;
    const std::pair<uint32_t, uint32_t> reasons[] = {{CANON_CAMERA_HEAT, SCOPES_HOT}, {CANON_DISPLAY_OUTPUT, SCOPES_CABLE}, {MODE, SCOPES_PHOTOS}};
    for (const auto &[address, reason] : reasons) {
        EXPECT_EQ(scopes_view(), 0u);
        EXPECT_EQ(scopes_state.hindered, reason);
        canon_memory()[address] = address == MODE ? MOVIE : 0u;
    }
    EXPECT_EQ(scopes_view(), SEEN);
    EXPECT_EQ(scopes_state.hindered, static_cast<uint32_t>(SCOPES_FAULTY));
}

TEST_F(ScopesView, APageThatInfoDoesNotHaveIsNotReadFromTheTable)
{
    info_page(0u, 1u, 0u); /* without displays, and 8 times 0x20000000 is 0 again */
    EXPECT_EQ(scopes_view(), SCOPES_MAY_OPEN);
    for (uint32_t page : {4u, 5u, 0x20000000u, ~0u}) {
        canon_memory()[CANON_INFO_PAGE] = page;
        EXPECT_EQ(scopes_view(), SEEN) << std::hex << page;
    }
    const std::pair<uint32_t, uint32_t> others[] = {{2u, 0u}, {~0u, 0u}, {1u, 1u}, {1u, ~0u}}; /* in use is 1, without displays is 0 */
    for (const auto &[used, displays] : others) {
        info_page(3u, used, displays);
        EXPECT_EQ(scopes_view(), SEEN) << used << " " << displays;
    }
    info_page(3u, 1u, 0u);
    for (uint32_t always : {0u, 2u, ~0u}) {
        canon_memory()[ALWAYS_BASIC] = always;
        EXPECT_EQ(scopes_view(), SCOPES_MAY_OPEN) << always;
    }
    canon_memory()[ALWAYS_BASIC] = 0u;
    canon_memory()[SELECT] = 1u;
    for (uint32_t mode : {BASIC - 1u, BASIC + 1u}) {
        canon_memory()[MODE] = mode;
        EXPECT_EQ(scopes_view(), SCOPES_MAY_OPEN) << mode;
    }
}

/* Each record with the bytes that are read of it. It may begin at 0x1000 and has to end at 0x80000000 */
TEST_F(ScopesView, ARecordAtTheEdgeOfTheMemoryIsReadOnlyWhenAllOfItLiesInIt)
{
    CanonMemory &m = canon_memory();
    const auto expect_places = [&m](uint32_t bytes, const auto &right) {
        const uint32_t last = 0x80000000u - bytes;
        for (uint32_t at : {0x1000u, last - 4u, last})
            EXPECT_TRUE(right(at)) << std::hex << at;
        for (uint32_t at : {0xFFCu, 0x1001u, last + 1u, last + 4u, ~0u}) {
            m.close(at, bytes);
            EXPECT_FALSE(right(at)) << std::hex << at;
        }
        m.close(0u, 0u);
    };
    expect_places(0x108Cu, [&m](uint32_t at) {
        m[CANON_GUI_SETTINGS] = at;
        m[at + 0x1F8u] = MOVIE;
        return scopes_view() == SEEN;
    });
    m[CANON_GUI_SETTINGS] = SETTINGS;
    const auto clip_needs_all = [&m] {
        const bool all = scopes_view() == 0u;
        m[CANON_RECORDING_STATE] = 0u;
        EXPECT_EQ(scopes_view(), SEEN);
        return all;
    };
    expect_places(0x2Cu, [&](uint32_t at) {
        m[CANON_RECORDING_STATE] = 1u;
        m[CANON_MOVIE_RECORDER] = at;
        m[at + 0x28u] = MAIN;
        m[BUFFER] = 100u;
        return clip_needs_all();
    });
    m[CANON_MOVIE_RECORDER] = RECORDER;
    expect_places(0x2308u, [&](uint32_t at) {
        m[CANON_RECORDING_STATE] = 1u;
        m[RECORDER + 0x28u] = at;
        m[at + 0x2304u] = 100u;
        return clip_needs_all();
    });
#ifdef R5_VIDEO_MENU
    constexpr uint32_t PICTURES = 36u; /* the record of the viewfinder follows that of the rear screen */
#else
    constexpr uint32_t PICTURES = 0u;
#endif
    expect_places(CANON_PICTURE_ON_DISPLAY + PICTURES + 0x10u, [&m](uint32_t at) {
        m[CANON_DVCTRL] = at;
        m[at + CANON_PICTURE_ON_DISPLAY + 0xCu] = 3u;
        return scopes_signal() == SCOPES_SIGNAL_PQ;
    });
}

/* ---- the camera's recorder comes first ---- */

TEST_F(ScopesView, TheBufferIsNearlyFullFrom76PercentOn)
{
    const std::pair<uint32_t, bool> parts[] = {{0u, false}, {74u, false}, {75u, false}, {76u, true}, {99u, true}, {100u, true}, {101u, true}, {~0u, true}};
    for (uint32_t recording : {1u, 2u, ~0u})
        for (const auto &[part, full] : parts) {
            canon_memory()[CANON_RECORDING_STATE] = recording;
            canon_memory()[BUFFER] = part;
            EXPECT_EQ(scopes_view(), full ? 0u : SEEN) << part;
            canon_memory()[CANON_RECORDING_STATE] = 0u;
            EXPECT_EQ(scopes_view(), SEEN);
        }
}

TEST_F(ScopesView, ANearlyFullBufferKeepsTheUnitAwayUntilTheClipHasEnded)
{
    canon_memory()[BUFFER] = 100u; /* without a clip that says nothing */
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[CANON_RECORDING_STATE] = 1u;
    canon_memory()[BUFFER] = 75u;
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[BUFFER] = 76u;
    EXPECT_EQ(scopes_view(), 0u);
    canon_memory()[BUFFER] = 0u;
    for (int i = 0; i < 1000; ++i)
        EXPECT_EQ(scopes_view(), 0u);
    canon_memory()[CANON_RECORDING_STATE] = 0u;
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[CANON_RECORDING_STATE] = 1u;
    EXPECT_EQ(scopes_view(), SEEN);
}

TEST_F(ScopesView, ARecorderThatIsNotThereIsNotFollowed)
{
    canon_memory()[CANON_RECORDING_STATE] = 1u;
    canon_memory()[BUFFER] = 100u;
    canon_memory()[RECORDER + 0x28u] = 0u;
    EXPECT_EQ(scopes_view(), SEEN);
    canon_memory()[CANON_MOVIE_RECORDER] = 0u;
    EXPECT_EQ(scopes_view(), SEEN);
}

/* ---- helpers for the others ---- */

/* The tests of the edges hold only because a wrong read fails them, also when its result is not used */
TEST(CanonMemoryOfTheTests, AWrongReadFailsTheTest)
{
    canon_memory().clear();
    for (uint32_t good : {0x1000u, 0x7FFFFFFCu, 0xC0000000u, 0xFFFFFFFCu})
        EXPECT_EQ(canon_memory().read(good), 0u);
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0xFFCu), "no word of the camera has the address 0xffc");
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0x1002u), "no word of the camera has the address 0x1002");
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0x80000000u), "no word of the camera has the address 0x80000000");
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0xBFFFFFFCu), "no word of the camera has the address 0xbffffffc");
    canon_memory().close(0x20000u, 8u);
    canon_memory().read(0x1FFFCu);
    canon_memory().read(0x20008u);
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0x20000u), "must not be read");
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0x20004u), "must not be read");
    canon_memory().close(0xFFFFFFFCu, 0x1008u); /* over the highest address */
    EXPECT_NONFATAL_FAILURE(canon_memory().read(0x1000u), "must not be read");
    canon_memory().read(0x1004u);
    canon_memory().clear();
    canon_memory().read(0x1000u);
}

TEST_F(ScopesView, APointerIsFollowedOnlyInsideTheMemory)
{
    EXPECT_EQ(scopes_pointer_ok(0x1000u, 4u), 1u);
    EXPECT_EQ(scopes_pointer_ok(0x80000000u - 0x60u, 0x60u), 1u);
    for (uint32_t pointer : {0u, 0xFFCu, 0x2001u, 0x2002u, 0x80000004u - 0x60u, 0x80000000u, 0xE0000000u})
        EXPECT_EQ(scopes_pointer_ok(pointer, 0x60u), 0u) << std::hex << pointer;
}

TEST_F(ScopesView, TheSignalIsThatOfThePictureOnTheDisplay)
{
    const uint32_t signals[7] = {SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_PQ, SCOPES_SIGNAL_NORMAL, SCOPES_SIGNAL_LOG, SCOPES_SIGNAL_NORMAL};
    uint32_t &curve = canon_memory()[CONTROL + CANON_PICTURE_ON_DISPLAY + 0xCu];
    for (uint32_t i = 0u; i < 7u; ++i) {
        curve = 0xABCDEF00u | i; /* it is a byte */
        EXPECT_EQ(scopes_signal(), signals[i]) << i;
    }
    curve = ~0u; /* 255 is no curve */
    EXPECT_EQ(scopes_signal(), static_cast<uint32_t>(SCOPES_SIGNAL_NORMAL));
    curve = 3u;
    canon_memory()[CANON_DVCTRL] = 0u;
    EXPECT_EQ(scopes_signal(), static_cast<uint32_t>(SCOPES_SIGNAL_NORMAL));
}

#ifdef R5_VIDEO_MENU
/* ---- two displays ---- */

TEST_F(ScopesView, EachDisplayHasItsOwnSwitch)
{
    for (uint32_t display : {REAR, FINDER})
        for (uint32_t rear : {VIDEO_ON, VIDEO_OFF})
            for (uint32_t finder : {VIDEO_ON, VIDEO_OFF}) {
                canon_memory()[CANON_DISPLAY_DEVICE] = display;
                chosen.value[VIDEO_SET_SCOPE_REAR] = rear;
                chosen.value[VIDEO_SET_SCOPE_FINDER] = finder;
                const bool on = (display == FINDER ? finder : rear) == VIDEO_ON;
                EXPECT_EQ(scopes_view(), !on ? SCOPES_MAY_OPEN : display == FINDER ? SEEN | SCOPES_ON_FINDER : SEEN);
            }
}

TEST_F(ScopesView, ThePagesOfInfoAreThoseOfTheRearScreen)
{
    canon_memory()[CANON_DISPLAY_DEVICE] = FINDER;
    info_page(0u, 1u, 0u);
    EXPECT_EQ(scopes_view(), SEEN | SCOPES_ON_FINDER);
}

/* Canon can go to the other display at any moment: one answer counts for the whole tick */
TEST_F(ScopesView, TheDisplayIsReadOnceInATick)
{
    int reads = 0;
    canon_memory().before_read = [&reads](uint32_t address) {
        if (address == CANON_DISPLAY_DEVICE && ++reads > 1)
            canon_memory()[address] = FINDER;
    };
    EXPECT_EQ(scopes_view(), SEEN);
    EXPECT_EQ(reads, 1);
    EXPECT_EQ(scopes_state.display, REAR);
}

TEST_F(ScopesView, EachDisplayHasTheSignalOfItsOwnPicture)
{
    canon_memory()[CONTROL + CANON_PICTURE_ON_DISPLAY + 0xCu] = 2u;
    canon_memory()[CONTROL + CANON_PICTURE_ON_DISPLAY + 36u + 0xCu] = 3u;
    EXPECT_EQ(scopes_signal(), static_cast<uint32_t>(SCOPES_SIGNAL_LOG));
    scopes_state.display = FINDER;
    EXPECT_EQ(scopes_signal(), static_cast<uint32_t>(SCOPES_SIGNAL_PQ));
}
#endif

#ifdef R5_QUICK_ROW
TEST_F(ScopesView, TheQuickRowAsksForTheCleanPage)
{
    EXPECT_EQ(scopes_clean_page(), 0u);
    info_page(0u, 1u, 0u);
    EXPECT_EQ(scopes_clean_page(), 1u);
    scopes_state.display = FINDER;
    EXPECT_EQ(scopes_clean_page(), 0u);
    scopes_state.display = REAR;
    canon_memory()[CANON_GUI_SETTINGS] = 0u;
    EXPECT_EQ(scopes_clean_page(), 0u);
}
#endif

} // namespace
