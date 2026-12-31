/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The quick row over the live picture as a whole (quick_row.c with all files of the row, the real settings and the real plan of the diagram): when it is
 * there, what each button does, what a finger and the keys do, and that no press or touch is torn between R Mod and Canon.
 * Which finger, which key and which button in detail: test_quick_touch.cpp, test_quick_keys.cpp, test_quick_row_items.cpp, test_quick_drag.cpp.
 * Real: all C files of the row, the dialog over the live picture, the settings and the plan of the diagram. Mocks: Canon's window system, keys and touches,
 * and what is seen (support/live_screen.h). Limits: the first and the last step of each button and one beside it; 24 and 25 ticks away from the live picture,
 * 400 without a key, 100 and 400 that the row waits for a release; each type at which the focus can begin. */
#include "support/live_screen.h"

using ::testing::_;
using ::testing::Each;
using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::InSequence;
using ::testing::IsEmpty;
using ::testing::Contains;

namespace {

using Names = std::vector<std::string>;
using Answers = std::vector<uint32_t>;
constexpr uint32_t REAR = VIDEO_SET_SCOPE_REAR, FINDER = VIDEO_SET_SCOPE_FINDER, KIND = VIDEO_SET_SCOPE_KIND;
constexpr uint32_t ON = VIDEO_ON, OFF = VIDEO_OFF, SECOND = LiveScreen::SECOND;
/* The joystick (free, eight directions, pressed) and SET as Canon's codes, and the two steps of a dial as events of the dialog */
constexpr uint32_t STICK_FREE = 118u, STICK_UP = 119u, STICK_UP_RIGHT = 120u, STICK_UP_LEFT = 121u, STICK_RIGHT = 122u, STICK_LEFT = 123u, STICK_DOWN = 126u, PRESSED = 127u;
constexpr uint32_t SET = QUICK_CODE_SET, SET_FREE = SET + 1u, RIGHT = 0x81Cu, LEFT = 0x81Du;
constexpr uint32_t TOP_RIGHT = 0x820u, TOP_LEFT = 0x821u, MAIN_RIGHT = 0x825u, MAIN_LEFT = 0x824u; /* quick control dial 2, and the main dial, which counts the other way round */
constexpr uint32_t OVER = 61u, ANOTHER_MODE = 0x2001u;
constexpr Spot OFF_BUTTON = {140u, 390u}; /* on "WFM Off" */
const Names FIRST = {"WFM Off", "Waveform", "Vectorscope", "Marks", "Place Locked", "< Left", "Size Normal", "Menu"};
const Names FIRST_FINDER = {"WFM Off", "Waveform", "Vectorscope", "Marks", "< Left", "Size Normal", "Menu"};

Names with_close(Names names)
{
    names.insert(names.begin(), "Close");
    return names;
}

class QuickRow : public ::testing::Test {
protected:
    /* A new camera with the row as it is after the start */
    void again()
    {
        cam.reset();
        cam = std::make_unique<LiveScreen>();
    }
    void SetUp() override { again(); }
    void expect_choices(const std::vector<std::pair<uint32_t, uint32_t>> &want)
    {
        for (const auto &c : want)
            EXPECT_EQ(cam->chosen(c.first), c.second) << "setting " << c.first;
    }
    std::unique_ptr<LiveScreen> cam;
};

/* ---- the row and its buttons ---- */
TEST_F(QuickRow, ClosedItIsOneFieldThatIsDrawnOnce)
{
    cam->settle();
    EXPECT_THAT(cam->buttons(), ElementsAre("Scope"));
    EXPECT_EQ(cam->button("Scope").at, (Place{488u, 422u, 73u, 54u}));
    EXPECT_EQ(cam->button("Scope").colour, +LiveScreen::USUAL);
    EXPECT_EQ(cam->there()->display, 0u);
    cam->tick(3000u);
    EXPECT_EQ(cam->made, 1u);
}

TEST_F(QuickRow, ATapOnTheSymbolOpensItAndClosesIt)
{
    EXPECT_THAT(cam->open().buttons(), ElementsAreArray(with_close(FIRST)));
    EXPECT_THAT(cam->bright(), ElementsAre("Waveform", "Marks"));
    EXPECT_THAT(cam->press({"Close"}).buttons(), ElementsAre("Scope"));
}

TEST_F(QuickRow, EachPressStandsInTheLog)
{
    cam->open();
    InSequence order;
    EXPECT_CALL(cam->canon, log(QUICK_VECT, _, _)).WillOnce([](uint32_t, uint32_t look, uint32_t contact) {
        EXPECT_EQ(look & (LOOK_ROW | LOOK_ON | LOOK_VECTOR), QUICK_FIRST | LOOK_ON);
        EXPECT_EQ(QUICK_CONTACT_AREA(contact), +QUICK_AT_ROW);
    });
    EXPECT_CALL(cam->canon, log(QUICK_OFF, _, _));
    cam->press({"Vectorscope", "WFM Off"});
}

TEST_F(QuickRow, OffAndOnAgainKeepsTheKind)
{
    cam->open().press({"Vectorscope", "WFM Off"});
    expect_choices({{REAR, OFF}, {KIND, 1u}});
    EXPECT_THAT(cam->bright(), ElementsAre("WFM Off", "Marks"));
    EXPECT_THAT(cam->buttons(), ElementsAre("Close", "WFM Off", "Waveform", "Vectorscope", "Marks", "Menu")) << "no diagram: no place, side and size";
    cam->press({"Vectorscope"});
    expect_choices({{REAR, ON}, {KIND, 1u}});
    EXPECT_THAT(cam->bright(), ElementsAre("Vectorscope", "Marks"));
    cam->press({"Waveform"});
    expect_choices({{REAR, ON}, {KIND, 0u}});
}

TEST_F(QuickRow, SideAndMarks)
{
    cam->open().press({"< Left", "Marks"});
    expect_choices({{VIDEO_SET_WAVEFORM_SIDE, 1u}, {VIDEO_SET_MARKERS, 2u /* the viewfinder keeps its own */}});
    EXPECT_THAT(cam->bright(), ElementsAre("Waveform"));
    cam->press({"Right >", "Marks"});
    expect_choices({{VIDEO_SET_WAVEFORM_SIDE, 0u}, {VIDEO_SET_MARKERS, VIDEO_SHOW_BOTH}});
    cam->press({"Vectorscope", "< Left"});
    expect_choices({{VIDEO_SET_VECTOR_SIDE, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 0u}});
}

/* The card can be ready later than the row. The button is that of the rear screen, so for the viewfinder the file still counts */
TEST_F(QuickRow, MarksBeforeTheFileIsReadLeavesTheViewfinderToTheFile)
{
    const std::pair<uint32_t, uint32_t> files[] = {{0u, 0u}, {1u, 3u}, {2u, 0u}, {2u, 2u}, {3u, 4u}, {3u, 1u}}; /* the lines before; the byte of the file */
    const uint32_t finder_in_file[] = {2u, 2u, 0u, 0u, 2u}; /* by the byte: never chosen, both, off, rear screen, viewfinder */
    for (const auto &[presses, byte] : files) {
        SCOPED_TRACE(::testing::Message() << presses << " presses, byte " << byte);
        again();
        cam->open();
        for (uint32_t i = 0u; i < presses; ++i)
            cam->press({"Marks"});
        uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
        words[1u + VIDEO_SET_MARKERS / 4u] = byte << 8u * (VIDEO_SET_MARKERS % 4u);
        video_settings_from_file(words);
        const uint32_t rear = presses ? presses % 2u == 0u : 1u; /* they are on at the start */
        expect_choices({{VIDEO_SET_MARKERS, rear | finder_in_file[byte]}});
        cam->press({"Marks"});
        expect_choices({{VIDEO_SET_MARKERS, (rear ^ 1u) | finder_in_file[byte]}});
    }
}

/* The size stands in the first row, the gain in the row of each diagram, and none of them changes another */
TEST_F(QuickRow, SizeAndGainGoRoundAndEachDiagramHasItsOwn)
{
    cam->open();
    const struct {
        const char *diagram;
        uint32_t size, gain;
    } diagrams[] = {{"Waveform", VIDEO_SET_WAVEFORM_SIZE, VIDEO_SET_WAVEFORM_GAIN}, {"Vectorscope", VIDEO_SET_VECTOR_SIZE, VIDEO_SET_VECTOR_GAIN}};
    for (const auto &d : diagrams) {
        SCOPED_TRACE(d.diagram);
        if (d.size == VIDEO_SET_VECTOR_SIZE)
            cam->press({d.diagram});
        const auto expect_only = [&](uint32_t setting, uint32_t value) {
            for (const auto &any : diagrams)
                expect_choices({{any.size, any.size == setting ? value : 0u}, {any.gain, any.gain == setting ? value : 0u}});
        };
        for (const auto &step : {std::pair<const char *, uint32_t>{"Size Normal", 1u}, {"Size 2x", 2u}, {"Fullscreen", 0u}}) {
            cam->press({step.first});
            expect_only(d.size, step.second);
        }
        cam->press({d.diagram});
        for (const auto &step : {std::pair<const char *, uint32_t>{"Gain 1x", 1u}, {"Gain 2x", 2u}, {"Gain 4x", 0u}}) {
            cam->press({step.first});
            expect_only(d.gain, step.second);
        }
        cam->press({"Back"});
    }
}

/* Its cells would be eight times as large, and nobody has seen the display do that */
TEST_F(QuickRow, ALargerVectorscopeHasNoGainOfFourAndWithThatGainThereIsOneSize)
{
    cam->open().press({"Vectorscope", "Size Normal", "Vectorscope", "Gain 1x", "Gain 2x"});
    expect_choices({{VIDEO_SET_VECTOR_SIZE, 1u}, {VIDEO_SET_VECTOR_GAIN, 0u}});
    cam->press({"Back", "Size 2x", "Fullscreen", "Vectorscope", "Gain 1x", "Gain 2x", "Back"});
    expect_choices({{VIDEO_SET_VECTOR_SIZE, 0u}, {VIDEO_SET_VECTOR_GAIN, VIDEO_GAIN_FOUR}});
    EXPECT_THAT(cam->buttons(), ElementsAre("Close", "WFM Off", "Waveform", "Vectorscope", "Marks", "Place Locked", "< Left", "Menu"));
    cam->press({"Vectorscope", "Gain 4x", "Back", "Size Normal"});
    expect_choices({{VIDEO_SET_VECTOR_SIZE, 1u}, {VIDEO_SET_VECTOR_GAIN, 0u}});
}

TEST_F(QuickRow, FullscreenHasNeitherSideNorLock)
{
    cam->open().press({"Place Locked", "Size Normal", "Size 2x"});
    EXPECT_THAT(cam->buttons(), ElementsAre("Close", "WFM Off", "Waveform", "Vectorscope", "Marks", "Fullscreen", "Menu"));
    cam->press({"Fullscreen"});
    EXPECT_TRUE(cam->has("Place Locked")) << "and locked again";
}

TEST_F(QuickRow, ADiagramPressedAgainOpensItsOwnRow)
{
    cam->open().press({"Waveform"});
    EXPECT_THAT(cam->buttons(), ElementsAre("Close", "Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 1x", "Menu"));
    EXPECT_THAT(cam->bright(), ElementsAre("Line"));
    uint32_t type = 0u;
    for (const char *const words : {"Line", "Line +Spot", "Select Line", "RGB", "YPbPr"}) {
        cam->press({words});
        expect_choices({{VIDEO_SET_WAVEFORM_TYPE, type++}});
        EXPECT_THAT(cam->bright(), ElementsAre(words));
    }
    cam->press({"Back", "Vectorscope", "Vectorscope"});
    EXPECT_THAT(cam->buttons(), ElementsAre("Close", "Back", "Normal", "Spot", "Lines", "Gain 1x", "Menu"));
    EXPECT_THAT(cam->bright(), ElementsAre("Normal", "Lines"));
    cam->press({"Lines"});
    expect_choices({{VIDEO_SET_VECTOR_SCALE, OFF}});
    for (const auto &step : {std::pair<const char *, uint32_t>{"Spot", 1u}, {"Normal", 0u}}) {
        cam->press({step.first});
        expect_choices({{VIDEO_SET_VECTOR_TYPE, step.second}});
        EXPECT_THAT(cam->bright(), ElementsAre(step.first));
    }
    cam->press({"Lines", "Back"});
    expect_choices({{VIDEO_SET_VECTOR_SCALE, ON}});
    EXPECT_THAT(cam->bright(), Contains("Vectorscope"));
}

/* ---- the edges of the buttons: seven in the lower line from x = 104 on, the eighth above the last one, each 72 x 52 ---- */
TEST_F(QuickRow, EachButtonReachesFromItsFirstStepToItsLast)
{
    for (uint32_t place = 0u; place < 8u; ++place) {
        const uint32_t left = place < 7u ? 104u + 72u * place : 536u, top = place < 7u ? 368u : 316u;
        for (const Spot &at : {Spot{left, top}, {left + 71u, top}, {left, top + 51u}, {left + 71u, top + 51u}}) {
            again();
            cam->open();
            const uint32_t button = quick_row_button(quick_row_state.live.drawn[1], place);
            EXPECT_CALL(cam->canon, log(button, _, _));
            EXPECT_EQ(cam->tap(at), (Answers{1u, 1u})) << at.x << "," << at.y;
        }
    }
}

TEST_F(QuickRow, OneStepBesideTheButtonsIsCanons)
{
    cam->open();
    EXPECT_CALL(cam->canon, log(_, _, _)).Times(0);
    for (const Spot &at : {Spot{103u, 390u}, {608u, 390u}, {120u, 367u}, {120u, 420u}, {535u, 340u}, {608u, 340u}, {550u, 315u}})
        EXPECT_EQ(cam->tap(at), (Answers{0u, 0u})) << at.x << "," << at.y;
}

TEST_F(QuickRow, TheSymbolReachesFromItsFirstStepToItsLast)
{
    for (const auto &[at, ours] : {std::pair<Spot, uint32_t>{{488u, 420u}, 1u}, {{559u, 420u}, 1u}, {{488u, 475u}, 1u}, {{559u, 475u}, 1u},
                                   {{487u, 440u}, 0u}, {{560u, 440u}, 0u}, {{500u, 419u}, 0u}, {{500u, 476u}, 0u}}) {
        again();
        cam->settle();
        EXPECT_EQ(cam->tap(at), Answers(2u, ours)) << at.x << "," << at.y;
        EXPECT_EQ(cam->has("Close"), ours == 1u) << at.x << "," << at.y;
    }
}

/* ---- the black ground ---- */
TEST_F(QuickRow, AGroundOnlyWhereADiagramCanLieUnderTheRow)
{
    cam->open();
    EXPECT_THAT(cam->there()->grounds, IsEmpty());
    EXPECT_EQ(cam->button("WFM Off").colour, +LiveScreen::USUAL);
    cam->press({"Size Normal"});
    EXPECT_EQ(cam->there()->grounds.size(), 3u);
    EXPECT_EQ(cam->button("WFM Off").colour, +LiveScreen::SOLID);
    EXPECT_EQ(cam->button("Waveform").colour, +LiveScreen::BRIGHT);
    cam->press({"WFM Off"});
    EXPECT_THAT(cam->there()->grounds, IsEmpty()) << "no diagram";
    cam->press({"Close"});
    EXPECT_EQ(cam->button("Scope").colour, +LiveScreen::USUAL);
}

TEST_F(QuickRow, AMovedDiagramCanLieUnderTheRow)
{
    cam->open().press({"Place Locked"});
    EXPECT_THAT(cam->there()->grounds, IsEmpty());
    const Spot at = cam->middle();
    EXPECT_EQ(cam->drag(at, {{at.x - 60u, at.y - 40u}, {at.x - 60u, at.y}}), 1u);
    cam->settle();
    EXPECT_EQ(cam->there()->grounds.size(), 3u);
    cam->press({"< Left"}); /* and back at a side */
    EXPECT_THAT(cam->there()->grounds, IsEmpty());
}

TEST_F(QuickRow, InTheViewfinderOnlyFullscreenReachesTheRow)
{
    cam->finder();
    for (uint32_t size = 0u; size <= VIDEO_FULLSCREEN; ++size) {
        video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, size);
        cam->settle();
        EXPECT_EQ(cam->there()->grounds.size(), size == VIDEO_FULLSCREEN) << size;
    }
}

