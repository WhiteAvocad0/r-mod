// SPDX-License-Identifier: GPL-2.0-or-later
//
// Canon opens a live view with its own waveform unit after counts in 8K (waveform_open_driver.c). Our receiver still stands at the counter then: that is no
// reason for a no as long as no count is at work, and in every other case the answer stays what it is without this option.
// Real: waveform_open_driver.c.
// Mocks: whether a count is at work, and the check of a receiver; memory in support/canon_memory.h.
// Limits: a receiver of ours before, during and after a count, and one of others while there is none.
#include "support/single_pass_gtest.h"
#include "support/canon_memory.h"
extern "C" {
#include "scopes.h"
#include "single_pass_diagram.h"
#include "video_menu.h"
struct video_choice_state video_choice_state;
}

namespace {
using U = uint32_t;
constexpr U Parameters = 0x40000, Ours = 0x00A3C5D7, Foreign = 0xE0111111;
U receiver_of_ours, open_count, stops;

class Opening : public ::testing::Test {
protected:
    void SetUp() override
    {
        scopes_opening = {};
        scopes_opening.wanted = 1;
        receiver_of_ours = Ours;
        open_count = stops = 0;
        CanonMemory &m = canon_memory();
        m.clear();
        m[CANON_LIVE_PARAMETERS] = Parameters;
        m[Parameters + 0x10] = 0x57;
        m[Parameters + 0x14] = m[Parameters + 0x3C] = 13;
        m[Parameters + 0x1C] = 3;
        for (U unit : {8u, 3u, 9u, 4u})
            m[CANON_UNIT_USERS + 4 * unit] = 2;
        m[CANON_LIVE_TRIGGER] = CANON_LIVE_TRIGGER_REGISTER;
        // As Canon's service leaves it: Canon's own handler, core 1, our function as the receiver
        m[CANON_INTERRUPT_HANDLERS + 8 * 0x1C5] = CANON_COUNTER_INTERRUPT;
        m[CANON_INTERRUPT_HANDLERS + 0x1600 + 4 * (0x1C5 / 16)] = 2u << 10;
        m[CANON_COUNTER_RECEIVER] = Ours;
    }
    static U ask() { return scopes_may_open(Parameters, 0, 1); }
};
} // namespace

extern "C" {
const struct scopes_api scopes_api = [] {
    struct scopes_api api = {};
    api.active = [] { return 1u; };
    api.core = [] { return 1u; };
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    return api;
}();
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t) { return pointer >= 0x1000u && !(pointer & 3u); }
uint32_t single_pass_receiver_look(uint32_t address)
{
    const uint32_t receiver = canon_memory().read(address);
    return receiver == receiver_of_ours && !open_count ? CANON_COUNTER_EMPTY : receiver;
}
void single_pass_diagram_stop(void) { ++stops; }
}

namespace {
TEST_F(Opening, WithOurReceiverBetweenTwoCounts)
{
    EXPECT_EQ(ask(), 1u) << "word " << scopes_opening.refused << " held " << std::hex << scopes_opening.value;
    EXPECT_EQ(scopes_opening.given, scopes_opening.asked);
    canon_memory()[CANON_COUNTER_RECEIVER] = CANON_COUNTER_EMPTY; // the next time it is Canon's again
    EXPECT_EQ(ask(), 1u);
}

TEST_F(Opening, NotDuringACountAndAgainAfterIt)
{
    open_count = 1;
    for (int i = 0; i < 100; ++i)
        EXPECT_EQ(ask(), 0u);
    EXPECT_EQ(scopes_opening.value, Ours);
    open_count = 0;
    EXPECT_EQ(ask(), 1u);
}

TEST_F(Opening, NeverWithAReceiverOfOthers)
{
    canon_memory()[CANON_COUNTER_RECEIVER] = Foreign;
    EXPECT_EQ(ask(), 0u);
    EXPECT_EQ(scopes_opening.value, Foreign);
}

TEST_F(Opening, ACountThatHasNotStartedStaysAway)
{
    ask();
    EXPECT_EQ(stops, 1u);
    scopes_opening.wanted = 0; // the diagram is off, but a count may still hold something
    ask();
    EXPECT_EQ(stops, 2u);
}
} // namespace
