/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The row of buttons that moves the line of Select Line (quick_line.c), with the row around it.
 * Real: quick_line.c, quick_row.c, quick_row_items.c, the panel, video_line.c, video_settings.c. Mocks: fingers, keys and Canon's window system
 * (support/quick_row_camera.h).
 * Limits: the first and the last line of pictures with 720, 1080, 2160 and 4320 lines, ten lines and one before them, 25 ticks until a button that is held
 * goes on, and 5 between two of its steps. */
#include "support/quick_row_camera.h"

namespace {

constexpr uint32_t HALF_SECOND = 25u;

class QuickLine : public QuickRow {
protected:
    static void open_rear()
    {
        tick(2u);
        down(field(QUICK_AT_SYMBOL, QUICK_SYMBOL_LEFT + 9u, QUICK_SYMBOL_TOP + 9u));
        up(true);
        tick(2u);
        tap(1u, 7u); /* Waveform, which is on already */
        ASSERT_EQ(row(), QUICK_WAVEFORM);
        tap(3u, 7u); /* Select Line, which is chosen already */
        ASSERT_EQ(row(), QUICK_LINE_NUMBER);
    }
    enum { BACK, UP_10, UP_1, MIDDLE, DOWN_1, DOWN_10, PLACES };
    static void press(uint32_t place) { tap(place, PLACES); }
    static void hold_down(uint32_t place) { down(field(QUICK_AT_ROW, x_of(place, PLACES), QUICK_TOP + 20u)); }

    static void open_finder()
    {
        camera.display = FINDER;
        tick();
        camera.button = true;
        tick(2u);
        key(QUICK_KEY_SET);
        ASSERT_EQ(row(), QUICK_WAVEFORM);
        key(QUICK_KEY_SET); /* the focus begins at the type that is chosen */
        ASSERT_EQ(row(), QUICK_LINE_NUMBER);
    }
    /* From the type RGB with the focus to Select Line, and SET */
    static void open_finder_row_of_types()
    {
        camera.display = FINDER;
        tick();
        camera.button = true;
        tick(2u);
        key(QUICK_KEY_SET);
        ASSERT_EQ(row(), QUICK_WAVEFORM);
        key(QUICK_KEY_LEFT);
        key(QUICK_KEY_SET);
    }
    static void hold_set(uint32_t ticks)
    {
        camera.set_held = 1u;
        tick(ticks);
        camera.set_held = 0u;
        key(QUICK_KEY_SET);
    }
};

TEST_F(QuickLine, SelectLinePressedAgainOpensItsRow)
{
    open_rear();
    EXPECT_EQ(camera.buttons, (Buttons{"", "Back", "Up 10", "Up 1", "Line 540", "Down 1", "Down 10"})) << "the first one is the X";
    press(BACK);
    EXPECT_EQ(row(), QUICK_WAVEFORM);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE), VIDEO_TYPE_ONE_LINE);
}

TEST_F(QuickLine, ChosenForTheFirstTimeTheRowOfTheTypesStays)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB);
    open_finder_row_of_types();
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE), VIDEO_TYPE_ONE_LINE);
    EXPECT_EQ(row(), QUICK_WAVEFORM);
}

TEST_F(QuickLine, EachButtonMovesTheLine)
{
    open_rear();
    const std::pair<uint32_t, uint32_t> steps[] = {{UP_10, 530u}, {UP_1, 529u}, {DOWN_1, 530u}, {DOWN_10, 540u}, {DOWN_10, 550u}, {MIDDLE, 540u}};
    for (const auto &[place, now] : steps) {
        press(place);
        EXPECT_EQ(line(), now);
        EXPECT_EQ(camera.buttons.at(4), "Line " + std::to_string(now));
    }
    EXPECT_EQ(video_line(), VIDEO_LINE_MIDDLE);
}

