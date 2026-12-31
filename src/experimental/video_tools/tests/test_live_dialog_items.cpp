/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fields and words in the form in which Canon keeps a dialog (live_dialog_items.c), read here as Canon reads them. Built for an image without the quick
 * row and for one with it, which has buttons and pictures too.
 * Real: live_dialog_items.c. Mock: Canon's ROM with the dialog whose head is copied. Limits: words of 0, 6, 7 and 8 letters, places left of and above the
 * picture, no item at all, a room that is one byte too small, the last address at which Canon's dialog can lie in the ROM. */
#include "support/dialog_words.h"
#include "support/live_dialog_canon.h"

using ::testing::NiceMock;

namespace {

constexpr uint32_t TABLE = 0xE0200000u, WAY = 0x5000u, MODEL = TABLE + WAY, HEAD = LIVE_DIALOG_HEAD_BYTES / 4u;
constexpr uint32_t COLOUR = 3u, NUMBER = 1u, FLAG = 0u, LETTERS = 2u, SMALL = 10u;
constexpr uint32_t WHITE = 0x40000001u, BLACK = 0x40000002u;

class LiveDialogItems : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_memory()[TABLE + 4u * LIVE_DIALOG_MODEL] = WAY;
        for (uint32_t i = 0u; i < HEAD; ++i)
            canon_memory()[MODEL + 4u * i] = 0xC0DE0000u + i;
        canon_memory()[MODEL] = 1u;
        canon_memory()[MODEL + 4u] = 0x70001u; /* seven items of its own */
        canon_memory()[MODEL + 8u] = 45u;
        canon_memory()[MODEL + 28u] = 52u;
        canon_memory()[MODEL + 32u] = 720u << 16;
        canon_memory()[MODEL + 36u] = 0x1230000u | 480u;
    }
    static std::vector<DialogItem> written(const std::vector<live_dialog_item> &items, uint32_t bytes)
    {
        uint32_t out[256];
        std::fill(out, out + 256, 0xAAAAAAAAu);
        EXPECT_EQ(live_dialog_write(TABLE, items.data(), static_cast<uint32_t>(items.size()), out, bytes), bytes); /* it needs just that room */
        EXPECT_EQ(out[bytes / 4u], 0xAAAAAAAAu);
        for (uint32_t i = 0u; i < HEAD; ++i)
            if (i != 1u && i != 2u) {
                EXPECT_EQ(out[i], canon_memory()[MODEL + 4u * i]) << i; /* Canon's own head */
            }
        EXPECT_EQ(out[1] & 0xFFFFu, 1u);
        const std::vector<DialogItem> read = dialog_items(out, bytes, HEAD);
        for (uint32_t i = 0u; i < read.size(); ++i) {
            EXPECT_EQ(read[i].number, 2u + i); /* as Canon numbers them */
            EXPECT_EQ(read[i].x, items[i].x);
            EXPECT_EQ(read[i].y, items[i].y);
            EXPECT_EQ(read[i].w, items[i].w);
            EXPECT_EQ(read[i].h, items[i].h);
            EXPECT_EQ(read[i].at(3u).value(), 0u);
            EXPECT_EQ(read[i].at(4u).value(), 0u);
        }
        return read;
    }
    static void expect(const DialogItem &item, uint32_t property, uint32_t form, uint32_t value)
    {
        EXPECT_EQ(item.at(property).form, form) << property;
        EXPECT_EQ(item.at(property).value(), value) << property;
    }
    NiceMock<WindowSystem> canon;
};

TEST_F(LiveDialogItems, AFieldIsFilledWithItsColourAndHasAWhiteEdge)
{
    const auto items = written({{LIVE_ITEM_FIELD, -5, 40, 100u, 30u, 77u, 0u, ""}}, LIVE_DIALOG_HEAD_BYTES + LIVE_FIELD_BYTES);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].kind, 10u);
    expect(items[0], 0x09u, FLAG, 1u);
    expect(items[0], 0x0Bu, NUMBER, 1u);
    expect(items[0], 0x10u, COLOUR, 0x40000000u | 77u);
    expect(items[0], 0x11u, COLOUR, WHITE);
    expect(items[0], 0x12u, COLOUR, WHITE);
}

