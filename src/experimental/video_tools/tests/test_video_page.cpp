/* SPDX-License-Identifier: GPL-2.0-or-later */
/* R Mod's pages in Canon's menu (video_page.c): the entry, the steps in which a page opens, tabs, lists, grey rows, and every way in which a page can go.
 * The pages have their real rows and descriptions, in Canon's own table; Canon's functions are mocks with a small model behind them (video_page_canon.h).
 * Built for an image with the pages, and for one with the quick row too.
 * Real: video_page.c, video_page_form.c, video_rows.c, video_settings.c, live_table.c, video_line.c.
 * Limits: the first and the last item of each page, one before and one behind them; a value behind the last one of each list; values of another length than
 * four bytes; a second (50 ticks) until a page counts as lost; answers of Canon's that are 0 or odd; Canon's functions beside the ROM. */
#include "support/video_page_canon.h"
#include "support/dialog_words.h"
#include "support/menu_rows.h"
#include "support/page_model.h"

extern "C" {
#include "markers.h"
#include "scopes.h"
#include "video_number_page.h"
extern uint32_t live_table[];
extern uint32_t (*const video_page_host_open)(void);
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
static uint32_t histogram_known; /* Canon's dialog, whose head the dialogs over the live picture take, is as we know it */
uint32_t live_dialog_model_ok(uint32_t) { return histogram_known; }

/* The page for a number has tests of its own (test_video_number_page.cpp). Here it is a page that opens above the one with its row */
static struct {
    uint32_t form_known, movie_lines, asked, ends;
    uint32_t page, dialog;
} number_page;
constexpr uint32_t NUMBER_WORD = 0x4E554Du; /* its whole description */
uint32_t video_number_form(uint32_t *out, uint32_t room)
{
    if (!number_page.form_known || room < NUMBER_FORM_BYTES / 4u)
        return 0u;
    out[0] = NUMBER_WORD;
    return 1u;
}
uint32_t video_movie_lines(void) { return number_page.movie_lines; }
static uint32_t number_event(uint32_t, uint32_t, uint32_t) { return 55u; }
static void number_end(void)
{
    ++number_page.ends;
    video_page_over(VIDEO_PAGE_NUMBER);
}
void video_number_open(uint32_t, const char *)
{
    ++number_page.asked;
    number_page.page = video_page_make(VIDEO_PAGE_NUMBER, number_event, number_end, &number_page.dialog);
}

using ::testing::Each;
using ::testing::ElementsAre;
using ::testing::InSequence;
using ::testing::Mock;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t TEXT = CANON_TEXT_ID_BATTERY_INFO, ENTRY = CANON_MENU_ENTRY_BATTERY_INFO;
constexpr uint32_t OURS = 0xAEu, CANONS = 0x44u; /* groups of colours */
constexpr uint32_t ON_TOP = 0x800u, NEXT_TAB = 0x820u, TAB_BEFORE = 0x821u /* quick control dial 2 */, MAIN_NEXT = 0x825u, MAIN_BEFORE = 0x824u /* the main dial */, FIRST_TAB = 10u, SECOND_TAB = 11u;
constexpr uint32_t NOT_OURS = 100u, USED = 101u, GOES_ON = 102u;
constexpr uint32_t TAKEN = 1u, LEFT = 2u; /* why a list closes */
constexpr uint32_t SECOND = 52u;          /* ticks, with one or two more */
constexpr uint32_t PLAIN_TEXT = 0x0000000Bu, PLAIN_NAME = 0x010C0B00u, PLAIN_VALUE = 0x010C4300u, LIST_NAME = 0x010C0D00u;
constexpr uint32_t MENU = CANON_GUI_MODE_IS_MENU, LIVE_PICTURE = 0u;
constexpr uint32_t NUMBER = VIDEO_PAGE_NUMBER, FIRST = VIDEO_PAGE_FIRST, WAVEFORM = VIDEO_PAGE_WAVEFORM, VECTOR = VIDEO_PAGE_VECTOR, EXTENDED = VIDEO_PAGE_EXTENDED, TRACE = VIDEO_PAGE_TRACE;
using Kinds = std::vector<uint32_t>;

/* The words in the title line, without the tabs */
std::string title_of(uint32_t page)
{
    if (page == VIDEO_PAGE_USER)
        return "User Marker 1"; /* the row that opens it */
    if (page == VIDEO_PAGE_CHOICES)
        return "Aspect Marker";
    return has_tabs(page) ? "" : menu_pages()[page].title;
}
std::string with_end(const std::string &text) { return text + std::string(1u, '\0'); }
uint32_t own_table() { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(live_table)); }

class VideoPage : public ::testing::Test {
protected:
    void SetUp() override { restart(); }
    void restart()
    {
        canon = nullptr; /* its expectations are checked here */
        canon = std::make_unique<NiceMock<CanonPages>>();
        CanonMemory &memory = canon_memory();
        memory.clear();
        memory[CANON_DIALOG_TABLE] = CANON_DIALOGS;
        memory[CANON_DIALOGS] = 621u;
        memory[CANON_MENU_COLOURS] = CANONS;
        memory[CANON_GUI_MODE] = MENU;
        PageModel().store();
        CanonPages::boot_checks_passed = histogram_known = 1u;
        scopes_state = {};
        video_choice_state = {};
        video_settings_state = {};
        video_page_state = {};
        number_page = {};
        number_page.form_known = 1u;
        number_page.movie_lines = 1080u;
    }
    /* The worker */
    static void tick(uint32_t count = 1u)
    {
        while (count--) {
            video_settings_use();
            video_page_step();
        }
    }
    static uint32_t &colours() { return canon_memory()[CANON_MENU_COLOURS]; }
    static std::string entry_name()
    {
        const char *name = video_menu_text(TEXT);
        return name ? name : "Canon's";
    }
    static uint32_t record(uint32_t entry = ENTRY)
    {
        uint32_t words[5];
        return video_menu_record(entry, words);
    }
    /* SET on the entry: Canon looks up what it starts, and starts it */
    static uint32_t enter()
    {
        uint32_t words[5] = {7u, 7u, 7u, 7u, 7u};
        EXPECT_EQ(video_menu_record(ENTRY, words), 1u);
        EXPECT_THAT(words, ElementsAre(ENTRY, 0u, 0u, 0u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(video_page_host_open))));
        return video_page_host_open();
    }
    void shown()
    {
        tick(2u);
        ASSERT_EQ(entry_name(), "Assistance Functions");
    }
    uint32_t event(uint32_t page, uint32_t number, uint32_t a = 5u, uint32_t b = 6u) { return canon->event[page](number, a, b); }
    /* SET on a row without a list, or on a grey one */
    void press(uint32_t page, uint32_t row) { canon->press[page](VIDEO_FIRST_ITEM + row, 0u); }
    /* The user goes to this page, from the entry on */
    CanonPage &go(uint32_t page)
    {
        EXPECT_EQ(enter(), 0u);
        go_on(page);
        return canon->page(page);
    }
    /* The same from there on: each page has one row that opens it, on the page before */
    void go_on(uint32_t page)
    {
        static const std::map<uint32_t, std::pair<uint32_t, uint32_t>> ways = {
            {WAVEFORM, {FIRST, 4u}}, {VECTOR, {FIRST, 5u}}, {TRACE, {EXTENDED, 1u}}, {VIDEO_PAGE_FALSE_COLOR, {EXTENDED, 3u}}, {VIDEO_PAGE_MARKERS, {EXTENDED, 4u}},
            {VIDEO_PAGE_CENTER, {VIDEO_PAGE_MARKERS, 1u}}, {VIDEO_PAGE_FRAMES, {VIDEO_PAGE_MARKERS, 5u}}, {VIDEO_PAGE_USERS, {VIDEO_PAGE_MARKERS, 6u}},
            {VIDEO_PAGE_USER, {VIDEO_PAGE_USERS, 0u}}, {VIDEO_PAGE_USER_SIZE, {VIDEO_PAGE_USER, 1u}}, {VIDEO_PAGE_USER_PLACE, {VIDEO_PAGE_USER, 2u}},
            {VIDEO_PAGE_CHOICES, {VIDEO_PAGE_FRAMES, 0u}},
#ifdef R5_QUICK_ROW
            {VIDEO_PAGE_TOUCH, {EXTENDED, 5u}},
#endif
        };
        if (page == FIRST)
            return;
        if (page == EXTENDED) {
            EXPECT_EQ(event(FIRST, NEXT_TAB), USED);
            return;
        }
        const auto &[before, row] = ways.at(page);
        go_on(before);
        press(before, row);
    }
    /* SET on a row, a value, SET; or MENU with another reason */
    void pick(uint32_t page, uint32_t row, uint32_t value, uint32_t reason = TAKEN)
    {
        EXPECT_EQ(canon->page(page).grey.count(2u + row), 0u);
        canon->focus = 2u + row;
        canon->taken = value;
        EXPECT_EQ(canon->list_opened[page](), 1u);
        canon->list_on_top = true;
        EXPECT_EQ(event(page, ON_TOP), GOES_ON); /* must not touch the open list */
        canon->list_on_top = false;
        EXPECT_EQ(canon->list_closed[page](reason), 1u);
    }
    void pick_setting(uint32_t setting, uint32_t value)
    {
        for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page)
            for (uint32_t row = 0u; row < menu_pages()[page].rows.size(); ++row)
                if (menu_pages()[page].rows[row].setting == setting) {
                    go(page);
                    pick(page, row, value);
                }
    }
    std::vector<uint32_t> tap(uint32_t page, uint32_t item, const std::vector<uint32_t> &actions = {CanonPages::DOWN, CanonPages::UP})
    {
        std::vector<uint32_t> answers;
        for (const uint32_t action : actions)
            answers.push_back(event(page, item, action, 1u));
        return answers;
    }
    /* The rows that this page shows while no diagram has been moved */
    static uint32_t rows_of(uint32_t page)
    {
        uint32_t rows = 0u;
        for (const MenuRow &row : menu_pages()[page].rows)
            rows += row.setting != VIDEO_RESETS;
        return rows;
    }
    /* From now on: these steps, in Canon's own order. The page number is known only when it is made */
    void expect_opening(uint32_t page)
    {
        EXPECT_CALL(*canon, make(CanonPages::FIRST_NUMBER + page)).WillOnce([this, page](uint32_t) {
            EXPECT_EQ(colours(), OURS);
            return canon->new_page(page);
        });
        const auto uppermost = ::testing::Truly([this](uint32_t number) { return number == canon->open.back()->number; });
        uint32_t lists = 0u;
        for (const MenuRow &row : menu_pages()[page].rows)
            lists += has_list(row);
        EXPECT_CALL(*canon, title(uppermost, TEXT));
        EXPECT_CALL(*canon, menu_field(uppermost, 0u));
        EXPECT_CALL(*canon, touch(uppermost));
        EXPECT_CALL(*canon, rows(uppermost, rows_of(page)));
        EXPECT_CALL(*canon, touch_fields(uppermost, rows_of(page)));
        EXPECT_CALL(*canon, lists(uppermost, lists));
        if (has_tabs(page)) {
            EXPECT_CALL(*canon, tabs(uppermost, 2u));
        }
        EXPECT_CALL(*canon, show(uppermost));
    }
    /* From now on Canon is asked for nothing that changes the screen */
    void expect_nothing()
    {
        Mock::VerifyAndClearExpectations(canon.get());
        EXPECT_CALL(*canon, make).Times(0);
        EXPECT_CALL(*canon, show).Times(0);
        EXPECT_CALL(*canon, remove).Times(0);
        EXPECT_CALL(*canon, reason).Times(0);
        EXPECT_CALL(*canon, row_event).Times(0);
        EXPECT_CALL(*canon, list_opens).Times(0);
        EXPECT_CALL(*canon, list_closes).Times(0);
        EXPECT_CALL(*canon, lock).Times(0);
    }
    void expect_anything() { Mock::VerifyAndClearExpectations(canon.get()); }
    static std::vector<uint32_t> chosen()
    {
        std::vector<uint32_t> values;
        for (uint32_t setting = 0u; setting < VIDEO_SETTINGS; ++setting)
            values.push_back(video_setting_chosen(setting));
        return values;
    }
    std::unique_ptr<NiceMock<CanonPages>> canon;
};