/* ---- the menu writes the same settings ---- */
TEST_F(QuickRow, WhileAPageOfTheMenuIsOpenNoButtonChangesAnything)
{
    cam->open();
    cam->others.busy = 1u; /* it stays so for ever */
    cam->press({"Vectorscope", "WFM Off", "Marks", "< Left"});
    expect_choices({{KIND, 0u}, {REAR, ON}, {VIDEO_SET_MARKERS, VIDEO_SHOW_BOTH}, {VIDEO_SET_WAVEFORM_SIDE, 0u}});
    EXPECT_EQ(video_settings_state.moving, 0u) << "and a page may open";
    cam->others.busy = 0u;
    cam->press({"Vectorscope"});
    expect_choices({{KIND, 1u}});
    EXPECT_EQ(video_settings_state.moving, 0u);
}

TEST_F(QuickRow, KindAndSwitchChangeTogetherOrNotAtAll)
{
    for (const uint32_t opens_after_the_question : {0u, 1u}) {
        again();
        cam->open().press({"WFM Off"});
        (opens_after_the_question ? cam->others.busy_after : cam->others.busy) = 1u;
        cam->press({"Vectorscope"});
        expect_choices({{KIND, opens_after_the_question}, {REAR, opens_after_the_question ? ON : OFF}});
    }
}

