/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The choice of the diagram and of the framing lines, and its file on the card with a copy, in an image without R Mod's pages (video_choice.c with
 * video_file.inc): files that are missing, damaged or not to be read, writes that fail, and a clip or a power off at any moment.
 * Real: both C files. Mock: the card with Canon's file functions (support/video_file_canon.h).
 * Limits: a file one word or one byte too short, the numbers 0 to 2 that are Canon's own files, the tick before and at each pause: the first look, five
 * seconds without a choice, two quiet seconds, and 1 to 16 minutes after a failed write. */
#include "support/video_file_canon.h"

using ::testing::InSequence;
using ::testing::NiceMock;

namespace {

constexpr uint32_t CHOSEN = VIDEO_CHOSEN, LINES = VIDEO_MARKERS, MINUTE = VIDEO_AGAIN;
/* Ticks until this has happened: the first look, the second look that finds no file, a look at a late card, a write after a change */
constexpr uint32_t FIRST_LOOK = 58u, NO_FILE = 258u, LATE = VIDEO_LATE_EVERY + 1u, QUIET = VIDEO_QUIET + 2u;
using Step = MemoryCard::Step;

class VideoChoice : public ::testing::Test {
protected:
    void SetUp() override { video_choice_state = {}; }
    static CardFile content(uint32_t choice) { return card_file(card_words(choice)); }
    void store(const CardFile &file) { card.files[VIDEO_FILE_PATH] = file; }
    const CardFile &file() { return card.files[VIDEO_FILE_PATH]; }
    const CardFile &copy() { return card.files[VIDEO_COPY_PATH]; }
    /* The file and its copy are written in the same tick */
    void expect_both(uint32_t choice)
    {
        EXPECT_EQ(file(), content(choice));
        EXPECT_EQ(copy(), content(choice));
    }
    void power_off()
    {
        video_choice_state = {};
        card.during.clear();
        card.before_each = nullptr;
        card.at_rest = true;
    }
    static void tick(uint32_t n = 1u)
    {
        while (n--)
            video_choice_step();
    }
    /* What SET does in the menu (video_menu.c) */
    static void set_scope(uint32_t scope)
    {
        const uint32_t now = video_choice_state.choice ? video_choice_state.choice : VIDEO_DEFAULT;
        video_choice_state.choice = (now & ~VIDEO_SCOPE) | scope | VIDEO_SCOPE_SET;
    }
    static void set_lines(bool on)
    {
        const uint32_t now = video_choice_state.choice ? video_choice_state.choice : VIDEO_DEFAULT;
        video_choice_state.choice = (now & ~LINES) | (on ? LINES : 0u) | VIDEO_MARKERS_SET;
    }
    NiceMock<MemoryCard> card;
};

/* ---- reading ---- */

TEST_F(VideoChoice, TheChoiceComesBackAfterPowerOff)
{
    tick(NO_FILE);
    set_scope(3u);
    set_lines(false);
    tick(QUIET);
    EXPECT_EQ(file(), content(CHOSEN | 3u));
    video_choice_state = {};
    EXPECT_EQ(video_choice(), 0u);
    tick(FIRST_LOOK);
    EXPECT_EQ(video_choice(), CHOSEN | 3u);
    EXPECT_CALL(card, remove).Times(0); /* nothing new, nothing written */
    tick(3000u);
}

TEST_F(VideoChoice, WithoutAGoodFileTheDefaultCountsAndNothingIsWritten)
{
    const auto changed = [](uint32_t word, uint32_t value, bool seal) { /* seal: the sum is right again */
        CardWords words = card_words(CHOSEN | 3u);
        words[word] = value;
        CardFile file = card_file(words);
        if (!seal)
            file[4u * 60u] ^= 1u;
        return file;
    };
    const CardFile good = content(CHOSEN | 3u);
    const std::pair<const char *, CardFile> bad[] = {
        {"empty", {}},
        {"a word too short", CardFile(good.begin(), good.end() - 4)},
        {"a byte too short", CardFile(good.begin(), good.end() - 1)},
        {"another magic", changed(0u, VIDEO_FILE_MAGIC + 1u, true)},
        {"an older version", changed(1u, VIDEO_FILE_VERSION - 1u, true)},
        {"a newer version", changed(1u, VIDEO_FILE_VERSION + 1u, true)},
        {"a wrong word in the middle", changed(2u, CHOSEN | 3u, false)},
        {"not chosen", content(3u)},
        {"unknown bits", content(CHOSEN | 0x43u)},
        {"the lowest unknown bit", content(CHOSEN | 4u)},
        {"all bits", content(~0u)},
        {"nothing", content(0u)},
        {"zeros", CardFile(VIDEO_FILE_BYTES, 0u)},
        {"ones", CardFile(VIDEO_FILE_BYTES, 0xFFu)},
    };
    for (const auto &[name, stored] : bad) {
        SCOPED_TRACE(name);
        SetUp();
        card.steps.clear();
        store(stored);
        tick(VIDEO_NO_LONGER - 1u);
        EXPECT_EQ(video_choice(), 0u);
        tick(3000u);
        EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
        EXPECT_EQ(file(), stored);
        EXPECT_EQ(card.count(Step::REMOVE), 0u);
        EXPECT_EQ(card.count(Step::OPEN), 4u); /* it and its copy are asked for twice */
    }
}

TEST_F(VideoChoice, EachChoiceThatCanBeStoredComesBack)
{
    for (uint32_t scope = 0u; scope < 4u; ++scope)
        for (uint32_t lines : {0u, LINES}) {
            SetUp();
            store(content(CHOSEN | lines | scope));
            tick(FIRST_LOOK);
            EXPECT_EQ(video_choice(), CHOSEN | lines | scope);
        }
}

TEST_F(VideoChoice, OneWrongBitInAnyWordIsNoFile)
{
    for (uint32_t word : {0u, 1u, 2u, 3u, CARD_WORDS - 2u, CARD_WORDS - 1u})
        for (uint32_t bit : {0u, 31u}) {
            SetUp();
            CardFile file = content(CHOSEN | 3u);
            file[4u * word + bit / 8u] ^= static_cast<uint8_t>(1u << bit % 8u);
            store(file);
            tick(NO_FILE);
            EXPECT_EQ(video_choice(), VIDEO_DEFAULT) << word << " " << bit;
        }
}

TEST_F(VideoChoice, SetBeforeTheReadingChangesOnlyItsOwnEntry)
{
    const std::pair<std::function<void()>, uint32_t> cases[] = {{[] { set_scope(2u); }, CHOSEN | LINES | 2u}, {[] { set_lines(false); }, CHOSEN | 3u}};
    for (const auto &[set, want] : cases) {
        SetUp();
        store(content(CHOSEN | LINES | 3u));
        set();
        tick(FIRST_LOOK);
        EXPECT_EQ(video_choice(), want);
        tick(QUIET);
        EXPECT_EQ(file(), content(want));
    }
}

TEST_F(VideoChoice, ACardCanShowItsFileOnlyAtTheSecondLook)
{
    store(content(CHOSEN | 3u));
    card.refuse = {Step::OPEN};
    tick(FIRST_LOOK);
    EXPECT_EQ(card.count(Step::OPEN), 2u); /* it and its copy */
    EXPECT_EQ(video_choice(), 0u);
    card.refuse.clear();
    tick(NO_FILE - FIRST_LOOK);
    EXPECT_EQ(video_choice(), CHOSEN | 3u);
}

TEST_F(VideoChoice, AFileThatCannotBeReadIsNotNoFile)
{
    for (bool press : {false, true}) {
        const uint32_t want = press ? CHOSEN : CHOSEN | 3u;
        SetUp();
        store(content(CHOSEN | 3u));
        card.refuse = {Step::READ};
        tick(1000u);
        EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
        if (press)
            set_scope(0u);
        tick(200u);
        EXPECT_EQ(file(), content(CHOSEN | 3u)); /* nobody knows what it holds, so it stays */
        card.refuse.clear();
        tick(LATE);
        EXPECT_EQ(video_choice(), want);
        tick(QUIET);
        EXPECT_EQ(file(), content(want));
    }
}

TEST_F(VideoChoice, AFileThatCanNeverBeReadIsReplacedAtTheNextChange)
{
    store(content(CHOSEN | 3u));
    card.refuse = {Step::READ};
    tick(3000u);
    const size_t looks = card.count(Step::OPEN);
    EXPECT_EQ(looks, 30u); /* VIDEO_LOOKS, about once a second */
    tick(3000u);
    EXPECT_EQ(card.count(Step::OPEN), looks);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.during[Step::REMOVE] = [this] { card.refuse.clear(); }; /* it was the file, not the card */
    set_scope(2u);
    tick(QUIET);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
}

TEST_F(VideoChoice, AFileThatComesAfterAllIsNotOverwritten)
{
    store(content(CHOSEN | 3u));
    card.refuse = {Step::OPEN};
    tick(NO_FILE + 1000u);
    card.refuse.clear();
    set_scope(2u);
    tick(2u * QUIET);
    EXPECT_EQ(video_choice(), CHOSEN | 2u); /* the lines are off, as in the file */
    EXPECT_EQ(file(), content(CHOSEN | 2u));
}

TEST_F(VideoChoice, ACameraThatIsNeverIdleHasTheToolsAfterFiveSeconds)
{
    store(content(CHOSEN | 2u));
    card.at_rest = false;
    tick(VIDEO_NO_LONGER - 1u);
    EXPECT_EQ(video_choice(), 0u);
    tick(3000u);
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
    EXPECT_TRUE(card.steps.empty());
    card.at_rest = true; /* then the file is read after all */
    tick(LATE);
    EXPECT_EQ(video_choice(), CHOSEN | 2u);
}

TEST_F(VideoChoice, ACardThatIsNotReadyIsLookedForAsLongAsTheCameraRuns)
{
    store(content(CHOSEN | 2u));
    card.ready = false;
    tick(VIDEO_NO_LONGER);
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
    card.steps.clear();
    tick(60000u);
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
    EXPECT_EQ(card.steps.size(), card.count(Step::MOUNT));
    EXPECT_NEAR(static_cast<double>(card.count(Step::MOUNT)), 60000.0 / LATE, 2.0); /* once a second */
    set_lines(false);
    card.ready = true;
    tick(LATE);
    EXPECT_EQ(video_choice(), CHOSEN | 2u); /* the file, and what SET has changed: that is the choice of the file, */
    tick(QUIET + MINUTE);
    EXPECT_EQ(card.count(Step::REMOVE), 0u); /* so nothing is written */
}

TEST_F(VideoChoice, TheCopyCountsOnlyWithoutAGoodFile)
{
    const CardFile good = content(CHOSEN | 3u), damaged(VIDEO_FILE_BYTES, 0xFFu);
    for (const auto &[first, want] : {std::pair<CardFile, uint32_t>{good, CHOSEN | 3u}, {damaged, CHOSEN | 2u}, {{}, CHOSEN | 2u}}) {
        SetUp();
        store(first);
        card.files[VIDEO_COPY_PATH] = content(CHOSEN | 2u);
        tick(FIRST_LOOK);
        EXPECT_EQ(video_choice(), want);
    }
}

/* Else no file and "not looked for the copy yet" would be the same, and the default would count */
TEST_F(VideoChoice, AClipThatBeginsBeforeTheCopyIsReadPutsTheReadingOff)
{
    store(CardFile(VIDEO_FILE_BYTES, 0xFFu));
    card.files[VIDEO_COPY_PATH] = content(CHOSEN | 2u);
    card.during[Step::CLOSE] = [this] { card.at_rest = false; };
    tick(NO_FILE + 1000u);
    EXPECT_EQ(card.count(Step::OPEN), 1u);
    card.at_rest = true;
    tick(LATE);
    EXPECT_EQ(video_choice(), CHOSEN | 2u);
}

/* ---- writing ---- */

TEST_F(VideoChoice, SeveralChangesAreOneWriteAfterTwoQuietSecondsInThisOrder)
{
    tick(NO_FILE);
    for (uint32_t scope : {2u, 3u, 0u, 1u, 2u, 3u}) {
        set_scope(scope);
        tick(QUIET - 10u);
    }
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    {
        InSequence order;
        EXPECT_CALL(card, mount(VIDEO_FILE_DRIVE));
        EXPECT_CALL(card, open(VIDEO_FILE_PATH, 0u)); /* has a file turned up after all? */
        EXPECT_CALL(card, open(VIDEO_COPY_PATH, 0u));
        EXPECT_CALL(card, open(VIDEO_FILE_PATH, 0u)); /* is it a good one, which has to stay until its copy is whole? */
        for (const char *path : {VIDEO_FILE_PATH, VIDEO_COPY_PATH}) {
            EXPECT_CALL(card, remove(path));
            EXPECT_CALL(card, create(path));
            EXPECT_CALL(card, map);
            EXPECT_CALL(card, write64);
            EXPECT_CALL(card, unmap);
            EXPECT_CALL(card, close);
            EXPECT_CALL(card, flush(VIDEO_FILE_DRIVE));
            EXPECT_CALL(card, open(path, 0u)); /* does the card have it? */
            EXPECT_CALL(card, read_file);
            EXPECT_CALL(card, close);
        }
    }
    tick(60000u);
    expect_both(CHOSEN | LINES | 3u);
}

TEST_F(VideoChoice, TheTwoQuietSecondsEndWithTheirLastTick)
{
    tick(NO_FILE);
    set_scope(2u);
    tick(VIDEO_QUIET);
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    tick();
    EXPECT_EQ(card.count(Step::CREATE), 2u);
}

TEST_F(VideoChoice, AChangeIsWrittenAsSoonAsTheMenuHasClosed)
{
    tick(NO_FILE);
    set_scope(2u);
    tick(20u);
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    card.menu_open = false;
    tick(VIDEO_CLOSED);
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    tick();
    expect_both(CHOSEN | LINES | 2u);
}

TEST_F(VideoChoice, AMenuThatClosesNearTheEndOfTheQuietSecondsDoesNotMakeThemLonger)
{
    tick(NO_FILE);
    set_scope(2u);
    tick(VIDEO_QUIET - 3u);
    card.menu_open = false;
    tick(3u);
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    tick();
    EXPECT_EQ(card.count(Step::CREATE), 2u);
}

/* REC closes the menu. The clip runs before the file is written, and the change is kept until it has ended */
TEST_F(VideoChoice, AClipThatClosesTheMenuGoesFirst)
{
    tick(NO_FILE);
    set_scope(2u);
    tick(20u);
    card.menu_open = false;
    tick(VIDEO_CLOSED / 2u);
    card.at_rest = false;
    tick(5000u);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.at_rest = true;
    tick();
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
}

TEST_F(VideoChoice, ClosingTheMenuDoesNotShortenThePauseAfterAFailedWrite)
{
    tick(NO_FILE);
    card.refuse = {Step::WRITE};
    set_scope(2u);
    tick(QUIET);
    EXPECT_EQ(card.count(Step::CREATE), 1u);
    card.menu_open = false;
    tick(MINUTE - 5u);
    EXPECT_EQ(card.count(Step::CREATE), 1u);
    card.refuse.clear();
    tick(6u);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
}

/* Canon's own files have the numbers 0 to 2. Such a number, or one below 0, is no file: it is neither read nor written nor closed */
TEST_F(VideoChoice, ANumberBelowThreeIsNoFile)
{
    store(content(CHOSEN | 3u));
    for (int32_t number : {INT32_MIN, -1, 0, 1, 2}) {
        SetUp();
        card.steps.clear();
        EXPECT_CALL(card, open).WillRepeatedly(::testing::Return(number));
        EXPECT_CALL(card, create).WillRepeatedly(::testing::Return(number));
        EXPECT_CALL(card, read_file).Times(0);
        EXPECT_CALL(card, write64).Times(0);
        EXPECT_CALL(card, close).Times(0);
        tick(NO_FILE);
        EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
        set_scope(2u);
        tick(QUIET);
        EXPECT_EQ(video_choice_state.failed, 1u) << number;
        ::testing::Mock::VerifyAndClearExpectations(&card);
    }
}

/* Canon says that it has read one byte less or more than the 512, and the content is right all the same */
TEST_F(VideoChoice, AnotherNumberOfBytesIsNoWholeFile)
{
    const CardFile good = content(CHOSEN | 3u);
    for (const auto &[got, whole] : {std::pair<int32_t, bool>{511, false}, {512, true}, {513, false}, {0, false}}) {
        SetUp();
        store(good);
        ON_CALL(card, read_file).WillByDefault([&good, got = got](int32_t, void *buffer, uint32_t bytes) {
            std::copy_n(good.begin(), bytes, static_cast<uint8_t *>(buffer));
            return got;
        });
        tick(NO_FILE);
        EXPECT_EQ(video_choice(), whole ? CHOSEN | 3u : VIDEO_DEFAULT) << got;
    }
}

TEST_F(VideoChoice, BackToTheStoredChoiceWritesNothing)
{
    store(content(VIDEO_DEFAULT));
    tick(FIRST_LOOK);
    set_scope(3u);
    tick(50u);
    set_scope(1u);
    tick(1000u);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
}

TEST_F(VideoChoice, NothingIsWrittenWhileAClipRuns)
{
    tick(NO_FILE);
    set_scope(2u);
    card.at_rest = false;
    card.steps.clear();
    tick(5000u);
    EXPECT_TRUE(card.steps.empty());
    EXPECT_EQ(video_choice(), CHOSEN | LINES | 2u); /* it counts all the same */
    card.at_rest = true;
    tick();
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
}

TEST_F(VideoChoice, AWriteThatFailsIsTriedAgainAfter1And2And4And8AndFrom16MinutesOnForEver)
{
    const struct { const char *name; std::set<Step> refuse; bool full; } faults[] = {
        {"create", {Step::CREATE}, false}, {"map", {Step::MAP}, false}, {"write", {Step::WRITE}, false}, {"read again", {Step::OPEN}, false}, {"full", {}, true}};
    for (const auto &fault : faults) {
        SCOPED_TRACE(fault.name);
        SetUp();
        card.files.clear();
        card.steps.clear();
        tick(NO_FILE);
        card.refuse = fault.refuse;
        card.full = fault.full;
        set_scope(2u);
        tick(QUIET);
        size_t tries = 1u;
        EXPECT_EQ(card.count(Step::CREATE), tries);
        for (uint32_t minutes : {1u, 2u, 4u, 8u, 16u, 16u}) {
            tick(minutes * MINUTE - 5u);
            EXPECT_EQ(card.count(Step::CREATE), tries) << minutes;
            tick(6u);
            EXPECT_EQ(card.count(Step::CREATE), ++tries) << minutes;
        }
        EXPECT_EQ(video_choice(), CHOSEN | LINES | 2u);
        EXPECT_EQ(card.count(Step::MAP), fault.refuse.count(Step::CREATE) ? 0u : tries);
        EXPECT_EQ(card.count(Step::UNMAP), fault.refuse.count(Step::CREATE) || fault.refuse.count(Step::MAP) ? 0u : tries);
        card.refuse.clear();
        card.full = false;
        tick(16u * MINUTE); /* the card is right again, and no other choice is needed */
        EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
        const size_t steps = card.steps.size();
        tick(60000u);
        EXPECT_EQ(card.steps.size(), steps);
    }
}

TEST_F(VideoChoice, AnotherChoiceIsWrittenWithoutTheLongPause)
{
    tick(NO_FILE);
    card.refuse = {Step::WRITE};
    set_scope(2u);
    tick(QUIET + 4u * MINUTE);
    card.refuse.clear();
    set_scope(3u);
    tick(QUIET);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 3u));
}