/* ---- the entry ---- */

TEST_F(VideoPage, TheEntryIsCanonsUntilCanonFindsOurDescriptions)
{
    EXPECT_EQ(entry_name(), "Canon's");
    EXPECT_EQ(record(), 0u);
    shown();
    for (uint32_t text = 0u; text < 0x4000u; ++text)
        ASSERT_EQ(video_menu_text(text) != nullptr, text == TEXT) << text;
    for (const uint32_t text : {0x4000u, TEXT | 0x80000000u, 0xFFFFFFFFu})
        EXPECT_EQ(video_menu_text(text), nullptr) << text;
    for (uint32_t entry = 0u; entry < 0x200u; ++entry)
        ASSERT_EQ(record(entry), entry == ENTRY) << entry;
    EXPECT_EQ(record(ENTRY | 0x80000000u), 1u); /* Canon leaves the first bit out too */
    uint32_t words[5] = {7u, 7u, 7u, 7u, 7u};
    EXPECT_EQ(video_menu_record(0xFFFFFFFFu, words), 0u);
    EXPECT_THAT(words, ::testing::Each(7u)) << "the record of another entry is Canon's";
}

TEST_F(VideoPage, WhenCanonHasItsOwnTableBackTheEntryIsCanonsForThatTime)
{
    shown();
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    EXPECT_EQ(entry_name(), "Canon's");
    EXPECT_EQ(record(), 0u);
    tick(SECOND);
    EXPECT_EQ(entry_name(), "Assistance Functions");
}

TEST_F(VideoPage, ATableThatNobodyKnowsStaysAndSoDoesTheEntry)
{
    canon_memory()[CANON_DIALOG_TABLE] = 0x700000u;
    tick(5000u);
    EXPECT_EQ(entry_name(), "Canon's");
    EXPECT_EQ(canon_memory()[CANON_DIALOG_TABLE], 0x700000u);
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    tick(SECOND);
    EXPECT_EQ(entry_name(), "Assistance Functions");
}

TEST_F(VideoPage, WithoutTheBootChecksNothingIsChanged)
{
    CanonPages::boot_checks_passed = 0u;
    tick(500u);
    EXPECT_EQ(entry_name(), "Canon's");
    EXPECT_TRUE(canon_memory().written.empty());
}

TEST_F(VideoPage, AnotherFormOfCanonsPageLeavesTheEntryAndIsLookedForAgain)
{
    PageModel other;
    other.head[2] = 1u << 16;
    other.store();
    tick(1000u);
    EXPECT_EQ(entry_name(), "Canon's");
    PageModel().store();
    tick(SECOND);
    EXPECT_EQ(entry_name(), "Assistance Functions");
    restart();
    number_page.form_known = 0u; /* the page for a number has models of its own */
    tick(1000u);
    EXPECT_EQ(entry_name(), "Canon's");
    number_page.form_known = 1u;
    tick(SECOND);
    EXPECT_EQ(entry_name(), "Assistance Functions");
}

/* Canon reads them whenever it likes while a page is open, for example at a change of the language */
TEST_F(VideoPage, TheDescriptionsAreInCanonsTableAndNeverWrittenAgain)
{
    const auto description = [](uint32_t page) {
        const auto way = static_cast<int32_t>(live_table[CanonPages::FIRST_NUMBER + page]);
        const uint32_t *const words = reinterpret_cast<const uint32_t *>(reinterpret_cast<const char *>(live_table) + way);
        size_t count = 19u + (has_tabs(page) ? 34u : 0u);
        for (const MenuRow &row : menu_pages()[page].rows)
            count += has_list(row) ? 39u : 17u;
        return PageModel::Words(words, words + count);
    };
    shown();
    ASSERT_EQ(canon_memory()[CANON_DIALOG_TABLE], own_table());
    std::vector<PageModel::Words> before;
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        PageModel::Words wanted(1000u);
        wanted.resize(video_page_form(page, wanted.data(), 1000u));
        before.push_back(description(page));
        EXPECT_EQ(before.back(), wanted) << page;
    }
    PageModel changed;
    changed.list[5] = 0x999u;
    changed.store();
    enter();
    pick(FIRST, 0u, 1u);
    press(FIRST, 4u);
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    tick(1000u);
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page)
        EXPECT_EQ(description(page), before[page]) << page;
    const auto way = static_cast<int32_t>(live_table[CanonPages::FIRST_NUMBER + NUMBER]);
    EXPECT_EQ(*reinterpret_cast<const uint32_t *>(reinterpret_cast<const char *>(live_table) + way), NUMBER_WORD);
}

/* ---- opening ---- */

TEST_F(VideoPage, APageOpensInCanonsOrder)
{
    shown();
    {
        InSequence order;
        expect_opening(FIRST);
        expect_opening(WAVEFORM);
        expect_opening(VECTOR);
    }
    EXPECT_EQ(enter(), 0u);
    press(FIRST, 4u);
    canon->leave(WAVEFORM);
    press(FIRST, 5u);
    canon->leave(VECTOR);
    EXPECT_EQ(colours(), OURS); /* the first page is still open */
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
}

