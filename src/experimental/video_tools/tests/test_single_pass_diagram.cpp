// SPDX-License-Identifier: GPL-2.0-or-later
//
// The diagram in 8K from the choice in the menu to the screen: scopes.c, the scheduling in single_pass_diagram.c, the driver and the invented units. With
// signals that never come, come late, or are right again; with Canon changing the mode or the recording in the middle of a count. Each time: no rule of the
// camera is broken, everything goes back, and the diagram is there again without switching off.
// Real: single_pass_diagram.c, all files of a count, single_pass_map.c, single_pass_marks.c, scopes.c, scopes_plan.c, scopes_look.c, scopes_trace.c, the
// drivers of the unit, video_settings.c, video_rows.c, video_line.c, video_marker_numbers.c.
// Mocks: the door to the camera with the invented unit, the view, the display and what draws lines (support/single_pass_screen.h).
// Limits: the four signals of a count missing for ever, once and late, pictures of 338 and 360 lines, another mode at every thirteenth call of a count, a
// clip that begins in a count, a count that takes too long.
#include "support/single_pass_screen.h"
extern "C" {
#include "video_page.h"
}

namespace {
using namespace screen;
constexpr U Start = 20, OneSecond = 50, Pause = SINGLE_PASS_PAUSE + 30;

class SmallPicture : public ::testing::Test {
protected:
    Screen screen;
    invented::Camera &camera = screen.camera;