/* ---- when it is there ---- */
TEST_F(QuickRow, OnlyOverTheLivePictureOfAMovie)
{
    cam->open();
    const std::pair<std::function<void()>, std::function<void()>> changes[] = {
        {[&] { cam->word(CANON_GUI_MODE) = CANON_GUI_MODE_IS_MENU; }, [&] { cam->word(CANON_GUI_MODE) = 0u; }},
        {[&] { cam->word(CANON_LIVE_VIEW_OVER) = 3u; }, [&] { cam->word(CANON_LIVE_VIEW_OVER) = 0u; }},
        {[&] { cam->others.clean = 1u; }, [&] { cam->others.clean = 0u; }},
        {[&] { scopes_state.hindered = SCOPES_PHOTOS; }, [&] { scopes_state.hindered = 0u; }},
    };
    int n = 0;
    for (const auto &change : changes) {
        SCOPED_TRACE(n++);
        change.first();
        cam->tick(15u);
        EXPECT_EQ(cam->there(), nullptr);
        EXPECT_EQ((Answers{cam->touch(DOWN, OFF_BUTTON), cam->touch(UP, OFF_BUTTON)}), (Answers{0u, 0u})) << "the place is Canon's";
        change.second();
        EXPECT_TRUE(cam->settle().has("WFM Off")) << "half a second has not passed";
        change.first();
        cam->tick(SECOND);
        change.second();
        EXPECT_THAT(cam->settle().buttons(), ElementsAre("Scope"));
        cam->press({"Scope"});
    }
}