TEST_F(VideoPage, EachPageHasItsNamesValuesAndLists)
{
    shown();
    const std::vector<uint32_t> start = chosen();
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const MenuRows &want = menu_pages()[page];
        SCOPED_TRACE(want.title);
        const CanonPage &there = go(page);
        std::vector<uint32_t> items, lists;
        for (uint32_t n = 0u; n < want.rows.size(); ++n) {
            if (n < rows_of(page))
                items.push_back(2u + n);
            if (has_list(want.rows[n]))
                lists.push_back(2u + n);
        }
        EXPECT_EQ(std::vector<uint32_t>(there.rows.begin(), there.rows.end()), items);
        EXPECT_EQ(there.fields, items);
        EXPECT_EQ(there.lists, lists);
        EXPECT_EQ(there.title.size(), 1u);
        EXPECT_EQ(there.title.at({3u, PLAIN_TEXT}), with_end(title_of(page))); /* the tabs stand in its place */
        EXPECT_EQ(there.title_drawn, 1u);
        if (page == VIDEO_PAGE_CHOICES) /* its rows are values of another one: test_marker_pages.cpp */
            continue;
        for (uint32_t n = 0u; n < want.rows.size(); ++n) {
            SCOPED_TRACE(want.rows[n].name);
            const uint32_t item = 2u + n;
            if (has_list(want.rows[n])) {
                EXPECT_EQ(there.values.at(item), start[want.rows[n].setting]);
                EXPECT_EQ(there.properties.at({item, LIST_NAME}), with_end(want.rows[n].name));
                continue;
            }
            EXPECT_EQ(there.properties.at({item, PLAIN_NAME}), with_end(want.rows[n].name));
            const uint32_t setting = want.rows[n].setting;
            if (video_row_grey(setting)) {
                EXPECT_EQ(there.properties.at({item, PLAIN_VALUE}), with_end("---"));
            } else if (!want.rows[n].values.empty()) {
                EXPECT_EQ(there.properties.at({item, PLAIN_VALUE}), with_end(want.rows[n].values[start[video_row_shows(setting)]]));
            } else {
                EXPECT_EQ(there.properties.at({item, PLAIN_VALUE}).size() > 1u, VIDEO_KIND(setting) == VIDEO_TYPED) << "only a number stands there";
            }
            for (uint32_t size = 0x0C0C3200u; size <= 0x0C0C3E00u; size += 0x400u)
                EXPECT_EQ(there.properties.at({item, size}), "\xFF"); /* letters one step smaller */
        }
    }
}

TEST_F(VideoPage, CanonKnowsTheWordsAndThePlaceOfEachList)
{
    std::map<uint32_t, uint32_t> lefts = {{FIRST, 322u}, {EXTENDED, 298u}, {VIDEO_PAGE_FRAMES, 420u}, {VIDEO_PAGE_USER, 298u}, {VIDEO_PAGE_USER_SIZE, 298u}, {VIDEO_PAGE_USER_PLACE, 298u}};
    shown();
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const CanonPage &there = go(page);
        const auto &rows = menu_pages()[page].rows;
        for (uint32_t n = 0u; n < rows.size(); ++n) {
            const auto &values = rows[n].values;
            if (!has_list(rows[n]))
                continue;
            SCOPED_TRACE(rows[n].name);
            const uint32_t item = 2u + n, count = static_cast<uint32_t>(rows.size()), size = static_cast<uint32_t>(values.size());
            EXPECT_EQ(there.word(item, 0x001D3100u), size);                  /* room */
            EXPECT_EQ(there.word(item, 0x001E2100u), size);                  /* values */
            EXPECT_EQ(there.word(item, 0x000C2700u), std::max(count, size)); /* lines that the open list clears away */
            EXPECT_EQ(there.properties.at({item, 0x0B0C6500u}), "\1");      /* it does not scroll */
            for (uint32_t property : {0x0C0C6700u, 0x0C0C6B00u, 0x0C0C6F00u})
                EXPECT_EQ(there.properties.at({item, property}), "\xFF");
            for (uint32_t v = 0u; v < size; ++v) {
                EXPECT_EQ(there.properties.at({item, 0x011C7D00u + v}), with_end(values[v]));
                EXPECT_EQ(there.properties.at({item, 0x0C1C8800u + v}), "\xFF");
            }
            /* The open list ends with the last row at the latest, and never reaches the field MENU */
            uint32_t place[2];
            const std::string &bytes = there.properties.at({item, 0x050C2300u});
            ASSERT_EQ(bytes.size(), sizeof place);
            std::memcpy(place, bytes.data(), sizeof place);
            EXPECT_EQ(place[0], lefts.count(page) ? lefts[page] : 390u);
            EXPECT_EQ(place[1], 92u + row_height(page) * std::min(n, size < count ? count - size : 0u));
            EXPECT_LE(place[1] + size * row_height(page), 401u);
        }
    }
}

TEST_F(VideoPage, ThePagesShowWhatWasChosenBefore)
{
    const std::map<uint32_t, uint32_t> before = {{VIDEO_SET_SCOPE_REAR, 1u}, {VIDEO_SET_SCOPE_FINDER, 0u}, {VIDEO_SET_SCOPE_KIND, 1u},
                                                 {VIDEO_SET_SCOPE_OPACITY, 5u}, {VIDEO_SET_WAVEFORM_TYPE, 4u}, {VIDEO_SET_WAVEFORM_GAIN, 2u},
                                                 {VIDEO_SET_WAVEFORM_LEVEL, 6u}, {VIDEO_SET_VECTOR_GAIN, 2u}, {VIDEO_SET_MARKERS, 1u},
                                                 {VIDEO_SET_TRACE_ATTACK, 1u}, {VIDEO_SET_TRACE_PERSISTENCE, 2u}, {VIDEO_SET_MENU_COLOUR, 3u}};
    for (const auto &[setting, value] : before)
        video_settings_state.stored[setting] = static_cast<uint8_t>(value + 1u); /* from the file */
    shown();
    using Values = std::map<uint32_t, uint32_t>;
    EXPECT_EQ(go(FIRST).values, (Values{{2u, 1u}, {3u, 0u}, {4u, 5u}, {5u, 1u}}));
    EXPECT_EQ(go(WAVEFORM).values, (Values{{2u, 0u}, {3u, 0u}, {4u, 4u}, {5u, 2u}, {6u, 0u}, {7u, 6u}, {9u, 0u}}));
    EXPECT_EQ(go(VECTOR).values, (Values{{2u, 0u}, {3u, 0u}, {4u, 0u}, {5u, 2u}, {6u, 0u}}));
    const auto &extended = menu_pages()[EXTENDED].rows;
    const uint32_t colour = std::find_if(extended.begin(), extended.end(), [](const MenuRow &a) { return a.setting == VIDEO_SET_MENU_COLOUR; }) - extended.begin();
    EXPECT_EQ(go(EXTENDED).values, (Values{{2u, 0u}, {4u, 0u}, {VIDEO_FIRST_ITEM + colour, 3u}}));
    EXPECT_EQ(go(VIDEO_PAGE_MARKERS).values.at(2u), 1u);
    EXPECT_EQ(go(TRACE).values, (Values{{2u, 1u}, {3u, 2u}}));
}

TEST_F(VideoPage, WhenCanonRefusesTheColoursAreCanonsAgain)
{
    for (uint32_t way = 0u; way < 3u; ++way) {
        SCOPED_TRACE(way);
        restart();
        shown();
        if (way < 2u)
            ON_CALL(*canon, make).WillByDefault(Return(way ? 0x25u : 0u));
        else
            ON_CALL(*canon, dialog).WillByDefault(Return(0u));
        EXPECT_CALL(*canon, show).Times(0);
        EXPECT_EQ(enter(), VIDEO_NOT_STARTED);
        EXPECT_EQ(colours(), CANONS);
        EXPECT_EQ(video_page_open(), 0u);
        EXPECT_EQ(video_page_busy(), 0u);
        canon = std::make_unique<NiceMock<CanonPages>>(); /* and then it does */
        EXPECT_EQ(enter(), 0u);
        EXPECT_EQ(video_page_open(), 1u);
        EXPECT_EQ(video_page_busy(), 1u);
    }
}

TEST_F(VideoPage, WhenCanonRefusesTheSecondPageTheFirstOneStays)
{
    for (uint32_t answer : {0u, 0x25u}) {
        restart();
        shown();
        enter();
        EXPECT_CALL(*canon, make(CanonPages::FIRST_NUMBER + WAVEFORM)).WillOnce(Return(answer)).WillOnce([this](uint32_t) { return canon->new_page(WAVEFORM); });
        press(FIRST, 4u);
        EXPECT_EQ(colours(), OURS);
        EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
        press(FIRST, 4u);
        EXPECT_EQ(event(WAVEFORM, ON_TOP), GOES_ON);
    }
}

TEST_F(VideoPage, WithoutAWindowForTheTitleThePageOpensAllTheSame)
{
    shown();
    ON_CALL(*canon, title_dialog).WillByDefault(Return(0u));
    enter();
    EXPECT_CALL(*canon, show);
    press(FIRST, 5u);
    EXPECT_TRUE(canon->page(VECTOR).title.empty());
}

