/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The right of the waveform unit to write into memory (memory_right_driver.c). The lists here are made up; a last word gives them the check sum that the
 * driver knows.
 * Real: memory_right_driver.c. Mock: Canon's memory with the lists, and the choice of the user. Limits: the first and the last place of memory window 2 (entries 100 to 199), a free
 * place directly behind the pair and at the end, the first and the last address at which the lists can lie, one bit of the sum. */
#include "support/scopes_canon.h"

using ::testing::StrictMock;

namespace {

constexpr uint32_t LISTS = 0xE0D00100u, CANONS_SUM = 0x632173ECu, BEFORE = 0x8Du, WRITER = 0x46u, AFTER = 0x48u, FREE = 0x17Fu;
constexpr uint32_t ENTRIES = 2u * SCOPES_LISTS_WORDS, WINDOW_2 = 100u, WINDOW_2_END = 200u;
using Entries = std::vector<uint32_t>;

/* CRC-32 as zlib counts it, over the bytes of the words */
uint32_t crc32_of(const std::vector<uint32_t> &list)
{
    uint32_t crc = ~0u;
    for (uint32_t word : list)
        for (int bit = 0; bit < 32; ++bit, word >>= 1)
            crc = crc >> 1 ^ ((crc ^ word) & 1u ? 0xEDB88320u : 0u);
    return ~crc;
}

/* The last word that gives the list this sum: the sum is linear, so 32 equations with 32 unknown bits */
void give_sum(std::vector<uint32_t> &list, uint32_t sum)
{
    list.back() = 0u;
    const uint32_t base = crc32_of(list);
    std::vector<std::pair<uint32_t, uint32_t>> rows;
    for (int bit = 0; bit < 32; ++bit) {
        list.back() = 1u << bit;
        rows.emplace_back(crc32_of(list) ^ base, 1u << bit);
    }
    uint32_t left = sum ^ base, value = 0u;
    for (int bit = 31; bit >= 0; --bit) {
        size_t at = 0;
        while (!(rows.at(at).first >> bit & 1u))
            ++at;
        const auto pivot = rows[at];
        rows.erase(rows.begin() + static_cast<long>(at));
        for (auto &row : rows)
            if (row.first >> bit & 1u) {
                row.first ^= pivot.first;
                row.second ^= pivot.second;
            }
        if (left >> bit & 1u) {
            left ^= pivot.first;
            value ^= pivot.second;
        }
    }
    list.back() = value;
}

uint32_t chosen;
extern "C" uint32_t scopes_chosen(void) { return chosen; }

class MemoryRightDriver : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_memory()[CANON_HOOK_MEMORY_LISTS] = LISTS;
        for (uint32_t &word : scopes_lists)
            word = 0u;
        scopes_canons_list = 0u;
        chosen = 1u;
    }
    /* Canon's lists with these entries at the beginning of window 2, the others numbered, so that a wrong place is seen */
    static Entries canon_has(const Entries &window, uint32_t sum = CANONS_SUM)
    {
        Entries entries(ENTRIES);
        for (uint32_t i = 0u; i < ENTRIES; ++i)
            entries[i] = i >= WINDOW_2 && i < WINDOW_2_END ? FREE : 0x200u + i;
        std::copy(window.begin(), window.end(), entries.begin() + WINDOW_2);
        std::vector<uint32_t> list(SCOPES_LISTS_WORDS);
        for (uint32_t i = 0u; i < SCOPES_LISTS_WORDS; ++i)
            list[i] = entries[2u * i] | entries[2u * i + 1u] << 16;
        give_sum(list, sum);
        for (uint32_t i = 0u; i < SCOPES_LISTS_WORDS; ++i)
            canon_memory()[LISTS + 4u * i] = list[i];
        entries[ENTRIES - 2u] = list.back() & 0xFFFFu;
        entries[ENTRIES - 1u] = list.back() >> 16;
        return entries;
    }
    static Entries ours()
    {
        Entries entries;
        for (uint32_t word : scopes_lists) {
            entries.push_back(word & 0xFFFFu);
            entries.push_back(word >> 16);
        }
        return entries;
    }
    StrictMock<WaveformUnit> unit;
};

