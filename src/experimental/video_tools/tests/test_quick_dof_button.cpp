/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The depth-of-field button that opens the quick row when it is held for a second (quick_keys.c). The worker looks at its level in each tick.
 * Real: quick_keys.c, quick_hold.c, quick_touch.c.
 * Mocks: Canon's memory with the record of the button (support/quick_row_canon.h).
 * Limits: 49 and 50 ticks, ten seconds without a release, the first and the last address of the record, a level that is not known. */
#include "support/quick_row_canon.h"

extern "C" uint32_t quick_row_wants_keys(void) { return 0u; }
extern "C" uint32_t live_dialog_picture(uint32_t) { return 1u; }

namespace {

using Answers = std::vector<uint32_t>;
constexpr uint32_t SECOND = 50u, FREE = 0u, HELD = 1u, RECORD = 0x720000u;

class DepthOfFieldButton : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        quick_keys_state = {};
        quick_keys_begin();
        canon_memory()[CANON_DOF_BUTTON] = RECORD;
        level(FREE);
    }
    static void level(uint32_t value) { canon_memory()[RECORD + 0xE0u] = value << 24 | 0x123456u; }
    /* In which of so many ticks it counted, from 1 on */
    static Answers ticks(uint32_t count)
    {
        Answers out;
        for (uint32_t i = 1u; i <= count; ++i)
            if (quick_button_long())
                out.push_back(i);
        return out;
    }
};

TEST_F(DepthOfFieldButton, CountsOnceAfterASecond)
{
    EXPECT_EQ(ticks(3u), Answers{});
    level(HELD);
    EXPECT_EQ(ticks(30000u), Answers{SECOND}); /* it hangs: one press, and no other one after it */
    level(FREE);
    EXPECT_EQ(ticks(1u), Answers{});
    level(HELD);
    EXPECT_EQ(ticks(400u), Answers{SECOND});
}

/* After ten seconds without a release the button has to be seen free first, also when its level was unknown for a moment */
TEST_F(DepthOfFieldButton, HangsAfterTenSeconds)
{
    for (const uint32_t held : {10u * SECOND - 1u, 10u * SECOND, 10u * SECOND + 1u}) {
        level(FREE);
        ticks(1u);
        level(HELD);
        EXPECT_EQ(ticks(held), Answers{SECOND});
        EXPECT_EQ(quick_keys_state.button_free, held < 10u * SECOND ? 1u : 0u) << held;
        EXPECT_EQ(ticks(30u * SECOND), Answers{}) << held;
    }
}

TEST_F(DepthOfFieldButton, AShortPressDoesNothing)
{
    for (int i = 0; i < 4; ++i) {
        level(FREE);
        EXPECT_EQ(ticks(1u), Answers{});
        level(HELD);
        EXPECT_EQ(ticks(SECOND - 1u), Answers{});
    }
}

TEST_F(DepthOfFieldButton, HeldAtTheStartItDoesNothing)
{
    level(HELD);
    EXPECT_EQ(ticks(500u), Answers{});
    level(FREE);
    ticks(1u);
    level(HELD);
    EXPECT_EQ(ticks(SECOND), Answers{SECOND});
}

TEST_F(DepthOfFieldButton, ALevelThatIsNotKnownEndsTheHold)
{
    for (const uint32_t unknown : {2u, 7u, 0xFFu}) {
        level(FREE);
        ticks(1u);
        level(HELD);
        ticks(SECOND - 1u);
        level(unknown);
        EXPECT_EQ(ticks(2u), Answers{});
        level(HELD);
        EXPECT_EQ(ticks(200u), Answers{}) << "it has to be seen free first";
    }
}

TEST_F(DepthOfFieldButton, AnAddressThatCannotBeTheRecordIsNotFollowed)
{
    constexpr uint32_t RAM_END = 0x40000000u;
    for (const uint32_t wrong : {0u, 1u, 0x11u, 0xFFCu, RECORD + 1u, RECORD + 2u, RECORD + 3u, RAM_END - 0xE0u, RAM_END, 0xE0123450u, 0xFFFFFFFCu, 0xFFFFFFFFu}) {
        SetUp();
        ticks(1u);
        level(HELD);
        ticks(SECOND - 1u);
        canon_memory()[CANON_DOF_BUTTON] = wrong;
        canon_memory().before_read = [](uint32_t address) { EXPECT_EQ(address, +CANON_DOF_BUTTON); };
        EXPECT_EQ(ticks(300u), Answers{}) << std::hex << wrong; /* wrong for ever */
        canon_memory().before_read = nullptr;
        canon_memory()[CANON_DOF_BUTTON] = RECORD; /* and right again */
        EXPECT_EQ(ticks(100u), Answers{});
        level(FREE);
        ticks(1u);
        level(HELD);
        EXPECT_EQ(ticks(SECOND), Answers{SECOND});
    }
}

/* The first and the last address of Canon's record with one word behind that of the button. One word further, at 0x40000000 - 0xE4, the button would just
 * fit: the code refuses that too, which no test asks for */
TEST_F(DepthOfFieldButton, TheFirstAndTheLastPlaceOfTheRecord)
{
    for (const uint32_t record : {0x1000u, 0x40000000u - 0xE8u}) {
        SetUp();
        canon_memory()[CANON_DOF_BUTTON] = record;
        canon_memory()[record + 0xE0u] = FREE << 24;
        ticks(1u);
        canon_memory()[record + 0xE0u] = HELD << 24;
        EXPECT_EQ(ticks(SECOND), Answers{SECOND}) << std::hex << record;
    }
}

} // namespace
