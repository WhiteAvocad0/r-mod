/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The key to the colours of false color (false_color_key.c, with the real live_dialog.c and live_dialog_items.c): what it shows, its six places in
 * Canon's table of colours, and when it is there. That each refusal of the window system is asked again stands in test_live_dialog.cpp.
 * Built for an image without the pages in the menu and for one with them, where a row switches the key.
 * Real: these three C files. Mocks: Canon's window system, its table of colours, and which displays have the colours.
 * Limits: each of the six places in use, the addresses at which Canon's table can lie (it has 512 words), the numbers of the displays. */
#include "support/dialog_words.h"
#include "support/false_colours.h"
#include "support/level_unit.h"
#include "support/live_dialog_canon.h"
#ifdef R5_VIDEO_MENU
#include "support/chosen_settings.h"
#endif

extern "C" {
#include "false_color_key.h"
}
struct false_color_state false_color_state;

using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t NUMBER = 622u, TAG = 0x44494C47u, DIALOG = 0x50000u, COLOURS = 0x610000u, UNUSED = 0xFFFF00FFu, FIVE_SECONDS = 250u;
constexpr uint32_t WAY = 0x5000u, MODEL = CANON_DIALOGS + WAY;
constexpr uint32_t places[FALSE_RANGES] = {0x13Bu, 0x13Cu, 0x13Du, 0x13Eu, 0x13Fu, 0x147u};
constexpr uint32_t DISPLAY_PASS_ON = 1u, EVENT_END = 0x804u;

live_dialog_handler handler; /* as Canon keeps it */
const uint32_t *description;

class FalseColorKey : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        false_color_key_state = {};
        false_color_state = {};
        description = nullptr;
        CanonMemory &m = canon_memory();
        m[CANON_GUI_TIMERS] = WindowSystem::QUEUE;
        m[CANON_DIALOG_TAG] = TAG;
        m[CANON_LIVE_VIEW_DIALOG] = 0x45180000u;
        m[CANON_GUI_COLOURS_READY] = 1u;
        m[CANON_GUI_COLOURS] = COLOURS;
        for (uint32_t place = 0x13Bu; place < 0x148u; ++place)
            m[COLOURS + 4u * place] = UNUSED;
        m[CANON_DIALOGS + 4u * LIVE_DIALOG_MODEL] = WAY;
        m[MODEL] = 1u;
        m[MODEL + 4u] = 0x30001u;
        m[MODEL + 28u] = 52u;
        m[MODEL + 32u] = 720u << 16;
        m[MODEL + 36u] = 480u;
        colours(true);
        ON_CALL(unit, active).WillByDefault(Return(1u));
        ON_CALL(canon, create).WillByDefault([](uint32_t, uint32_t, live_dialog_handler event, uint32_t number, uint32_t) {
            handler = event;
            canon_memory()[DIALOG] = TAG;
            canon_memory()[DIALOG + LIVE_DIALOG_NUMBER] = number;
            canon_memory()[DIALOG + 0x54u] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(event));
            return DIALOG;
        });
        ON_CALL(canon, destroy).WillByDefault([](uint32_t dialog) { canon_memory()[dialog] = 0u; });
    }
    /* false_color.c has all six in the unit of this display */
    static void colours(bool on, uint32_t display = 0u) { false_color_state.complete[display] = on; }
    void tick(uint32_t n = 1u)
    {
        while (n--) {
            false_color_key_step();
            canon.run_timer();
        }
    }
    static bool there() { return false_color_key_state.live.dialog != 0u; }
    static std::vector<uint32_t> in_places()
    {
        std::vector<uint32_t> words;
        for (uint32_t place : places)
            words.push_back(canon_memory()[COLOURS + 4u * place]);
        return words;
    }
    static std::vector<uint32_t> expected_colours()
    {
        std::vector<uint32_t> words;
        for (const FalseColour &c : false_colours)
            words.push_back(0xFF000000u | c.red << 16 | c.green << 8 | c.blue);
        return words;
    }
    NiceMock<LevelUnit> unit;
    NiceMock<WindowSystem> canon;
};

