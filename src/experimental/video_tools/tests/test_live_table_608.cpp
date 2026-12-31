// SPDX-License-Identifier: GPL-2.0-or-later
// The table of dialogs (live_table.c) on a firmware on which Canon has fewer of them than on 2.2.1.
// Real: live_table.c with the numbers of that firmware (access/live_table_608.c).
// Mocks: Canon's memory with its table, and the check of the camera model.
// Limits: the last of 608 dialogs and the first of ours, and the number of another firmware, which is refused.
#include <gmock/gmock.h>
#include "support/canon_memory.h"

extern "C" {
#include "live_dialog.h"
extern uint32_t live_table[];
uint32_t live_dialog_model_ok(uint32_t) { return 1u; }
const struct live_dialog_api live_dialog_api = [] {
    struct live_dialog_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.write = [](uint32_t address, uint32_t value) { canon_memory()[address] = value; };
    return api;
}();
}

namespace {

constexpr uint32_t kCanon = 608;

uint32_t way(uint32_t number) // of a dialog of Canon's, behind the start of the table
{
    return 0x1000 + 0x40 * number;
}
uint32_t own()
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(live_table));
}

class FewerDialogs : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
        canon_memory()[CANON_DIALOGS] = kCanon;
        for (uint32_t i = 1; i <= kCanon; ++i)
            canon_memory()[CANON_DIALOGS + 4 * i] = way(i);
    }
    void TearDown() override { canon_memory().clear(); }
};

TEST_F(FewerDialogs, ours_follow_the_last_one_of_canon)
{
    ASSERT_EQ(live_table_ready(), 1u);
    EXPECT_EQ(canon_memory().read(CANON_DIALOG_TABLE), own());
    EXPECT_EQ(live_table[0], kCanon + LIVE_DIALOGS);
    EXPECT_EQ(live_table_number(0), kCanon + 1);
    for (uint32_t i = 1; i <= kCanon; ++i)
        ASSERT_EQ(own() + live_table[i], CANON_DIALOGS + way(i)) << "dialog " << i;
    for (uint32_t i = 0; i < LIVE_DIALOGS; ++i) // each leads to a dialog of Canon's until its own is there
        EXPECT_EQ(own() + live_table[live_table_number(i)], CANON_DIALOGS + way(LIVE_DIALOG_MODEL));
    const uint32_t ours[1] = {0};
    live_table_put(LIVE_DIALOGS - 1, ours);
    EXPECT_EQ(own() + live_table[kCanon + LIVE_DIALOGS], static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ours)));
}

TEST_F(FewerDialogs, the_number_of_2_2_1_is_refused_there)
{
    canon_memory()[CANON_DIALOGS] = 621;
    EXPECT_EQ(live_table_ready(), 0u);
    EXPECT_EQ(canon_memory().read(CANON_DIALOG_TABLE), static_cast<uint32_t>(CANON_DIALOGS));
}

} // namespace
