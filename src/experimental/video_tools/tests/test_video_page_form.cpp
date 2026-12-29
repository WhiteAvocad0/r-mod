/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The descriptions of R Mod's pages, made from a page of Canon's (video_page_form.c): each row in its place, and none at all when Canon's page has another
 * form or the memory is too small. Built for images with and without the key, the framing lines and the quick row.
 * Real: video_page_form.c, video_rows.c, video_settings.c. Mock: Canon's ROM with a page of made-up values in Canon's form (support/page_model.h).
 * Limits: each room from 0 words to one more than is needed, each word of the form that is checked with the values beside it, the first and the last place
 * of Canon's page in the ROM, one to eight rows. */
#include <functional>

#include "support/dialog_words.h"
#include "support/menu_rows.h"
#include "support/page_model.h"

extern "C" {
#include "scopes.h"
uint32_t video_page_form_property(const uint32_t *row, uint32_t number, uint32_t bytes, uint32_t words); /* access/video_page_form.c */
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;

namespace {

using Words = PageModel::Words;
constexpr uint32_t ROOM = 600u, UNTOUCHED = 0x5A5A5A5Au;
constexpr uint32_t VALUE = 0x1Fu, LIST = 0x23u, LIST_SIZE = 0x24u, RIGHT = 0x26u, PLAIN_VALUE = 0x0Fu; /* properties of a row */

class VideoPageForm : public ::testing::Test {
protected:
    void SetUp() override { restart(); }
    static void restart()
    {
        canon_memory().clear();
        PageModel().store();
    }
    /* The description of a page; empty: there is none */
    static Words form(uint32_t page)
    {
        Words out(ROOM, UNTOUCHED);
        out.resize(video_page_form(page, out.data(), ROOM));
        return out;
    }
    struct Columns { uint32_t value, list, width; };
    /* Where the values and the open lists stand: long names and long values need other places */
    static Columns columns_of(uint32_t page)
    {
        if (page == VIDEO_PAGE_FIRST)
            return {350u, 322u, 364u};
        if (page == VIDEO_PAGE_EXTENDED)
            return {326u, 298u, 388u};
#ifdef R5_MARKERS
        if (page == VIDEO_PAGE_FRAMES)
            return {424u, 420u, 266u};
        if (page == VIDEO_PAGE_USER || page == VIDEO_PAGE_USER_SIZE || page == VIDEO_PAGE_USER_PLACE)
            return {326u, 298u, 388u};
#endif
        return {414u, 390u, 296u};
    }
    static size_t words_of(uint32_t page)
    {
        size_t words = 19u + (has_tabs(page) ? 2u * 17u : 0u);
        for (const MenuRow &row : menu_pages()[page].rows)
            words += has_list(row) ? 39u : 17u;
        return words;
    }
};

TEST_F(VideoPageForm, TheHeadIsCanonsWithTheNumberOfOurItemsAndProperties)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        SCOPED_TRACE(page);
        const Words words = form(page), head = PageModel().head;
        ASSERT_EQ(words.size(), words_of(page));
        uint32_t properties = has_tabs(page) ? 12u : 0u;
        const auto &rows = menu_pages()[page].rows;
        for (const MenuRow &row : rows)
            properties += has_list(row) ? 16u : 6u;
        for (uint32_t i = 0u; i < head.size(); ++i)
            EXPECT_EQ(words[i], i == 1u ? 1u | static_cast<uint32_t>(rows.size() + (has_tabs(page) ? 2u : 0u)) << 16 : i == 2u ? properties : head[i]) << i;
    }
}