TEST_F(VideoChoice, BackToTheOldChoiceAfterAFailedWriteWritesItAgain)
{
    store(content(CHOSEN | LINES));
    tick(FIRST_LOOK);
    card.refuse = {Step::CREATE};
    set_scope(1u);
    tick(QUIET);
    EXPECT_EQ(file(), content(CHOSEN | LINES)); /* the good file is not begun */
    card.refuse.clear();
    set_scope(0u);
    tick(QUIET);
    expect_both(CHOSEN | LINES);
}

TEST_F(VideoChoice, ACardThatIsTakenOutIsNotWritten)
{
    store(content(VIDEO_DEFAULT));
    tick(FIRST_LOOK);
    card.ready = false;
    set_scope(2u);
    tick(QUIET + 5u * MINUTE);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.ready = true;
    tick(4u * MINUTE);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
}

/* No further step on the card, except to close what is open. After the clip the file is written */
TEST_F(VideoChoice, AClipCanBeginInEachStepOfTheWriting)
{
    const std::pair<Step, Step> last[] = {{Step::REMOVE, Step::REMOVE}, {Step::CREATE, Step::CLOSE}, {Step::MAP, Step::CLOSE},
                                          {Step::WRITE, Step::CLOSE},   {Step::CLOSE, Step::CLOSE},  {Step::FLUSH, Step::FLUSH}};
    for (const auto &[begins, ends] : last) {
        SCOPED_TRACE(begins);
        SetUp();
        card.files.clear();
        tick(NO_FILE);
        card.steps.clear();
        set_scope(2u);
        card.during[begins] = [this] { card.at_rest = false; };
        tick(QUIET);
        EXPECT_TRUE(card.during.empty());
        EXPECT_EQ(card.steps.back(), ends);
        EXPECT_EQ(card.count(Step::WRITE), begins == Step::WRITE || begins == Step::CLOSE || begins == Step::FLUSH);
        const size_t steps = card.steps.size();
        tick(20u * MINUTE);
        EXPECT_EQ(card.steps.size(), steps);
        EXPECT_FALSE(card.is_open());
        card.at_rest = true;
        tick(QUIET);
        EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
    }
}

