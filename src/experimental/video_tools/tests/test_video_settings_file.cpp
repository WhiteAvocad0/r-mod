/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The settings of R Mod's pages on the card, in two files (video_settings_file.c with video_file.inc): one of the two is always whole, an image without the
 * pages can have written the first one, and nothing changes under an open page. How one file is written, step by step, stands in test_video_choice.cpp.
 * Built with and without the quick row, which has the places of the diagrams in the file.
 * Real: both, and video_settings.c. Mocks: the card with Canon's file functions (support/video_file_canon.h) and whether a page is open. Limits: files of 0, 200, 511, 512 and 513 bytes,
 * the number of a file through 0 and as far from the other one as it can be. */
#include "support/file_numbers.h"
#include "support/video_file_canon.h"

extern "C" {
#include "scopes.h"
#include "video_page.h"
#include "video_settings.h"
}

using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t CHOSEN = VIDEO_CHOSEN, LINES = VIDEO_MARKERS, SECOND = 50u, MINUTE = VIDEO_AGAIN;
constexpr uint32_t FOR_EVER = 0xFFFFFFFFu; /* reads that fail */
constexpr uint32_t FIRST_LOOK = 59u, NO_FILE = 258u, QUIET = VIDEO_QUIET + 4u; /* ticks, as in test_video_choice.cpp */
const std::string FIRST = VIDEO_FILE_PATH, SECOND_FILE = VIDEO_FILE_PATH_2;
using Step = MemoryCard::Step;
using Settings = std::map<uint32_t, uint32_t>;

class Page {
public:
    MOCK_METHOD(uint32_t, busy, ());
    Page() { now = this; }
    static inline Page *now = nullptr;
};

class VideoSettingsFile : public ::testing::Test {
protected:
    void SetUp() override { power_off(); }
    static void power_off()
    {
        video_choice_state = {};
        video_settings_state = {};
    }
    static CardFile content(uint32_t choice) { return card_file(card_words(choice)); }
    /* A file of an image with the pages: a byte for each setting; what is not named was never chosen */
    static CardFile stored(const Settings &values, uint32_t turn = 1u, uint32_t count = VIDEO_SETTINGS)
    {
        const auto kind = values.find(VIDEO_SET_SCOPE_KIND);
        CardWords words = card_words(CHOSEN | LINES | (kind != values.end() && kind->second == 1u ? 3u : 1u));
        words[3] = count;
        for (const auto &[setting, value] : values)
            words[3u + word_in_file(setting)] |= byte_in_file(setting, value) << 8u * (setting % 4u);
        words[CARD_WORDS - 2u] = turn;
        return card_file(words);
    }
    /* The number of a file on the card, which goes up with each change that is written */
    uint32_t turn_of(const std::string &name)
    {
        const CardFile &file = card.files[name];
        uint32_t turn = 0u;
        EXPECT_EQ(file.size(), VIDEO_FILE_BYTES);
        if (file.size() == VIDEO_FILE_BYTES)
            std::copy_n(file.begin() + 4 * (CARD_WORDS - 2), 4, reinterpret_cast<uint8_t *>(&turn));
        return turn;
    }
    static void tick(uint32_t n = 1u)
    {
        while (n--)
            video_choice_step();
    }
    void choose(const Settings &values)
    {
        for (const auto &[setting, value] : values)
            video_setting_choose(setting, value);
    }
    static void expect_nothing_known()
    {
        for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s)
            EXPECT_EQ(video_settings_state.used[s], 0u) << s;
    }
    /* These settings count now, and all others are where they start */
    static void expect_used(const Settings &values)
    {
        for (uint32_t s = 0u; s < VIDEO_SETTINGS; ++s) {
            const auto value = values.find(s);
            EXPECT_EQ(video_setting_is(s, value != values.end() ? value->second : setting_values[s].start), 1u) << "setting " << s;
        }
    }
    /* After power off these are read back, and nothing is written */
    void expect_after_power_off(const Settings &values)
    {
        power_off();
        tick(FIRST_LOOK);
        expect_used(values);
        card.steps.clear();
        tick(3000u);
        EXPECT_EQ(card.count(Step::REMOVE), 0u);
    }
    NiceMock<MemoryCard> card;
    NiceMock<Page> page;
};

/* ---- two files ---- */

TEST_F(VideoSettingsFile, TheSettingsComeBackAfterPowerOff)
{
    Settings all = {{VIDEO_SET_SCOPE_REAR, 1u}, {VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 4u},
                          {VIDEO_SET_WAVEFORM_SIZE, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}, {VIDEO_SET_WAVEFORM_TYPE, 3u}, {VIDEO_SET_WAVEFORM_GAIN, 2u},
                          {VIDEO_SET_WAVEFORM_LEVEL, 6u}, {VIDEO_SET_WAVEFORM_SCALE, 1u}, {VIDEO_SET_VECTOR_SIDE, 1u}, {VIDEO_SET_VECTOR_GAIN, 2u},
                          {VIDEO_SET_VECTOR_SCALE, 1u}, {VIDEO_SET_COLOUR_KEY, 1u}, {VIDEO_SET_MARKERS, 1u}, {VIDEO_SET_CANON_HISTOGRAM, 1u},
                          {VIDEO_SET_TRACE_ATTACK, 2u}, {VIDEO_SET_TRACE_PERSISTENCE, 1u}, {VIDEO_SET_VECTOR_TYPE, 1u},
                          {VIDEO_SET_VECTOR_SIZE, 0u}}; /* with its highest gain the vectorscope has no other size */
    for (uint32_t s = VIDEO_SET_SCOPE_TAP; s < VIDEO_SETTINGS; ++s) /* these do not depend on each other */
        all[s] = setting_values[s].values - 1u;
    ASSERT_EQ(all.size(), static_cast<size_t>(VIDEO_SETTINGS));
    tick(NO_FILE);
    choose(all);
    tick(QUIET);
    EXPECT_FALSE(card.files[FIRST].empty());
    EXPECT_EQ(card.files[FIRST], card.files[SECOND_FILE]);
    expect_after_power_off(all);
}

/* The power goes at each step of a write, and once more at each step of the next one. The start is a card with both files, with one of them, with an older
 * one, and with the first one written by an image without the pages, so that only the second one has the settings. What counts after it is the value from before
 * the change or the new one, never the start value 0 */