TEST_F(VideoPage, NoPageOpensWhenCanonHasChangedItsTableSinceTheEntryWasShown)
{
    shown();
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    expect_nothing();
    EXPECT_EQ(video_page_host_open(), VIDEO_NOT_STARTED);
    EXPECT_EQ(colours(), CANONS);
    canon_memory()[CANON_DIALOG_TABLE] = own_table();
    expect_anything();
    enter();
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
    expect_nothing();
    press(FIRST, 4u);
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
}

/* The worker is putting the values of the file in their places just now */
TEST_F(VideoPage, NoPageOpensWhileTheValuesOfTheFileGoIn)
{
    shown();
    video_settings_state.moving = 1u;
    expect_nothing();
    EXPECT_EQ(enter(), VIDEO_NOT_STARTED);
    EXPECT_EQ(colours(), CANONS);
    EXPECT_EQ(video_page_busy(), 0u);
    video_settings_state.moving = 0u;
    expect_anything();
    EXPECT_EQ(enter(), 0u);
    EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
}

/* So that the values of the file do not go in under a page that is just being made */
TEST_F(VideoPage, ThePageCountsAsBusyBeforeItIsThere)
{
    shown();
    EXPECT_EQ(video_page_busy(), 0u);
    EXPECT_CALL(*canon, make).WillOnce([this](uint32_t) {
        EXPECT_EQ(video_page_open(), 0u);
        EXPECT_EQ(video_page_busy(), 1u);
        return canon->new_page(FIRST);
    });
    enter();
    EXPECT_EQ(video_page_busy(), 1u);
    canon->leave(FIRST);
    EXPECT_EQ(video_page_busy(), 0u);
}

TEST_F(VideoPage, PagesThatAreStillOpenGoFirstTheUppermostBeforeTheOthers)
{
    shown();
    enter();
    press(FIRST, 4u);
    const uint32_t first = canon->page(FIRST).number, waveform = canon->page(WAVEFORM).number;
    {
        InSequence order;
        EXPECT_CALL(*canon, remove(waveform));
        EXPECT_CALL(*canon, remove(first));
        expect_opening(FIRST);
    }
    enter();
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
    EXPECT_NE(canon->page(FIRST).number, first);
    canon->leave(FIRST);
    EXPECT_EQ(colours(), CANONS);
}

/* ---- the two tabs ---- */

class VideoPageTabs : public VideoPage {
protected:
    /* Both tabs as they stand on this page */
    static void look(const CanonPage &there, uint32_t open)
    {
        const char *const names[] = {"Assistance Functions", "Extended Settings"};
        for (uint32_t tab = 0u; tab < 2u; ++tab) {
            const uint32_t item = FIRST_TAB + tab;
            SCOPED_TRACE(names[tab]);
            EXPECT_EQ(there.properties.at({item, PLAIN_NAME}), with_end(names[tab]));
            EXPECT_EQ(there.properties.at({item, PLAIN_VALUE}), with_end(""));
            EXPECT_EQ(there.word(item, 0x030C0200u), 0u); /* the focus never comes here */
            EXPECT_EQ(there.word(item, 0x000C0D00u), 16u); /* the free space left of the name, and right of it */
            EXPECT_EQ(there.word(item, 0x000C1300u), 0u);
            EXPECT_EQ(there.word(item, 0x090C1D00u), tab == open ? 0x400000A9u /* dark orange */ : 0x4000019Au /* black */) << "the ground";
            EXPECT_EQ(there.word(item, 0x090C1F00u), tab == open ? 0x40000118u /* white */ : 0x40000119u /* grey */) << "the letters";
        }
        EXPECT_THAT(there.buttons, ElementsAre(FIRST_TAB, SECOND_TAB));
        EXPECT_THAT(there.rows, Each(::testing::Lt(FIRST_TAB)));
    }
};

TEST_F(VideoPageTabs, BothDialsAtTheTopGoFromOneToTheOtherInOnePicture)
{
    shown();
    enter();
    look(canon->page(FIRST), 0u);
    const struct { uint32_t event, from, to; } ways[] = {{NEXT_TAB, FIRST, EXTENDED},     {TAB_BEFORE, EXTENDED, FIRST}, {MAIN_NEXT, FIRST, EXTENDED},
                                                              {MAIN_BEFORE, EXTENDED, FIRST}, {MAIN_NEXT, FIRST, EXTENDED},  {TAB_BEFORE, EXTENDED, FIRST},
                                                              {NEXT_TAB, FIRST, EXTENDED}};
    for (const auto &way : ways) {
        {
            InSequence order; /* lock and hold, unlock and resume: after it the screen changes once */
            EXPECT_CALL(*canon, lock);
            EXPECT_CALL(*canon, hold);
            EXPECT_CALL(*canon, remove(canon->page(way.from).number));
            expect_opening(way.to);
            EXPECT_CALL(*canon, unlock);
            EXPECT_CALL(*canon, resume);
        }
        EXPECT_EQ(event(way.from, way.event), USED);
        EXPECT_EQ(canon->kinds(), Kinds({way.to}));
        look(canon->page(way.to), way.to == EXTENDED);
        EXPECT_EQ(colours(), OURS);
        EXPECT_EQ(video_page_open(), 1u);
        expect_anything();
    }
    canon->leave(EXTENDED);
    EXPECT_EQ(colours(), CANONS);
    EXPECT_EQ(video_page_open(), 0u);
}

/* Canon's menu behind our pages is the uppermost one between the two tabs, and writes its own group of colours */
TEST_F(VideoPageTabs, TheOtherTabIsOrangeWhenCanonsMenuTakesTheColoursBetweenThem)
{
    shown();
    enter();
    ON_CALL(*canon, remove).WillByDefault([this](uint32_t page) {
        canon->leave(canon->at(page).kind);
        colours() = 1u;
    });
    for (const auto &[from, to, number] : {std::tuple<uint32_t, uint32_t, uint32_t>{FIRST, EXTENDED, NEXT_TAB}, {EXTENDED, FIRST, TAB_BEFORE}}) {
        expect_opening(to); /* it looks at the colours when the page is made */
        EXPECT_EQ(event(from, number), USED);
        EXPECT_EQ(colours(), OURS);
        expect_anything();
    }
    ON_CALL(*canon, remove).WillByDefault([this](uint32_t page) { canon->leave(canon->at(page).kind); });
    canon->leave(FIRST);
    EXPECT_EQ(colours(), 1u); /* what Canon has written last */
}

/* Its menu can also write them later. The next key, list or press makes them orange before Canon colours the row in focus */
TEST_F(VideoPageTabs, EachKeyMakesThePageOrangeAgain)
{
    shown();
    enter();
    const auto after = [this](const char *what, const auto &does) {
        colours() = 1u;
        does();
        EXPECT_EQ(colours(), OURS) << what;
    };
    after("the page is on top again", [this] { event(FIRST, ON_TOP); });
    after("a key that is Canon's", [this] { EXPECT_EQ(event(FIRST, 0x815u), NOT_OURS); });
    after("SET on a row", [this] { event(FIRST, VIDEO_FIRST_ITEM); });
    after("a list opens", [this] { canon->list_opened[FIRST](); });
    after("a list closes", [this] { canon->list_closed[FIRST](0u); });
    after("a row opens a page", [this] { press(FIRST, 4u); });
    canon->leave(WAVEFORM);
    canon->leave(FIRST);
    EXPECT_EQ(colours(), 1u);
    EXPECT_EQ(event(FIRST, ON_TOP), NOT_OURS); /* a late call: no page of ours is open */
    EXPECT_EQ(colours(), 1u);
}

/* The row "Menu Color": each of Canon's seven groups. The page on which it is chosen stays as it is, or its parts would have two colours */
TEST_F(VideoPageTabs, TheMenuTakesTheChosenColourWithTheNextTab)
{
    const struct { uint32_t function, dark; } groups[] = {{0xAEu, 0x400000A9u}, {0x01u, 0x40000061u}, {0x23u, 0x400000F9u}, {0x4Cu, 0x40000079u},
                                                          {0x56u, 0x400001D2u}, {0x71u, 0x40000091u}, {0x86u, 0x400000C1u}};
    ASSERT_EQ(std::size(groups), VIDEO_MENU_COLOURS);
    const auto &rows = menu_pages()[EXTENDED].rows;
    const uint32_t row = std::find_if(rows.begin(), rows.end(), [](const MenuRow &a) { return a.setting == VIDEO_SET_MENU_COLOUR; }) - rows.begin();
    ASSERT_LT(row, rows.size());
    const auto ground = [this](uint32_t page, uint32_t tab) { return canon->page(page).word(FIRST_TAB + tab, 0x090C1D00u); };
    shown();
    enter();
    event(FIRST, NEXT_TAB);
    uint32_t before = OURS;
    for (uint32_t value = VIDEO_MENU_COLOURS; value-- > 0u;) {
        SCOPED_TRACE(value);
        pick(EXTENDED, row, value);
        event(EXTENDED, ON_TOP);
        EXPECT_EQ(colours(), before);
        EXPECT_EQ(event(EXTENDED, TAB_BEFORE), USED);
        EXPECT_EQ(colours(), groups[value].function);
        EXPECT_EQ(ground(FIRST, 0u), groups[value].dark);
        EXPECT_EQ(event(FIRST, NEXT_TAB), USED);
        EXPECT_EQ(ground(EXTENDED, 1u), groups[value].dark);
        EXPECT_EQ(ground(EXTENDED, 0u), 0x4000019Au);
        before = groups[value].function;
    }
    pick(EXTENDED, row, 3u);
    canon->leave(EXTENDED);
    EXPECT_EQ(colours(), CANONS); /* put back, though another colour has been chosen in between */
    enter();
    EXPECT_EQ(colours(), 0x4Cu); /* and from the entry on */
    EXPECT_EQ(ground(FIRST, 0u), 0x40000079u);
    canon->leave(FIRST);
    EXPECT_EQ(colours(), CANONS);
}