/* What is still in Canon's memory may go to the card only when Canon is idle again: then the whole file is written once more */
TEST_F(VideoChoice, NothingIsFlushedOrReadBackInAClipThatBeganDuringTheWrite)
{
    tick(NO_FILE);
    set_scope(2u);
    card.steps.clear();
    card.during[Step::WRITE] = [this] { card.at_rest = false; };
    tick(QUIET);
    EXPECT_FALSE(card.is_open());
    EXPECT_EQ(card.count(Step::WRITE), 1u);
    EXPECT_EQ(card.count(Step::FLUSH) + card.count(Step::READ), 0u);
    card.at_rest = true;
    tick(MINUTE);
    EXPECT_EQ(card.count(Step::FLUSH), 2u);
    expect_both(CHOSEN | LINES | 2u);
}

/* The clip begins at any step of the writing, maybe a second one at any step of the next try, and then the power goes */
TEST_F(VideoChoice, AfterAClipAtAnyStepAndAPowerOffTheNewOrTheOldChoiceIsThere)
{
    const uint32_t old = CHOSEN | 3u, chosen = CHOSEN | 2u; /* neither is the default */
    const auto clip_at = [this](uint32_t step) {
        card.before_each = [this, left = step]() mutable {
            if (left-- == 0u)
                card.at_rest = false;
        };
    };
    const auto expect_a_choice = [&] {
        power_off();
        tick(NO_FILE);
        EXPECT_TRUE(video_choice() == chosen || video_choice() == old) << video_choice();
    };
    const auto begin = [&](uint32_t step) { /* 0: the clip never began */
        power_off();
        card.files = {{VIDEO_FILE_PATH, content(old)}};
        tick(FIRST_LOOK);
        set_scope(2u);
        clip_at(step);
        tick(QUIET);
        return !card.at_rest;
    };
    uint32_t first = 0u;
    for (; begin(first); ++first) {
        SCOPED_TRACE(first);
        expect_a_choice();
        for (uint32_t second = 0u;; ++second) {
            SCOPED_TRACE(second);
            (void)begin(first);
            card.at_rest = true;
            clip_at(second);
            tick(MINUTE + 1u);
            const bool began = !card.at_rest;
            expect_a_choice();
            if (!began)
                break;
        }
    }
    EXPECT_GE(first, 20u); /* both files */
}

TEST_F(VideoChoice, AClipThatBeginsWhileTheCardIsLookedForLeavesTheOldFile)
{
    store(content(CHOSEN | LINES | 2u));
    tick(FIRST_LOOK);
    set_scope(3u);
    card.during[Step::MOUNT] = [this] { card.at_rest = false; };
    tick(QUIET);
    EXPECT_EQ(card.steps.back(), Step::MOUNT);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 2u));
    card.at_rest = true;
    tick(2u * MINUTE);
    EXPECT_EQ(file(), content(CHOSEN | LINES | 3u));
}

/* What stood in the buffer from the last write must not be taken for the file */
TEST_F(VideoChoice, AReadThatBringsNothingIsNotTheLastWrite)
{
    tick(NO_FILE);
    set_scope(2u);
    ON_CALL(card, read_file).WillByDefault([](int32_t, void *, uint32_t bytes) { return static_cast<int32_t>(bytes); }); /* "done", and no byte came */
    tick(QUIET);
    EXPECT_EQ(video_choice_state.failed, 1u);
}

} // namespace