TEST_F(VideoSettingsFile, WheneverThePowerGoesTheOldSettingsAreThereOrTheNewOnes)
{
    using Files = std::map<std::string, CardFile>;
    const auto opacity = [](uint32_t value, uint32_t turn) { return stored({{VIDEO_SET_SCOPE_OPACITY, value}}, turn); };
    const auto start = [this](const Files &files) {
        power_off();
        card.files = files;
        tick(FIRST_LOOK);
        return video_setting_used(VIDEO_SET_SCOPE_OPACITY);
    };
    /* The card at each step of the write after this change */
    const auto cuts = [this](uint32_t value) {
        std::vector<Files> cards;
        card.before_each = [&] { cards.push_back(card.files); };
        choose({{VIDEO_SET_SCOPE_OPACITY, value}});
        tick(QUIET);
        card.before_each = nullptr;
        EXPECT_EQ(card.files[FIRST], card.files[SECOND_FILE]);
        cards.push_back(card.files);
        return cards;
    };
    const Files starts[] = {{{FIRST, opacity(1u, 7u)}, {SECOND_FILE, opacity(1u, 7u)}}, {{FIRST, opacity(1u, 7u)}},
                            {{SECOND_FILE, opacity(1u, 7u)}},                           {{FIRST, opacity(1u, 7u)}, {SECOND_FILE, opacity(4u, 6u)}},
                            {{FIRST, opacity(4u, 6u)}, {SECOND_FILE, opacity(1u, 7u)}}, {{FIRST, content(CHOSEN | LINES | 1u)}, {SECOND_FILE, opacity(1u, 7u)}}};
    for (const Files &files : starts) {
        ASSERT_EQ(start(files), 1u);
        const std::vector<Files> first = cuts(2u);
        EXPECT_GT(first.size(), 20u); /* ten steps for each file, and the look at the card */
        for (size_t i = 0u; i < first.size(); ++i) {
            const uint32_t before = start(first[i]);
            ASSERT_TRUE(before == 1u || before == 2u) << "step " << i << ": " << before;
            for (const Files &second : cuts(3u)) {
                const uint32_t now = start(second);
                ASSERT_TRUE(now == before || now == 3u) << "after step " << i << ": " << now;
            }
        }
        EXPECT_EQ(start(first.back()), 2u);
    }
}

/* Else the two files would have the same number and another content, and which one counts after power off would be chance */
TEST_F(VideoSettingsFile, AChoiceBetweenTheTwoWritesComesIntoBothFilesWithTheNextNumber)
{
    const CardFile before = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 7u);
    card.files = {{FIRST, before}, {SECOND_FILE, before}};
    tick(FIRST_LOOK);
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    card.during[Step::FLUSH] = [this] { choose({{VIDEO_SET_SCOPE_OPACITY, 3u}}); };
    tick(QUIET);
    EXPECT_TRUE(card.during.empty());
    EXPECT_EQ(card.files[FIRST], stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, 8u));
    EXPECT_EQ(card.files[SECOND_FILE], card.files[FIRST]);
    tick(QUIET);
    EXPECT_EQ(turn_of(FIRST), 9u);
    EXPECT_EQ(card.files[SECOND_FILE], card.files[FIRST]);
    expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 3u}});
}

TEST_F(VideoSettingsFile, PowerOffInTheMiddleOfAWriteLeavesAWholeFile)
{
    const CardFile whole = stored({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}}, 8u), other = stored({}, 9u);
    const CardFile halves[] = {{}, CardFile(other.begin(), other.begin() + 200)};
    for (const std::string &name : {FIRST, SECOND_FILE})
        for (int half = -1; half < 2; ++half) {
            power_off();
            card.files = {{name, whole}};
            if (half >= 0)
                card.files[name == FIRST ? SECOND_FILE : FIRST] = halves[half];
            tick(FIRST_LOOK);
            expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}});
        }
}

TEST_F(VideoSettingsFile, TheNewerFileCountsAlsoWhenItsNumberRunsOver)
{
    const std::pair<uint32_t, uint32_t> turns[] = {{1u, 2u}, {4u, 5u}, {0xFFFFFFFFu, 0u}, {0x7FFFFFFFu, 0x80000000u}};
    for (const auto &[old, newer] : turns)
        for (bool first : {false, true}) {
            power_off();
            const CardFile a = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, old), b = stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, newer);
            card.files = {{FIRST, first ? b : a}, {SECOND_FILE, first ? a : b}};
            tick(FIRST_LOOK);
            expect_used({{VIDEO_SET_SCOPE_OPACITY, 2u}});
            choose({{VIDEO_SET_SCOPE_OPACITY, 3u}});
            tick(QUIET);
            expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 3u}});
        }
}

/* A number counts as newer when it is less than half of all numbers ahead. With the same number in both, or just half of them apart, the first file counts */
TEST_F(VideoSettingsFile, WhichFileIsNewerAtTheLimits)
{
    const struct { uint32_t first, second, newer; } all[] = {
        {7u, 7u, 1u}, {7u, 6u, 1u}, {7u, 8u, 2u}, {0u, 0x7FFFFFFFu, 2u}, {0u, 0x80000000u, 1u}, {0u, 0x80000001u, 1u}, {0u, 0xFFFFFFFFu, 1u},
    };
    for (const auto &one : all) {
        power_off();
        card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, one.first)}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, one.second)}};
        tick(FIRST_LOOK);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), one.newer) << one.first << " " << one.second;
    }
}

/* The newer file is damaged: the older one counts, whole. A file that is empty or too short, with another beginning or version, and with one wrong bit in any
 * of its words, that of the sum too */