TEST_F(VideoPageTabs, AtTheLastTabTheDialDoesNothing)
{
    shown();
    for (const auto &[page, number] : {std::pair<uint32_t, uint32_t>{FIRST, TAB_BEFORE}, {FIRST, MAIN_BEFORE}, {EXTENDED, NEXT_TAB}, {EXTENDED, MAIN_NEXT}}) {
        go(page);
        expect_nothing();
        EXPECT_EQ(event(page, number), USED);
        expect_anything();
    }
}

TEST_F(VideoPageTabs, OtherPagesLeaveTheDialToCanon)
{
    shown();
    for (uint32_t page : {WAVEFORM, VECTOR, TRACE}) {
        EXPECT_TRUE(go(page).buttons.empty());
        expect_nothing();
        for (uint32_t number : {NEXT_TAB, TAB_BEFORE, MAIN_NEXT, MAIN_BEFORE, FIRST_TAB, SECOND_TAB})
            EXPECT_EQ(event(page, number), NOT_OURS);
        expect_anything();
    }
}

/* Canon can call a page that lies under another one. The tab must stay then: only the uppermost page may be taken away */
TEST_F(VideoPageTabs, UnderAnotherPageATabStaysWhereItIs)
{
    const struct { uint32_t below, above, dials[2], item, to; } ways[] = {{FIRST, WAVEFORM, {MAIN_NEXT, NEXT_TAB}, SECOND_TAB, EXTENDED},
                                                                          {EXTENDED, TRACE, {MAIN_BEFORE, TAB_BEFORE}, FIRST_TAB, FIRST}};
    for (const auto &way : ways)
        for (const bool without_a_word : {false, true}) {
            SCOPED_TRACE(::testing::Message() << way.below << (without_a_word ? ", the page above goes without a word" : ", MENU"));
            restart();
            shown();
            go(way.above);
            expect_nothing();
            for (const uint32_t dial : way.dials)
                EXPECT_EQ(event(way.below, dial), NOT_OURS);
            EXPECT_THAT(tap(way.below, way.item), Each(NOT_OURS));
            EXPECT_EQ(canon->kinds(), Kinds({way.below, way.above}));
            expect_anything();
            if (without_a_word)
                canon->open.pop_back(); /* and nobody calls the end */
            else
                canon->leave(way.above);
            EXPECT_EQ(event(way.below, way.dials[0]), USED);
            EXPECT_EQ(canon->kinds(), Kinds({way.to}));
        }
}

TEST_F(VideoPageTabs, InAnOpenListTheDialBelongsToTheList)
{
    shown();
    const struct { uint32_t page, event, item; } ways[] = {{FIRST, NEXT_TAB, SECOND_TAB}, {EXTENDED, TAB_BEFORE, FIRST_TAB}, {FIRST, MAIN_NEXT, SECOND_TAB}, {EXTENDED, MAIN_BEFORE, FIRST_TAB}};
    for (const auto &way : ways) {
        go(way.page);
        canon->list_opened[way.page]();
        EXPECT_EQ(event(way.page, way.event), NOT_OURS);
        EXPECT_THAT(tap(way.page, way.item), Each(NOT_OURS));
        canon->list_closed[way.page](LEFT);
        EXPECT_EQ(event(way.page, way.event), USED);
        EXPECT_FALSE(canon->is_open(way.page));
    }
}

TEST_F(VideoPageTabs, AFingerTapsATab)
{
    using P = CanonPages;
    shown();
    enter();
    expect_nothing();
    EXPECT_THAT(tap(FIRST, FIRST_TAB), Each(USED)); /* the one that is open */
    EXPECT_THAT(tap(FIRST, SECOND_TAB, {P::DOWN, P::OUT, P::UP}), Each(USED)); /* it slid off */
    EXPECT_THAT(tap(FIRST, SECOND_TAB, {P::DOWN, P::CANCELLED, P::UP}), Each(USED));
    EXPECT_THAT(tap(FIRST, SECOND_TAB, {P::UP}), Each(USED));
    tap(FIRST, SECOND_TAB, {P::DOWN});
    EXPECT_EQ(event(FIRST, SECOND_TAB, P::UP, 0u), USED); /* not from a finger */
    expect_anything();
    tap(FIRST, SECOND_TAB);
    EXPECT_EQ(canon->kinds(), Kinds({EXTENDED}));
    tap(EXTENDED, FIRST_TAB);
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
}

/* The word where Canon's function should be can hold anything */
TEST_F(VideoPageTabs, WithoutAFunctionForTheFingerNoneIsCalled)
{
    for (uint32_t function : {0u, 0xE0C00000u, 0x12345u, 1u, 0xDFFFFFFFu}) {
        restart();
        shown();
        canon->finger = false;
        enter();
        video_page_state.tab_touch[5] = function; /* none; not a function of this processor; not in the ROM */
        expect_nothing();
        tap(FIRST, SECOND_TAB); /* CanonPages::ask() would complain */
        expect_anything();
        event(FIRST, NEXT_TAB);
        look(canon->page(EXTENDED), 1u); /* both are seen all the same */
    }
}

/* Without a number of ours in the dialog nobody knows whose page it is */
TEST_F(VideoPageTabs, APageThatMayBeCanonsIsNotRemoved)
{
    canon->unsure = true;
    shown();
    enter();
    expect_nothing();
    EXPECT_EQ(event(FIRST, NEXT_TAB), USED);
    EXPECT_THAT(tap(FIRST, SECOND_TAB), Each(USED));
    expect_anything();
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
    pick(FIRST, 3u, 1u); /* all else works */
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 1u);
}

TEST_F(VideoPageTabs, WhenCanonRefusesTheOtherOneTheOldOneComesBack)
{
    shown();
    enter();
    for (uint32_t answer : {0x25u, 0u}) {
        EXPECT_CALL(*canon, make(CanonPages::FIRST_NUMBER + EXTENDED)).WillOnce(Return(answer));
        EXPECT_CALL(*canon, make(CanonPages::FIRST_NUMBER + FIRST));
        EXPECT_EQ(event(FIRST, NEXT_TAB), USED);
        EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
        EXPECT_EQ(colours(), OURS);
        expect_anything();
    }
    event(FIRST, NEXT_TAB);
    EXPECT_EQ(canon->kinds(), Kinds({EXTENDED}));
}

TEST_F(VideoPageTabs, WhenCanonRefusesBothTheUserIsInCanonsMenu)
{
    shown();
    enter();
    {
        InSequence order;
        EXPECT_CALL(*canon, make).Times(2).WillRepeatedly(Return(0u));
        EXPECT_CALL(*canon, unlock).WillOnce([] { EXPECT_EQ(colours(), CANONS); }); /* before Canon draws again */
        EXPECT_CALL(*canon, resume);
    }
    EXPECT_EQ(event(FIRST, NEXT_TAB), USED);
    EXPECT_TRUE(canon->open.empty());
    EXPECT_EQ(video_page_open() | video_page_busy(), 0u);
    expect_anything();
    EXPECT_EQ(enter(), 0u);
    EXPECT_EQ(colours(), OURS);
}

TEST_F(VideoPageTabs, DuringTheChangeAPageCountsAsOpen)
{
    shown();
    enter();
    EXPECT_CALL(*canon, make).WillOnce([this](uint32_t) {
        EXPECT_EQ(video_page_open(), 0u);
        EXPECT_EQ(video_page_busy(), 1u);
        return canon->new_page(EXTENDED);
    });
    event(FIRST, NEXT_TAB);
    EXPECT_EQ(video_page_busy(), 1u);
    canon->leave(EXTENDED);
    EXPECT_EQ(video_page_busy(), 0u);
}

