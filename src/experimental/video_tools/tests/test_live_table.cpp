/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The table in which Canon finds the dialogs of R Mod (live_table.c): all of Canon's 621 dialogs stay where they were, ours come behind them, and Canon sees
 * the table only when it is whole.
 * Real: live_table.c. Mock: Canon's memory with its table, and the check of the dialog whose head is copied.
 * Limits: the first and the last of Canon's 621 dialogs, the first and the last of ours, a table of Canon's with one dialog less or more. */
#include "support/live_dialog_canon.h"

extern "C" {
extern uint32_t live_table[];
void live_table_forget(void);
}

using ::testing::NiceMock;

namespace {

constexpr uint32_t CANONS = 621u, ALL = CANONS + LIVE_DIALOGS;
uint32_t own() { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(live_table)); }
uint32_t in_canons_table(uint32_t n) { return 0x1000u + 0x40u * n; }

class LiveTable : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        live_table_forget();
        std::fill(live_table, live_table + 1u + ALL, 0u);
        canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
        canon_memory()[CANON_DIALOGS] = CANONS;
        for (uint32_t n = 1u; n <= CANONS; ++n)
            canon_memory()[CANON_DIALOGS + 4u * n] = in_canons_table(n);
        model_ok = 1u;
    }
    /* Where Canon goes for this number: the table and the way in it, as a sum of 32 bits */
    static uint32_t leads_to(uint32_t n) { return own() + live_table[n]; }
    static void expect_whole_table()
    {
        EXPECT_EQ(live_table[0], ALL);
        for (uint32_t n = 1u; n <= CANONS; ++n)
            EXPECT_EQ(leads_to(n), CANON_DIALOGS + in_canons_table(n)) << n;
        for (uint32_t n = CANONS + 1u; n <= ALL; ++n) /* until ours is written, this is Canon's histogram */
            EXPECT_EQ(leads_to(n), CANON_DIALOGS + in_canons_table(LIVE_DIALOG_MODEL)) << n;
    }
    NiceMock<WindowSystem> canon;

public:
    static inline uint32_t model_ok = 1u;
};

TEST_F(LiveTable, TheWordIsWrittenLastAndThenCanonFindsEverythingWhereItWas)
{
    canon_memory().before_write = [](uint32_t, uint32_t) { expect_whole_table(); };
    EXPECT_EQ(live_table_in_use(), 0u);
    EXPECT_EQ(live_table_ready(), 1u);
    EXPECT_EQ(live_table_in_use(), 1u);
    EXPECT_EQ(canon_memory().written, (std::vector<std::pair<uint32_t, uint32_t>>{{CANON_DIALOG_TABLE, own()}}));
    EXPECT_EQ(live_table_ready(), 1u); /* and nothing is written again */
    EXPECT_EQ(canon_memory().written.size(), 1u);
}

TEST_F(LiveTable, OurDialogsComeBehindCanons)
{
    ASSERT_EQ(live_table_ready(), 1u);
    static uint32_t resource[LIVE_DIALOGS];
    for (uint32_t owner = 0u; owner < LIVE_DIALOGS; ++owner) {
        EXPECT_EQ(live_table_number(owner), CANONS + 1u + owner);
        live_table_put(owner, &resource[owner]);
    }
    for (uint32_t owner = 0u; owner < LIVE_DIALOGS; ++owner)
        EXPECT_EQ(leads_to(CANONS + 1u + owner), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&resource[owner])));
    EXPECT_EQ(leads_to(CANONS), CANON_DIALOGS + in_canons_table(CANONS));
}

TEST_F(LiveTable, WhenCanonSetsTheWordBackTheSameTableGoesInAgain)
{
    ASSERT_EQ(live_table_ready(), 1u);
    static uint32_t resource;
    live_table_put(0u, &resource);
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    EXPECT_EQ(live_table_ready(), 1u);
    EXPECT_EQ(live_table_in_use(), 1u);
    EXPECT_EQ(leads_to(CANONS + 1u), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&resource))); /* with our dialog in it */
}

TEST_F(LiveTable, WhatIsNotAsKnownIsLeftAloneForAsLongAsItIs)
{
    uint32_t *const words[] = {&canon_memory()[CANON_DIALOG_TABLE], &canon_memory()[CANON_DIALOGS], &model_ok};
    for (uint32_t *word : words)
        for (uint32_t wrong : {0u, CANONS - 1u, CANONS + 1u, 0x7000u, ~0u}) {
            const uint32_t good = *word;
            *word = word == &model_ok ? 0u : wrong;
            for (int i = 0; i < 100; ++i)
                EXPECT_EQ(live_table_ready(), 0u);
            EXPECT_TRUE(canon_memory().written.empty());
            *word = good;
        }
    EXPECT_EQ(live_table_ready(), 1u);
}

TEST_F(LiveTable, AnotherTableThatComesWhileOursIsMadeStays)
{
    canon_memory().before_read = [](uint32_t address) {
        if (address == CANON_DIALOGS + 4u * CANONS)
            canon_memory()[CANON_DIALOG_TABLE] = 0x7000u;
    };
    EXPECT_EQ(live_table_ready(), 0u);
    EXPECT_TRUE(canon_memory().written.empty());
    EXPECT_EQ(canon_memory()[CANON_DIALOG_TABLE], 0x7000u);
}

} // namespace

extern "C" uint32_t live_dialog_model_ok(uint32_t canon)
{
    EXPECT_EQ(canon, CANON_DIALOGS);
    return LiveTable::model_ok;
}