TEST_F(VideoPageForm, EachRowHasItsPlaceAndItsColumnsAndIsOtherwiseCanons)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const Words words = form(page);
        const auto items = dialog_items(words.data(), static_cast<uint32_t>(4u * words.size()), 19u);
        const auto &rows = menu_pages()[page].rows;
        const uint32_t height = row_height(page);
        for (uint32_t n = 0u; n < rows.size(); ++n) {
            SCOPED_TRACE(rows[n].name);
            const DialogItem &item = items.at(n);
            EXPECT_EQ(item.kind, has_list(rows[n]) ? 7u : 23u);
            EXPECT_EQ(item.number, 2u + n);
            EXPECT_EQ(std::vector<int32_t>({item.x, item.y}), std::vector<int32_t>({0, static_cast<int32_t>(92u + height * n)}));
            EXPECT_EQ(std::vector<uint32_t>({item.w, item.h}), std::vector<uint32_t>({720u, height}));
            if (!has_list(rows[n])) {
                EXPECT_EQ(item.at(PLAIN_VALUE).words, Words({columns_of(page).value, 0u}));
            } else {
                EXPECT_EQ(item.at(VALUE).words, Words({columns_of(page).value, 0u}));
                EXPECT_EQ(item.at(LIST).words, Words({columns_of(page).list, 0u}));
                EXPECT_EQ(item.at(LIST_SIZE).words, Words({columns_of(page).width, 0u}));
                EXPECT_EQ(item.at(RIGHT).words, Words({38u}));
                EXPECT_EQ(item.at(12u).words, Words({0x10Cu}));
            }
            EXPECT_EQ(item.at(1u).words, Words({0x101u}));
            EXPECT_EQ(item.at(2u).words, Words({0x102u}));
        }
        ASSERT_EQ(items.size(), rows.size() + (has_tabs(page) ? 2u : 0u));
        const struct { int32_t left; uint32_t width; } places[] = {{26, 354u}, {384, 310u}}; /* the longer name has the wider one */
        for (uint32_t tab = 0u; tab < items.size() - rows.size(); ++tab) { /* side by side in the title line */
            const DialogItem &item = items.at(rows.size() + tab);
            EXPECT_EQ(item.kind, 23u);
            EXPECT_EQ(item.number, 10u + tab);
            EXPECT_EQ(std::vector<int32_t>({item.x, item.y}), std::vector<int32_t>({places[tab].left, 24}));
            EXPECT_EQ(std::vector<uint32_t>({item.w, item.h}), std::vector<uint32_t>({places[tab].width, 46u}));
        }
    }
}

TEST_F(VideoPageForm, AllRowsStayAboveTheFieldMenu)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        EXPECT_EQ(video_row_height(page), row_height(page)) << page;
        EXPECT_LE(92u + menu_pages()[page].rows.size() * video_row_height(page), 401u) << page;
    }
}

/* In each image, also in one with few rows: a list opens over the rows of its page, and one with more values than rows goes on below them */
TEST_F(VideoPageForm, AllOpenListsStayAboveTheFieldMenu)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page)
        for (const MenuRow &row : menu_pages()[page].rows) {
            const size_t values = has_list(row) ? row.values.size() : 0u; /* one with more than eight has a page of its own */
            EXPECT_LE(92u + values * video_row_height(page), 401u) << page << " " << row.name;
        }
}