TEST_F(VideoPageTabs, ThePageAboveTheSecondTab)
{
    shown();
    go(TRACE);
    pick(TRACE, 0u, 2u);
    canon->leave(TRACE);
    EXPECT_EQ(event(EXTENDED, ON_TOP), GOES_ON);
    EXPECT_EQ(colours(), OURS);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_TRACE_ATTACK), 2u);
    press(EXTENDED, 1u);
    EXPECT_EQ(canon->page(TRACE).values, (std::map<uint32_t, uint32_t>{{2u, 2u}, {3u, 0u}}));
}

/* ---- closing ---- */

TEST_F(VideoPage, TheColoursAreCanonsAgainWhenTheLowestPageHasGone)
{
    shown();
    go(WAVEFORM);
    canon->leave(WAVEFORM);
    EXPECT_EQ(colours(), OURS);
    EXPECT_EQ(video_page_open(), 1u);
    canon->leave(FIRST);
    EXPECT_EQ(colours(), CANONS);
    EXPECT_EQ(video_page_open(), 0u);
}

TEST_F(VideoPage, ColoursThatCanonHasWrittenSinceStay)
{
    shown();
    enter();
    colours() = 0x55u;
    canon->leave(FIRST);
    EXPECT_EQ(colours(), 0x55u);
}

/* Our page went without a word, and Canon has given its number to a page of its own. The menu is still on the screen */
TEST_F(VideoPage, ANumberThatCanonUsesAgainForAPageOfItsOwnIsLeftAlone)
{
    for (uint32_t page : {FIRST, WAVEFORM}) {
        SCOPED_TRACE(page);
        restart();
        shown();
        go(WAVEFORM);
        CanonPage &ours = canon->page(page);
        canon_memory()[ours.dialog() + LIVE_DIALOG_NUMBER] = 0x55u;
        ours.kind = CanonPages::CANONS;
        const CanonPage before = ours;
        expect_nothing();
        EXPECT_EQ(event(page, ON_TOP), NOT_OURS);
        EXPECT_EQ(canon->list_opened[page](), 1u);
        EXPECT_EQ(canon->list_closed[page](TAKEN), 1u);
        press(page, 4u);
        expect_anything();
        EXPECT_CALL(*canon, remove).Times(::testing::AnyNumber());
        EXPECT_CALL(*canon, remove(before.number)).Times(0);
        enter();
        EXPECT_EQ(ours.properties, before.properties);
        EXPECT_EQ(ours.values, before.values);
        EXPECT_EQ(ours.drawn, before.drawn);
        EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
    }
}

TEST_F(VideoPage, WhereTheNumberCannotBeSeenThePageWorksButIsNeverRemoved)
{
    canon->unsure = true;
    shown();
    enter();
    pick(FIRST, 3u, 1u);
    EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 1u);
    EXPECT_CALL(*canon, remove).Times(0);
    enter();
    canon->leave(FIRST);
    EXPECT_EQ(colours(), CANONS);
}

TEST_F(VideoPage, TheColoursOfAPageThatWentWithoutAWordGoWithTheNextMenu)
{
    for (bool text : {true, false}) {
        restart();
        shown();
        enter();
        canon->open.clear();
        video_menu_text(TEXT);
        EXPECT_EQ(colours(), OURS); /* nobody knows it yet */
        canon_memory()[CANON_GUI_MODE] = LIVE_PICTURE;
        tick(60u);
        canon_memory()[CANON_GUI_MODE] = MENU;
        if (text)
            video_menu_text(0x123u);
        else
            record(0x99u);
        EXPECT_EQ(colours(), CANONS);
        colours() = OURS; /* Canon's own choice from now on: it is given back once only */
        video_menu_text(0x123u);
        EXPECT_EQ(colours(), OURS);
    }
}

TEST_F(VideoPage, ALateCallOfAPageThatIsGoneDoesNotTouchTheOpenListOfAnother)
{
    shown();
    go(VECTOR);
    canon->leave(VECTOR);
    press(FIRST, 4u);
    EXPECT_EQ(canon->list_opened[WAVEFORM](), 1u);
    canon->list_on_top = true; /* the model fails when the open list is written */
    canon->list_closed[VECTOR](LEFT);
    EXPECT_EQ(event(WAVEFORM, ON_TOP), GOES_ON);
    canon->end[VECTOR]();
    EXPECT_EQ(event(WAVEFORM, ON_TOP), GOES_ON);
    canon->list_on_top = false;
    EXPECT_EQ(canon->list_closed[WAVEFORM](LEFT), 1u);
    const uint32_t drawn = canon->page(WAVEFORM).drawn;
    event(WAVEFORM, ON_TOP);
    EXPECT_EQ(canon->page(WAVEFORM).drawn, drawn + 1u);
}

TEST_F(VideoPage, CanonsTableIsOursAgainAtOnceWhileAPageIsOpen)
{
    shown();
    enter();
    for (uint32_t n = 0u; n < 60u; ++n) {
        canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS;
        tick();
        ASSERT_EQ(canon_memory()[CANON_DIALOG_TABLE], own_table()) << n;
    }
}

/* The shutter button: Canon removes the pages, also under an open list */
TEST_F(VideoPage, EveryCallAfterAPageHasGoneDoesNothing)
{
    shown();
    go(WAVEFORM);
    const std::vector<uint32_t> before = chosen();
    for (uint32_t page : {WAVEFORM, FIRST}) {
        EXPECT_EQ(canon->list_opened[page](), 1u);
        canon->leave(page);
        expect_nothing();
        canon->focus = 3u;
        canon->taken = 1u;
        for (uint32_t number : {2u, ON_TOP, 0x33u, NEXT_TAB})
            EXPECT_EQ(event(page, number), NOT_OURS);
        EXPECT_EQ(canon->list_opened[page](), 1u); /* another answer, and the screen stands still */
        EXPECT_EQ(canon->list_closed[page](TAKEN), 1u);
        press(page, 4u);
        EXPECT_EQ(chosen(), before);
        expect_anything();
    }
}

/* Canon's calls do not say which page they mean: each page, up to the last one, has functions of its own */
TEST_F(VideoPage, EachPageGetsTheCallsThatAreMeantForIt)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        SCOPED_TRACE(page);
        restart();
        shown();
        go(page);
        const std::vector<uint32_t> before = chosen();
        const size_t open = canon->kinds().size();
        EXPECT_EQ(event(page, ON_TOP), GOES_ON);
        press(page, 100u); /* no page has so many rows */
        canon->focus = 100u;
        canon->taken = 1u;
        EXPECT_EQ(canon->list_opened[page](), 1u);
        EXPECT_EQ(canon->list_closed[page](TAKEN), 1u);
        EXPECT_EQ(chosen(), before);
        EXPECT_EQ(canon->kinds().size(), open);
        canon->leave(page);
        EXPECT_EQ(video_page_state.page[page], 0u);
        EXPECT_EQ(event(page, ON_TOP), NOT_OURS);
        for (uint32_t other = 0u; other < page; ++other)
            EXPECT_EQ(video_page_state.page[other] != 0u, canon->is_open(other)) << other;
    }
}

TEST_F(VideoPage, APageThatWentWithoutAWordIsNoticedByTheLivePicture)
{
    for (bool two : {false, true}) {
        SCOPED_TRACE(two);
        restart();
        shown();
        go(two ? VECTOR : FIRST);
        canon->open.clear(); /* and nobody calls the end */
        tick(1000u);
        EXPECT_EQ(video_page_open(), 1u); /* another page of Canon's menu can be open */
        canon_memory()[CANON_GUI_MODE] = LIVE_PICTURE;
        tick(45u);
        canon_memory()[CANON_GUI_MODE] = MENU; /* too short */
        tick();
        canon_memory()[CANON_GUI_MODE] = LIVE_PICTURE;
        tick(49u);
        EXPECT_EQ(video_page_open(), 1u);
        tick();
        EXPECT_EQ(video_page_open(), 0u);
        EXPECT_CALL(*canon, remove).Times(0); /* the number is Canon's now */
        EXPECT_EQ(enter(), 0u);
        EXPECT_EQ(video_page_open(), 1u);
        if (two) {
            EXPECT_EQ(event(VECTOR, ON_TOP), NOT_OURS);
        }
        canon->leave(FIRST);
        EXPECT_EQ(colours(), CANONS);
    }
}

TEST_F(VideoPage, AWordForTheLivePictureThatIsWrongForEverDoesNotBreakAPage)
{
    shown();
    canon_memory()[CANON_GUI_MODE] = LIVE_PICTURE;
    enter();
    tick(500u);
    pick(FIRST, 3u, 1u);
    EXPECT_EQ(video_setting_chosen(VIDEO_SET_SCOPE_KIND), 1u);
    canon->leave(FIRST);
    EXPECT_EQ(colours(), CANONS);
}

/* ---- choosing ---- */