/* Six buttons, each 72 points wide with the gap behind it, up to the point 608: the first and the last point of each one, and the ones beside the row */
TEST_F(QuickLine, TheEdgesOfTheButtons)
{
    const int32_t steps[PLACES] = {0, -10, -1, 40, 1, 10}; /* from line 500; the middle one goes to the middle of 1080 lines, which is 540 */
    const uint32_t first = QUICK_RIGHT - PLACES * QUICK_WIDTH;
    open_rear();
    const auto moved = [](uint32_t x) {
        line_is(500u);
        tick(2u);
        down(field(QUICK_AT_ROW, x, QUICK_TOP + 20u));
        tick(3u);
        up(true);
        tick(2u);
        return static_cast<int32_t>(line()) - 500;
    };
    for (uint32_t place = UP_10; place < PLACES; ++place) /* Back has no line to move */
        for (const uint32_t x : {first + place * QUICK_WIDTH, first + (place + 1u) * QUICK_WIDTH - 1u})
            EXPECT_EQ(moved(x), steps[place]) << x;
    EXPECT_EQ(moved(first - 1u), 0);
    EXPECT_EQ(moved(QUICK_RIGHT), 0);
    EXPECT_EQ(moved(1023u), 0);
    EXPECT_EQ(row(), QUICK_LINE_NUMBER);
    moved(first); /* the first point of Back */
    EXPECT_EQ(row(), QUICK_WAVEFORM);
}

TEST_F(QuickLine, FromFourKOnOneStepIsTwoLines)
{
    for (const uint32_t lines : {2160u, 4320u}) {
        begin(lines);
        open_rear();
        press(UP_1);
        EXPECT_EQ(line(), lines / 2u - 2u);
        press(DOWN_10);
        EXPECT_EQ(line(), lines / 2u + 8u);
        press(DOWN_1);
        EXPECT_EQ(line(), lines / 2u + 10u);
    }
}

TEST_F(QuickLine, ItEndsAtTheFirstAndTheLastLine)
{
    for (const auto &[lines, last] : {std::make_pair(720u, 719u), {1080u, 1079u}, {2160u, 2158u}, {4320u, 4318u}}) {
        begin(lines);
        open_rear();
        for (const auto &[place, from, to] : {std::make_tuple(UP_10, 4u, 0u), {UP_10, 0u, 0u}, {UP_1, 0u, 0u}, {DOWN_10, last - 4u, last},
                                             {DOWN_10, last, last}, {DOWN_1, last, last}, {UP_10, 8u, 0u}, {DOWN_10, last - 8u, last}, {UP_10, 10u, 0u}, {DOWN_10, last - 10u, last},
                                             {UP_10, 12u, 2u}, {DOWN_10, last - 12u, last - 2u}, {UP_1, 2u, last & 1u ? 1u : 0u}}) {
            line_is(from);
            tick(2u);
            press(place);
            EXPECT_EQ(line(), to) << lines << " lines, from " << from;
            EXPECT_EQ(camera.buttons.at(4), "Line " + std::to_string(to));
        }
    }
}

TEST_F(QuickLine, AnEndThatIsReachedAlreadyKeepsTheExactPlace)
{
    open_rear();
    video_line_choose(3u); /* line 0 too */
    tick(2u);
    const uint32_t count = video_settings_state.count;
    press(UP_1);
    EXPECT_EQ(video_line(), 3u);
    EXPECT_EQ(video_settings_state.count, count) << "nothing to write into the file";
}

TEST_F(QuickLine, TheLastPlaceStaysAsExactAsTheFirstOne)
{
    for (const uint32_t lines : {720u, 1080u, 2160u, 4320u}) {
        begin(lines);
        open_rear();
        video_line_choose(VIDEO_LINE_PARTS - 1u);
        for (const uint32_t place : {DOWN_1, DOWN_10}) {
            press(place);
            EXPECT_EQ(video_line(), VIDEO_LINE_PARTS - 1u) << lines;
        }
        press(UP_1);
        EXPECT_EQ(line(), lines == 720u ? 718u : lines == 1080u ? 1078u : lines - 4u);
    }
}

/* Line 360 of 720 is line 2160 of 4320. One step down, with the two sizes mixed, would be the first line of the picture */
TEST_F(QuickLine, AnotherMovieSizeInTheMiddleOfAStepIsOneStepAllTheSame)
{
    for (const auto &[button, want] : {std::make_pair(QUICK_DOWN_1, 361u), {QUICK_UP_1, 359u}, {QUICK_DOWN_10, 370u}, {QUICK_UP_10, 350u}}) {
        begin(720u);
        camera.lines_then = 4320u;
        quick_line_press(button);
        EXPECT_EQ(video_line_number(video_line(), 720u), want);
    }
}

