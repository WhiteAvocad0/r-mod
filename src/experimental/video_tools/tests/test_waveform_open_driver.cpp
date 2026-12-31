/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The question of the hook in Canon's display task (waveform_open_driver.c): may the waveform unit open with this live view? Each doubt is a no, and each no
 * ends as soon as its reason is over. Built for an image without the quick row and for one with it.
 * Real: waveform_open_driver.c. Mocks: Canon's memory with all words that are looked at, and the check of a pointer.
 * Limits: each word with a wrong value, for long and only between the two looks; the kinds of picture; the numbers of the openings through 0. */
#include "support/scopes_canon.h"

extern "C" {
#include "video_menu.h"

struct video_choice_state video_choice_state;
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return bytes == 0x60u && pointer >= 0x1000u; }
}

using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t PARAMETERS = 0x40000u;
constexpr uint32_t COUNTED = CANON_INTERRUPT_HANDLERS + 8u * 0x1C5u, COUNTED_CORES = CANON_INTERRUPT_HANDLERS + 0x1600u + 4u * 0x1Cu;
constexpr uint32_t WRITTEN = CANON_INTERRUPT_HANDLERS + 8u * 0x185u, WRITTEN_CORES = CANON_INTERRUPT_HANDLERS + 0x1600u + 4u * 0x18u;

/* All words that are looked at, in the order of their numbers in the log, and a wrong value for each */
struct Look {
    uint32_t address, wrong;
};
const std::vector<Look> looks = {
    {PARAMETERS + 0x18u, 1u},
    {PARAMETERS + 0x10u, 0x56u},
    {PARAMETERS + 0x14u, 12u},
    {PARAMETERS + 0x3Cu, 0u},
    {PARAMETERS + 0x5Cu, 1u},
    {CANON_UNIT_USERS + 4u * 8u, 0u},
    {CANON_UNIT_USERS + 4u * 3u, 0u},
    {CANON_UNIT_USERS + 4u * 9u, 0u},
    {CANON_UNIT_USERS + 4u * 4u, 0u},
    {CANON_LIVE_FRAME_AT_WORK, 1u},
    {CANON_LIVE_TRIGGER, CANON_LIVE_TRIGGER_REGISTER + 4u},
    {COUNTED, 0xE0100001u},
    {COUNTED + 4u, 1u},
    {COUNTED_CORES, 1u << 10},
    {WRITTEN, 1u},
    {WRITTEN + 4u, 1u},
    {WRITTEN_CORES, 3u << 10},
    {CANON_WAVEFORM_RECEIVER, 0xE0100001u},
    {CANON_COUNTER_RECEIVER, 0xE0100001u},
    {CANON_LIVE_UNITS + 8u, 1u << 25},
    {CANON_WAVEFORM_INPUT + 0x20u, 1u},
    {CANON_JOB_STATE_MAIN, 1u},
    {CANON_JOB_STATE_SUB, 1u},
    {PARAMETERS + 0x1Cu, 2u}, /* the kind of picture comes last */
};
const uint32_t NO_KIND = 24u, NO_CALLER = 25u, MIXED = 26u;

class WaveformOpenDriver : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_opening = {};
        video_choice_state = {};
        scopes_opening.wanted = 1u;
        CanonMemory &m = canon_memory();
        m[CANON_LIVE_PARAMETERS] = PARAMETERS;
        m[PARAMETERS + 0x10u] = 0x57u;
        m[PARAMETERS + 0x14u] = m[PARAMETERS + 0x3Cu] = 13u;
        m[PARAMETERS + 0x1Cu] = 3u;
        for (uint32_t unit_number : {3u, 4u, 8u, 9u})
            m[CANON_UNIT_USERS + 4u * unit_number] = 1u;
        m[CANON_LIVE_TRIGGER] = CANON_LIVE_TRIGGER_REGISTER;
        ON_CALL(unit, active).WillByDefault(Return(1u));
        ON_CALL(unit, core).WillByDefault(Return(1u));
    }
    void TearDown() override { EXPECT_TRUE(canon_memory().written.empty()); } /* the answer alone decides */

    /* What the interrupts look like after the first opening. The words with the cores belong to other interrupts too */
    static void counter_was_used()
    {
        canon_memory()[COUNTED] = CANON_COUNTER_INTERRUPT;
        canon_memory()[COUNTED_CORES] = 0xF000F3FFu | 2u << 10;
        canon_memory()[CANON_COUNTER_RECEIVER] = CANON_COUNTER_EMPTY;
    }
    static void writer_was_used()
    {
        canon_memory()[WRITTEN] = CANON_WAVEFORM_INTERRUPT;
        canon_memory()[WRITTEN_CORES] = 2u << 10;
    }
    static uint32_t ask() { return scopes_may_open(PARAMETERS, 0u, 1u); }
    static void expect_no(uint32_t why, uint32_t value)
    {
        const uint32_t given = scopes_opening.given;
        EXPECT_EQ(ask(), 0u);
        EXPECT_EQ(scopes_opening.refused, why);
        EXPECT_EQ(scopes_opening.value, value);
        EXPECT_EQ(scopes_opening.given, given);
        EXPECT_EQ(scopes_opening.answered, scopes_opening.asked);
    }
    NiceMock<WaveformUnit> unit;
};