TEST_F(VideoPage, AValueCountsAtTheNextTickAndTheRowShowsIt)
{
    shown();
    go(WAVEFORM);
    pick(WAVEFORM, 3u, 2u); /* a gain, so that there is a level to choose */
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        go(page);
        const auto &rows = menu_pages()[page].rows;
        for (uint32_t n = 0u; n < rows.size(); ++n)
            for (uint32_t i = 0u, values = static_cast<uint32_t>(rows[n].values.size()); has_list(rows[n]) && i < values; ++i) {
                const uint32_t value = page < VIDEO_PAGE_FALSE_COLOR ? values - 1u - i : i; /* the last one must not make the next row grey */
                SCOPED_TRACE(rows[n].name + " " + rows[n].values[value]);
                if (rows[n].setting == VIDEO_SET_WAVEFORM_LEVEL || rows[n].setting == VIDEO_SET_USER_AREA) {
                    video_setting_choose(VIDEO_SET_WAVEFORM_GAIN, 2u);
                    video_setting_choose(VIDEO_SET_USER_SIZE, MARKERS_AREA_MAGNIFIED);
                    event(page, ON_TOP);
                }
                pick(page, n, value);
                EXPECT_EQ(canon->page(page).values[2u + n], value);
                tick();
                EXPECT_EQ(video_setting_used(rows[n].setting), value);
            }
    }
}

TEST_F(VideoPage, AValueBehindTheLastOneOfEachListChangesNothing)
{
    shown();
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        go(page);
        const auto &rows = menu_pages()[page].rows;
        for (uint32_t n = 0u; n < rows.size(); ++n)
            for (const uint32_t value : {static_cast<uint32_t>(rows[n].values.size()), 0x100u, 0xFFFFFFFFu}) {
                if (rows[n].values.empty())
                    continue;
                SCOPED_TRACE(rows[n].name);
                const std::vector<uint32_t> before = chosen();
                canon->focus = 2u + n;
                canon->taken = value;
                canon->list_opened[page]();
                canon->list_closed[page](TAKEN);
                EXPECT_EQ(chosen(), before);
            }
    }
}

/* Canon draws only after both calls, and hides and shows its field MENU itself */
TEST_F(VideoPage, TheOldValueStaysWhenTheListIsLeft)
{
    shown();
    enter();
    const uint32_t number = canon->page(FIRST).number;
    for (uint32_t reason : {0u, LEFT, 3u, 0xFFFFFFFFu}) {
        {
            InSequence order;
            EXPECT_CALL(*canon, list_opens(number));
            EXPECT_CALL(*canon, list_closes(number)); /* for each reason: without it the page stays without its field MENU */
        }
        pick(FIRST, 3u, 1u, reason);
        EXPECT_EQ(canon->page(FIRST).values[5], 0u);
        expect_anything();
    }
}

TEST_F(VideoPage, AnAnswerOfCanonsThatMakesNoSenseChangesNothing)
{
    const struct { uint32_t focus, taken, bytes; } answers[] = {{0u, 1u, 4u}, {1u, 1u, 4u}, {6u, 1u, 4u}, {10u, 1u, 4u}, {0xFFFFu, 1u, 4u},
                                                                {5u, 2u, 4u}, {5u, 0xFFFFFFFFu, 4u}, {5u, 1u, 0u}, {5u, 1u, 2u},
                                                                {5u, 1u, 3u}, {5u, 1u, 5u}, {5u, 1u, 8u}, {5u, 1u, 0xFFFFu}};
    shown();
    const std::vector<uint32_t> before = chosen();
    for (const auto &answer : answers) {
        SCOPED_TRACE(::testing::Message() << answer.focus << " " << answer.taken << " " << answer.bytes);
        enter();
        canon->focus = answer.focus;
        canon->taken = answer.taken;
        canon->taken_bytes = answer.bytes;
        canon->list_opened[FIRST]();
        canon->list_closed[FIRST](TAKEN);
        EXPECT_EQ(chosen(), before);
    }
}

TEST_F(VideoPage, EventsOfRowsGoToCanonAndAllOthersToo)
{
    shown();
    enter();
    const uint32_t number = canon->page(FIRST).number;
    for (uint32_t item = 2u; item < 8u; ++item) {
        EXPECT_CALL(*canon, row_event(number, item, 5u, 6u)).WillOnce(Return(77u + item));
        EXPECT_EQ(event(FIRST, item), 77u + item);
    }
    expect_nothing();
    for (uint32_t other : {0u, 1u, 8u, 9u, 12u, 0x7FFu, 0x801u, 0x81Cu, 0x81Du, 0x81Fu, 0x822u, 0x823u, 0x826u, 0xFFFFFFFFu}) /* the dial on the rear moves Canon's focus */
        EXPECT_EQ(event(FIRST, other), NOT_OURS) << other;
    EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
    EXPECT_EQ(canon->page(FIRST).drawn, 1u);
    for (uint32_t row : {0u, 0xFFFFFFFEu, 6u, 8u, 100u}) /* a list that is not grey, and rows that are not there */
        press(FIRST, row);
}

/* No row of this page is grey or opens a page. Canon can ask all the same */
TEST_F(VideoPage, SetOnAPageWithListsOnlyDoesNothing)
{
    shown();
    go(TRACE);
    expect_nothing();
    for (uint32_t row = 0u; row < VIDEO_ROWS_MOST; ++row)
        press(TRACE, row);
    EXPECT_EQ(canon->kinds(), Kinds({EXTENDED, TRACE}));
}

TEST_F(VideoPage, TheChoicesOfThePagesMakeTheWordThatTheToolsRead)
{
    shown();
    const struct { uint32_t rear, finder, kind, type, lines, scope; } cases[] = {
        {0u, 1u, 0u, 0u, 0u, SCOPES_WAVEFORM}, {0u, 1u, 0u, 1u, 0u, SCOPES_WAVEFORM}, {0u, 1u, 0u, 2u, 0u, SCOPES_WAVEFORM},
        {0u, 1u, 0u, 3u, 0u, SCOPES_PARADE}, {0u, 1u, 0u, 4u, 0u, SCOPES_PARADE},
        {0u, 1u, 1u, 0u, 1u, SCOPES_VECTORSCOPE}, {1u, 1u, 1u, 0u, 0u, 0u},           {1u, 0u, 0u, 0u, 1u, SCOPES_WAVEFORM}, {1u, 1u, 0u, 0u, 1u, 0u}};
    for (const auto &c : cases) {
        pick_setting(VIDEO_SET_SCOPE_REAR, c.rear);
        pick_setting(VIDEO_SET_SCOPE_FINDER, c.finder);
        pick_setting(VIDEO_SET_SCOPE_KIND, c.kind);
        pick_setting(VIDEO_SET_WAVEFORM_TYPE, c.type);
        pick_setting(VIDEO_SET_MARKERS, c.lines ? 0u : VIDEO_SHOW_BOTH);
        tick();
        EXPECT_EQ(video_choice_state.choice, VIDEO_CHOSEN | c.scope | (c.lines ? 0u : VIDEO_MARKERS));
    }
}

/* ---- grey rows ---- */

TEST_F(VideoPage, TheLevelIsGreyUntilThereIsAGain)
{
    shown();
    CanonPage &there = go(WAVEFORM);
    EXPECT_EQ(there.grey.count(7u), 1u);
    EXPECT_EQ(there.counts[7], 0u);
    for (const auto &[gain, values] : {std::pair<uint32_t, uint32_t>{1u, 5u}, {2u, 7u}}) {
        pick(WAVEFORM, 3u, gain);
        EXPECT_EQ(there.grey.count(7u), 0u);
        EXPECT_EQ(there.counts[7], values);
    }
    pick(WAVEFORM, 5u, 6u);
    pick(WAVEFORM, 3u, 1u); /* 75 % is not there any more, so the highest one that is */
    EXPECT_EQ(there.values[7], 4u);
    pick(WAVEFORM, 3u, 0u);
    EXPECT_EQ(there.grey.count(7u), 1u);
    EXPECT_EQ(there.values[7], 4u); /* it still shows its value */
}

TEST_F(VideoPage, WhatIsGreyIsAskedEachTimeThePageIsOnTop)
{
    shown();
    scopes_state.hindered = SCOPES_PHOTOS;
    enter();
    EXPECT_EQ(canon->page(FIRST).grey, std::set<uint32_t>({2u, 3u}));
    scopes_state.hindered = SCOPES_NOTHING;
    event(FIRST, ON_TOP);
    EXPECT_TRUE(canon->page(FIRST).grey.empty());
}