    void begin() { ASSERT_NE(screen.ticks_to_map(Start), 0u) << std::hex << single_pass_diagram_state.why << " " << screen.faults(); }
    void at_rest()
    {
        for (U i = 0; i < 400 && single_pass_diagram_state.state == SINGLE_PASS_CLOSING; i++)
            screen.tick();
        camera.rest_check();
        EXPECT_EQ(screen.faults(), "");
        EXPECT_TRUE(single_pass_may_replace_receiver(invented::OwnReceiver)) << "nothing of a count is open";
    }
    // Something was wrong for a long time and is right now
    void comes_back(U most = Pause)
    {
        EXPECT_NE(screen.ticks_to_map(most), 0u) << std::hex << single_pass_diagram_state.why;
        EXPECT_TRUE(screen.visible);
        EXPECT_EQ(scopes_state.trouble, 0u);
        at_rest();
    }
};

TEST_F(SmallPicture, ComesSoonAndThenTwelveTimesASecond)
{
    begin();
    const size_t before = screen.shown.size();
    screen.tick(100);
    EXPECT_EQ(screen.shown.size() - before, 100u / SINGLE_PASS_EVERY);
    EXPECT_TRUE(screen.visible && scopes_state.expected && !scopes_state.trouble);
    for (size_t i = 1; i < screen.shown.size(); i++)
        EXPECT_NE(screen.shown[i], screen.shown[i - 1]) << "a map on the screen is never written";
    at_rest();
}

TEST_F(SmallPicture, NothingIsCountedWithoutAWish)
{
    screen.choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    screen.choose(VIDEO_SET_SCOPE_FINDER, VIDEO_OFF);
    screen.tick(OneSecond);
    EXPECT_EQ(camera.touches, 0u);
    screen.choose(VIDEO_SET_SCOPE_REAR, VIDEO_ON);
    begin();
    screen.view = SCOPES_MAY_OPEN; // Canon's menu
    screen.tick();
    EXPECT_FALSE(screen.visible);
    const U touches = camera.touches;
    screen.tick(OneSecond);
    EXPECT_EQ(camera.touches, touches);
    EXPECT_FALSE(scopes_state.expected);
    screen.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;
    comes_back(Start);
}

// An image for several firmwares on one whose numbers for a count are not known: nothing of a count happens, in any mode, for any wish
TEST_F(SmallPicture, NothingIsUsedOnAFirmwareWithoutTheNumbers)
{
    camera.known = false;
    for (U path : {TwoOutputs, OneOutput, Closed, TwoOutputs})
        for (U kind : {0u, 1u}) {
            canon_memory()[CANON_LIVE_PATH] = path;
            screen.choose(VIDEO_SET_SCOPE_KIND, kind);
            screen.tick(2 * OneSecond);
        }
    EXPECT_EQ(camera.calls, 0u);
    EXPECT_EQ(camera.touches, 0u);
    EXPECT_FALSE(screen.visible || single_pass_diagram_state.here || single_pass_diagram_state.maps);
    camera.known = true; // the same with the numbers
    begin();
}

TEST_F(SmallPicture, HasEveryTypeAndEveryGain)
{
    std::set<Map> seen;
    U number = 0;
    screen.choose(VIDEO_SET_WAVEFORM_LEVEL, 3); // 45 %: the levels of the spot are in each window
    for (U vector : {0u, 1u})
        for (U type = 0; type <= (vector ? U(VIDEO_VECTOR_SPOT) : U(VIDEO_TYPE_YPBPR)); type++)
            for (U gain = 0; gain <= (vector ? 0u : U(VIDEO_GAIN_FOUR)); gain++) {
                SCOPED_TRACE(::testing::Message() << vector << " type " << type << " gain " << gain);
                screen.choose(VIDEO_SET_SCOPE_KIND, vector);
                screen.choose(vector ? VIDEO_SET_VECTOR_TYPE : VIDEO_SET_WAVEFORM_TYPE, type);
                screen.choose(VIDEO_SET_WAVEFORM_GAIN, gain);
                begin();
                seen.insert(screen.maps[screen.shown.back()]);
                const bool spot = vector ? type == VIDEO_VECTOR_SPOT : type == VIDEO_TYPE_SPOT;
                U red = 0;
                for (U i = 0; i < 512 * 128; i++)
                    red += screen.cell(i) >> 2 == SCOPES_CELL_SECOND;
                EXPECT_EQ(red > 0, spot);
                // The invented unit counts a parade as a pattern that does not know a window
                number += vector || type < VIDEO_TYPE_RGB || !gain;
            }
    EXPECT_EQ(seen.size(), number) << "each looks different";
    at_rest();
}

// Select Line: each column has its level in one row, and that of a dark line is another one
TEST_F(SmallPicture, SelectLineShowsThatLineAlone)
{
    screen.type(VIDEO_TYPE_ONE_LINE);
    for (U line : {0u, 100u, 359u}) {
        std::fill(camera.picture.begin(), camera.picture.end(), uint8_t(0));
        for (U x = 0; x < 640; x++)
            camera.picture[(line * 640 + x) * 2 + 1] = 200;
        video_line_choose((line * 65536 + 180) / 360);
        video_settings_use();
        begin();
        for (U column = 0; column < 512; column += 73) {
            EXPECT_EQ(screen.count(column, 127 - 100), SINGLE_PASS_COUNT_MOST) << line;
            EXPECT_EQ(screen.count(column, 127), 0u);
        }
    }
}

// The number of lines is not known before: 338 in a movie of 17:9
TEST_F(SmallPicture, FindsTheHeightOfThePicture)
{
    camera.picture.resize(640 * 2 * 338);
    ASSERT_NE(screen.ticks_to_map(2 * Start), 0u);
    EXPECT_EQ(single_pass_diagram_state.lines, 338u);
    EXPECT_TRUE(screen.visible);
    at_rest();
}

/* ---- signals ---- */

struct Signal {
    const char *name;
    U invented::Camera::*when;
    U late;                               // longer than usual, but within its limit
};
class LostSignal : public SmallPicture, public ::testing::WithParamInterface<Signal> {};

// For ever: after a second the old diagram goes away and the menu says so. Meanwhile the units are left alone for most of the time
TEST_P(LostSignal, MissingForEverAndThenRightAgain)
{
    begin();
    const U good = camera.*GetParam().when;
    camera.*GetParam().when = Never;
    screen.tick(OneSecond + 5);
    EXPECT_FALSE(screen.visible);
    EXPECT_EQ(scopes_state.trouble, U(SCOPES_FAULTY));
    EXPECT_FALSE(scopes_state.expected) << "Canon's histogram may come back";
    EXPECT_NE(single_pass_diagram_state.why, 0u);
    screen.tick(20 * OneSecond);
    EXPECT_EQ(screen.faults(), "") << GetParam().name;
    camera.*GetParam().when = good;
    comes_back(4 * Pause);
}

TEST_P(LostSignal, LateAndThenInTime)
{
    begin();
    const U good = camera.*GetParam().when;
    camera.*GetParam().when = GetParam().late;
    screen.tick(OneSecond + 10);
    EXPECT_TRUE(screen.visible) << "late is not lost";
    EXPECT_EQ(screen.faults(), "");
    camera.*GetParam().when = good;
    comes_back(Pause);
}

// Once: the diagram stays on the screen, and the next one follows in less than a second
TEST_P(LostSignal, MissingOnce)
{
    begin();
    const U good = camera.*GetParam().when;
    camera.*GetParam().when = Never;
    screen.tick(SINGLE_PASS_EVERY);
    camera.*GetParam().when = good;
    screen.tick(OneSecond - 10);
    EXPECT_TRUE(screen.visible) << std::hex << single_pass_diagram_state.why;
    comes_back(Start);
}

INSTANTIATE_TEST_SUITE_P(Each, LostSignal,
                         ::testing::Values(Signal{"the memory", &invented::Camera::grant_after, 90000}, Signal{"the emptied counter", &invented::Camera::empty_end, 1500},
                                           Signal{"the reader", &invented::Camera::reader_end, 4000}, Signal{"the writer", &invented::Camera::writer_end, 4500}));

/* ---- Canon does something else ---- */

// Another movie mode at any moment of a count: the diagram goes, nothing stays open, and Canon finds the counter as it must be
TEST_F(SmallPicture, AnotherModeInTheMiddleOfACount)
{
    begin();
    const U before = camera.calls;
    screen.tick(SINGLE_PASS_EVERY);                                 // one count
    const U all = camera.calls - before;
    ASSERT_GT(all, 100u);
    for (U at = 1; at <= all; at += 13) {
        SCOPED_TRACE(at);
        camera.at_call[camera.calls + at] = [&] {
            canon_memory()[CANON_LIVE_PATH] = Closed;
            single_pass_diagram_stop();
            camera.calm.live_view.state = 0;
        };
        screen.tick(SINGLE_PASS_EVERY + 1);
        ASSERT_EQ(canon_memory()[CANON_LIVE_PATH], Closed);
        EXPECT_FALSE(screen.visible);
        EXPECT_EQ(single_pass_diagram_state.here, 0u);
        at_rest();
        screen.tick(3);
        canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
        camera.calm.live_view.state = LIVE_VIEW_STANDBY;
        ASSERT_NE(screen.ticks_to_map(2 * Start), 0u) << std::hex << single_pass_diagram_state.why;
    }
}

// Playback and back in 8K MP4: Canon closes the live view and opens it again, and neither the hook nor the number of openings says so. Whatever moment of
// a count it is, the looks see it: nothing stays open, and the diagram comes again
TEST_F(SmallPicture, ViewClosedAndOpenAgainWithTheCounterUnchanged)
{
    const U all = invented::usual().calls;
    begin();
    const U asked = scopes_opening.asked;
    for (U at = 1; at <= all; at += 13) {
        SCOPED_TRACE(at);
        camera.at_call[camera.calls + at] = [&] { camera.calm.live_view.state = 0; };
        screen.tick(SINGLE_PASS_EVERY + 1);
        const size_t before = screen.shown.size();
        screen.tick(OneSecond + 5);
        EXPECT_EQ(screen.shown.size(), before) << "closed: nothing is counted";
        EXPECT_FALSE(screen.visible) << "not even when Canon's pages do not say that this is playback";
        at_rest();
        camera.calm.live_view.state = LIVE_VIEW_STANDBY;
        ++camera.calm.live_path.number;
        comes_back(4 * Pause);
        ASSERT_EQ(single_pass_diagram_state.stop, 0u);
        ASSERT_EQ(scopes_opening.asked, asked);
    }
}

// The same so fast that no look sees it closed: the first count does not trust the look of the live view before
TEST_F(SmallPicture, AnotherLiveViewBetweenTwoCountsIsLookedAtAnew)
{
    begin();
    const U asked = scopes_opening.asked;
    for (bool entry : {true, false}) {
        SCOPED_TRACE(entry);
        const size_t before = screen.shown.size();
        if (entry)
            camera.calm.live_path.entry += 0x40;
        else
            ++camera.calm.live_path.number;
        screen.tick(SINGLE_PASS_EVERY);
        EXPECT_EQ(screen.shown.size(), before);
        EXPECT_EQ(single_pass_diagram_state.why, SINGLE_PASS_WHY_COUNT | U(PASS_REFUSED_NOT_FREE) | U(PASS_WHY_CHANGED) << 16);
        comes_back(Start);
        EXPECT_EQ(scopes_opening.asked, asked);
    }
}

// What was found out about the speed of one live view is not kept for the next
TEST_F(SmallPicture, FineAgainAfterPlayback)
{
    begin();
    single_pass_diagram_state.narrow = 1;
    screen.view = SCOPES_MAY_OPEN;
    screen.tick();
    screen.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;
    comes_back(Start);
    EXPECT_FALSE(single_pass_diagram_state.narrow);
}

// Then the unit is open, and the usual way takes over
TEST_F(SmallPicture, ALiveViewWithTheUnitIsNotTouched)
{
    begin();
    canon_memory()[CANON_LIVE_PATH] = OneOutput;
    canon_memory()[CANON_LIVE_UNITS + 8] = UnitOpen;
    scopes_opening.asked = scopes_opening.given = 1;
    screen.tick();
    EXPECT_FALSE(screen.visible);
    const U touches = camera.touches;
    screen.tick(OneSecond);
    EXPECT_EQ(camera.touches, touches);
    EXPECT_NE(scopes_state.state, U(SCOPES_CLOSED));
    canon_memory()[CANON_LIVE_UNITS + 8] = 0;
    canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
    comes_back(Start);
    EXPECT_EQ(scopes_state.state, U(SCOPES_CLOSED));
}

// The look begins anew with the clip and again behind it. The diagram stays on the screen
TEST_F(SmallPicture, FromStandbyIntoAClipAndBack)
{
    begin();
    for (U clip : {1u, 0u, 1u, 0u}) {
        camera.at_call[camera.calls + 30] = [&, clip] {
            canon_memory()[CANON_RECORDING_STATE] = clip;
            camera.calm.live_view.state = clip ? LIVE_VIEW_CLIP : LIVE_VIEW_STANDBY;
        };
        const size_t before = screen.shown.size();
        for (U i = 0; i < OneSecond; i++) {
            screen.tick();
            EXPECT_TRUE(screen.visible);
        }
        EXPECT_GT(screen.shown.size(), before + 6);
        at_rest();
    }
}

// Canon needs a part of the way at any moment. It has it at once, and gives it back later
TEST_F(SmallPicture, CanonTakesTheReaderAndGivesItBack)
{
    begin();
    const pass_look calm = camera.calm;
    camera.calm.view.drive_mode = 0x2F; // no word that a count knows
    camera.calm.memory.waiting = 1;
    screen.tick(3 * OneSecond);
    EXPECT_FALSE(screen.visible);
    EXPECT_EQ(screen.faults(), "");
    EXPECT_EQ(single_pass_diagram_state.why & 0xF00, U(SINGLE_PASS_WHY_CHECK));
    camera.calm = calm;
    comes_back(Pause);
}

// A unit writes over a border of the borrowed memory: that diagram is never shown, and the next one is good
TEST_F(SmallPicture, ASpoiledCountIsNotShown)
{
    begin();
    const size_t before = screen.shown.size();
    camera.at_start = [&] { camera.area[0] ^= 1; };
    screen.tick(SINGLE_PASS_EVERY);
    EXPECT_EQ(screen.shown.size(), before);
    EXPECT_EQ(single_pass_diagram_state.why, SINGLE_PASS_WHY_SPOILED | U(PASS_PART_BORDER_FIRST));
    camera.at_start = {};
    comes_back(Start);
}

// A reader that neither ends nor confirms its stop is all that stays open. After three seconds the menu says what helps. In a movie mode with one output Canon's
// own unit makes the diagram, and it does not need this reader: the hook lets it open, and the sentence is not shown. For ever, and then the reader answers
TEST_F(SmallPicture, AReaderThatNeverAnswers)
{
    begin();
    const U end = camera.reader_end, answer = camera.reader_answer;
    camera.reader_end = camera.reader_answer = Never;
    screen.tick(2 * OneSecond);
    EXPECT_EQ(scopes_state.trouble, U(SCOPES_FAULTY)) << "it may still answer";
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_REAR), nullptr);
    screen.tick(2 * OneSecond);
    const U left = PASS_OPEN_READER | PASS_OPEN_RECEIVERS | PASS_OPEN_POWER;
    EXPECT_EQ(single_pass_diagram_state.open, left);
    EXPECT_FALSE(camera.area_ours || camera.locked) << "Canon has its memory";
    EXPECT_EQ(scopes_state.trouble, U(SCOPES_HELD));
    EXPECT_EQ(scopes_state.seen_row[0] >> 16, left) << "the row in the log says what is open";
    EXPECT_EQ(scopes_state.seen_row[0] >> 8 & 0xFF, single_pass_diagram_state.result);
    EXPECT_NE(single_pass_diagram_state.result, 0u);
    screen.view = SCOPES_MAY_OPEN;                                  // Canon's menu
    screen.tick(OneSecond);
    EXPECT_STREQ(video_row_grey(VIDEO_SET_SCOPE_REAR), "Switch the camera off and on to use this function.");
    EXPECT_STREQ(video_row_grey(VIDEO_SET_SCOPE_FINDER), "Switch the camera off and on to use this function.");
    screen.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;

    canon_memory()[CANON_LIVE_PATH] = OneOutput;
    const U touches = camera.touches;
    screen.tick(OneSecond);
    EXPECT_TRUE(single_pass_may_replace_receiver(invented::OwnReceiver)) << "Canon's own waveform may open";
    EXPECT_NE(scopes_state.trouble, U(SCOPES_HELD));
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_REAR), nullptr);
    camera.calm.outputs.units_in_use = UnitOpen;                    // it has opened
    screen.tick(OneSecond);
    EXPECT_EQ(single_pass_diagram_state.open, left);
    EXPECT_EQ(screen.faults(), "");
    EXPECT_GE(camera.touches, touches);
    camera.calm.outputs.units_in_use = 0;

    canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
    screen.tick(OneSecond);
    EXPECT_EQ(scopes_state.trouble, U(SCOPES_HELD));
    camera.reader_end = end;
    camera.reader_answer = answer;
    camera.event_add(1, PASS_RECEIVER_READER_ANSWER);
    comes_back(4 * Pause);
    EXPECT_EQ(single_pass_diagram_state.open, 0u);
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_REAR), nullptr);
}