TEST_F(MemoryRightDriver, TheWriterGoesBetweenItsNeighboursAndNobodyDropsOut)
{
    for (uint32_t in_front = 0u; in_front < 2u; ++in_front) { /* an even and an odd place in the words */
        Entries window(in_front, 0x20u);
        window.insert(window.end(), {BEFORE, AFTER, 0x31u, 0x32u, 0x33u});
        Entries want = canon_has(window);
        want.insert(want.begin() + WINDOW_2 + in_front + 1u, WRITER);
        want.erase(want.begin() + WINDOW_2 + in_front + 6u); /* the first free place is used up */
        EXPECT_EQ(scopes_lists_prepare(), 1u);
        EXPECT_EQ(ours(), want);
    }
    EXPECT_TRUE(canon_memory().written.empty());
}

/* The window has entries 0 to 99. What is needed is the pair and a free place behind it */
TEST_F(MemoryRightDriver, TheFirstAndTheLastPlaceOfTheWindow)
{
    const struct {
        uint32_t before, free; /* the places of the first of the pair and of the one free place */
        bool right;
    } cases[] = {{0u, 2u, true}, {0u, 99u, true}, {96u, 98u, true}, {97u, 99u, true}, {98u, 97u, false}, {98u, 0u, false}};
    for (const auto &c : cases) {
        SCOPED_TRACE(::testing::Message() << c.before << " " << c.free);
        Entries window(WINDOW_2_END - WINDOW_2, 0x30u);
        window[c.before] = BEFORE;
        window[c.before + 1u] = AFTER;
        window[c.free] = FREE;
        Entries want = canon_has(window);
        if (c.right) {
            want.insert(want.begin() + WINDOW_2 + c.before + 1u, WRITER);
            want.erase(want.begin() + WINDOW_2 + c.free + 1u);
        }
        EXPECT_EQ(scopes_lists_prepare(), c.right);
        EXPECT_EQ(ours(), want);
    }
    Entries over_the_end(WINDOW_2_END - WINDOW_2 + 1u, 0x30u); /* the second of the pair lies in the next window */
    over_the_end[99] = BEFORE;
    over_the_end[100] = AFTER;
    const Entries canons = canon_has(over_the_end);
    EXPECT_EQ(scopes_lists_prepare(), 0u);
    EXPECT_EQ(ours(), canons);
}

TEST_F(MemoryRightDriver, OtherListsAreRefusedAndStayAsTheyAre)
{
    Entries full(WINDOW_2_END - WINDOW_2, 0x30u);
    full[10] = BEFORE;
    full[11] = AFTER;
    Entries free_only_before = full;
    free_only_before[3] = FREE;
    const std::vector<Entries> others = {
        full,
        free_only_before,
        {BEFORE, WRITER, AFTER},
        {BEFORE, AFTER, 0x31u, AFTER},
        {AFTER, BEFORE},
        {BEFORE, 0x31u},
        {BEFORE, 0x31u, AFTER},
        {AFTER, 0x31u},
    };
    for (const Entries &window : others) {
        SCOPED_TRACE(::testing::PrintToString(window));
        const Entries canons = canon_has(window);
        EXPECT_EQ(scopes_lists_prepare(), 0u);
        EXPECT_EQ(ours(), canons);
    }
}

/* A list that has the writer already is another one than the one that was looked at. In another window it says nothing */
TEST_F(MemoryRightDriver, TheWriterCountsOnlyInTheWindow)
{
    for (const auto &[place, right] : {std::pair<uint32_t, bool>{3u, false}, {99u, false}, {100u, true}}) {
        Entries window(place + 1u, FREE);
        window[0] = BEFORE;
        window[1] = AFTER;
        window[place] = WRITER;
        canon_has(window);
        EXPECT_EQ(scopes_lists_prepare(), right) << place;
    }
}