TEST_F(VideoSettingsFile, ADamagedFileNeverCounts)
{
    const CardFile old = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 1u), good = stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, 2u);
    std::vector<CardFile> all;
    for (const size_t size : {size_t{0}, size_t{1}, size_t{VIDEO_FILE_BYTES / 2u}, size_t{VIDEO_FILE_BYTES - 1u}})
        all.emplace_back(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size));
    for (size_t bit = 0; bit < 8u * VIDEO_FILE_BYTES; bit += bit % 32u ? 1u : 31u) { /* the first and the last one of each word */
        all.push_back(good);
        all.back()[bit / 8u] ^= uint8_t(1u << bit % 8u);
    }
    for (const auto &[word, value] : {std::pair<uint32_t, uint32_t>{0u, VIDEO_FILE_MAGIC - 1u}, {0u, VIDEO_FILE_MAGIC + 1u}, {1u, VIDEO_FILE_VERSION - 1u},
                                      {1u, VIDEO_FILE_VERSION + 1u}, {1u, 0xFFFFFFFFu}}) {
        CardWords words;
        std::copy(good.begin(), good.end(), reinterpret_cast<uint8_t *>(words.data()));
        words[word] = value;
        all.push_back(card_file(words)); /* with the right sum */
    }
    for (size_t i = 0; i <= all.size(); ++i) {
        power_off();
        card.files = {{FIRST, i < all.size() ? all[i] : good}, {SECOND_FILE, old}};
        tick(FIRST_LOOK);
        ASSERT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), i < all.size() ? 1u : 2u) << i;
    }
}

/* Only 1 says that the card can be used, and it is asked again for as long as the camera runs */
TEST_F(VideoSettingsFile, EachAnswerOfTheCard)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_OPACITY, 2u}})}};
    for (const int32_t answer : {INT32_MIN, -1, 0, 2, 3, INT32_MAX}) {
        power_off();
        EXPECT_CALL(card, mount(::testing::_)).WillRepeatedly(::testing::Return(answer));
        card.steps.clear();
        tick(2000u);
        EXPECT_EQ(card.count(Step::OPEN), 0u) << answer;
        ::testing::Mock::VerifyAndClearExpectations(&card);
        tick(60u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_OPACITY), 2u) << answer;
    }
}

/* ---- an image without the pages, on the same card ---- */

TEST_F(VideoSettingsFile, AFileOfAnImageWithoutThePages)
{
    const std::pair<uint32_t, Settings> choices[] = {{CHOSEN | LINES | 1u, {}},
                                                     {CHOSEN | LINES | 3u, {{VIDEO_SET_SCOPE_KIND, 1u}}},
                                                     {CHOSEN | 2u, {{VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB}, {VIDEO_SET_MARKERS, 1u}}},
                                                     {CHOSEN, {{VIDEO_SET_SCOPE_REAR, 1u}, {VIDEO_SET_MARKERS, 1u}}}};
    for (const auto &[choice, settings] : choices) {
        power_off();
        card.files = {{FIRST, content(choice)}};
        tick(FIRST_LOOK);
        expect_used(settings);
        EXPECT_EQ(video_choice(), choice);
    }
}

/* It writes the first file only. All that it does not know comes from the second one */
TEST_F(VideoSettingsFile, WhatWasChosenInSuchAnImageGoesOverTheSettings)
{
    const Settings settings = {{VIDEO_SET_WAVEFORM_SIDE, 1u}, {VIDEO_SET_SCOPE_OPACITY, 3u}, {VIDEO_SET_WAVEFORM_TYPE, 3u}, {VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_FINDER, 0u}};
    const std::pair<uint32_t, Settings> choices[] = {{LINES | 1u, {{VIDEO_SET_SCOPE_KIND, 0u}, {VIDEO_SET_WAVEFORM_TYPE, 0u}}},
                                                     {LINES | 2u, {{VIDEO_SET_SCOPE_KIND, 0u}}},
                                                     {3u, {{VIDEO_SET_MARKERS, 1u}}},
                                                     {0u, {{VIDEO_SET_SCOPE_REAR, 1u}, {VIDEO_SET_MARKERS, 1u}}}};
    for (const auto &[choice, over] : choices) {
        power_off();
        card.files = {{FIRST, content(CHOSEN | choice)}, {SECOND_FILE, stored(settings, 7u)}};
        Settings want = over;
        want.insert(settings.begin(), settings.end());
        tick(FIRST_LOOK);
        expect_used(want);
        choose({{VIDEO_SET_WAVEFORM_SIDE, 0u}});
        want[VIDEO_SET_WAVEFORM_SIDE] = 0u;
        tick(QUIET);
        expect_after_power_off(want);
    }
}

/* Its choice is one word of our first file */
TEST_F(VideoSettingsFile, SuchAnImageFindsOurLastChoiceInTheFirstFile)
{
    const std::pair<Settings, uint32_t> changes[] = {{{{VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_SPOT}}, LINES | 1u},
                                                     {{{VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB}}, LINES | 2u},
                                                     {{{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_MARKERS, 1u}}, 3u},
                                                     {{{VIDEO_SET_SCOPE_REAR, 1u}}, 0u}};
    tick(NO_FILE);
    for (const auto &[change, choice] : changes) {
        choose(change);
        tick(QUIET);
        CardWords words;
        ASSERT_EQ(card.files[FIRST].size(), sizeof words);
        std::copy(card.files[FIRST].begin(), card.files[FIRST].end(), reinterpret_cast<uint8_t *>(words.data()));
        EXPECT_EQ(words[2], CHOSEN | choice);
    }
}

/* It knows less than the pages do: its "Off" is also a diagram of the processor, and its "Waveform" also one that is on in the viewfinder only. So what the
 * user has not changed there stays as the pages have left it. */
TEST_F(VideoSettingsFile, SuchAnImageChangesOnlyWhatWasChangedInIt)
{
    const Settings chosen[] = {
        {{VIDEO_SET_SCOPE_REAR, 1u}, {VIDEO_SET_SCOPE_FINDER, 0u}},
        {{VIDEO_SET_SCOPE_REAR, 1u}},
        {{VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_ONE_LINE}},
        {{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_MARKERS, 1u}},
#ifdef VIDEO_COUNTED_KINDS
        {{VIDEO_SET_SCOPE_KIND, VIDEO_KIND_HISTOGRAM}},
        {{VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE}, {VIDEO_SET_SCOPE_FINDER, 0u}},
#endif
    };
    for (size_t i = 0u; i < std::size(chosen); ++i) {
        SCOPED_TRACE(i);
        power_off();
        card.files.clear();
        tick(NO_FILE);
        choose(chosen[i]);
        tick(QUIET);
        const CardFile ours = card.files[FIRST];
        ASSERT_EQ(ours.size(), sizeof(CardWords));
        const uint32_t choice = ours[8] | ours[9] << 8; /* what such an image finds */

        card.files[FIRST] = content(choice ^ LINES); /* the framing lines were switched there */
        Settings want = chosen[i];
        want[VIDEO_SET_MARKERS] = choice & LINES ? VIDEO_OFF : VIDEO_ON;
        expect_after_power_off(want);
        card.files[FIRST] = content(choice); /* and back again */
        expect_after_power_off(chosen[i]);

        const uint32_t other = (choice & VIDEO_SCOPE) == SCOPES_VECTORSCOPE ? 0u : SCOPES_VECTORSCOPE; /* now the diagram, and the lines stay */
        card.files[FIRST] = content((choice & ~VIDEO_SCOPE) | other);
        want = chosen[i];
        want[VIDEO_SET_SCOPE_REAR] = other ? VIDEO_ON : VIDEO_OFF;
        want[VIDEO_SET_SCOPE_KIND] = 1u;
        expect_after_power_off(want);
    }
}