TEST_F(QuickLine, ItGoesOnInTheTwentySixthTickAndThenInEachFifth)
{
    open_rear();
    hold_down(DOWN_1);
    tick(1u); /* here the button is down for the first time */
    const uint32_t steps[][2] = {{24u, 540u}, {1u, 541u}, {4u, 541u}, {1u, 542u}, {4u, 542u}, {1u, 543u}};
    for (const auto &[ticks, want] : steps) {
        tick(ticks);
        EXPECT_EQ(line(), want);
    }
}

TEST_F(QuickLine, AFingerThatStaysGoesOnAfterHalfASecond)
{
    open_rear();
    hold_down(UP_10);
    tick(HALF_SECOND);
    EXPECT_EQ(line(), 540u);
    tick(51u);
    EXPECT_EQ(line(), 430u) << "ten steps in a second, the first one after half a second";
    up(true); /* short enough for a tap, but it has done its work */
    tick(3u);
    EXPECT_EQ(line(), 430u);
    press(UP_10);
    EXPECT_EQ(line(), 420u) << "the next one is a press again";
    tick(200u);
    EXPECT_EQ(line(), 420u) << "nobody holds it";
}

TEST_F(QuickLine, ItGoesOnOnlyWhenTheNumberIsOnTheScreen)
{
    open_rear();
    hold_down(DOWN_1);
    tick(HALF_SECOND + 1u);
    EXPECT_EQ(line(), 541u);
    camera.late = true;
    tick(1000u);
    EXPECT_LE(line(), 541u + 1u);
    const uint32_t shown = line();
    camera.late = false;
    tick(30u);
    EXPECT_GT(line(), shown);
}

TEST_F(QuickLine, AFingerThatLeavesTheButtonStopsIt)
{
    open_rear();
    for (const auto &[x, y] : {std::make_pair(x_of(DOWN_1, PLACES), QUICK_TOP + 20u), {x_of(DOWN_10, PLACES), QUICK_TOP - 20u}, {700u, QUICK_TOP + 20u}}) {
        hold_down(DOWN_10);
        tick(HALF_SECOND + 1u);
        const uint32_t now = line();
        EXPECT_GT(now, 540u);
        quick_touch_state.point = (quick_touch_state.point & ~0x7FFFFu) | y << 10 | x;
        tick(200u);
        EXPECT_EQ(line(), now);
        up(false);
        tick(2u);
    }
}

TEST_F(QuickLine, OnlyTheStepsGoOnByThemselves)
{
    open_rear();
    for (const uint32_t place : {BACK, MIDDLE}) {
        line_is(100u);
        tick(2u);
        hold_down(place);
        tick(300u);
        EXPECT_EQ(line(), 100u);
        EXPECT_EQ(row(), QUICK_LINE_NUMBER);
        up(false);
        tick(2u);
    }
}

TEST_F(QuickLine, AFingerFromBeforeTheRowMovesNothing)
{
    tick(2u);
    down(field(QUICK_AT_SYMBOL, QUICK_SYMBOL_LEFT + 9u, QUICK_SYMBOL_TOP + 9u));
    up(true);
    tick(2u);
    tap(1u, 7u);
    hold_down(DOWN_10);
    quick_row_state.row = QUICK_LINE_NUMBER; /* it changes below the finger */
    tick(300u);
    EXPECT_EQ(line(), 540u);
}

TEST_F(QuickLine, InTheViewfinderTheKeysDoTheSame)
{
    open_finder();
    EXPECT_EQ(camera.buttons, (Buttons{"Back", "Up 10", "Up 1", "Line 540", "Down 1", "Down 10"}));
    key(QUICK_KEY_SET);
    EXPECT_EQ(line(), 539u) << "the focus begins at Up 1";
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_SET);
    EXPECT_EQ(line(), 529u);
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_SET);
    EXPECT_EQ(row(), QUICK_WAVEFORM);
}

TEST_F(QuickLine, SetThatStaysDownGoesOnAndItsReleaseIsNoPress)
{
    open_finder();
    key(QUICK_KEY_LEFT);
    hold_set(HALF_SECOND + 11u);
    EXPECT_EQ(line(), 510u) << "three steps";
    EXPECT_EQ(camera.buttons.at(3), "Line 510") << "after the release";
    hold_set(10u);
    EXPECT_EQ(line(), 500u) << "a short press is one step";
}