/* An eye may leave the viewfinder for a moment. Half a second is 25 ticks */
TEST_F(QuickRow, TheTwentyFifthTickAwayClosesIt)
{
    for (const uint32_t ticks : {24u, 25u}) {
        again();
        cam->open();
        cam->word(CANON_LIVE_VIEW_OVER) = OVER;
        cam->tick(ticks);
        cam->word(CANON_LIVE_VIEW_OVER) = 0u;
        EXPECT_EQ(cam->settle().has("WFM Off"), ticks == 24u);
    }
}

TEST_F(QuickRow, AnotherHindranceDoesNotTakeItAway)
{
    cam->open();
    for (uint32_t why = 0u; why < 8u; ++why)
        if (why != SCOPES_PHOTOS) {
            scopes_state.hindered = why;
            EXPECT_TRUE(cam->settle().has("WFM Off")) << why;
        }
}

TEST_F(QuickRow, WithoutTheBootChecksNothingIsDone)
{
    EXPECT_CALL(cam->canon, active()).WillRepeatedly(::testing::Return(0u));
    cam->settle();
    EXPECT_EQ(cam->tap({500u, 440u}), (Answers{0u, 0u}));
    EXPECT_EQ(cam->made, 0u);
    EXPECT_TRUE(canon_memory().written.empty());
}

/* ---- the finger and the picture under it ---- */
TEST_F(QuickRow, ATapOnAnEmptyPlaceDoesNothing)
{
    cam->open();
    const Place lock = cam->button("Place Locked").at;
    cam->press({"WFM Off"});
    const uint32_t made = cam->made;
    EXPECT_EQ(cam->tap({lock[0] + 5u, lock[1] + 5u}), (Answers{1u, 1u}));
    EXPECT_EQ(cam->made, made);
    EXPECT_EQ(quick_row_state.free, 0u);
    expect_choices({{REAR, OFF}});
}

TEST_F(QuickRow, AFingerThatWasDownBeforeThePictureChangedPressesNothing)
{
    cam->open();
    EXPECT_EQ(cam->touch(DOWN, OFF_BUTTON), 1u);
    video_setting_choose(KIND, VIDEO_KIND_VECTOR); /* another picture of the row */
    cam->settle();
    cam->touch(UP, OFF_BUTTON);
    cam->settle();
    expect_choices({{REAR, ON}});
    cam->press({"WFM Off"});
    expect_choices({{REAR, OFF}});
}

TEST_F(QuickRow, ATapBeforeTheNewPictureIsThereDoesNothing)
{
    cam->open();
    cam->timers_late = true;
    video_setting_choose(KIND, VIDEO_KIND_VECTOR);
    cam->tick(3u);
    EXPECT_EQ((Answers{cam->touch(DOWN, OFF_BUTTON), cam->touch(UP, OFF_BUTTON)}), (Answers{1u, 1u}));
    cam->tick(3u);
    cam->timers_late = false;
    cam->settle();
    expect_choices({{REAR, ON}});
}

TEST_F(QuickRow, WhenCanonMakesNoDialogTheFingersAreCanons)
{
    cam->open();
    cam->refuses = true;
    video_setting_choose(KIND, VIDEO_KIND_VECTOR); /* another picture of the row */
    cam->settle();
    for (int i = 0; i < 400; ++i) { /* refused for ever, and asked for again and again */
        ASSERT_EQ(cam->there(), nullptr);
        ASSERT_EQ((Answers{cam->touch(DOWN, OFF_BUTTON), cam->touch(UP, OFF_BUTTON)}), (Answers{0u, 0u}));
        cam->tick(3u);
    }
    cam->refuses = false;
    cam->tick(400u);
    cam->press({"WFM Off"});
}

TEST_F(QuickRow, ATimerThatCanonGivesUpIsAskedForAgain)
{
    cam->timers_late = true;
    cam->tick(3u);
    ASSERT_TRUE(cam->windows.run_timer(true));
    EXPECT_EQ(cam->made, 0u);
    cam->timers_late = false;
    EXPECT_THAT(cam->tick(400u).buttons(), ElementsAre("Scope"));
}

TEST_F(QuickRow, AScreenOfCanonsBetweenTwoTicks)
{
    cam->open();
    cam->word(CANON_LIVE_VIEW_OVER) = OVER;
    EXPECT_EQ(cam->touch(DOWN, OFF_BUTTON), 0u);
}

/* ---- the diagram follows a finger ---- */
TEST_F(QuickRow, LockedAFingerOnTheDiagramIsCanons)
{
    cam->open();
    const Place before = cam->diagram();
    EXPECT_EQ(cam->drag(cam->middle(), {{300u, 200u}}), 0u);
    EXPECT_EQ(cam->diagram(), before);
}