TEST_F(WaveformOpenDriver, YesGivesTheOpeningItsNumber)
{
    scopes_opening.refused = scopes_opening.value = 9u;
    EXPECT_EQ(ask(), 1u);
    EXPECT_EQ(scopes_opening.asked, 1u);
    EXPECT_EQ(scopes_opening.given, 1u);
    EXPECT_EQ(scopes_opening.answered, 1u);
    EXPECT_EQ(scopes_opening.parameters, PARAMETERS);
    EXPECT_EQ(scopes_opening.refused, 0u);
    EXPECT_EQ(scopes_opening.value, 0u);
}

TEST_F(WaveformOpenDriver, YesAlsoAfterAnOpeningAndForTheOtherKindOfPicture)
{
    counter_was_used();
    EXPECT_EQ(ask(), 1u); /* it was opened, but no map was finished */
    writer_was_used();
    EXPECT_EQ(ask(), 1u);
    canon_memory()[PARAMETERS + 0x1Cu] = 1u; /* RAW, log, HDR PQ */
    EXPECT_EQ(ask(), 1u);
    EXPECT_EQ(scopes_opening.given, 3u);
}

TEST_F(WaveformOpenDriver, OnlyTwoKindsOfPictureCanBeCounted)
{
    for (uint32_t kind : {0u, 1u, 2u, 3u, 4u, ~0u}) {
        canon_memory()[PARAMETERS + 0x1Cu] = kind;
        if (kind == 1u || kind == 3u)
            EXPECT_EQ(ask(), 1u) << kind;
        else
            expect_no(NO_KIND, kind);
    }
}

TEST_F(WaveformOpenDriver, TheNumbersOfTheOpeningsRunThroughZero)
{
    scopes_opening.asked = scopes_opening.answered = scopes_opening.given = ~0u;
    EXPECT_EQ(ask(), 1u);
    EXPECT_EQ(scopes_opening.asked, 0u);
    EXPECT_EQ(scopes_opening.answered, 0u);
    EXPECT_EQ(scopes_opening.given, 0u);
    EXPECT_EQ(ask(), 1u);
    EXPECT_EQ(scopes_opening.given, 1u);
}

TEST_F(WaveformOpenDriver, WhileItIsAskedTheWorkerSeesIt)
{
    int reads = 0;
    canon_memory().before_read = [&reads](uint32_t) {
        ++reads;
        EXPECT_EQ(scopes_opening.asked, scopes_opening.answered + 1u);
    };
    EXPECT_EQ(ask(), 1u);
    EXPECT_GT(reads, 0);
}

TEST_F(WaveformOpenDriver, EachWrongWordIsANoForAsLongAsItIsWrong)
{
    for (uint32_t i = 0u; i < looks.size(); ++i) {
        uint32_t &word = canon_memory()[looks[i].address];
        const uint32_t good = word;
        word = looks[i].wrong;
        const uint32_t value = looks[i].address == COUNTED_CORES || looks[i].address == WRITTEN_CORES ? looks[i].wrong >> 10 : looks[i].wrong;
        SCOPED_TRACE(i + 1u);
        for (int again = 0; again < 20; ++again)
            expect_no(i + 1u, value);
        word = good;
        EXPECT_EQ(ask(), 1u);
        EXPECT_EQ(scopes_opening.refused, 0u);
    }
    EXPECT_EQ(looks.size(), NO_KIND);
}

/* The words that always have to have one value: the values right beside it, the highest one, and the right one with its highest bit turned */
TEST_F(WaveformOpenDriver, NoOtherValueIsNearEnough)
{
    for (uint32_t i : {0u, 1u, 2u, 3u, 4u, 9u, 10u, 12u, 15u, 17u, 19u, 20u, 21u, 22u}) {
        uint32_t &word = canon_memory()[looks[i].address];
        const uint32_t good = word;
        for (uint32_t wrong : {good - 1u, good + 1u, ~0u, good ^ 1u << 31}) {
            SCOPED_TRACE(::testing::Message() << "word " << i + 1u << ": " << std::hex << wrong);
            word = wrong;
            expect_no(i + 1u, wrong);
        }
        word = good;
        EXPECT_EQ(ask(), 1u);
    }
}

/* Before the first opening the two bits with the core of an interrupt are 0, after it they are 2. The bits around them belong to others */
TEST_F(WaveformOpenDriver, TheCoreOfAnInterruptHasOneValueToo)
{
    const std::pair<uint32_t, void (*)()> interrupts[] = {{COUNTED_CORES, counter_was_used}, {WRITTEN_CORES, writer_was_used}};
    for (const auto &[address, was_used] : interrupts)
        for (bool used : {false, true})
            for (uint32_t core = 0u; core < 4u; ++core)
                for (uint32_t others : {0u, 0xFFFFF3FFu}) {
                    SetUp();
                    if (used) {
                        counter_was_used(); /* a map is never finished without an opening */
                        was_used();
                    }
                    canon_memory()[address] = others | core << 10;
                    EXPECT_EQ(ask(), core == (used ? 2u : 0u)) << std::hex << address << " " << used << " " << core;
                }
}