TEST_F(FalseColorKey, SixFieldsWithAWordEachFromDarkToBright)
{
    tick(3u);
    ASSERT_TRUE(there());
    ASSERT_NE(description, nullptr);
    const auto items = dialog_items(description, FALSE_COLOR_KEY_BYTES, LIVE_DIALOG_HEAD_BYTES / 4u);
    ASSERT_EQ(items.size(), 12u);
    for (uint32_t i = 0u; i < FALSE_RANGES; ++i) {
        const DialogItem &field = items[i], &word = items[i + 6u]; /* the words come later, so they are on top */
        EXPECT_EQ(field.kind, 10u);
        EXPECT_EQ(word.kind, 14u);
        for (const DialogItem *item : {&field, &word}) {
            EXPECT_EQ(item->x, static_cast<int32_t>(12u + 44u * i));
            EXPECT_EQ(item->y, 60);
            EXPECT_EQ(item->w, 44u);
            EXPECT_EQ(item->h, 18u);
        }
        EXPECT_EQ(field.at(0x10u).value(), 0x40000000u | places[i]);
        EXPECT_EQ(word.at(0x09u).text(), false_colours[i].word);
        EXPECT_EQ(word.at(0x17u).value(), 11u);
    }
    EXPECT_EQ(in_places(), expected_colours());
}

TEST_F(FalseColorKey, ItComesAndGoesWithTheColours)
{
    colours(false);
    EXPECT_CALL(canon, count).Times(0);
    EXPECT_CALL(canon, log).Times(0);
    tick(100u);
    EXPECT_TRUE(canon_memory().written.empty());
    ::testing::Mock::VerifyAndClearExpectations(&canon);
    for (int i = 0; i < 3; ++i) {
        colours(true);
        tick(20u);
        EXPECT_TRUE(there());
        colours(false);
        tick(3u);
        EXPECT_FALSE(there());
    }
}

TEST_F(FalseColorKey, AKeyThatStandsCostsNothing)
{
    tick(20u);
    canon_memory().written.clear();
    EXPECT_CALL(canon, count).Times(0);
    EXPECT_CALL(canon, timer).Times(0);
    EXPECT_CALL(canon, log).Times(0);
    tick(5000u);
    EXPECT_TRUE(canon_memory().written.empty());
}

TEST_F(FalseColorKey, ItFollowsTheDisplay)
{
    tick(20u);
    canon_memory()[CANON_GUI_DISPLAY] = 1u; /* the viewfinder has no colours yet */
    tick(20u);
    EXPECT_FALSE(there());
    colours(true, 1u);
    EXPECT_CALL(canon, place(DIALOG, 1u));
    tick(20u);
    EXPECT_TRUE(there());
    for (uint32_t cable : {2u, 4u, 6u, 0xFFFFFFFFu}) {
        canon_memory()[CANON_GUI_DISPLAY] = cable;
        tick(20u);
        EXPECT_FALSE(there()) << cable;
    }
}

TEST_F(FalseColorKey, OnlyOverThePlainLivePicture)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {{CANON_GUI_MODE, 0x2002u}, {CANON_LIVE_VIEW_OVER, 3u}, {CANON_LIVE_VIEW_OVER, 61u}, {CANON_LIVE_VIEW_DIALOG, 0u}};
    tick(20u);
    for (const auto &[address, value] : wrong) {
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        tick(1000u);
        EXPECT_FALSE(there()) << std::hex << address;
        canon_memory()[address] = good;
        tick(20u);
        EXPECT_TRUE(there());
    }
}

TEST_F(FalseColorKey, AfterFailedBootChecksNothingIsDone)
{
    EXPECT_CALL(unit, active).WillRepeatedly(Return(0u));
    EXPECT_CALL(canon, count).Times(0);
    tick(50u);
    EXPECT_TRUE(canon_memory().written.empty());
}

/* Canon reads it again when the user changes the language with the dialog open */
TEST_F(FalseColorKey, ItsDescriptionStaysTheSameWhileItLives)
{
    tick(3u);
    const std::vector<uint32_t> before(description, description + FALSE_COLOR_KEY_BYTES / 4u);
    canon_memory()[MODEL] = 9u;
    tick(300u);
    EXPECT_TRUE(there());
    EXPECT_EQ(std::vector<uint32_t>(description, description + FALSE_COLOR_KEY_BYTES / 4u), before);
}

TEST_F(FalseColorKey, CanonsEventsReachTheDialog)
{
    tick(3u);
    EXPECT_CALL(canon, destroy).Times(0);
    EXPECT_EQ(handler(DIALOG, 0u, EVENT_END, 0u, 0u), DISPLAY_PASS_ON);
    EXPECT_FALSE(there());
}

TEST_F(FalseColorKey, ATimerThatCanonTakesBackIsAskedForAgain)
{
    false_color_key_step();
    ASSERT_TRUE(canon.run_timer(true));
    EXPECT_FALSE(there());
    tick(20u);
    EXPECT_TRUE(there());
}

/* ---- the six places in Canon's table of colours ---- */