// Canon's answer about the memory is given up as lost and comes after all, while nobody wants a diagram: in playback, in a menu, in another movie mode. The
// memory goes back at the next tick
TEST_F(SmallPicture, TheMemoryComesLongAfterwards)
{
    const std::vector<std::function<void()>> places = {
        [&] { screen.choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF), screen.choose(VIDEO_SET_SCOPE_FINDER, VIDEO_OFF); },
        [&] { screen.view = SCOPES_MAY_OPEN; }, [&] { canon_memory()[CANON_LIVE_PATH] = OneOutput; }, [&] { canon_memory()[CANON_LIVE_PATH] = Closed; }
    };
    for (const auto &go : places) {
        begin();
        const U good = camera.grant_after;
        camera.grant_after = Never;
        screen.tick(SINGLE_PASS_EVERY + 1);
        go();
        ASSERT_TRUE(camera.question_out);
        camera.calm.memory.waiting = U(0) - 1;                      // it stands in no list of Canon's any more
        screen.tick(15 * OneSecond);
        ASSERT_TRUE(camera.question_out && !camera.area_ours);
        EXPECT_NE(single_pass_diagram_state.state, U(SINGLE_PASS_CLOSING)) << "given up as lost";
        camera.calm.memory.waiting = 0;
        camera.grant_after = good;
        screen.tick(2);
        EXPECT_FALSE(camera.area_ours) << "given back at once";
        EXPECT_EQ(screen.faults(), "");
        screen.view = SCOPES_MAY_OPEN | SCOPES_VISIBLE;
        canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
        screen.choose(VIDEO_SET_SCOPE_REAR, VIDEO_ON), screen.choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
        comes_back(4 * Pause);
    }
}

