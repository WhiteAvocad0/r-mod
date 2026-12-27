/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The driver of the open waveform unit (waveform_driver.c): what it reads, and the words that go to Canon's functions.
 * That no call meets a closed unit, at whatever moment Canon closes it: test_unit_closes.cpp. Built for an image without the menu and for one with it.
 * Real: waveform_driver.c. Mocks: Canon's functions of the unit (support/scopes_canon.h), its memory, and the check of a pointer.
 * Limits: a picture of one strip and of more, one line or column beside its size, the maps from the first to the last, the number of the opening through 0. */
#include "support/scopes_canon.h"

extern "C" {
#include "waveform_driver.h"

struct scopes_state scopes_state;
struct scopes_opening scopes_opening;
const uint32_t scopes_matrix[13] = {101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u};
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return bytes == 0x60u && pointer >= 0x1000u; }
}

using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::InSequence;
using ::testing::StrictMock;

namespace {

constexpr uint32_t PARAMETERS = 0x40000u, ENABLED = PARAMETERS + 0x5Cu, UNIT_OPEN = 1u << 25, OPENING = 7u, MATRIX_UNIT = 0x0B000000u;
constexpr uint32_t RIGHT = 0x100u; /* in the word of the rights: the byte of the unit */

class WaveformDriver : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_state = {};
        scopes_opening = {};
        scopes_opening.asked = scopes_opening.given = scopes_opening.answered = scopes_state.opening = OPENING;
        scopes_opening.parameters = PARAMETERS;
        canon_memory()[CANON_LIVE_UNITS + 8u] = UNIT_OPEN;
        canon_memory()[CANON_LIVE_PARAMETERS] = PARAMETERS;
        canon_memory()[ENABLED] = 1u;
        canon_memory()[CANON_MEMORY_CONFIG] = 1u;
        canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = RIGHT;
        for (uint32_t i = 0u; i < 8u; ++i)
            scopes_state.plan.area[i] = 20u + i;
        size(2048u, 1080u);
        scopes_state.width = 2048u;
        scopes_state.height = 1080u;
        cores();
    }
    static void size(uint32_t width, uint32_t height)
    {
        canon_memory()[CANON_LIVE_PICTURE_SIZE + 8u] = width;
        canon_memory()[CANON_LIVE_PICTURE_SIZE + 16u + 8u] = height;
    }
    static void close() { canon_memory()[CANON_LIVE_UNITS + 8u] = 0u; }
    /* Canon has prepared another live view, with the unit or without it */
    static void another_live_view(bool with_unit, uint32_t parameters = PARAMETERS)
    {
        scopes_opening.asked = scopes_opening.asked + 1u;
        if (with_unit) {
            scopes_opening.parameters = parameters;
            scopes_opening.given = scopes_opening.asked;
        }
    }
    static waveform_live look()
    {
        waveform_live live{};
        waveform_look(&live);
        return live;
    }
    /* Canon does this right before the worker switches the interrupts off on the core of the unit: the last moment before the question */
    void just_before(const std::function<void()> &what) { arrives = what; }

    StrictMock<WaveformUnit> unit;

private:
    void cores()
    {
        core = 0u;
        arrives = nullptr;
        EXPECT_CALL(unit, core).WillRepeatedly([this] { return core; });
        EXPECT_CALL(unit, to_core).WillRepeatedly([this](uint32_t to) { core = to; });
        EXPECT_CALL(unit, quiet).WillRepeatedly([this] {
            if (core && arrives)
                arrives();
            return 0x60000113u;
        });
        EXPECT_CALL(unit, loud(0x60000113u)).Times(::testing::AnyNumber());
    }
    uint32_t core = 0u;
    std::function<void()> arrives;
};

/* ---- what the camera does now ---- */

TEST_F(WaveformDriver, LookSeesEachWordOfItsOwn)
{
    waveform_live live = look();
    EXPECT_EQ(live.open, 1u);
    EXPECT_EQ(live.joined, 0u);
    EXPECT_EQ(live.input, 0u);
    EXPECT_EQ(live.right, 1u);
    EXPECT_EQ(live.width, 2048u);
    EXPECT_EQ(live.height, 1080u);
    canon_memory()[CANON_LIVE_UNITS + 8u] = ~UNIT_OPEN;
    canon_memory()[CANON_LIVE_UNITS + 0x58u] = 0x10u;
    canon_memory()[CANON_WAVEFORM_INPUT] = 5u;
    live = look();
    EXPECT_EQ(live.open, 0u);
    EXPECT_EQ(live.joined, 1u);
    EXPECT_EQ(live.input, 5u);
    canon_memory()[CANON_LIVE_UNITS + 0x58u] = ~0x10u;
    EXPECT_EQ(look().joined, 0u);
    canon_memory()[CANON_LIVE_UNITS + 0x58u] = canon_memory()[CANON_WAVEFORM_INPUT] = canon_memory()[CANON_LIVE_UNITS + 8u] = ~0u;
    live = look();
    EXPECT_EQ(live.open, 1u);
    EXPECT_EQ(live.joined, 1u);
    EXPECT_EQ(live.input, ~0u);
}