TEST_F(QuickRow, FreeTheDiagramFollowsTheFingerAndStaysThere)
{
    cam->open().press({"Place Locked"});
    EXPECT_THAT(cam->bright(), Contains("Place Free"));
    const Place from = cam->diagram();
    const Spot at = cam->middle();
    EXPECT_EQ(cam->drag(at, {{at.x - 100u, at.y - 60u}, {at.x - 200u, at.y + 30u}}), 1u);
    const Place now = cam->diagram();
    EXPECT_NEAR(now[0], from[0] - 200 * 1024.0 / 720, 16);
    EXPECT_NEAR(now[1], from[1] + 30 * 682.0 / 480, 6);
    cam->press({"Close"}).tick(100u);
    EXPECT_EQ(cam->diagram(), now);
    EXPECT_TRUE(cam->press({"Scope"}).has("Place Locked")) << "and is locked again";
    EXPECT_EQ(cam->drag(cam->middle(), {{300u, 200u}}), 0u);
}

TEST_F(QuickRow, ATapOnTheDiagramPressesNothing)
{
    cam->open().press({"Place Locked"});
    const Place before = cam->diagram();
    EXPECT_CALL(cam->canon, log(_, _, _)).Times(0);
    EXPECT_EQ(cam->tap(cam->middle()), (Answers{1u, 1u}));
    EXPECT_EQ(cam->diagram(), before);
}

TEST_F(QuickRow, TheButtonsGoBeforeTheDiagram)
{
    cam->open().press({"Place Locked"});
    cam->drag(cam->middle(), {{300u, 479u}}); /* over the row */
    cam->press({"WFM Off"});
    expect_choices({{REAR, OFF}});
    EXPECT_FALSE(cam->has("Place Free"));
}

TEST_F(QuickRow, EachKindHasAPlaceOfItsOwnAndTheSideClearsIt)
{
    cam->open();
    const Place wave = cam->diagram();
    cam->press({"Place Locked"});
    cam->drag(cam->middle(), {{200u, 150u}});
    const Place moved = cam->diagram();
    cam->press({"Vectorscope"});
    const Place vector = cam->diagram();
    EXPECT_EQ(vector[0] + vector[2], 900u) << "at the right";
    cam->drag(cam->middle(), {{400u, 300u}});
    EXPECT_NE(cam->diagram(), vector);
    cam->press({"Waveform"});
    EXPECT_EQ(cam->diagram(), moved);
    video_setting_choose(VIDEO_SET_WAVEFORM_SIDE, 0u); /* the side that it has: back to it all the same */
    EXPECT_EQ(cam->tick().diagram(), wave);
    cam->press({"Vectorscope"});
    EXPECT_NE(cam->diagram(), vector);
    cam->press({"< Left"});
    EXPECT_EQ(cam->diagram()[0], 132u);
}

TEST_F(QuickRow, AFingerMovesNothingInTheViewfinder)
{
    cam->open().press({"Place Locked"});
    cam->drag(cam->middle(), {{200u, 150u}});
    video_setting_choose(FINDER, ON);
    cam->word(CANON_GUI_DISPLAY) = 1u;
    const Place there = cam->settle().diagram();
    EXPECT_EQ(there[0] + there[2], 1480u) << "the place of the side";
}

TEST_F(QuickRow, ALostReleaseOrASecondFingerEndsTheWay)
{
    for (int second = 0; second < 3; ++second) {
        SCOPED_TRACE(second);
        again();
        cam->open().press({"Place Locked"});
        const Spot at = cam->middle();
        cam->drag(at, {{at.x - 50u, at.y}}, false);
        const Place there = cam->diagram();
        if (second == 2)
            cam->touch(UP, {0u, 0u}, 1u, false); /* its release cannot be read */
        else
            second ? cam->touch(DOWN, {500u, 100u}, 2u) : cam->touch(TWO_DOWN);
        cam->touch(MOVED, {100u, 100u});
        EXPECT_EQ(cam->tick(20u).diagram(), there);
        cam->touch(TWO_UP);
        EXPECT_EQ(cam->drag(cam->middle(), {{300u, 200u}}), 1u) << "the next touch is whole again";
        EXPECT_NE(cam->diagram(), there);
    }
}

TEST_F(QuickRow, WhileAPageIsOpenTheDiagramDoesNotMove)
{
    cam->open().press({"Place Locked"});
    cam->others.busy = 1u;
    const Place before = cam->diagram();
    cam->drag(cam->middle(), {{200u, 150u}});
    EXPECT_EQ(cam->diagram(), before);
}

/* ---- the depth-of-field button and the viewfinder ---- */
TEST_F(QuickRow, HeldForASecondTheButtonOpensTheRowAndClosesIt)
{
    video_setting_choose(FINDER, ON);
    cam->word(CANON_GUI_DISPLAY) = 1u;
    EXPECT_EQ(cam->settle().there(), nullptr) << "no symbol there";
    EXPECT_EQ(cam->hold(SECOND - 2u).there(), nullptr);
    cam->hold();
    EXPECT_THAT(cam->buttons(), ElementsAreArray(FIRST_FINDER));
    EXPECT_EQ(cam->there()->display, 1u);
    EXPECT_EQ(cam->hold(3u * SECOND).there(), nullptr) << "once, however long it is";
}

TEST_F(QuickRow, TheButtonWorksOnTheRearScreenToo)
{
    EXPECT_TRUE(cam->settle().hold().has("WFM Off"));
    EXPECT_THAT(cam->hold().buttons(), ElementsAre("Scope"));
}

TEST_F(QuickRow, OverAScreenOfCanonsTheButtonOpensNothing)
{
    cam->word(CANON_LIVE_VIEW_OVER) = OVER;
    cam->settle().hold();
    cam->word(CANON_LIVE_VIEW_OVER) = 0u;
    EXPECT_THAT(cam->settle().buttons(), ElementsAre("Scope"));
    cam->word(CANON_GUI_DISPLAY) = 7u; /* another display than these two */
    EXPECT_EQ(cam->settle().hold().there(), nullptr);
}