/* ---- damaged and older files ---- */

TEST_F(VideoSettingsFile, AValueThatTheListDoesNotHaveCostsOnlyItself)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 6u}, {VIDEO_SET_WAVEFORM_SIZE, 0xFEu}})}};
    tick(FIRST_LOOK);
    expect_used({{VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u}});
}

TEST_F(VideoSettingsFile, AFileWithFewerSettings)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}}, 1u, 3u)}};
    tick(FIRST_LOOK);
    expect_used({{VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u}});
}

TEST_F(VideoSettingsFile, WhatWasChosenBeforeTheReadingStaysAndIsWritten)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 3u}})}};
    choose({{VIDEO_SET_SCOPE_OPACITY, 1u}});
    tick();
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT); /* it counts at once */
    tick(FIRST_LOOK);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 1u}});
    tick(QUIET);
    expect_after_power_off({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 1u}});
}

TEST_F(VideoSettingsFile, FilesThatCannotBeReadAreNotNoFiles)
{
    const CardFile both = stored({{VIDEO_SET_SCOPE_KIND, 1u}});
    for (bool change : {false, true}) {
        power_off();
        card.files = {{FIRST, both}, {SECOND_FILE, both}};
        card.refuse = {Step::READ};
        tick(1000u);
        expect_used({});
        Settings want = {{VIDEO_SET_SCOPE_KIND, 1u}};
        if (change)
            want[VIDEO_SET_SCOPE_OPACITY] = 2u;
        choose(change ? Settings{{VIDEO_SET_SCOPE_OPACITY, 2u}} : Settings{});
        EXPECT_EQ(card.files[FIRST], both);
        card.refuse.clear();
        tick(SECOND + 2u);
        expect_used(want);
        tick(QUIET);
        expect_after_power_off(want);
    }
}

/* Each of them may be the only one with the settings, so the start values count and nothing is written, however often something is chosen. It ends with the first
 * read that says something: the settings, or that a file is missing or damaged */
TEST_F(VideoSettingsFile, FilesThatCanNeverBeReadAreNotWrittenOver)
{
    const CardFile both = stored({{VIDEO_SET_SCOPE_KIND, 1u}});
    enum { READ_AGAIN, FIRST_DAMAGED, SECOND_MISSING };
    for (int end : {READ_AGAIN, FIRST_DAMAGED, SECOND_MISSING}) {
        power_off();
        card.files = {{FIRST, both}, {SECOND_FILE, both}};
        card.unreadable = {{FIRST, FOR_EVER}, {SECOND_FILE, FOR_EVER}};
        tick(3000u);
        expect_used({});
        card.steps.clear();
        tick(3000u);
        EXPECT_EQ(card.count(Step::OPEN), 0u) << "without a change it is not asked for any more";
        choose({{VIDEO_SET_SCOPE_OPACITY, 1u}});
        tick(20u * MINUTE);
        choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
        tick(20u * MINUTE);
        EXPECT_LT(card.count(Step::OPEN), 200u) << "and not over and over";
        EXPECT_EQ(card.count(Step::REMOVE), 0u);
        expect_used({{VIDEO_SET_SCOPE_OPACITY, 2u}});
        if (end == READ_AGAIN)
            card.unreadable.clear();
        else if (end == FIRST_DAMAGED)
            card.files[FIRST].resize(200u), card.unreadable.erase(FIRST);
        else
            card.files.erase(SECOND_FILE);
        choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
        card.removed.clear();
        card.during[Step::FLUSH] = [this] { card.unreadable.clear(); }; /* the new files can be read */
        tick(QUIET + 40u * SECOND);
        ASSERT_EQ(card.removed.size(), 2u);
        if (end != READ_AGAIN) {
            EXPECT_EQ(card.removed[0], end == FIRST_DAMAGED ? FIRST : SECOND_FILE) << "first the one that has nothing to lose";
        }
        Settings want = {{VIDEO_SET_SCOPE_OPACITY, 2u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}};
        if (end == READ_AGAIN)
            want[VIDEO_SET_SCOPE_KIND] = 1u;
        expect_after_power_off(want);
    }
}

/* The files can be read again at any moment, also between the last look that gives up and the write. What they hold is taken in first, and only then
 * the change is written: never the start values over settings that nobody has seen */
TEST_F(VideoSettingsFile, FilesThatCanBeReadAgainJustBeforeTheWriteAreTakenIn)
{
    const CardFile both = stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 7u), choice = content(CHOSEN | 3u);
    for (const auto &[first, second] : {std::pair(both, both), std::pair(both, CardFile()), std::pair(CardFile(), both), std::pair(choice, both), std::pair(choice, CardFile())})
        for (uint32_t fails = 2u * VIDEO_LOOKS - 2u; fails <= 2u * VIDEO_LOOKS + 2u; ++fails) { /* so many at the start and before the write */
            if (fails > 2u * VIDEO_LOOKS && (first.empty() || second.empty()))
                continue; /* an only file is replaced after them */
            SCOPED_TRACE(fails);
            power_off();
            card.files.clear();
            if (!first.empty())
                card.files[FIRST] = first;
            if (!second.empty())
                card.files[SECOND_FILE] = second;
            card.unreadable = {{FIRST, fails}, {SECOND_FILE, fails}};
            tick(2000u);
            expect_used({});
            choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
            Settings want = {{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}};
            if (first == choice)
                want[VIDEO_SET_MARKERS] = 1u;
            tick(2u * MINUTE);
            expect_used(want);
            card.unreadable.clear();
            expect_after_power_off(want);
        }
}