TEST_F(SmallPicture, TheScreenSaysWhyInTheLog)
{
    camera.calm.memory.display = 2; // 4K over HDMI
    screen.tick(OneSecond);
    EXPECT_EQ(scopes_state.seen_row[1], single_pass_diagram_state.why);
    EXPECT_EQ(scopes_state.seen_row[1] & 0xFF, U(PASS_WHY_HDMI));
    EXPECT_NE(scopes_state.seen_row[2], 0u) << "which word";
    EXPECT_EQ(scopes_state.seen_row[3], 2u) << "and what it held";
}

/* ---- how fine ---- */

TEST_F(SmallPicture, FewerColumnsWhenACountTakesTooLong)
{
    begin();
    camera.reader_end = 5300;
    camera.writer_end = 5400;
    screen.tick(2 * SINGLE_PASS_EVERY);
    EXPECT_FALSE(single_pass_diagram_state.narrow) << "twice is chance";
    screen.tick(SINGLE_PASS_EVERY);
    EXPECT_TRUE(single_pass_diagram_state.narrow);
    camera.reader_end = invented::ReaderEnd;
    camera.writer_end = invented::WriterEnd;
    screen.tick(OneSecond);
    EXPECT_TRUE(single_pass_diagram_state.narrow) << "as long as this live view lasts";
    canon_memory()[CANON_LIVE_PATH] = Closed;
    screen.tick();
    canon_memory()[CANON_LIVE_PATH] = TwoOutputs;
    comes_back(Start);
    EXPECT_FALSE(single_pass_diagram_state.narrow);
}

TEST_F(SmallPicture, ALongCountNowAndThenDoesNoHarm)
{
    begin();
    for (U i = 0; i < 4; i++) {
        camera.reader_end = 5300;
        camera.writer_end = 5400;
        screen.tick(SINGLE_PASS_EVERY);
        EXPECT_GT(single_pass_diagram_state.held_us, SINGLE_PASS_LONG_US);
        camera.reader_end = invented::ReaderEnd;
        camera.writer_end = invented::WriterEnd;
        screen.tick(SINGLE_PASS_LONG_WORTH * SINGLE_PASS_EVERY);
        EXPECT_FALSE(single_pass_diagram_state.narrow);
        EXPECT_TRUE(screen.visible);
    }
    EXPECT_EQ(screen.faults(), "");
}
} // namespace