TEST_F(WaveformDriver, TheRightToWriteIsOneByteAndOnlyInTheMemoryConfigurationOfTheLiveView)
{
    canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = 0xFFFF01FFu;
    EXPECT_EQ(look().right, 1u);
    for (uint32_t other : {0u, 1u, 0xFFFF00FFu, 0x200u, 0x1100u, 0xFF00u, 0x10000u, ~0u}) {
        canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = other;
        EXPECT_EQ(look().right, 0u) << other;
    }
    canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = RIGHT;
    for (uint32_t other : {0u, 2u, 0x101u, ~0u}) {
        canon_memory()[CANON_MEMORY_CONFIG] = other;
        EXPECT_EQ(look().right, 0u) << other;
    }
    canon_memory()[CANON_MEMORY_CONFIG] = 1u;
    EXPECT_EQ(look().right, 1u);
}

TEST_F(WaveformDriver, ThePictureIsTheSumOfItsStrips)
{
    for (uint32_t i = 0u; i < 2u; ++i) { /* first, each between, last, number of the last */
        const uint32_t at = CANON_LIVE_PICTURE_SIZE + 16u * i;
        canon_memory()[at] = 1000u;
        canon_memory()[at + 4u] = 1100u;
        canon_memory()[at + 8u] = 896u + i;
        canon_memory()[at + 12u] = 3u;
    }
    const waveform_live live = look();
    EXPECT_EQ(live.width, 1000u + 2u * 1100u + 896u);
    EXPECT_EQ(live.height, 1000u + 2u * 1100u + 897u);
}

/* The words are first, each between, last, and the number of the last: with the number 0 only "last" counts, with 1 there is none between */
TEST_F(WaveformDriver, APictureOfOneStripAndOfMore)
{
    const std::pair<uint32_t, uint32_t> widths[] = {{0u, 7u}, {1u, 1000u + 7u}, {2u, 1000u + 30u + 7u}, {3u, 1000u + 60u + 7u}, {15u, 1000u + 14u * 30u + 7u}};
    canon_memory()[CANON_LIVE_PICTURE_SIZE] = 1000u;
    canon_memory()[CANON_LIVE_PICTURE_SIZE + 4u] = 30u;
    canon_memory()[CANON_LIVE_PICTURE_SIZE + 8u] = 7u;
    for (const auto &[last, width] : widths) {
        canon_memory()[CANON_LIVE_PICTURE_SIZE + 12u] = last;
        EXPECT_EQ(look().width, width) << last;
        EXPECT_EQ(look().height, 1080u);
    }
}

TEST_F(WaveformDriver, PicturesAreCountedByTheChangesOfCanonsPlace)
{
    for (uint32_t place : {1u, 1u, 2u, 0u, 0u, 0u, 1u}) {
        canon_memory()[CANON_LIVE_UNITS] = place;
        look();
    }
    EXPECT_EQ(scopes_state.pictures, 4u);
    scopes_state.pictures = ~0u;
    canon_memory()[CANON_LIVE_UNITS] = 2u;
    look();
    EXPECT_EQ(scopes_state.pictures, 0u);
}

TEST_F(WaveformDriver, TheUnitIsOursOnlyWhileItIsOpenAndOfTheOpeningThatWeKnow)
{
    EXPECT_EQ(waveform_ours(), 1u);
    close();
    for (int i = 0; i < 5; ++i)
        EXPECT_EQ(waveform_ours(), 0u);
    canon_memory()[CANON_LIVE_UNITS + 8u] = UNIT_OPEN;
    EXPECT_EQ(waveform_ours(), 1u);
    another_live_view(true);
    EXPECT_EQ(waveform_last_opening(), OPENING + 1u);
    EXPECT_EQ(waveform_ours(), 0u);
    scopes_state.opening = OPENING + 1u;
    EXPECT_EQ(waveform_ours(), 1u);
}

TEST_F(WaveformDriver, TheNumberOfTheOpeningRunsThroughZero)
{
    scopes_opening.asked = scopes_opening.given = scopes_opening.answered = scopes_state.opening = ~0u;
    EXPECT_EQ(waveform_ours(), 1u);
    another_live_view(true);
    EXPECT_EQ(waveform_last_opening(), 0u);
    EXPECT_EQ(waveform_ours(), 0u);
    scopes_state.opening = 0u;
    EXPECT_EQ(waveform_ours(), 1u);
}