/* The same with files that a card has not shown before: each open was refused */
TEST_F(VideoSettingsFile, FilesThatComeJustBeforeTheWriteAreTakenInToo)
{
    tick(NO_FILE);
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    card.steps.clear();
    card.before_each = [this] {
        if (card.files.empty() && card.count(Step::OPEN) == 3u) /* the look before the write has asked for both */
            card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 7u)}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 7u)}};
    };
    tick(QUIET + 3u * SECOND);
    card.before_each = nullptr;
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
    expect_after_power_off({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
}

/* A whole file that says nothing is none: nobody waits for it */
TEST_F(VideoSettingsFile, AWholeFileWithoutAnyChoiceIsReplaced)
{
    card.files = {{FIRST, content(0u)}, {SECOND_FILE, content(0u)}};
    tick(NO_FILE);
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    tick(QUIET);
    EXPECT_EQ(card.count(Step::REMOVE), 2u);
    expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 2u}});
}

/* The worst card: it can be read only when a write is about to begin, for ever. Nothing is written, and it is not asked at each tick. When it is right again,
 * so are the settings */
TEST_F(VideoSettingsFile, FilesThatCanBeReadOnlyBeforeTheWriteAreNotWrittenOver)
{
    const CardFile both = stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 7u);
    card.files = {{FIRST, both}, {SECOND_FILE, both}};
    card.unreadable = {{FIRST, VIDEO_LOOKS}, {SECOND_FILE, VIDEO_LOOKS}};
    tick(2000u);
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    card.steps.clear();
    for (uint32_t i = 0u; i < 10u * MINUTE; ++i) {
        if (!card.unreadable[FIRST] && !card.unreadable[SECOND_FILE])
            card.unreadable = {{FIRST, VIDEO_LOOKS}, {SECOND_FILE, VIDEO_LOOKS}};
        tick();
    }
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    EXPECT_EQ(card.files[FIRST], both);
    EXPECT_LT(card.count(Step::OPEN), 3u * 10u * MINUTE / SECOND);
    card.unreadable.clear();
    tick(QUIET);
    expect_after_power_off({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
}

/* ---- a read that fails says nothing about the file ---- */

/* One file has the newest settings and cannot be read for some looks, one in a second. With the fourth one the older file counts, before the start values would */
TEST_F(VideoSettingsFile, TheNewestSettingsAreAskedForFourTimes)
{
    for (const std::string &name : {FIRST, SECOND_FILE})
        for (uint32_t fails : {1u, 3u, 4u, FOR_EVER}) {
            power_off();
            card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 6u)}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 6u)}};
            card.files[name] = stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, 7u);
            card.unreadable = {{name, fails}};
            const uint32_t looks = std::min(fails, 3u);
            tick(FIRST_LOOK + (looks - 1u) * (SECOND + 1u));
            expect_nothing_known();
            EXPECT_EQ(video_choice(), 0u) << "the start values never come between";
            tick(SECOND + 1u);
            expect_used({{VIDEO_SET_SCOPE_OPACITY, fails < 4u ? 2u : 1u}});
            card.unreadable.clear();
        }
}

/* The choice of an image without the pages is no reason to go on without the settings, so here it is asked for half a minute */
TEST_F(VideoSettingsFile, AChoiceAloneDoesNotTakeThePlaceOfSettingsThatCannotBeRead)
{
    for (uint32_t fails : {1u, VIDEO_LOOKS - 1u, VIDEO_LOOKS}) {
        power_off();
        card.files = {{FIRST, content(CHOSEN | 1u)}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_OPACITY, 2u}}, 7u)}};
        card.unreadable = {{SECOND_FILE, fails}};
        tick(FIRST_LOOK + VIDEO_LOOKS * (SECOND + 1u));
        Settings want = {{VIDEO_SET_MARKERS, 1u}};
        if (fails < VIDEO_LOOKS)
            want[VIDEO_SET_SCOPE_OPACITY] = 2u;
        expect_used(want);
        EXPECT_EQ(card.count(Step::REMOVE), 0u);
    }
}

/* A file cannot be read for some looks, at the start or when a change is to be written, and the power goes at any step. The reads work again after it. What counts
 * then is the value from before or the new one, and never the start value */
TEST_F(VideoSettingsFile, AReadThatFailsAndAPowerCutLoseNothing)
{
    using Files = std::map<std::string, CardFile>;
    const auto opacity = [](uint32_t turn) { return stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, turn); };
    const CardFile choice = content(CHOSEN | LINES | 1u), damaged(200u, 0u);
    const struct {
        Files files;
        const char *what;
    } starts[] = {{{{FIRST, opacity(7u)}, {SECOND_FILE, opacity(7u)}}, "both"},        {{{FIRST, opacity(7u)}, {SECOND_FILE, opacity(6u)}}, "the first is newer"},
                  {{{FIRST, opacity(6u)}, {SECOND_FILE, opacity(7u)}}, "the second is newer"}, {{{FIRST, opacity(7u)}}, "only the first"},
                  {{{SECOND_FILE, opacity(7u)}}, "only the second"},                      {{{FIRST, opacity(7u)}, {SECOND_FILE, damaged}}, "the second is damaged"},
                  {{{FIRST, damaged}, {SECOND_FILE, opacity(7u)}}, "the first is damaged"}, {{{FIRST, choice}, {SECOND_FILE, opacity(7u)}}, "an image without the pages"}};
    const auto has_settings = [](const Files &files, const std::string &name) {
        const auto file = files.find(name);
        return file != files.end() && file->second.size() == VIDEO_FILE_BYTES && file->second[12u] != 0u; /* word 3 */
    };
    for (const auto &start : starts)
        for (const std::string &name : {FIRST, SECOND_FILE})
            for (uint32_t fails : {1u, 3u, VIDEO_LOOKS - 1u, FOR_EVER})
                for (bool at_start : {false, true}) {
                    SCOPED_TRACE(std::string(start.what) + ", " + name + ", " + std::to_string(fails) + (at_start ? ", at the start" : ", at the write"));
                    const bool other = has_settings(start.files, name == FIRST ? SECOND_FILE : FIRST);
                    if (fails == FOR_EVER && !other)
                        continue; /* given up at last: FilesThatCanNeverBeReadAreNotWrittenOver, AnOnlyFileThatCannotBeReadIsReplacedAtLast */
                    power_off();
                    card.files = start.files;
                    card.unreadable.clear();
                    if (at_start)
                        card.unreadable[name] = fails;
                    tick(FIRST_LOOK + VIDEO_LOOKS * (SECOND + 1u));
                    ASSERT_EQ(video_setting_used(VIDEO_SET_SCOPE_OPACITY), 1u);
                    if (!at_start)
                        card.unreadable[name] = fails;
                    std::vector<Files> cards;
                    card.before_each = [&] { cards.push_back(card.files); };
                    card.during[Step::REMOVE] = [&] {
                        if (!at_start && fails < 4u && card.files.count(name)) {
                            EXPECT_EQ(card.unreadable[name], 0u) << "nothing is written before both were read";
                        }
                    };
                    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
                    tick(QUIET + VIDEO_LOOKS * (SECOND + 1u) + 2u * MINUTE);
                    card.before_each = nullptr;
                    card.during.clear();
                    cards.push_back(card.files);
                    card.unreadable.clear();
                    ASSERT_GT(cards.size(), 20u);
                    for (size_t i = 0u; i < cards.size(); ++i) {
                        if (i && cards[i] == cards[i - 1u])
                            continue;
                        power_off();
                        card.files = cards[i];
                        tick(FIRST_LOOK);
                        const uint32_t now = video_setting_used(VIDEO_SET_SCOPE_OPACITY);
                        ASSERT_TRUE(now == 1u || now == 2u) << "step " << i << ": " << now;
                    }
                }
}

