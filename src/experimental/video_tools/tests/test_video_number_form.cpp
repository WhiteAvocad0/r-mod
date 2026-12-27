// SPDX-License-Identifier: GPL-2.0-or-later
// The description of the page for a number, made from two pages of Canon's (video_number_form.c).
// Real: video_number_form.c. Mock: Canon's ROM with both pages (support/canon_number_pages.h; its values are made up, only the form is Canon's).
// Limits: the room of 347 words, one less and one more; the longest item that is read, 40 words; each word of the form that is checked, one below and one
// above; the first and the last place of a page in the ROM.
#include "support/canon_number_pages.h"

extern "C" {
#include "live_dialog.h"
#include "video_number_page.h"
#include "video_page.h"
}

extern "C" {
const struct live_dialog_api live_dialog_api = [] {
    struct live_dialog_api api = {};
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    return api;
}();
}

namespace {

using ::testing::ElementsAreArray;
constexpr uint32_t kRoom = NUMBER_FORM_BYTES / 4, kDigits = 0x6000, kLine = 0x7000;

class NumberForm : public ::testing::Test {
protected:
    void SetUp() override { good(); }
    void TearDown() override { canon_memory().clear(); }

    void put(uint32_t number, uint32_t at, const Words &words)
    {
        canon_memory()[CANON_DIALOGS + 4 * number] = at;
        for (uint32_t i = 0; i < words.size(); ++i)
            canon_memory()[CANON_DIALOGS + at + 4 * i] = words[i];
    }
    void good()
    {
        put(511, kDigits, digits);
        put(592, kLine, line);
    }
    uint32_t make(uint32_t room = kRoom)
    {
        out.assign(kRoom + kBehind, 0xEEEEEEEE);
        const uint32_t words = video_number_form(out.data(), room);
        EXPECT_EQ(Words(out.begin() + kRoom, out.end()), Words(kBehind, 0xEEEEEEEE)) << "it writes behind its end";
        return words;
    }
    static constexpr uint32_t kBehind = 128; // more than three items of 40 words and the line could write there