TEST_F(LiveDialogItems, AWordHasItsLettersAndNeverMoreThanSeven)
{
    live_dialog_item longest = {LIVE_ITEM_WORD, 3, 4, 50u, 20u, 0u, 24u, ""};
    std::fill(longest.word, longest.word + 8, 'W'); /* without an end */
    const auto items = written({{LIVE_ITEM_WORD, 1, 2, 60u, 20u, 0u, 18u, "Skin"}, longest, {LIVE_ITEM_WORD, 1, 2, 60u, 20u, 0u, 18u, ""}},
                               LIVE_DIALOG_HEAD_BYTES + 3u * LIVE_WORD_BYTES);
    ASSERT_EQ(items.size(), 3u);
    EXPECT_EQ(items[0].kind, 14u);
    EXPECT_EQ(items[0].at(9u).form, LETTERS);
    EXPECT_EQ(items[0].at(9u).text(), "Skin");
    EXPECT_EQ(items[1].at(9u).text(), "WWWWWWW");
    EXPECT_EQ(items[2].at(9u).text(), "");
    expect(items[0], 0x08u, COLOUR, WHITE);
    expect(items[0], 0x0Du, NUMBER, 1u); /* in the middle */
    expect(items[0], 0x0Fu, SMALL, 3u);  /* with an edge, */
    expect(items[0], 0x15u, COLOUR, BLACK);
    expect(items[0], 0x16u, FLAG, 1u);
    expect(items[0], 0x17u, SMALL, 18u); /* and of this size */
    expect(items[1], 0x17u, SMALL, 24u);
}

TEST_F(LiveDialogItems, TheLongestWordsAndTheSmallestDialog)
{
    const auto items = written({{LIVE_ITEM_WORD, -1, -2, 0xFFFFu, 0u, 0u, 1u, "Double"}, {LIVE_ITEM_WORD, 719, 479, 1u, 1u, 0u, 99u, "Persist"}},
                               LIVE_DIALOG_HEAD_BYTES + 2u * LIVE_WORD_BYTES);
    ASSERT_EQ(items.size(), 2u);
    EXPECT_EQ(items[0].at(9u).text(), "Double");
    EXPECT_EQ(items[1].at(9u).text(), "Persist");
    EXPECT_TRUE(written({}, LIVE_DIALOG_HEAD_BYTES).empty());
}

TEST_F(LiveDialogItems, CanonsDialogCanLieAtTheEndOfTheRom)
{
    const uint32_t last = 0xE4000000u - LIVE_DIALOG_HEAD_BYTES;
    for (uint32_t i = 0u; i < HEAD; ++i)
        canon_memory()[last + 4u * i] = canon_memory()[MODEL + 4u * i];
    canon_memory()[TABLE + 4u * LIVE_DIALOG_MODEL] = last - TABLE;
    EXPECT_EQ(live_dialog_model_ok(TABLE), 1u);
}

TEST_F(LiveDialogItems, WithoutRoomNothingIsWritten)
{
    const live_dialog_item field = {LIVE_ITEM_FIELD, 0, 0, 1u, 1u, 1u, 0u, ""};
    uint32_t out[64] = {0u};
    EXPECT_EQ(live_dialog_write(TABLE, &field, 1u, out, LIVE_DIALOG_HEAD_BYTES + LIVE_FIELD_BYTES - 1u), 0u);
    EXPECT_EQ(out[0], 0u);
    EXPECT_EQ(live_dialog_write(TABLE, &field, 1u, out, sizeof out), LIVE_DIALOG_HEAD_BYTES + LIVE_FIELD_BYTES);
}