TEST_F(QuickRow, TheFocusGoesWithDialAndJoystick)
{
    cam->finder();
    EXPECT_THAT(cam->bright(), ElementsAre("Waveform")) << "yellow is the focus there";
    EXPECT_THAT(cam->marked(), ElementsAre("Waveform", "Marks"));
    const std::pair<Answers, const char *> steps[] = {
        {{RIGHT}, "Vectorscope"},
        {{RIGHT + 2u, RIGHT + 4u, MAIN_RIGHT}, "Size Normal"},
        {{LEFT, MAIN_LEFT}, "Marks"},
        {{LEFT, LEFT, LEFT, LEFT}, "Menu"},
        {{STICK_RIGHT, STICK_FREE}, "WFM Off"},
        {{STICK_LEFT, STICK_FREE}, "Menu"},
        {{STICK_UP_RIGHT, STICK_RIGHT, STICK_RIGHT, STICK_RIGHT, STICK_FREE}, "WFM Off"},
        {{STICK_UP, STICK_UP_LEFT, STICK_UP_LEFT, STICK_FREE}, "Menu"},
        {{STICK_UP, STICK_FREE, STICK_DOWN, STICK_FREE}, "Menu"},
    };
    for (const auto &step : steps) {
        EXPECT_THAT(cam->key(step.first), Each(0u));
        EXPECT_THAT(cam->bright(), ElementsAre(step.second));
    }
}

TEST_F(QuickRow, EachDialGoesBothWaysInTheRowAndInThePanel)
{
    const std::pair<uint32_t, uint32_t> dials[] = {{RIGHT, LEFT}, {TOP_RIGHT, TOP_LEFT}, {MAIN_RIGHT, MAIN_LEFT}};
    cam->finder();
    for (const auto &[on, back] : dials) {
        SCOPED_TRACE(on);
        cam->key({on});
        EXPECT_THAT(cam->bright(), ElementsAre("Vectorscope"));
        cam->key({back});
        EXPECT_THAT(cam->bright(), ElementsAre("Waveform"));
    }
    cam->word(CANON_RECORDING_STATE) = 3u; /* in a clip the button Menu opens the panel */
    cam->key({LEFT, LEFT, SET, SET_FREE});
    ASSERT_EQ(quick_row_state.row, +QUICK_PANEL);
    const uint32_t line = video_panel_state.way.focus;
    for (const auto &[on, back] : dials) {
        SCOPED_TRACE(on);
        cam->key({on});
        EXPECT_EQ(video_panel_state.way.focus, line + 1u) << "one line down";
        cam->key({back});
        EXPECT_EQ(video_panel_state.way.focus, line);
    }
}

TEST_F(QuickRow, SetAndThePressedJoystickChooseAtTheRelease)
{
    cam->finder();
    cam->key({RIGHT});
    EXPECT_EQ(cam->key({SET}), Answers{0u});
    expect_choices({{KIND, 0u}});
    EXPECT_EQ(cam->key({SET_FREE}), Answers{0u});
    expect_choices({{FINDER, ON}, {KIND, 1u}, {REAR, ON}});
    cam->key({PRESSED, STICK_RIGHT, STICK_FREE}); /* pushed aside while it was pressed: still SET */
    EXPECT_THAT(cam->buttons(), ElementsAre("Back", "Normal", "Spot", "Lines", "Gain 1x", "Menu"));
}

TEST_F(QuickRow, TheRowOfTheWaveformInTheViewfinderIsOneLine)
{
    cam->finder().key({SET, SET_FREE});
    EXPECT_THAT(cam->buttons(), ElementsAre("Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 1x")) << "Menu is in the first row";
    for (const std::string &words : cam->buttons())
        EXPECT_EQ(cam->button(words).at[1], cam->button("Back").at[1]);
    cam->key({RIGHT, RIGHT, RIGHT, RIGHT, RIGHT, SET, SET_FREE});
    expect_choices({{VIDEO_SET_WAVEFORM_GAIN, 1u}});
    EXPECT_THAT(cam->bright(), ElementsAre("Gain 2x"));
}

TEST_F(QuickRow, TheFocusBeginsOnWhatIsChosen)
{
    video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB);
    cam->finder();
    EXPECT_THAT(cam->bright(), ElementsAre("Waveform"));
    cam->key({SET, SET_FREE});
    EXPECT_THAT(cam->bright(), ElementsAre("RGB"));
    video_setting_choose(KIND, VIDEO_KIND_VECTOR);
    video_setting_choose(VIDEO_SET_VECTOR_TYPE, VIDEO_VECTOR_SPOT);
    cam->settle().hold().hold();
    EXPECT_THAT(cam->bright(), ElementsAre("Vectorscope"));
    cam->key({SET, SET_FREE});
    EXPECT_THAT(cam->bright(), ElementsAre("Spot"));
}

TEST_F(QuickRow, TheFocusBeginsOnEachTypeThatCanBeChosen)
{
    const struct {
        uint32_t kind, setting;
        std::vector<const char *> types;
    } rows[] = {{0u, VIDEO_SET_WAVEFORM_TYPE, {"Line", "Line +Spot", "Select Line", "RGB", "YPbPr"}}, {VIDEO_KIND_VECTOR, VIDEO_SET_VECTOR_TYPE, {"Normal", "Spot"}}};
    for (const auto &row : rows)
        for (uint32_t type = 0u; type < row.types.size(); ++type) {
            again();
            video_setting_choose(KIND, row.kind);
            video_setting_choose(row.setting, type);
            cam->finder().key({SET, SET_FREE});
            EXPECT_THAT(cam->bright(), ElementsAre(row.types[type]));
        }
}

/* The settings file is read late and says Fullscreen: that has no side, and the focus stood on it. SET does nothing then, and one step brings the focus back */
TEST_F(QuickRow, AFocusWhoseButtonHasGoneIsFoundAgainWithOneStep)
{
    cam->finder().key({LEFT, LEFT, LEFT, LEFT});
    EXPECT_THAT(cam->bright(), ElementsAre("< Left"));
    video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, VIDEO_FULLSCREEN);
    EXPECT_THAT(cam->settle().bright(), IsEmpty());
    const uint32_t count = video_settings_state.count;
    cam->key({SET, SET_FREE});
    EXPECT_EQ(video_settings_state.count, count);
    cam->key({RIGHT});
    EXPECT_THAT(cam->bright(), ElementsAre("Fullscreen"));
}