TEST_F(VideoPageForm, AnotherFormOfCanonsPageGivesNone)
{
    struct Change { const char *part; size_t index; uint32_t value; };
    const Change changes[] = {
        {"head", 0u, 0u}, {"head", 1u, 1u | 3u << 16}, {"head", 7u, 51u}, {"head", 7u, 53u}, {"list", 0u, 6u | 16u << 16}, {"list", 1u, 1u}, /* one beside it */
        {"list", 2u, 91u << 16}, {"list", 2u, 93u << 16}, {"list", 2u, 1u | 92u << 16}, {"list", 3u, 719u | 52u << 16}, {"list", 3u, 721u | 52u << 16},
        {"list", 3u, 720u | 51u << 16}, {"list", 3u, 720u | 53u << 16}, {"plain", 0u, 22u | 6u << 16}, {"plain", 0u, 24u | 6u << 16}, {"plain", 1u, 3u},
        {"plain", 2u, 195u << 16}, {"plain", 2u, 197u << 16}, {"plain", 3u, 720u | 53u << 16}, {"head", 2u, 0xFFFFFFFFu}, /* and what is quite another thing */
        {"head", 0u, 2u}, {"head", 1u, 1u | 5u << 16}, {"head", 1u, 2u | 4u << 16}, {"head", 2u, 1u << 16}, {"head", 7u, 48u},
        {"list", 0u, 8u | 16u << 16}, {"list", 0u, 7u | 15u << 16}, {"list", 0u, 7u | 17u << 16}, {"list", 1u, 3u}, {"list", 2u, 90u << 16},
        {"list", 3u, 720u | 50u << 16}, {"list", 4u, 0xFF000100u}, {"list", 4u, 0x02000100u}, {"list", 14u, 0x1Eu << 8 | 8u << 24},
        {"list", 17u, 0x22u << 8 | 8u << 24}, {"list", 20u, 0x25u << 8 | 8u << 24}, {"list", 37u, 0x27u << 8 | 4u << 24}, {"list", 37u, 0x26u << 8 | 8u << 24},
        {"plain", 0u, 7u | 6u << 16}, {"plain", 0u, 23u | 5u << 16}, {"plain", 0u, 23u | 7u << 16}, {"plain", 1u, 5u}, {"plain", 2u, 92u << 16},
        {"plain", 3u, 720u | 50u << 16}, {"plain", 8u, 0x0Eu << 8 | 8u << 24}};
    for (const Change &change : changes) {
        SCOPED_TRACE(::testing::Message() << change.part << " " << change.index << " " << change.value);
        restart();
        PageModel model;
        (change.part[0] == 'h' ? model.head : change.part[0] == 'l' ? model.list : model.plain).at(change.index) = change.value;
        model.store();
        EXPECT_TRUE(form(VIDEO_PAGE_FIRST).empty());
        PageModel().store();
        EXPECT_FALSE(form(VIDEO_PAGE_FIRST).empty());
    }
}

/* Canon's number of properties is not used, and what stands beside the size of the window is nobody's business */
TEST_F(VideoPageForm, WordsThatSayNothingAboutTheFormCanBeOthers)
{
    const Words want = form(VIDEO_PAGE_FIRST);
    PageModel model;
    model.head[2] = 0xFFFFu;
    model.head[7] = 0xFFFF0034u;
    model.store();
    Words is = form(VIDEO_PAGE_FIRST);
    ASSERT_EQ(is.size(), want.size());
    EXPECT_EQ(is[7], 0xFFFF0034u);
    is[7] = want[7];
    EXPECT_EQ(is, want);
}

/* All properties still fill the row exactly */
TEST_F(VideoPageForm, APropertyWithAnotherLengthOrTwiceGivesNone)
{
    PageModel lengths;
    Words &list = lengths.list;
    const auto place = std::find(list.begin() + 4, list.end(), 0x1Fu << 8 | 8u << 24);
    ASSERT_NE(place, list.end());
    *place = 0x1Fu << 8 | 4u << 24; /* one word */
    list.erase(place + 2);
    list[list.size() - 2u] = RIGHT << 8 | 8u << 24; /* and the last one two */
    list.push_back(0u);
    ASSERT_EQ(list.size(), 39u);
    lengths.store();
    EXPECT_TRUE(form(VIDEO_PAGE_WAVEFORM).empty());
    PageModel twice;
    twice.list[4] = RIGHT << 8 | 4u << 24;
    twice.store();
    EXPECT_TRUE(form(VIDEO_PAGE_WAVEFORM).empty());
}