TEST_F(VideoPage, SetOnAGreyRowSaysWhyOnCanonsScreen)
{
    shown();
    scopes_state.hindered = SCOPES_PHOTOS;
    video_setting_choose(VIDEO_SET_WAVEFORM_SIZE, 2u);
    video_setting_choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
    const struct { uint32_t page, row; } grey[] = {{FIRST, 0u}, {FIRST, 1u}, {WAVEFORM, 1u}, {WAVEFORM, 5u}, {WAVEFORM, 6u}, {VECTOR, 1u}};
    for (const auto &[page, row] : grey) {
        const MenuRow &want = menu_pages()[page].rows[row];
        SCOPED_TRACE(want.name);
        go(page);
        const std::vector<uint32_t> before = chosen();
        for (uint32_t twice = 0u; twice < 2u; ++twice) { /* each time with a fresh state */
            EXPECT_CALL(*canon, reason(TEXT));
            press(page, row);
            const CanonPage &screen = canon->page(CanonPages::REASON);
            using Texts = std::map<CanonPage::Key, std::string>;
            EXPECT_EQ(screen.title, (Texts{{{3u, PLAIN_TEXT}, with_end(want.name)}}));
            EXPECT_EQ(screen.properties, (Texts{{{4u, PLAIN_TEXT}, with_end(video_row_grey(want.setting))}}));
            EXPECT_EQ(screen.hidden, std::set<uint32_t>({2u, 3u, 5u, 6u})); /* Canon's own sentences */
            EXPECT_EQ(screen.drawn, 1u);
            EXPECT_EQ(screen.title_drawn, 1u);
            canon->leave(CanonPages::REASON);
            expect_anything();
        }
        EXPECT_EQ(event(page, ON_TOP), GOES_ON);
        EXPECT_EQ(chosen(), before);
    }
}

TEST_F(VideoPage, WhenCanonDoesNotOpenThatScreenNothingIsWritten)
{
    shown();
    scopes_state.hindered = SCOPES_PHOTOS;
    for (uint32_t number : {0u, 0x25u, 0x7000u}) { /* none, a refusal, and one whose page is gone */
        enter();
        EXPECT_CALL(*canon, reason).WillOnce(Return(number));
        press(FIRST, 0u);
        EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
        EXPECT_EQ(event(FIRST, ON_TOP), GOES_ON);
    }
}

/* ---- the row Select Line ---- */

class VideoPageLine : public VideoPage {
protected:
    static constexpr uint32_t ROW = 6u, ITEM = 2u + ROW;
    void SetUp() override
    {
        VideoPage::SetUp();
        shown();
        go(WAVEFORM);
    }
    std::string value() { return canon->page(WAVEFORM).properties.at({ITEM, PLAIN_VALUE}).c_str(); }
};

TEST_F(VideoPageLine, ItShowsItsNumberOnlyWhileItsTypeIsChosen)
{
    EXPECT_EQ(value(), "---");
    EXPECT_EQ(canon->page(WAVEFORM).grey.count(ITEM), 1u);
    pick(WAVEFORM, 2u, VIDEO_TYPE_ONE_LINE);
    EXPECT_EQ(value(), "540");
    EXPECT_EQ(canon->page(WAVEFORM).grey.count(ITEM), 0u);
    const struct { uint32_t part, lines; const char *number; } lines[] = {
        {0u, 720u, "0"},   {65535u, 720u, "719"},  {0u, 1080u, "0"}, {65535u, 1080u, "1079"},
        {0u, 2160u, "0"},  {32768u, 2160u, "1080"}, {65535u, 2160u, "2158"}, {0u, 4320u, "0"}, {65535u, 4320u, "4318"}};
    for (const auto &line : lines) {
        video_line_choose(line.part);
        number_page.movie_lines = line.lines;
        event(WAVEFORM, ON_TOP);
        EXPECT_EQ(value(), line.number);
    }
    pick(WAVEFORM, 2u, VIDEO_TYPE_SPOT);
    EXPECT_EQ(value(), "---");
}

TEST_F(VideoPageLine, SetOpensThePageForANumberAboveThisOne)
{
    press(WAVEFORM, ROW); /* grey: a reason, and no page */
    EXPECT_EQ(number_page.asked, 0u);
    EXPECT_TRUE(canon->is_open(CanonPages::REASON));
    canon->leave(CanonPages::REASON);
    pick(WAVEFORM, 2u, VIDEO_TYPE_ONE_LINE);
    press(WAVEFORM, ROW);
    EXPECT_EQ(number_page.asked, 1u);
    EXPECT_EQ(canon->kinds(), Kinds({FIRST, WAVEFORM, NUMBER}));
    EXPECT_EQ(number_page.page, canon->page(NUMBER).number);
    EXPECT_EQ(number_page.dialog, canon->page(NUMBER).dialog());
    EXPECT_EQ(video_page_dialog(NUMBER), number_page.dialog);
    canon->leave(NUMBER);
    EXPECT_EQ(video_page_dialog(NUMBER), 0u);
    EXPECT_EQ(event(WAVEFORM, ON_TOP), GOES_ON);
    EXPECT_EQ(colours(), OURS);
}

TEST_F(VideoPageLine, WhenThatPageIsLeftOpenItIsTheFirstToGo)
{
    pick(WAVEFORM, 2u, VIDEO_TYPE_ONE_LINE);
    press(WAVEFORM, ROW);
    {
        InSequence order;
        for (uint32_t page : {NUMBER, WAVEFORM, FIRST})
            EXPECT_CALL(*canon, remove(canon->page(page).number));
        EXPECT_CALL(*canon, make);
    }
    enter();
    EXPECT_EQ(number_page.ends, 1u);
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
}

TEST_F(VideoPageLine, WhenCanonDoesNotMakeItThePageWithTheRowStays)
{
    pick(WAVEFORM, 2u, VIDEO_TYPE_ONE_LINE);
    for (uint32_t answer : {0u, 0x25u}) {
        EXPECT_CALL(*canon, make).WillOnce(Return(answer));
        press(WAVEFORM, ROW);
        EXPECT_EQ(number_page.page, 0u);
        EXPECT_EQ(event(WAVEFORM, ON_TOP), GOES_ON);
    }
    canon_memory()[CANON_DIALOG_TABLE] = CANON_DIALOGS; /* its number leads nowhere now */
    EXPECT_CALL(*canon, make).Times(0);
    press(WAVEFORM, ROW);
    EXPECT_EQ(number_page.page, 0u);
}

#ifdef R5_QUICK_ROW
/* ---- with the quick row ---- */

TEST_F(VideoPage, ResetPositionIsThereOnlyWhileADiagramStandsSomewhereElse)
{
    const uint32_t row = static_cast<uint32_t>(menu_pages()[EXTENDED].rows.size()) - 1u, item = 2u + row;
    shown();
    EXPECT_EQ(go(EXTENDED).hidden, std::set<uint32_t>({item}));
    EXPECT_EQ(canon->page(EXTENDED).rows.size(), row);
    for (uint32_t vector : {0u, 1u}) {
        video_place_choose(vector, VIDEO_PLACE(400u, 200u));
        CanonPage &there = go(EXTENDED);
        EXPECT_TRUE(there.hidden.empty());
        EXPECT_EQ(there.rows.size(), row + 1u);
        for (uint32_t twice = 1u; twice <= 2u; ++twice) {
            press(EXTENDED, row);
            EXPECT_EQ(video_place(0u) | video_place(1u), 0u);
            EXPECT_EQ(there.properties.at({item, PLAIN_VALUE}), with_end("Done"));
            EXPECT_EQ(there.drawn, twice);
        }
        EXPECT_EQ(there.rows.size(), row + 1u); /* it stays until the page opens the next time */
        EXPECT_EQ(go(EXTENDED).hidden, std::set<uint32_t>({item}));
    }
}

TEST_F(VideoPage, ResetPositionPutsBothDiagramsBack)
{
    shown();
    video_place_choose(0u, VIDEO_PLACE(400u, 200u));
    video_place_choose(1u, VIDEO_PLACE(600u, 300u));
    CanonPage &there = go(EXTENDED);
    press(EXTENDED, static_cast<uint32_t>(menu_pages()[EXTENDED].rows.size()) - 1u);
    EXPECT_EQ(video_place(0u), 0u);
    EXPECT_EQ(video_place(1u), 0u);
    EXPECT_EQ(there.drawn, 1u);
}

TEST_F(VideoPage, PositionInTheMenuBringsAMovedDiagramBack)
{
    shown();
    for (const auto &[page, row, vector] : {std::tuple<uint32_t, uint32_t, uint32_t>{WAVEFORM, 1u, 0u}, {VECTOR, 1u, 1u}}) {
        video_place_choose(0u, VIDEO_PLACE(400u, 200u));
        video_place_choose(1u, VIDEO_PLACE(500u, 300u));
        go(page);
        pick(page, row, 0u); /* the side that was chosen before */
        EXPECT_EQ(video_place(vector), 0u);
        EXPECT_NE(video_place(1u - vector), 0u);
    }
}

TEST_F(VideoPage, TheQuickRowOpensTheFirstPageAsItsEntryDoes)
{
    shown();
    InSequence order;
    expect_opening(FIRST);
    video_page_from_row();
    EXPECT_EQ(canon->kinds(), Kinds({FIRST}));
}
#endif

} // namespace

extern "C" const struct live_dialog_api live_dialog_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [](uint32_t address, uint32_t value) { canon_memory().write(address, value); },
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};