/* The head is copied from Canon's histogram dialog. Another firmware can have another one */
TEST_F(LiveDialogItems, AnotherFormOfCanonsDialogIsRefused)
{
    const std::pair<uint32_t, uint32_t> wrong[] = {
        {MODEL, 0u}, {MODEL, 2u}, {MODEL, ~0u}, {MODEL + 4u, 0x70000u}, {MODEL + 4u, 0x70002u}, {MODEL + 4u, ~0u}, {MODEL + 8u, 0x10000u}, {MODEL + 8u, ~0u},
        {MODEL + 28u, 51u}, {MODEL + 28u, 53u}, {MODEL + 32u, 720u}, {MODEL + 32u, 719u << 16}, {MODEL + 32u, 721u << 16}, {MODEL + 32u, 720u << 16 | 1u},
        {MODEL + 36u, 479u}, {MODEL + 36u, 481u}, {MODEL + 36u, 540u},
        {TABLE + 4u * LIVE_DIALOG_MODEL, WAY + 1u}, {TABLE + 4u * LIVE_DIALOG_MODEL, WAY + 2u}, /* no address of a word */
        {TABLE + 4u * LIVE_DIALOG_MODEL, 0u - TABLE}, {TABLE + 4u * LIVE_DIALOG_MODEL, 0xE4000000u - LIVE_DIALOG_HEAD_BYTES + 4u - TABLE}, /* outside of the ROM */
    };
    uint32_t out[64] = {0u};
    for (const auto &[address, value] : wrong) {
        SCOPED_TRACE(::testing::Message() << std::hex << address << " " << value);
        uint32_t &word = canon_memory()[address];
        const uint32_t good = word;
        word = value;
        EXPECT_EQ(live_dialog_model_ok(TABLE), 0u);
        EXPECT_EQ(live_dialog_write(TABLE, nullptr, 0u, out, sizeof out), 0u);
        EXPECT_EQ(out[0], 0u);
        word = good;
        EXPECT_EQ(live_dialog_model_ok(TABLE), 1u);
    }
}

#ifdef R5_QUICK_ROW
TEST_F(LiveDialogItems, AButtonHasCanonsRoundCornersInItsThreeLooks)
{
    const uint32_t inside[3] = {0x40000019u, 0x4000005Au, BLACK}, edge[3] = {0x40000077u, 0x40000059u, 0x40000077u};
    std::vector<live_dialog_item> buttons;
    for (uint16_t look : {LIVE_BUTTON_USUAL, LIVE_BUTTON_CHOSEN, LIVE_BUTTON_SOLID})
        buttons.push_back({LIVE_ITEM_BUTTON, 10, 20, 90u, 40u, look, 0u, ""});
    const auto items = written(buttons, LIVE_DIALOG_HEAD_BYTES + 3u * LIVE_BUTTON_BYTES);
    ASSERT_EQ(items.size(), 3u);
    for (uint32_t i = 0u; i < 3u; ++i) {
        EXPECT_EQ(items[i].kind, 10u);
        expect(items[i], 0x09u, FLAG, 1u);
        expect(items[i], 0x0Du, FLAG, 1u);
        expect(items[i], 0x0Fu, 4u, 0x4000000Bu);
        expect(items[i], 0x10u, COLOUR, inside[i]);
        expect(items[i], 0x11u, COLOUR, edge[i]);
        expect(items[i], 0x12u, COLOUR, edge[i]);
    }
}

TEST_F(LiveDialogItems, APictureIsShownInItsSize)
{
    const auto items = written({{LIVE_ITEM_PICTURE, 10, 20, 32u, 24u, 0x155u, 0u, ""}}, LIVE_DIALOG_HEAD_BYTES + LIVE_PICTURE_BYTES);
    ASSERT_EQ(items.size(), 1u);
    EXPECT_EQ(items[0].kind, 1u);
    expect(items[0], 0x0Eu, 4u, 0x40000155u);
    expect(items[0], 0x0Fu, COLOUR, WHITE);
    expect(items[0], 0x14u, FLAG, 1u);
    expect(items[0], 0x15u, 9u, 2u);
    expect(items[0], 0x16u, COLOUR, 0x40000086u);
    expect(items[0], 0x19u, 9u, 32u);
    expect(items[0], 0x1Au, 9u, 24u);
}

TEST_F(LiveDialogItems, AGroundIsBlackToItsEdge)
{
    const auto items = written({{LIVE_ITEM_GROUND, 0, 0, 720u, 60u, 9u, 0u, ""}}, LIVE_DIALOG_HEAD_BYTES + LIVE_FIELD_BYTES);
    ASSERT_EQ(items.size(), 1u);
    for (uint32_t property : {0x10u, 0x11u, 0x12u})
        expect(items[0], property, COLOUR, BLACK);
}
#endif

} // namespace