TEST_F(MemoryRightDriver, OneWrongBitAnywhereIsAnotherSum)
{
    for (uint32_t word : {0u, 1u, SCOPES_LISTS_WORDS / 2u, SCOPES_LISTS_WORDS - 1u})
        for (uint32_t bit : {0u, 31u}) {
            canon_has({BEFORE, AFTER});
            canon_memory()[LISTS + 4u * word] ^= 1u << bit;
            EXPECT_EQ(scopes_lists_prepare(), 0u) << word << " " << bit;
        }
}

TEST_F(MemoryRightDriver, AnotherSumIsAnotherFirmware)
{
    const Entries canons = canon_has({BEFORE, AFTER}, CANONS_SUM ^ 1u);
    EXPECT_EQ(scopes_lists_prepare(), 0u);
    EXPECT_EQ(ours(), canons);
    canon_has({BEFORE, AFTER});
    EXPECT_EQ(scopes_lists_prepare(), 1u);
}

/* ---- which list Canon loads ---- */

constexpr uint32_t CHOSEN_BY_CANON = 0x199100u;

TEST_F(MemoryRightDriver, CanonLoadsItsOwnListWhileNoDiagramIsChosen)
{
    canon_has({BEFORE, AFTER});
    ASSERT_EQ(scopes_lists_prepare(), 1u);
    for (uint32_t configuration : {1u, 2u}) {
        chosen = 1u;
        EXPECT_EQ(scopes_list_of_window_2(configuration, CHOSEN_BY_CANON), CHOSEN_BY_CANON);
        chosen = 0u;
        EXPECT_EQ(scopes_list_of_window_2(configuration, CHOSEN_BY_CANON), LISTS + 2u * WINDOW_2);
    }
}

TEST_F(MemoryRightDriver, TheListsOfOtherConfigurationsStay)
{
    canon_has({BEFORE, AFTER});
    ASSERT_EQ(scopes_lists_prepare(), 1u);
    for (uint32_t configuration : {0u, 3u, ~0u})
        for (chosen = 0u; chosen < 2u; ++chosen)
            EXPECT_EQ(scopes_list_of_window_2(configuration, CHOSEN_BY_CANON), CHOSEN_BY_CANON) << configuration;
}

TEST_F(MemoryRightDriver, AskingForTheListChangesNone)
{
    canon_has({BEFORE, AFTER});
    ASSERT_EQ(scopes_lists_prepare(), 1u);
    const Entries before = ours();
    for (chosen = 0u; chosen < 2u; ++chosen)
        (void)scopes_list_of_window_2(1u, CHOSEN_BY_CANON);
    EXPECT_EQ(ours(), before);
    EXPECT_TRUE(canon_memory().written.empty());
}

TEST_F(MemoryRightDriver, AnAddressOutsideCanonsProgramIsNotFollowed)
{
    const uint32_t end = CANON_MAIN_START + 0x03F00000u - 4u * SCOPES_LISTS_WORDS;
    for (uint32_t address : {0u, 0x1000u, CANON_MAIN_START - 4u, LISTS + 1u, LISTS + 2u, end + 4u, 0xF0000000u}) {
        canon_memory()[CANON_HOOK_MEMORY_LISTS] = address;
        int reads = 0;
        canon_memory().before_read = [&reads](uint32_t) { ++reads; };
        EXPECT_EQ(scopes_lists_prepare(), 0u) << std::hex << address;
        EXPECT_EQ(reads, 1) << std::hex << address;
    }
    for (uint32_t address : {CANON_MAIN_START, end}) { /* the first and the last place that count */
        canon_memory()[CANON_HOOK_MEMORY_LISTS] = address;
        int reads = 0;
        canon_memory().before_read = [&reads](uint32_t) { ++reads; };
        EXPECT_EQ(scopes_lists_prepare(), 0u);
        EXPECT_EQ(reads, 1 + static_cast<int>(SCOPES_LISTS_WORDS));
    }
}

} // namespace