TEST_F(WaveformDriver, AnotherSizeIsAnotherPicture)
{
    EXPECT_EQ(waveform_same_picture(), 1u);
    for (const auto &[width, height] : {std::pair<uint32_t, uint32_t>{2047u, 1080u}, {2049u, 1080u}, {2048u, 1079u}, {2048u, 1081u}, {0u, 0u}, {~0u, ~0u}}) {
        size(width, height);
        EXPECT_EQ(waveform_same_picture(), 0u) << width << " x " << height;
    }
    size(4096u, 1080u);
    EXPECT_EQ(waveform_same_picture(), 0u);
    size(2048u, 2160u);
    EXPECT_EQ(waveform_same_picture(), 0u);
    size(2048u, 1080u);
    EXPECT_EQ(waveform_same_picture(), 1u);
    close();
    EXPECT_EQ(waveform_same_picture(), 0u);
}

/* ---- Canon does not wait for the unit any more ---- */

TEST_F(WaveformDriver, UnknownParametersAreNeverWritten)
{
    canon_memory()[CANON_LIVE_PARAMETERS] = PARAMETERS + 0x100u;
    EXPECT_EQ(waveform_leave(), 0u);
    canon_memory()[CANON_LIVE_PARAMETERS] = scopes_opening.parameters = 0x10u; /* no pointer */
    EXPECT_EQ(waveform_leave(), 0u);
    EXPECT_TRUE(canon_memory().written.empty());
}

TEST_F(WaveformDriver, AWordThatIsNotOursIsNoAnswer)
{
    canon_memory()[ENABLED] = 0u; /* right, but not by our own write */
    EXPECT_EQ(waveform_leave(), 0u);
    scopes_state.left = 1u;
    EXPECT_EQ(waveform_leave(), 1u);
    for (uint32_t other : {2u, 0x101u, ~0u}) {
        canon_memory()[ENABLED] = other;
        EXPECT_EQ(waveform_leave(), 0u) << other;
    }
    canon_memory()[ENABLED] = 0u;
    EXPECT_EQ(waveform_leave(), 1u);
    EXPECT_TRUE(canon_memory().written.empty());
}

/* What Canon can do between the first look and the last question */
TEST_F(WaveformDriver, NothingIsWrittenWhenCanonWasFaster)
{
    const std::function<void()> changes[] = {
        [] { close(); },
        [] { another_live_view(true); },
        [] { another_live_view(false); },
        [] { canon_memory()[CANON_LIVE_PARAMETERS] = PARAMETERS + 0x100u; },
        [] { canon_memory()[ENABLED] = 0u; },
    };
    for (const auto &change : changes) {
        SetUp();
        just_before(change);
        EXPECT_EQ(waveform_leave(), 0u);
        EXPECT_TRUE(canon_memory().written.empty());
        EXPECT_EQ(scopes_state.left, 0u);
    }
}

/* ---- settings and maps ---- */

TEST_F(WaveformDriver, TheFiveSettingsGoInOneOrder)
{
#ifdef R5_VIDEO_MENU
    scopes_state.plan.levels[0] = 2u;
    scopes_state.plan.levels[1] = 45u;
    scopes_state.plan.line = 321u;
    const Words levels = {2u, 45u};
    const uint32_t line = 321u;
#else
    const Words levels = {0u, 0u}; /* all of them */
    const uint32_t line = 0u;
#endif
    InSequence order;
    EXPECT_CALL(unit, area(ElementsAre(20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u)));
    EXPECT_CALL(unit, levels(levels));
    EXPECT_CALL(unit, matrix(MATRIX_UNIT, ElementsAreArray(scopes_matrix))); /* after the levels, which load another one */
    EXPECT_CALL(unit, spot(0u, nullptr));
    EXPECT_CALL(unit, line(line));
    EXPECT_EQ(waveform_set_up(), 1u);
}

/* The maps that were shown last, one for each display */
void set_last(uint32_t rear, uint32_t finder)
{
#ifdef R5_VIDEO_MENU
    scopes_state.last[0] = rear;
    scopes_state.last[1] = finder;
#else
    (void)finder;
    scopes_state.last = rear;
#endif
}

TEST_F(WaveformDriver, AMapThatCanStillBeOnAScreenIsNeverWritten)
{
#ifdef R5_VIDEO_MENU
    const uint32_t finders = SCOPES_MAPS;
#else
    const uint32_t finders = 1u;
#endif
    Words given;
    EXPECT_CALL(unit, start).WillRepeatedly([&](const Words &map) { given = map; });
    for (uint32_t writing = 0u; writing < SCOPES_MAPS; ++writing)
        for (uint32_t rear = 0u; rear < SCOPES_MAPS; ++rear)
            for (uint32_t finder = 0u; finder < finders; ++finder) {
                scopes_state.writing = writing;
                set_last(rear, finder);
                uint32_t next = (writing + 1u) % SCOPES_MAPS;
                while (next == rear || (finders > 1u && next == finder))
                    next = (next + 1u) % SCOPES_MAPS;
                ASSERT_EQ(waveform_write_next(), 1u);
                /* The first map is at 0x6A000 in its window, and from one to the next it is a map and a half */
                ASSERT_EQ(given, (Words{27u, 0u, 0x6A000u + next * 0x1E000u, 2u, 0u, 0u}));
                ASSERT_EQ(scopes_state.writing, next);
            }
}

} // namespace