/* Its settings have come from the file that cannot be read any more. After half a minute they are written again: first over that file, and the good one of the other
 * image stays until it is whole */
TEST_F(VideoSettingsFile, AnOnlyFileThatCannotBeReadIsReplacedAtLast)
{
    const CardFile choice = content(CHOSEN | LINES | 1u);
    for (const CardFile &other : {choice, CardFile{}}) {
        power_off();
        card.files = {{FIRST, other}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 7u)}};
        tick(FIRST_LOOK);
        card.unreadable = {{SECOND_FILE, FOR_EVER}};
        choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
        card.steps.clear();
        tick(QUIET + (VIDEO_LOOKS - 2u) * (SECOND + 1u));
        EXPECT_EQ(card.count(Step::REMOVE), 0u);
        card.removed.clear();
        card.during[Step::FLUSH] = [this] { card.unreadable.clear(); }; /* the new files can be read */
        tick(3u * SECOND);
        ASSERT_EQ(card.removed.size(), 2u);
        EXPECT_EQ(card.removed[0], other.empty() ? FIRST : SECOND_FILE);
        expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}});
    }
}

/* The new file is whole on the card, only the read after it has failed. So it is the newest one, and the next write begins with the other one */
TEST_F(VideoSettingsFile, AFileWhoseCheckCouldNotBeReadIsNotWrittenFirstAgain)
{
    const CardFile before = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 7u);
    card.files = {{FIRST, before}, {SECOND_FILE, before}};
    tick(FIRST_LOOK);
    card.during[Step::FLUSH] = [this] { card.unreadable[SECOND_FILE] = 1u; };
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    tick(QUIET);
    EXPECT_EQ(card.files[FIRST], before);
    EXPECT_EQ(turn_of(SECOND_FILE), 8u);
    const CardFile newer = card.files[SECOND_FILE];
    card.during[Step::REMOVE] = [&] { EXPECT_EQ(card.files[SECOND_FILE], newer); };
    card.during[Step::FLUSH] = [&] { EXPECT_EQ(card.files[SECOND_FILE], newer); };
    choose({{VIDEO_SET_SCOPE_OPACITY, 3u}});
    tick(QUIET);
    EXPECT_EQ(turn_of(FIRST), 9u);
    expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 3u}});
}

TEST_F(VideoSettingsFile, TheNumberInTheFilesGoesFromTheHighestToZero)
{
    const CardFile before = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 0xFFFFFFFEu);
    card.files = {{FIRST, before}, {SECOND_FILE, before}};
    tick(FIRST_LOOK);
    uint32_t value = 1u;
    for (uint32_t turn : {0xFFFFFFFFu, 0u, 1u}) {
        choose({{VIDEO_SET_SCOPE_OPACITY, ++value}});
        /* The power goes between the two files: the older one has the number before */
        CardFile old_first;
        card.during[Step::FLUSH] = [&] { old_first = card.files[FIRST]; };
        tick(QUIET);
        EXPECT_EQ(turn_of(FIRST), turn);
        EXPECT_EQ(turn_of(SECOND_FILE), turn);
        const auto files = card.files;
        card.files[FIRST] = old_first;
        power_off();
        tick(FIRST_LOOK);
        expect_used({{VIDEO_SET_SCOPE_OPACITY, value}});
        card.files = files;
        power_off();
        tick(FIRST_LOOK);
        expect_used({{VIDEO_SET_SCOPE_OPACITY, value}});
    }
}

/* A clip that begins while the files are looked at before a write puts it off, and only until it ends */
TEST_F(VideoSettingsFile, AClipThatBeginsBeforeTheWriteIsWaitedFor)
{
    const CardFile before = stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 7u);
    card.files = {{FIRST, before}, {SECOND_FILE, before}};
    tick(FIRST_LOOK);
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    card.steps.clear();
    card.during[Step::CLOSE] = [this] { card.at_rest = false; };
    tick(QUIET + 1000u);
    EXPECT_EQ(card.count(Step::OPEN), 1u);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.at_rest = true;
    tick(2u);
    EXPECT_EQ(turn_of(FIRST), 8u);
    expect_after_power_off({{VIDEO_SET_SCOPE_OPACITY, 2u}});
}

TEST_F(VideoSettingsFile, FilesThatComeAfterAllAreNotOverwritten)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
    card.refuse = {Step::OPEN};
    tick(NO_FILE + 1000u);
    card.refuse.clear();
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    tick(QUIET + 1u);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
    tick(QUIET);
    expect_after_power_off({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
}

/* ---- an open page: no row changes while the user looks at it ---- */

TEST_F(VideoSettingsFile, NothingIsReadWhileAPageIsOpen)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
    ON_CALL(page, busy).WillByDefault(Return(1u));
    tick(1000u);
    EXPECT_TRUE(card.steps.empty());
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
    ON_CALL(page, busy).WillByDefault(Return(0u));
    tick(SECOND + 1u);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}});
}