    const Words digits = page(head(17, 91), digit_items()), line = page(head(39, 206), line_items());
    Words out;
};

TEST_F(NumberForm, is_canon_s_page_with_a_fourth_digit_and_the_line_of_text)
{
    std::vector<CanonItem> items = digit_items();
    for (const uint32_t copied : {4, 7, 10}) // the last digit once more, with field and frame
        items.push_back(items[copied]);
    items.push_back(line_items().back());
#ifdef R5_MARKERS /* and the text once more, for a sign or a point */
    items.push_back(line_items().back());
    items.back().x = 200;
    items.back().y = 220;
    items.back().width = 24;
    Words want = head(22, 116);
#else
    Words want = head(21, 114);
#endif
    const uint32_t places[4][3] = {{2, 5, 8}, {3, 6, 9}, {4, 7, 10}, {17, 18, 19}}; // field, frame, digit
    const uint32_t fields[4][2] = {{224, 62}, {286, 74}, {360, 74}, {434, 62}};     // side by side without a gap
    for (uint32_t n = 0; n < 4; ++n) {
        items[places[n][0]].x = fields[n][0];
        items[places[n][0]].width = fields[n][1];
        items[places[n][1]].x = items[places[n][2]].x = 224 + 74 * n;
    }
    ASSERT_EQ(make(), kRoom);
    for (const CanonItem &item : items) { // the values are those of the item that was copied
        Words words = item.words();
        const size_t n = &item - items.data();
        if (n >= 17)
            words[1] = 19 + n - 17;
        want.insert(want.end(), words.begin(), words.end());
    }
    EXPECT_THAT(Words(out.begin(), out.begin() + kRoom), ElementsAreArray(want));
}

/* The description has 347 words: 281 of Canon's page, 58 of its last digit once more, 8 of the line. When Canon's last field has some words more, and items
 * before it as many less, that page still has its 281, but the copy of the digit would be longer than its room. */
struct LastField {
    const char *name;
    uint32_t bytes;                                  // of the value of its one property, 4 in Canon's page
    std::vector<std::pair<uint32_t, Words>> shorter; // items before it, and the lengths that they have now
    bool fits;
};
void PrintTo(const LastField &field, std::ostream *out)
{
    *out << field.name;
}
class RoomForTheFourthDigit : public NumberForm, public ::testing::WithParamInterface<LastField> {};
TEST_P(RoomForTheFourthDigit, is_never_left)
{
    std::vector<CanonItem> items = digit_items();
    items[4].lengths = {GetParam().bytes};
    for (const auto &[item, lengths] : GetParam().shorter)
        items[item].lengths = lengths;
    const Words other = page(head(17, 91), items);
    ASSERT_EQ(other.size(), 281u) << "else it is refused before the copy";
    put(511, kDigits, other);
    EXPECT_EQ(make(), GetParam().fits ? kRoom : 0u);
    EXPECT_EQ(make(kRoom + 1), GetParam().fits ? kRoom : 0u) << "with more room it is the same description";
    good();
    EXPECT_EQ(make(), kRoom);
}
INSTANTIATE_TEST_SUITE_P(Words, RoomForTheFourthDigit,
                         ::testing::Values(LastField{"one word less than the room", 0, {{0, {4, 4, 4, 8}}}, false}, LastField{"all of the room", 4, {}, true},
                                           LastField{"one word more", 8, {{0, {4, 4, 4, 0}}}, false},
                                           LastField{"the digit fills it and the line has none", 36, {{0, {}}}, false},
                                           LastField{"the digit alone is one word too long", 40, {{0, {}}, {1, {4, 4, 4, 0}}}, false},
                                           LastField{"the longest item that is read, 40 words", 140, {{0, {}}, {1, {}}, {2, {}}, {5, {}}, {6, {}}}, false}));

TEST_F(NumberForm, needs_its_room)
{
    EXPECT_EQ(make(kRoom - 1), 0u);
    EXPECT_EQ(out[0], 0xEEEEEEEE);
    EXPECT_EQ(make(kRoom), kRoom);
}

/* One word of one page is another one: for as long as it is so there is no description, and there is one as soon as it is right */
struct Other {
    const char *name;
    bool in_line;
    uint32_t index, value;
};
void PrintTo(const Other &other, std::ostream *out)
{
    *out << other.name;
}
class OtherForm : public NumberForm, public ::testing::WithParamInterface<Other> {};
TEST_P(OtherForm, gives_none_until_it_is_right_again)
{
    const Other &other = GetParam();
    canon_memory()[CANON_DIALOGS + (other.in_line ? kLine : kDigits) + 4 * other.index] = other.value;
    EXPECT_EQ(make(), 0u);
    EXPECT_EQ(make(), 0u);
    good();
    EXPECT_EQ(make(), kRoom);
}
constexpr uint32_t kLast = 281 - 16; // the last item of the page of digits: four words, and six properties of two
constexpr uint32_t kFirst = 19, kLineItem = 19 + 8 + 4 + 3 * 12 + 12; // the first item; the line of text
INSTANTIATE_TEST_SUITE_P(
    Words, OtherForm,
    ::testing::Values(Other{"another kind of page", false, 0, 2}, Other{"an item less", false, 1, 1 | 16 << 16}, Other{"another number of properties", false, 2, 90},
                      Other{"no kind of page", false, 0, 0}, Other{"an item more", false, 1, 1 | 18 << 16}, Other{"a property more in the head", false, 2, 92},
                      Other{"a smaller window", false, 7, 51}, Other{"a larger window", false, 7, 53}, Other{"another window", false, 7, 48},
                      Other{"the other page has an item more", true, 1, 1 | 40 << 16}, Other{"the other page has another window", true, 7, 51},
                      Other{"another kind of line", true, kLineItem, 15 | 2 << 16}, Other{"a line with the number before it", true, kLineItem + 1, 7},
                      Other{"a line with a property more", true, kLineItem, 14 | 3 << 16},
                      Other{"another kind of item", false, kFirst, 3 | 4 << 16}, Other{"another number", false, kFirst + 1, 3},
                      Other{"a property less", false, kFirst, 2 | 3 << 16}, Other{"no end of the properties", false, kFirst, 2 | 0xFFFu << 16},
                      Other{"another kind of the last item", false, kLast, 2 | 6 << 16}, Other{"another number of the last item", false, kLast + 1, 19},
                      Other{"a value of three bytes", false, kFirst + 4, 1 << 8 | 3u << 24}, Other{"a longer value at the end", false, 279, 6 << 8 | 8u << 24},
                      Other{"a longer value that hides a property", false, kFirst + 6, 2 << 8 | 0x80u << 24},
                      Other{"the other page has an item less", true, 1, 1 | 38 << 16}, Other{"an item before the line has no end", true, kFirst, 14 | 0xFFFu << 16},
                      Other{"no line of text", true, kLineItem, 13 | 2 << 16}, Other{"a line with another number", true, kLineItem + 1, 9},
                      Other{"a longer line", true, kLineItem + 4, 1 << 8 | 12u << 24}, Other{"a shorter line", true, kLineItem, 14 | 1 << 16},
                      Other{"a line with a shorter text", true, kLineItem + 4, 1 << 8}));

/* An item before the line is only passed over: its head of four words, and one property with this value */
TEST_F(NumberForm, passes_over_an_item_of_forty_words_and_not_over_a_longer_one)
{
    for (const auto &[bytes, fits] : {std::make_pair(0u, true), {3u, false}, {4u, true}, {5u, false}, {136u, true}, {140u, true}, {144u, false}, {252u, false}, {255u, false}}) {
        std::vector<CanonItem> items = line_items();
        items[1].lengths = {bytes};
        put(592, kLine, page(head(39, 206), items));
        EXPECT_EQ(make(), fits ? kRoom : 0u) << bytes;
    }
}

/* Of the first page 281 words are read. The last place at which it can stand leaves room for 512 words, which is more than either page needs */
TEST_F(NumberForm, finds_the_pages_at_both_ends_of_the_rom)
{
    const Words digits = page(head(17, 91), digit_items()), line = page(head(39, 200), line_items());
    for (const auto &[number, words] : {std::pair<uint32_t, const Words &>{511, digits}, {592, line}})
        for (const auto &[start, fits] : {std::make_pair(0xE0000000u, true), {0xE3FFF800u, true}, {0xDFFFFFFCu, false}, {0xE3FFF804u, false}, {0xE0000002u, false}}) {
            good();
            put(number, start - CANON_DIALOGS, words);
            EXPECT_EQ(make(), fits ? kRoom : 0u) << number << " " << std::hex << start;
        }
}

TEST_F(NumberForm, never_reads_outside_the_rom)
{
    for (const uint32_t number : {511u, 592u})
        for (const uint32_t way : {kDigits + 2, 0x30000000u, 0xF0000000u}) {
            canon_memory()[CANON_DIALOGS + 4 * number] = way;
            canon_memory().before_read = [](uint32_t address) { EXPECT_TRUE(address >= 0xE0000000 && address < 0xE4000000) << std::hex << address; };
            EXPECT_EQ(make(), 0u);
            good();
            EXPECT_EQ(make(), kRoom);
        }
}

} // namespace