TEST_F(VideoPageForm, AWayOutOfTheRomIsNotFollowed)
{
    const uint32_t rom_end = 0xE4000000u, bytes = 76u + 2u * 156u + 68u;
    for (uint32_t way : {PageModel::PLACE + 2u, 0x30000000u, 0xF0000000u, 0xE0000000u - 4u - CANON_DIALOGS, rom_end - bytes + 4u - CANON_DIALOGS}) {
        canon_memory()[CANON_DIALOGS + 4u * PageModel::NUMBER] = way;
        canon_memory().before_read = [](uint32_t address) { EXPECT_EQ(address, CANON_DIALOGS + 4u * PageModel::NUMBER); };
        EXPECT_TRUE(form(VIDEO_PAGE_FIRST).empty()) << way;
    }
}

/* 456 bytes: the head, two rows with a list, of which the second one is only passed over, and one without */
TEST_F(VideoPageForm, CanonsPageCanStandAtBothEndsOfTheRom)
{
    const Words want = form(VIDEO_PAGE_EXTENDED);
    std::vector<uint32_t> page;
    for (uint32_t at = 0u; at < 456u; at += 4u)
        page.push_back(canon_memory()[CANON_DIALOGS + PageModel::PLACE + at]);
    for (const uint32_t start : {0xE0000000u, 0xE4000000u - 456u}) {
        canon_memory().clear();
        for (uint32_t i = 0u; i < page.size(); ++i)
            canon_memory()[start + 4u * i] = page[i];
        canon_memory()[CANON_DIALOGS + 4u * PageModel::NUMBER] = start - CANON_DIALOGS;
        EXPECT_EQ(form(VIDEO_PAGE_EXTENDED), want) << std::hex << start;
    }
}

TEST_F(VideoPageForm, WithoutRoomThereIsNoneAndNothingIsWrittenBehindIt)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const size_t size = words_of(page);
        Words out(size + 1u, UNTOUCHED);
        for (uint32_t room = 0u; room < size; ++room) {
            ASSERT_EQ(video_page_form(page, out.data(), room), 0u) << room;
            ASSERT_TRUE(std::all_of(out.begin() + room, out.end(), [](uint32_t word) { return word == UNTOUCHED; })) << room;
        }
        for (const size_t room : {size, size + 1u}) {
            EXPECT_EQ(video_page_form(page, out.data(), static_cast<uint32_t>(room)), size);
            EXPECT_EQ(out[size], UNTOUCHED);
        }
    }
}

/* The page is read anew for each row. One that has another form by then, which a ROM does not do, gives none either */
TEST_F(VideoPageForm, APageThatChangesWhileItIsReadGivesNone)
{
    for (uint32_t page = 0u; page < VIDEO_ROW_PAGES; ++page) {
        const uint32_t plain = CANON_DIALOGS + PageModel::PLACE + 76u + 2u * 156u;
        uint32_t reads = 0u;
        canon_memory().before_read = [&](uint32_t address) { reads += address == plain; };
        ASSERT_FALSE(form(page).empty());
        for (uint32_t good = 0u, all = reads; good < all; ++good) {
            restart();
            reads = 0u;
            canon_memory().before_read = [&](uint32_t address) {
                if (address == plain && reads++ == good)
                    canon_memory()[plain] = 0u;
            };
            EXPECT_TRUE(form(page).empty()) << page << " " << good;
        }
        restart();
    }
}

TEST_F(VideoPageForm, APropertyIsNotLookedForBehindTheRow)
{
    const Words row = PageModel().plain;
    EXPECT_EQ(video_page_form_property(row.data(), PLAIN_VALUE, 8u, 17u), 9u);
    EXPECT_EQ(video_page_form_property(row.data(), PLAIN_VALUE, 8u, 10u), 0u); /* only a part of it is there */
    EXPECT_EQ(video_page_form_property(row.data(), 0x12u, 4u, 15u), 0u);       /* it begins behind the end */
}

} // namespace

extern "C" const struct live_dialog_api live_dialog_api = {
    [](uint32_t address) { return canon_memory().read(address); }, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};