TEST_F(VideoSettingsFile, FilesThatComeAfterAllWaitForTheEndOfThePage)
{
    const CardFile both = stored({{VIDEO_SET_SCOPE_KIND, 1u}});
    card.files = {{FIRST, both}, {SECOND_FILE, both}};
    card.refuse = {Step::OPEN};
    tick(NO_FILE + 1000u);
    card.refuse.clear();
    ON_CALL(page, busy).WillByDefault(Return(1u));
    choose({{VIDEO_SET_SCOPE_OPACITY, 2u}});
    tick(QUIET + 500u);
    EXPECT_EQ(card.files[FIRST], both);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 0u);
    ON_CALL(page, busy).WillByDefault(Return(0u));
    tick(QUIET + 3u);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_SCOPE_OPACITY, 2u}});
}

TEST_F(VideoSettingsFile, APageThatOpensWhileTheFilesAreReadKeepsItsRows)
{
    for (Step step : {Step::OPEN, Step::READ, Step::CLOSE}) {
        power_off();
        card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
        card.during[step] = [this] { ON_CALL(page, busy).WillByDefault(Return(1u)); };
        tick(FIRST_LOOK + 400u);
        EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 0u) << step;
        ON_CALL(page, busy).WillByDefault(Return(0u));
        tick(SECOND + 1u);
        expect_used({{VIDEO_SET_SCOPE_KIND, 1u}});
    }
}

/* So that a page which opens right now sees it, and waits (video_page.c) */
TEST_F(VideoSettingsFile, ItSaysThatTheValuesMoveBeforeItAsksForThePage)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
    std::vector<uint32_t> moving;
    ON_CALL(page, busy).WillByDefault([&moving] {
        moving.push_back(+video_settings_state.moving);
        return 0u;
    });
    tick(FIRST_LOOK);
    ASSERT_GE(moving.size(), 2u);
    EXPECT_EQ(moving.back(), 1u);
    EXPECT_EQ(moving.front(), 0u);
    EXPECT_EQ(video_settings_state.moving, 0u);
}

/* ---- a camera at work, a card that refuses ---- */

/* The file is open then. It is closed, and nobody knows yet what it holds */
TEST_F(VideoSettingsFile, AClipThatBeginsBetweenOpeningAndReadingIsWaitedFor)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
    card.during[Step::OPEN] = [this] { card.at_rest = false; };
    tick(FIRST_LOOK + SECOND); /* before the start values count */
    EXPECT_FALSE(card.is_open());
    EXPECT_EQ(card.count(Step::READ), 0u);
    expect_nothing_known();
    card.at_rest = true;
    tick(SECOND + 1u);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}});
}

/* The first file alone could be the older one */
TEST_F(VideoSettingsFile, AClipThatBeginsBetweenTheTwoFilesPutsBothOff)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 1u)}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}}, 2u)}};
    card.during[Step::CLOSE] = [this] { card.at_rest = false; };
    tick(FIRST_LOOK);
    expect_nothing_known();
    card.at_rest = true;
    tick(SECOND);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}});
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
}