TEST_F(QuickLine, SetGoesOnOnlyWhenTheNumberIsOnTheScreen)
{
    open_finder();
    camera.set_held = 1u;
    tick(HALF_SECOND + 1u);
    EXPECT_EQ(line(), 539u);
    EXPECT_EQ(camera.buttons.at(3), "Line 539");
    camera.late = true;
    tick(200u);
    EXPECT_GE(line(), 538u);
    camera.late = false;
    tick(30u);
    EXPECT_LT(line(), 538u);
}

/* Its release may be lost, so the row must not stay for ever */
TEST_F(QuickLine, WhileSetMovesTheLineTheRowStaysAndAtTheLastLineItClosesByItself)
{
    open_finder();
    line_is(200u);
    camera.set_held = 1u;
    tick(900u);
    EXPECT_EQ(row(), QUICK_LINE_NUMBER);
    EXPECT_GT(line(), 0u);
    tick(200u);
    EXPECT_EQ(line(), 0u);
    EXPECT_EQ(row(), QUICK_LINE_NUMBER);
    tick(400u);
    EXPECT_EQ(row(), QUICK_CLOSED) << "eight seconds without a step";
}

TEST_F(QuickLine, TheFirstSetCountsAfterARowThatClosedWhileSetMovedTheLine)
{
    for (const bool away : {false, true}) { /* closed; or only for a moment nothing to see, and let go then */
        begin(1080u);
        open_finder();
        camera.set_held = 1u;
        tick(HALF_SECOND + 6u);
        ASSERT_LT(line(), 540u);
        camera.live_picture = !away;
        camera.button = !away;
        tick();
        camera.set_held = 0u;
        if (away) {
            key(QUICK_KEY_SET);
            camera.live_picture = true;
            tick(2u);
            ASSERT_EQ(row(), QUICK_LINE_NUMBER);
            const uint32_t now = line();
            key(QUICK_KEY_SET);
            EXPECT_EQ(line(), now - 1u);
        } else {
            ASSERT_EQ(row(), QUICK_CLOSED);
            camera.button = true;
            tick(2u);
            key(QUICK_KEY_SET);
            EXPECT_EQ(row(), QUICK_WAVEFORM);
        }
    }
}

/* The hook keeps the release from Canon (quick_keys.c), so the row need not wait for it */
TEST_F(QuickLine, ARowClosesAtOnceAlsoWithAKeyThatIsHeld)
{
    for (const bool menu : {false, true}) { /* closed with the button; something of Canon's over the picture */
        begin(1080u);
        open_finder();
        camera.set_held = 1u;
        camera.button = !menu;
        camera.live_picture = !menu;
        tick(menu ? 24u : 1u);
        EXPECT_EQ(row(), menu ? QUICK_LINE_NUMBER : QUICK_CLOSED);
        tick();
        EXPECT_EQ(row(), QUICK_CLOSED);
    }
}

/* ---- the button that opens the row, as chosen in the menu ---- */

TEST_F(QuickLine, SetOrMagnifyOpensAndClosesTheRowWhenItWasChosenAndTheDofButtonDoesNothing)
{
    for (const auto &[display, button, code] : {std::make_tuple(REAR, VIDEO_BUTTON_SET, QUICK_CODE_SET), {FINDER, VIDEO_BUTTON_SET, QUICK_CODE_SET},
                                                {REAR, VIDEO_BUTTON_MAGNIFY, QUICK_CODE_MAGNIFY}, {FINDER, VIDEO_BUTTON_MAGNIFY, QUICK_CODE_MAGNIFY}}) {
        begin(1080u);
        camera.display = display;
        tick(2u);
        EXPECT_EQ(camera.hold_code, 0u) << "the keys are Canon's as long as nobody has chosen one";
        video_setting_choose(VIDEO_SET_QUICK_BUTTON, button);
        tick(2u);
        EXPECT_EQ(camera.hold_code, code);
        camera.button = true;
        tick(2u);
        EXPECT_EQ(row(), QUICK_CLOSED);
        camera.set_long = true;
        tick(2u);
        EXPECT_EQ(row(), QUICK_FIRST);
        camera.set_long = true;
        tick(2u);
        EXPECT_EQ(row(), QUICK_CLOSED);
    }
}