TEST_F(QuickRow, PlacesWithoutAButtonAreLeftOut)
{
    cam->finder(OFF);
    EXPECT_THAT(cam->buttons(), ElementsAre("WFM Off", "Waveform", "Vectorscope", "Marks", "Menu"));
    cam->key({RIGHT, RIGHT, RIGHT});
    EXPECT_THAT(cam->bright(), ElementsAre("Menu"));
    cam->key({RIGHT});
    EXPECT_THAT(cam->bright(), ElementsAre("WFM Off"));
    cam->key({LEFT});
    EXPECT_THAT(cam->bright(), ElementsAre("Menu"));
}

TEST_F(QuickRow, ItClosesByItselfInTheViewfinderOnly)
{
    cam->finder().tick(350u);
    cam->key({RIGHT});
    cam->tick(350u);
    EXPECT_NE(cam->there(), nullptr);
    cam->tick(60u);
    EXPECT_EQ(cam->settle().there(), nullptr);
    again();
    EXPECT_TRUE(cam->open().tick(3000u).has("WFM Off")) << "on the rear screen a finger closes it";
}

/* Eight seconds, 400 ticks, and the tick that takes the key is the first one */
TEST_F(QuickRow, TheFourHundredthTickWithoutAKeyClosesIt)
{
    cam->finder();
    cam->event(RIGHT);
    cam->tick(399u);
    EXPECT_EQ(quick_row_state.row, +QUICK_FIRST);
    cam->tick();
    EXPECT_EQ(quick_row_state.row, +QUICK_CLOSED);
}

/* ---- a press and its release ---- */
TEST_F(QuickRow, AKeyAndItsReleaseGoTheSameWay)
{
    cam->finder();
    EXPECT_CALL(cam->canon, log(_, _, _)).Times(0); /* a row that closes chooses nothing */
    EXPECT_EQ(cam->key({SET_FREE, STICK_FREE}), (Answers{1u, 1u})) << "pressed before the row was there";
    EXPECT_EQ(cam->key({0x800u, 0x826u, 0x83Eu}), (Answers{1u, 1u, 1u})) << "not ours";
    EXPECT_EQ(cam->key({SET}), Answers{0u});
    cam->hold();
    EXPECT_EQ(cam->there(), nullptr) << "it closes at once";
    EXPECT_EQ(cam->events({PRESSED, STICK_FREE, SET_FREE}), (Answers{1u, 1u, 0u})) << "new keys are Canon's, and the release of SET is not";
    EXPECT_EQ(cam->events({SET, SET_FREE}), (Answers{1u, 1u}));
    cam->settle();
}

/* Also long after the dialog has gone, and also when Canon has removed it itself */
TEST_F(QuickRow, CanonNeverGetsAReleaseAloneWhenSomethingElseComes)
{
    const std::pair<uint32_t, uint32_t> changes[] = {{CANON_GUI_DISPLAY, 0u}, {CANON_LIVE_VIEW_OVER, OVER}, {CANON_GUI_MODE, ANOTHER_MODE}, {0u, 0u}};
    for (const auto &change : changes)
        for (const auto &keys : {std::pair<uint32_t, uint32_t>{SET, SET_FREE}, {STICK_LEFT, STICK_FREE}, {PRESSED, STICK_FREE}})
            for (const uint32_t ticks : {0u, 1u, 60u, 2000u}) {
                SCOPED_TRACE(::testing::Message() << change.first << " " << keys.first << " " << ticks);
                again();
                cam->finder();
                EXPECT_EQ(cam->key({keys.first}), Answers{0u});
                if (change.first)
                    cam->word(change.first) = change.second;
                else
                    EXPECT_EQ(cam->canon_removes_it(), 1u);
                cam->tick(ticks);
                if (change.first && ticks >= 60u) {
                    EXPECT_TRUE(!cam->there() || cam->there()->display == 0u) << "it does not wait for the release";
                }
                EXPECT_CALL(cam->canon, log(_, _, _)).Times(change.first ? ::testing::Exactly(0) : ::testing::AnyNumber());
                EXPECT_EQ(cam->event(keys.second), 0u) << "Canon got no press, so it must not get the release";
                if (change.first) {
                    EXPECT_EQ(cam->events({keys.first, keys.second}), (Answers{1u, 1u}));
                }
                cam->settle();
            }
}

TEST_F(QuickRow, ANewPictureOfTheRowDoesNotWaitForTheRelease)
{
    for (const bool set : {true, false}) {
        again();
        cam->finder();
        EXPECT_EQ(cam->event(set ? SET : STICK_LEFT), 0u);
        const uint32_t made = cam->made;
        video_setting_choose(VIDEO_SET_WAVEFORM_SIDE, 1u);
        EXPECT_EQ(cam->settle().dialogs.size(), 1u);
        EXPECT_GT(cam->made, made);
        EXPECT_TRUE(cam->has("Right >"));
        EXPECT_EQ(cam->key({set ? SET_FREE : STICK_FREE}), Answers{0u});
        EXPECT_TRUE(cam->has(set ? "Back" : "Right >")) << "Waveform was pressed, or the focus went on";
    }
}

TEST_F(QuickRow, NewKeysAreCanonsWhenSomethingOfCanonsIsOverTheRow)
{
    cam->finder();
    EXPECT_EQ(cam->key({SET}), Answers{0u});
    cam->word(CANON_LIVE_VIEW_OVER) = OVER;
    EXPECT_EQ(cam->events({RIGHT, STICK_LEFT, STICK_FREE, SET_FREE}), (Answers{1u, 1u, 1u, 0u}));
}

TEST_F(QuickRow, OnTheRearScreenTheKeysAreCanons)
{
    cam->open();
    EXPECT_EQ(cam->events({RIGHT, SET, SET_FREE, STICK_LEFT, STICK_FREE}), Answers(5u, 1u));
}