TEST_F(VideoSettingsFile, ACameraThatIsNeverIdleHasTheToolsAfterFiveSeconds)
{
    card.files = {{FIRST, stored({{VIDEO_SET_SCOPE_KIND, 1u}})}};
    card.at_rest = false;
    tick(VIDEO_NO_LONGER - 2u);
    EXPECT_EQ(video_choice(), 0u);
    expect_nothing_known();
    tick(1u);
    EXPECT_EQ(video_choice(), 0u);
    tick(3000u);
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
    expect_used({});
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick();
    expect_used({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    card.at_rest = true;
    tick(SECOND + 1u);
    expect_used({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}});
}

TEST_F(VideoSettingsFile, TheDefaultCountsForTheHookBeforeTheFirstTickAfterFiveSeconds)
{
    video_choice_state.ticks = VIDEO_NO_LONGER;
    EXPECT_EQ(video_choice(), VIDEO_DEFAULT);
}

TEST_F(VideoSettingsFile, AWriteThatFailsLeavesTheOtherFileAndIsTriedAgain)
{
    const CardFile first = stored({{VIDEO_SET_SCOPE_KIND, 1u}}, 4u);
    for (Step step : {Step::CREATE, Step::WRITE}) {
        power_off();
        card.files = {{FIRST, first}, {SECOND_FILE, stored({{VIDEO_SET_SCOPE_OPACITY, 1u}}, 3u)}};
        tick(FIRST_LOOK);
        card.refuse = {step};
        choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
        tick(QUIET);
        EXPECT_EQ(card.files[FIRST], first);
        card.refuse.clear();
        tick(MINUTE + 100u);
        EXPECT_EQ(card.files[FIRST], card.files[SECOND_FILE]);
        expect_after_power_off({{VIDEO_SET_SCOPE_KIND, 1u}, {VIDEO_SET_WAVEFORM_SIDE, 1u}});
    }
}

TEST_F(VideoSettingsFile, WhatTheCardHasMadeOfTheFileIsCompared)
{
    const auto change = [this](uint32_t word) {
        CardFile &file = card.files[SECOND_FILE];
        ASSERT_EQ(file.size(), VIDEO_FILE_BYTES);
        file[4u * word] ^= 1u;
    };
    const std::function<void()> made[] = {
        [this] { card.files[SECOND_FILE] = stored({}, 1u); }, /* whole, but not ours */
        [this] { card.files.erase(SECOND_FILE); },
        [this] { card.files[SECOND_FILE].resize(200u); },
        [change] { change(0u); }, /* the mark */
        [change] { change(1u); }, /* the version */
        [change] { change(60u); }, /* so the sum is wrong */
    };
    for (const auto &happens : made) {
        power_off();
        const CardFile before = stored({}, 1u);
        card.files = {{FIRST, before}, {SECOND_FILE, before}};
        tick(FIRST_LOOK);
        choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
        card.during[Step::FLUSH] = happens;
        tick(QUIET);
        EXPECT_EQ(card.files[FIRST], before); /* the first file is not begun */
        EXPECT_EQ(video_choice_state.failed, 1u);
    }
}

TEST_F(VideoSettingsFile, ACardThatNeverTakesAFileIsNotWrittenToOverAndOver)
{
    tick(NO_FILE);
    card.refuse = {Step::CREATE};
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick(QUIET + 60000u);
    EXPECT_LE(card.count(Step::CREATE), 6u);
    expect_used({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
}

TEST_F(VideoSettingsFile, AChangeIsInBothFilesAsSoonAsThePageHasClosed)
{
    tick(NO_FILE);
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick(20u);
    EXPECT_EQ(card.count(Step::CREATE), 0u);
    card.menu_open = false;
    tick(VIDEO_CLOSED + 4u); /* some ticks more: files that turn up after all are looked for first */
    EXPECT_FALSE(card.files[FIRST].empty());
    EXPECT_EQ(card.files[FIRST], card.files[SECOND_FILE]);
    expect_after_power_off({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
}

/* REC has closed the page */
TEST_F(VideoSettingsFile, AClipThatClosesThePageGoesFirst)
{
    tick(NO_FILE);
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick(20u);
    card.menu_open = false;
    tick(VIDEO_CLOSED / 2u);
    card.at_rest = false;
    tick(5000u);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.at_rest = true;
    tick(4u);
    expect_after_power_off({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
}

TEST_F(VideoSettingsFile, ClosingThePageDoesNotShortenThePauseAfterAFailedWrite)
{
    tick(NO_FILE);
    card.refuse = {Step::CREATE};
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick(QUIET);
    const size_t tries = card.count(Step::CREATE);
    EXPECT_GE(tries, 1u);
    card.menu_open = false;
    tick(MINUTE - 10u);
    EXPECT_EQ(card.count(Step::CREATE), tries);
}

TEST_F(VideoSettingsFile, ACardThatIsTakenOutIsWrittenWhenItIsBack)
{
    tick(NO_FILE);
    card.ready = false;
    choose({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
    tick(QUIET + MINUTE);
    EXPECT_EQ(card.count(Step::REMOVE), 0u);
    card.ready = true;
    tick(2u * MINUTE + 5u);
    expect_after_power_off({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
}

TEST_F(VideoSettingsFile, AFileIsWholeWith512Bytes)
{
    for (const auto &[bytes, whole] : {std::pair<uint32_t, bool>{0u, false}, {1u, false}, {511u, false}, {512u, true}, {513u, true}, {4096u, true}}) {
        power_off(); /* what comes behind the 512 bytes is not read */
        CardFile file = stored({{VIDEO_SET_WAVEFORM_SIDE, 1u}});
        file.resize(bytes);
        card.files = {{FIRST, file}};
        tick(NO_FILE);
        EXPECT_EQ(video_setting_is(VIDEO_SET_WAVEFORM_SIDE, 1u), whole) << bytes;
        power_off();
        card.files[SECOND_FILE] = stored({{VIDEO_SET_VECTOR_SIDE, 1u}}, 0u); /* an older one, and it is whole */
        tick(NO_FILE);
        EXPECT_EQ(video_setting_is(VIDEO_SET_VECTOR_SIDE, 1u), !whole) << bytes;
    }
}

/* Each write counts the number of the file up by 1, so the newer one is that which is less than half of all numbers ahead */
TEST_F(VideoSettingsFile, TheNewerOfTheTwoFilesCounts)
{
    const struct {
        uint32_t first, second;
        bool second_counts;
    } cases[] = {{5u, 4u, false}, {5u, 5u, false}, {5u, 6u, true}, {~0u, 0u, true}, {0u, ~0u, false}, {0u, 0x7FFFFFFFu, true}, {0u, 0x80000000u, false},
                 {0u, 0x80000001u, false}, {0x80000000u, 0u, false}, {0x80000001u, 0u, true}};
    for (const auto &c : cases) {
        power_off();
        card.files = {{FIRST, stored({{VIDEO_SET_WAVEFORM_SIDE, 1u}}, c.first)}, {SECOND_FILE, stored({{VIDEO_SET_VECTOR_SIDE, 1u}}, c.second)}};
        tick(FIRST_LOOK);
        expect_used({{c.second_counts ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE, 1u}});
    }
}

#ifdef R5_QUICK_ROW
/* A file of an image that had neither the quick row nor the settings from Attack on */
TEST_F(VideoSettingsFile, AnOlderFileGetsTheNewSettingsAndBothPlaces)
{
    Settings all;
    for (uint32_t s = 0u; s < VIDEO_SET_TRACE_ATTACK; ++s)
        all[s] = 1u;
    card.files = {{FIRST, stored(all, 1u, VIDEO_SET_TRACE_ATTACK)}};
    tick(FIRST_LOOK);
    expect_used(all);
    EXPECT_EQ(video_place(0u) | video_place(1u), 0u);
    const Settings more = {{VIDEO_SET_TRACE_ATTACK, 1u}, {VIDEO_SET_TRACE_PERSISTENCE, 2u}};
    choose(more);
    video_place_choose(0u, 0x3040u);
    video_place_choose(1u, 0x5060u);
    tick(QUIET);
    all.insert(more.begin(), more.end());
    expect_after_power_off(all);
    EXPECT_EQ(video_place(0u), 0x3040u);
    EXPECT_EQ(video_place(1u), 0x5060u);
}

/* The side that the diagram has already, chosen before the file with the place of a finger is read */
TEST_F(VideoSettingsFile, ASideThatWasChosenBeforeTheReadingStaysToo)
{
    tick(NO_FILE);
    video_place_choose(0u, 0x3040u);
    video_place_choose(1u, 0x5060u);
    tick(QUIET);
    power_off();
    choose({{VIDEO_SET_WAVEFORM_SIDE, 0u}});
    tick(FIRST_LOOK);
    for (int start = 0; start < 2; ++start) {
        EXPECT_EQ(video_place(0u), 0u);
        EXPECT_EQ(video_place(1u), 0x5060u);
        tick(QUIET);
        power_off();
        tick(FIRST_LOOK);
    }
}

TEST_F(VideoSettingsFile, APlaceThatAFingerHasChosenComesBackToo)
{
    tick(NO_FILE);
    video_place_choose(1u, VIDEO_PLACE(400u, 300u));
    tick(QUIET);
    power_off();
    tick(FIRST_LOOK);
    EXPECT_EQ(video_place(0u), 0u);
    EXPECT_EQ(video_place(1u), VIDEO_PLACE(400u, 300u));
}
#endif

} // namespace

extern "C" uint32_t video_page_busy(void) { return Page::now->busy(); }