TEST_F(QuickLine, SetIsOnlyOursOverTheLivePicture)
{
    video_setting_choose(VIDEO_SET_QUICK_BUTTON, VIDEO_BUTTON_SET);
    camera.live_picture = false;
    tick(2u);
    EXPECT_EQ(camera.hold_code, 0u);
    camera.live_picture = true;
    scopes_state.hindered = SCOPES_PHOTOS;
    tick(2u);
    EXPECT_EQ(camera.hold_code, 0u);
    scopes_state.hindered = 0u;
    tick(2u);
    EXPECT_EQ(camera.hold_code, QUICK_CODE_SET);
}

TEST_F(QuickLine, InTheRowForTheLineAHeldSetStaysAKeyOfTheRow)
{
    video_setting_choose(VIDEO_SET_QUICK_BUTTON, VIDEO_BUTTON_SET);
    camera.display = FINDER;
    tick();
    camera.set_long = true;
    tick(2u);
    key(QUICK_KEY_SET);
    key(QUICK_KEY_SET);
    ASSERT_EQ(row(), QUICK_LINE_NUMBER);
    EXPECT_EQ(camera.hold_code, 0u);
    video_setting_choose(VIDEO_SET_QUICK_BUTTON, VIDEO_BUTTON_MAGNIFY);
    tick();
    EXPECT_EQ(camera.hold_code, QUICK_CODE_MAGNIFY) << "Magnify is no key of the row";
    video_setting_choose(VIDEO_SET_QUICK_BUTTON, VIDEO_BUTTON_SET);
    tick();
    hold_set(HALF_SECOND + 1u);
    EXPECT_EQ(line(), 539u);
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_LEFT);
    key(QUICK_KEY_SET); /* Back */
    EXPECT_EQ(row(), QUICK_WAVEFORM);
    EXPECT_EQ(camera.hold_code, QUICK_CODE_SET);
}

TEST_F(QuickLine, TheHintNamesTheButtonUntilTheRowHasBeenOpenedInTheViewfinder)
{
    tick(100u);
    EXPECT_EQ(camera.buttons, Buttons{""}) << "the rear screen has its symbol";
    camera.display = FINDER;
    tick(60u);
    EXPECT_EQ(camera.buttons, Buttons{"Hold the DOF button: scopes"});
    video_setting_choose(VIDEO_SET_QUICK_BUTTON, VIDEO_BUTTON_SET);
    tick(2u);
    EXPECT_EQ(camera.buttons, Buttons{"Hold SET: scopes"});
    canon_memory()[CANON_RECORDING_STATE] = 1u;
    tick(200u);
    EXPECT_EQ(camera.buttons, Buttons{}) << "never in a clip";
    canon_memory()[CANON_RECORDING_STATE] = 0u;
    tick(60u);
    EXPECT_EQ(camera.buttons, Buttons{"Hold SET: scopes"});
    camera.set_long = true;
    tick(2u);
    EXPECT_EQ(row(), QUICK_FIRST);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_QUICK_HINT), VIDEO_OFF);
    camera.set_long = true;
    tick(200u);
    EXPECT_EQ(row(), QUICK_CLOSED);
    EXPECT_EQ(camera.buttons, Buttons{});
}

TEST_F(QuickLine, OpenedOnTheRearScreenTheHintStays)
{
    camera.button = true;
    tick(2u);
    EXPECT_EQ(row(), QUICK_FIRST);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_QUICK_HINT), VIDEO_ON);
}

TEST_F(QuickLine, WhileRecordingTooAndWhileAPageOpensNot)
{
    canon_memory()[CANON_RECORDING_STATE] = 3u;
    open_rear();
    press(DOWN_1);
    EXPECT_EQ(line(), 541u);
    camera.page_open = 1u;
    press(DOWN_1);
    EXPECT_EQ(line(), 541u);
    camera.page_open = 0u;
    press(DOWN_1);
    EXPECT_EQ(line(), 542u);
}

TEST_F(QuickLine, TheLiveViewGoesAndTheRowWithIt)
{
    open_rear();
    hold_down(DOWN_1);
    tick(5u);
    camera.live_picture = false;
    tick(300u);
    EXPECT_EQ(line(), 540u);
    EXPECT_EQ(row(), QUICK_CLOSED);
    camera.live_picture = true;
    tick(300u);
    EXPECT_EQ(line(), 540u);
    EXPECT_EQ(row(), QUICK_CLOSED);
}

} // namespace