TEST_F(QuickRow, WhatWasHeldInAnOlderRowDoesNotCount)
{
    for (const auto &keys : {std::pair<uint32_t, uint32_t>{SET, SET_FREE}, {PRESSED, STICK_FREE}}) {
        again();
        cam->finder();
        EXPECT_CALL(cam->canon, log(_, _, _)).Times(0);
        EXPECT_EQ(cam->key({keys.first}), Answers{0u});
        EXPECT_EQ(cam->hold().there(), nullptr);
        EXPECT_NE(cam->hold().there(), nullptr);
        EXPECT_EQ(cam->key({keys.second}), Answers{0u});
        EXPECT_THAT(cam->bright(), ElementsAre("Waveform"));
        ::testing::Mock::VerifyAndClearExpectations(&cam->canon);
        EXPECT_CALL(cam->canon, log(_, _, _)).Times(::testing::AnyNumber());
        cam->word(CANON_RECORDING_STATE) = 1u; /* a clip begins: the keys are Canon's */
        EXPECT_EQ(cam->key({keys.first, keys.second}), (Answers{1u, 1u}));
        cam->word(CANON_RECORDING_STATE) = 3u;
        EXPECT_EQ(cam->key({keys.first, keys.second}), (Answers{0u, 0u}));
    }
}

TEST_F(QuickRow, AReleaseThatNeverComesStopsNothing)
{
    cam->finder().key({SET});
    cam->tick(420u);
    EXPECT_EQ(cam->settle().there(), nullptr) << "it closes by itself as ever";
    EXPECT_NE(cam->hold().there(), nullptr);
    EXPECT_EQ(cam->key({SET, SET_FREE}), (Answers{0u, 0u}));
}

TEST_F(QuickRow, WithAFullListNewStepsOfADialAreCanons)
{
    cam->finder();
    EXPECT_EQ(cam->event(SET), 0u);
    for (uint32_t n = 0u; n < 20u; ++n)
        EXPECT_EQ(cam->event(LEFT), n < QUICK_LIST ? 0u : 1u) << n;
    EXPECT_EQ(cam->event(SET_FREE), 0u);
    EXPECT_EQ(cam->settle().key({RIGHT}), Answers{0u});
}

TEST_F(QuickRow, WhileARecordingBeginsOrEndsTheKeysAreCanons)
{
    cam->finder();
    for (const auto &state : {std::pair<uint32_t, uint32_t>{1u, 1u}, {2u, 1u}, {3u, 0u}, {4u, 1u}, {0u, 0u}}) {
        cam->word(CANON_RECORDING_STATE) = state.first;
        EXPECT_EQ(cam->event(RIGHT), state.second) << state.first;
        cam->settle();
    }
}

/* SET or Magnify in place of the depth-of-field button: a short press is Canon's, but it gets it only when the key is let go */
TEST_F(QuickRow, SetOrMagnifyOpensItWhenThatWasChosen)
{
    for (const auto &choice : {std::pair<uint32_t, uint32_t>{VIDEO_BUTTON_SET, QUICK_CODE_SET}, {VIDEO_BUTTON_MAGNIFY, QUICK_CODE_MAGNIFY}}) {
        const uint32_t down = choice.second, up = down + 1u;
        SCOPED_TRACE(down);
        again();
        EXPECT_EQ(cam->settle().events({down, up}), (Answers{1u, 1u})) << "not chosen: Canon's at once";
        video_setting_choose(VIDEO_SET_QUICK_BUTTON, choice.first);
        EXPECT_THAT(cam->settle().hold().buttons(), ElementsAre("Scope")) << "the other button is only Canon's now";
        EXPECT_CALL(cam->canon, post(_, _, _, _)).Times(0);
        EXPECT_EQ(cam->event(down), 0u);
        EXPECT_TRUE(cam->tick(SECOND + 2u).settle().has("WFM Off"));
        EXPECT_EQ(cam->event(up), 0u);
        cam->settle();
        EXPECT_EQ(cam->event(down), 0u);
        ::testing::Mock::VerifyAndClearExpectations(&cam->canon);
        EXPECT_CALL(cam->canon, handle(_)).WillOnce([down](const uint32_t *slot) { EXPECT_EQ(slot[1], down); });
        EXPECT_EQ(cam->event(up), 1u) << "Canon gets the press now, and then this release";
        EXPECT_TRUE(cam->settle().has("WFM Off"));
    }
}

TEST_F(QuickRow, AnEventOfAnotherDialogIsNotOurs)
{
    cam->finder();
    const uint32_t dialog = cam->dialog();
    EXPECT_EQ(cam->event(RIGHT), 0u);
    cam->dialogs[dialog - 4u]; /* Canon says another dialog */
    EXPECT_EQ(cam->event(RIGHT), 1u);
    cam->dialogs.erase(dialog - 4u);
}

/* ---- the button Menu ---- */
TEST_F(QuickRow, MenuClosesTheRowAndOpensThePageInCanonsMenu)
{
    for (int i = 0; i < 2; ++i) {
        cam->open();
        {
            InSequence order;
            EXPECT_CALL(cam->canon, log(QUICK_MENU, _, _));
            EXPECT_CALL(cam->canon, post(0u, 12u, 0u, 1u));
            EXPECT_CALL(cam->canon, post(0u, 13u, 0u, 1u));
            EXPECT_CALL(cam->others, open_page());
        }
        cam->press({"Menu"});
        EXPECT_THAT(cam->buttons(), ElementsAre("Scope"));
        cam->word(CANON_GUI_MODE) = CANON_GUI_MODE_IS_MENU;
        cam->word(CANON_LIVE_VIEW_DIALOG) = 0u;
        cam->tick(30u);
        ::testing::Mock::VerifyAndClearExpectations(&cam->canon);
        ::testing::Mock::VerifyAndClearExpectations(&cam->others);
        cam->word(CANON_GUI_MODE) = 0u;
        cam->word(CANON_LIVE_VIEW_DIALOG) = LiveScreen::LIVE_DIALOG;
        EXPECT_CALL(cam->canon, log(_, _, _)).Times(::testing::AnyNumber());
    }
}

/* Canon opens no menu then. What the panel shows and does: test_quick_panel.cpp */
TEST_F(QuickRow, WhileAClipRunsMenuOpensThePanelInPlaceOfCanonsMenu)
{
    cam->open();
    cam->word(CANON_RECORDING_STATE) = 3u;
    EXPECT_CALL(cam->canon, post(_, _, _, _)).Times(0);
    EXPECT_CALL(cam->others, open_page()).Times(0);
    cam->settle().press({"Menu"});
    EXPECT_EQ(quick_row_state.row, +QUICK_PANEL);
}

} // namespace