TEST_F(WaveformOpenDriver, AWordThatChangesBetweenTheTwoLooksIsANo)
{
    for (uint32_t i = 0u; i < looks.size(); ++i) {
        SetUp();
        int seen = 0;
        canon_memory().before_read = [&seen, i](uint32_t address) {
            if (address == looks[i].address && ++seen == 2)
                canon_memory()[address] = looks[i].wrong;
        };
        SCOPED_TRACE(i + 1u);
        const bool kind = i + 1u == NO_KIND;
        expect_no(kind ? NO_KIND : MIXED, kind ? looks[i].wrong : i + 1u);
    }
}

TEST_F(WaveformOpenDriver, TheNumberOfUsersMayBeAnyButNotChange)
{
    const uint32_t users = CANON_UNIT_USERS + 4u * 9u;
    canon_memory()[users] = 7u;
    EXPECT_EQ(ask(), 1u);
    int seen = 0;
    canon_memory().before_read = [&seen](uint32_t address) {
        if (address == users && ++seen == 2)
            canon_memory()[users] = 8u;
    };
    expect_no(MIXED, 8u);
}

TEST_F(WaveformOpenDriver, TheWordsOfAnInterruptBelongTogether)
{
    counter_was_used();
    canon_memory()[CANON_COUNTER_RECEIVER] = 0u;
    expect_no(19u, 0u);
    SetUp();
    writer_was_used(); /* a map was finished, but nobody has ever counted */
    expect_no(MIXED, 0u);
}

TEST_F(WaveformOpenDriver, OnlyCanonsOwnCallerGetsAYes)
{
    EXPECT_EQ(scopes_may_open(PARAMETERS, 1u, 1u), 0u);
    EXPECT_EQ(scopes_opening.refused, NO_CALLER);
    EXPECT_EQ(scopes_may_open(PARAMETERS, 0u, 0u), 0u);
    EXPECT_EQ(scopes_may_open(PARAMETERS + 4u, 0u, 1u), 0u);
    EXPECT_EQ(scopes_opening.value, PARAMETERS + 4u);
    for (const auto &[zero, one] : {std::pair<uint32_t, uint32_t>{0u, 2u}, {0u, ~0u}, {~0u, 1u}})
        EXPECT_EQ(scopes_may_open(PARAMETERS, zero, one), 0u) << zero << " " << one;
    canon_memory()[CANON_LIVE_PARAMETERS] = 0x100u;
    EXPECT_EQ(scopes_may_open(0x100u, 0u, 1u), 0u); /* the same, but no pointer */
    EXPECT_EQ(scopes_opening.refused, NO_CALLER);
    canon_memory()[CANON_LIVE_PARAMETERS] = PARAMETERS;
    EXPECT_CALL(unit, core).WillOnce(Return(0u)).WillOnce(Return(2u)).WillOnce(Return(~0u)).WillRepeatedly(Return(1u));
    for (int i = 0; i < 3; ++i)
        expect_no(NO_CALLER, PARAMETERS);
    EXPECT_EQ(ask(), 1u);
}

TEST_F(WaveformOpenDriver, TheWorkerDecidesWhetherAtAll)
{
    scopes_opening.wanted = 0u;
    expect_no(0u, 0u);
    scopes_opening.wanted = 1u;
    EXPECT_CALL(unit, active).WillOnce(Return(0u)).WillRepeatedly(Return(1u));
    expect_no(0u, 0u);
    EXPECT_EQ(ask(), 1u);
}

TEST_F(WaveformOpenDriver, AYesThatIsTakenBackMeanwhileIsANo)
{
    int seen = 0;
    canon_memory().before_read = [&seen](uint32_t address) {
        if (address == PARAMETERS + 0x1Cu && ++seen == 2)
            scopes_opening.wanted = 0u;
    };
    expect_no(0u, 0u);
}

TEST_F(WaveformOpenDriver, WhatWasChosenCountsAtOnce)
{
    video_choice_state.choice = 0u; /* the file was not read yet: the unit opens all the same */
    EXPECT_EQ(ask(), 1u);
    for (uint32_t scope : {SCOPES_WAVEFORM, SCOPES_PARADE, SCOPES_VECTORSCOPE}) {
        video_choice_state.choice = VIDEO_CHOSEN | VIDEO_MARKERS | scope;
        EXPECT_EQ(ask(), 1u);
    }
    video_choice_state.choice = VIDEO_CHOSEN | VIDEO_MARKERS; /* off */
#ifdef R5_QUICK_ROW
    EXPECT_EQ(ask(), 1u); /* the row can switch it on at any moment */
#else
    expect_no(0u, 0u);
#endif
}

} // namespace