TEST_F(FalseColorKey, APlaceThatCanonUsesIsNotWrittenAndThereIsNoKey)
{
    for (uint32_t place : places) {
        SetUp();
        canon_memory()[COLOURS + 4u * place] = 0xFF123456u;
        tick(2000u);
        EXPECT_FALSE(there());
        EXPECT_TRUE(canon_memory().written.empty()) << std::hex << place;
        EXPECT_EQ(false_color_key_state.live.why, static_cast<uint32_t>(LIVE_NO_FORM));
        canon_memory()[COLOURS + 4u * place] = UNUSED;
        tick(FIVE_SECONDS + 5u);
        EXPECT_TRUE(there());
    }
}

TEST_F(FalseColorKey, CanonChangesItsTableWhileTheColoursGoIn)
{
    const std::pair<uint32_t, uint32_t> changes[] = {{COLOURS + 4u * 0x147u, 0xFF123456u}, {CANON_GUI_COLOURS, 0x620000u}};
    for (const auto &change : changes) {
        SetUp();
        canon_memory().before_write = [change](uint32_t, uint32_t) { canon_memory()[change.first] = change.second; };
        tick(5u);
        EXPECT_FALSE(there());
        EXPECT_EQ(canon_memory().written.size(), 1u + 4u * (change.first != CANON_GUI_COLOURS)); /* nothing more is written into the other table */
    }
}

TEST_F(FalseColorKey, WithoutATableThereIsNoKey)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {{CANON_GUI_COLOURS_READY, 0u}, {CANON_GUI_COLOURS, 0u}, {CANON_GUI_COLOURS, COLOURS + 2u}, {CANON_GUI_COLOURS, 0x80000000u}};
    for (const auto &[address, value] : wrong) {
        SetUp();
        const uint32_t good = canon_memory()[address];
        canon_memory()[address] = value;
        tick(2000u);
        EXPECT_FALSE(there());
        EXPECT_TRUE(canon_memory().written.empty());
        canon_memory()[address] = good;
        tick(FIVE_SECONDS + 5u);
        EXPECT_TRUE(there());
    }
}

TEST_F(FalseColorKey, TheTableIsUsedOnlyWhenAllOfItLiesInTheMemory)
{
    const uint32_t last = 0x80000000u - 2048u;
    for (const auto &[at, right] : {std::pair<uint32_t, bool>{0xFFCu, false}, {0x1000u, true}, {last, true}, {last + 4u, false}, {~0u, false}}) {
        SCOPED_TRACE(::testing::Message() << std::hex << at);
        SetUp();
        for (uint32_t place : places)
            canon_memory()[at + 4u * place] = UNUSED;
        canon_memory()[CANON_GUI_COLOURS] = at;
        tick(20u);
        EXPECT_EQ(there(), right);
        EXPECT_EQ(canon_memory().written.empty(), !right);
    }
    for (uint32_t ready : {2u, ~0u}) { /* 1 is ready */
        SetUp();
        canon_memory()[CANON_GUI_COLOURS_READY] = ready;
        tick(20u);
        EXPECT_FALSE(there());
    }
}

TEST_F(FalseColorKey, WhenCanonWritesItsTableAgainTheColoursGoInAgain)
{
    tick(20u);
    for (uint32_t place : places)
        canon_memory()[COLOURS + 4u * place] = UNUSED;
    EXPECT_CALL(canon, create).Times(0); /* the dialog stands */
    tick();
    EXPECT_EQ(in_places(), expected_colours());
    EXPECT_TRUE(there());
}

#ifdef R5_VIDEO_MENU
TEST_F(FalseColorKey, TheRowInTheMenuSwitchesIt)
{
    const std::pair<uint32_t, bool> values[] = {{9u, false}, {VIDEO_ON, true}, {VIDEO_OFF, false}, {VIDEO_ON, true}}; /* 9: not known yet */
    for (const auto &[value, shown] : values) {
        chosen.value[VIDEO_SET_COLOUR_KEY] = value;
        tick(20u);
        EXPECT_EQ(there(), shown) << value;
    }
    chosen = ChosenSettings();
}
#endif

} // namespace

extern "C" {
uint32_t live_table_ready(void) { return 1u; }
uint32_t live_table_in_use(void) { return 1u; }
uint32_t live_table_number(uint32_t owner) { return NUMBER + owner; }
void live_table_put(uint32_t owner, const uint32_t *resource)
{
    EXPECT_EQ(owner, static_cast<uint32_t>(LIVE_KEY_OF_FALSE_COLOR));
    description = resource;
}
}
