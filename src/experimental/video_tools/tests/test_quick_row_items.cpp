/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The buttons of the quick row (quick_row_items.c): which one stands in which place, what is written on it, which one is bright, and what lies under it.
 * Only calculation. Built for an image with the framing lines and for one without.
 * Real: quick_row_items.c and the writing of a number in video_line.c. Limits: every combination of the bits that move a button, each place from the first to
 * one behind the last, each value of size, gain and type, and the number of items that the row has room for (QUICK_ITEMS). */
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <set>
#include <string>

extern "C" {
#include "quick_row.h"
}

using ::testing::ElementsAre;
using ::testing::ElementsAreArray;
using ::testing::IsEmpty;

namespace {

constexpr uint32_t REAR = 0u, FINDER = 1u, YELLOW = 0xFu;
constexpr uint32_t FOCUS = 1u << LOOK_FOCUS_AT; /* the focus is on the first place */
#if R5_MARKERS
constexpr bool WITH_MARKS = true;
#else
constexpr bool WITH_MARKS = false;
#endif
constexpr uint32_t LOCK = WITH_MARKS ? 4u : 3u; /* the place of the lock in the first row; the side, the size and Menu stand behind it */

struct Rect {
    uint32_t x, y, w, h;
    bool operator==(const Rect &b) const { return x == b.x && y == b.y && w == b.w && h == b.h; }
};
void PrintTo(const Rect &r, std::ostream *out) { *out << r.x << "," << r.y << " " << r.w << "x" << r.h; }

struct Button {
    uint32_t button; /* enum quick_button */
    std::string words;
    Rect at;
    uint32_t colour;
    bool bar; /* a yellow bar below it: on, in the viewfinder */
};

/* The row as it is drawn */
struct Picture {
    std::vector<live_dialog_item> items;
    std::vector<Button> buttons;
    std::vector<Rect> grounds;
    uint32_t symbol = 0u, symbol_colour = 0u; /* Canon's number of the picture on the symbol, 0: there is none */
    std::vector<std::string> words() const
    {
        std::vector<std::string> out;
        for (const Button &b : buttons)
            out.push_back(b.words);
        return out;
    }
    std::vector<std::string> bright() const
    {
        std::vector<std::string> out;
        for (const Button &b : buttons)
            if (b.colour == LIVE_BUTTON_CHOSEN)
                out.push_back(b.words);
        return out;
    }
    std::vector<std::string> marked() const
    {
        std::vector<std::string> out;
        for (const Button &b : buttons)
            if (b.bar)
                out.push_back(b.words);
        return out;
    }
};
Rect rect_of(const live_dialog_item &i) { return {static_cast<uint32_t>(i.x), static_cast<uint32_t>(i.y), i.w, i.h}; }
bool inside(const Rect &a, const Rect &b) { return a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h; }

void put_on_button(Picture &p, const live_dialog_item &i)
{
    if (p.buttons.empty() || !inside(rect_of(i), p.buttons.back().at)) {
        ADD_FAILURE() << "a word beside its button: " << i.word;
        return;
    }
    std::string &words = p.buttons.back().words;
    words += (words.empty() ? "" : " ") + std::string(i.word, strnlen(i.word, sizeof i.word));
}

Picture picture(uint32_t display, uint32_t look, uint32_t line = 540u)
{
    std::vector<live_dialog_item> items(QUICK_ITEMS + 1u);
    const uint32_t count = quick_row_items(display, look, line, items.data());
    EXPECT_LE(count, QUICK_ITEMS);
    items.resize(count);
    Picture p;
    p.items = items;
    std::vector<uint32_t> places;
    for (uint32_t place = 0u; place < quick_row_places(look); ++place)
        if (quick_row_button(look, place) != QUICK_NONE)
            places.push_back(quick_row_button(look, place));
    for (const live_dialog_item &i : items)
        switch (i.kind) {
        case LIVE_ITEM_GROUND:
            EXPECT_TRUE(p.buttons.empty() && !p.symbol) << "a ground lies under everything";
            p.grounds.push_back(rect_of(i));
            break;
        case LIVE_ITEM_PICTURE: /* the button before it is the symbol */
            p.symbol = i.colour;
            p.symbol_colour = p.buttons.empty() ? 0u : p.buttons.back().colour;
            p.buttons.clear();
            break;
        case LIVE_ITEM_BUTTON:
            p.buttons.push_back({0u, "", rect_of(i), i.colour, false});
            break;
        case LIVE_ITEM_WORD:
            EXPECT_EQ(i.points, 16u);
            put_on_button(p, i);
            break;
        case LIVE_ITEM_FIELD: {
            const Rect &b = p.buttons.back().at;
            EXPECT_EQ(rect_of(i), (Rect{b.x, b.y + b.h, b.w, 5u}));
            EXPECT_EQ(i.colour, YELLOW);
            p.buttons.back().bar = true;
            break;
        }
        default: ADD_FAILURE() << "kind " << i.kind;
        }
    EXPECT_EQ(p.buttons.size(), places.size()) << "a button for each place that is not empty, and no other one";
    for (size_t n = 0u; n < p.buttons.size() && n < places.size(); ++n)
        p.buttons[n].button = places[n];
    return p;
}

/* The words of a row, without those for the framing lines where the image has none */
std::vector<std::string> row(std::vector<std::string> words)
{
    if (!WITH_MARKS)
        for (size_t i = 0u; i < words.size(); ++i)
            if (words[i] == "Marks")
                words.erase(words.begin() + static_cast<std::ptrdiff_t>(i--));
    return words;
}

/* ---- the symbol ---- */
TEST(QuickRowItems, ClosedThereIsOnlyTheSymbol)
{
    const Picture p = picture(REAR, 0u);
    ASSERT_EQ(p.items.size(), 2u);
    EXPECT_EQ(rect_of(p.items[0]), (Rect{488u, 422u, 73u, 54u}));
    EXPECT_EQ(p.symbol, 0x623u) << "Canon's histogram";
    EXPECT_EQ(rect_of(p.items[1]), (Rect{501u, 429u, 46u, 40u})) << "in the middle";
    EXPECT_EQ(p.symbol_colour, static_cast<uint32_t>(LIVE_BUTTON_USUAL));
    EXPECT_EQ(quick_row_places(0u), 0u);
    EXPECT_EQ(quick_row_button(0u, 0u), +QUICK_NONE);
}

TEST(QuickRowItems, OpenTheSymbolIsAnX)
{
    for (const uint32_t open : {QUICK_FIRST, QUICK_WAVEFORM, QUICK_VECTOR, QUICK_LINE_NUMBER}) {
        const Picture p = picture(REAR, open);
        EXPECT_EQ(p.symbol, 0x750u);
        EXPECT_EQ(rect_of(p.items[1]), (Rect{509u, 434u, 30u, 30u}));
        EXPECT_EQ(picture(FINDER, open | FOCUS).symbol, 0u) << "nobody can touch the viewfinder";
    }
}

/* ---- which buttons ---- */
TEST(QuickRowItems, TheFirstRow)
{
    const Picture p = picture(REAR, QUICK_FIRST | LOOK_ON);
    EXPECT_THAT(p.words(), ElementsAreArray(row({"WFM Off", "Wave- form", "Vector- scope", "Marks", "Place Locked", "< Left", "Size Normal", "Menu"})));
    if (WITH_MARKS) {
        for (uint32_t i = 0u; i < 7u; ++i)
            EXPECT_EQ(p.buttons[i].at, (Rect{104u + 72u * i, 368u, 70u, 52u}));
        EXPECT_EQ(p.buttons[7].at, (Rect{536u, 314u, 70u, 52u})) << "no room left: it stands above";
    } else {
        for (uint32_t i = 0u; i < 7u; ++i)
            EXPECT_EQ(p.buttons[i].at, (Rect{104u + 72u * i, 368u, 70u, 52u})) << "one line is enough";
    }
}

TEST(QuickRowItems, TheViewfinderHasNoLock)
{
    const Picture p = picture(FINDER, QUICK_FIRST | LOOK_ON | FOCUS);
    EXPECT_THAT(p.words(), ElementsAreArray(row({"WFM Off", "Wave- form", "Vector- scope", "Marks", "< Left", "Size Normal", "Menu"})));
    const uint32_t first = 676u - 79u * static_cast<uint32_t>(p.buttons.size());
    for (uint32_t i = 0u; i < p.buttons.size(); ++i)
        EXPECT_EQ(p.buttons[i].at, (Rect{first + 79u * i, 328u, 77u, 52u}));
}

TEST(QuickRowItems, TheRowsOfTheDiagrams)
{
    std::vector<std::string> waveform = {"Back", "Line", "Line +Spot", "Select Line", "RGB", "YPbPr", "Gain 1x", "Menu"};
    const Picture p = picture(REAR, QUICK_WAVEFORM);
    EXPECT_THAT(p.words(), ElementsAreArray(waveform));
    EXPECT_EQ(p.buttons.back().at, (Rect{536u, 314u, 70u, 52u})) << "no room left: Menu stands above";
    waveform.pop_back();
    EXPECT_THAT(picture(FINDER, QUICK_WAVEFORM | FOCUS).words(), ElementsAreArray(waveform)) << "the viewfinder has one line, and Menu is in the first row";
    for (const uint32_t focus : {0u, FOCUS})
        EXPECT_THAT(picture(focus ? FINDER : REAR, QUICK_VECTOR | focus).words(), ElementsAre("Back", "Normal", "Spot", "Lines", "Gain 1x", "Menu"));
}

TEST(QuickRowItems, TheRowOfSelectLineHasTheNumberInTheMiddle)
{
    for (const uint32_t focus : {0u, FOCUS})
        for (const uint32_t line : {0u, 9u, 10u, 99u, 100u, 999u, 1000u, 4318u}) { /* 4318: the last one of a movie in 8K */
            const Picture p = picture(focus ? FINDER : REAR, QUICK_LINE_NUMBER | LOOK_ON | focus, line);
            EXPECT_THAT(p.words(), ElementsAre("Back", "Up 10", "Up 1", "Line " + std::to_string(line), "Down 1", "Down 10"));
        }
    /* The same in a clip and with each other choice: these buttons are never without a meaning */
    for (const uint32_t other : {LOOK_CLIP, LOOK_VECTOR, LOOK_FULL, 2u << LOOK_GAIN_AT})
        EXPECT_EQ(picture(REAR, QUICK_LINE_NUMBER | LOOK_ON | other).buttons.size(), 6u);
}

TEST(QuickRowItems, WhatMeansNothingNowLeavesItsPlaceEmpty)
{
    const auto left_out = [](uint32_t look) {
        std::vector<uint32_t> out;
        for (uint32_t place = 0u; place < quick_row_places(look); ++place)
            if (quick_row_button(look, place) == QUICK_NONE)
                out.push_back(place - LOCK); /* 0 lock, 1 side, 2 size, 3 Menu */
        return out;
    };
    EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON), IsEmpty());
    EXPECT_THAT(left_out(QUICK_FIRST), ElementsAre(0u, 1u, 2u)) << "no diagram";
    EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON | LOOK_FULL), ElementsAre(0u, 1u)) << "Fullscreen has one place";
    EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON | LOOK_CLIP), IsEmpty()) << "while it records Menu opens the panel";
    for (uint32_t gain = 0u; gain < 3u; ++gain) {
        EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON | gain << LOOK_GAIN_AT), IsEmpty());
        EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON | LOOK_VECTOR | gain << LOOK_GAIN_AT).size(), gain == 2u ? 1u : 0u);
    }
    EXPECT_THAT(left_out(QUICK_FIRST | LOOK_ON | LOOK_VECTOR | 2u << LOOK_GAIN_AT), ElementsAre(2u)) << "with this gain the vectorscope has one size";
    for (const uint32_t open : {QUICK_WAVEFORM, QUICK_VECTOR}) {
        EXPECT_THAT(left_out(open | LOOK_FULL), IsEmpty());
        EXPECT_THAT(left_out(open | LOOK_CLIP), IsEmpty());
    }
    /* The others stay where they are */
    EXPECT_EQ(picture(REAR, QUICK_FIRST).buttons.back().at, picture(REAR, QUICK_FIRST | LOOK_ON).buttons.back().at);
}

TEST(QuickRowItems, BehindTheLastPlaceThereIsNoButton)
{
    for (const uint32_t look : {0u, 1u, 2u, 3u, 4u, 1u | FOCUS, 2u | FOCUS, 4u | FOCUS})
        for (uint32_t place = quick_row_places(look); place < 40u; ++place)
            EXPECT_EQ(quick_row_button(look, place), +QUICK_NONE);
}

/* ---- their words ---- */
TEST(QuickRowItems, TheWordsSayWhatIsChosenAndTheSideWhereItWouldGo)
{
    const auto words = [](uint32_t look, uint32_t button, uint32_t row = QUICK_FIRST) {
        for (const Button &b : picture(REAR, row | LOOK_ON | look).buttons)
            if (b.button == button)
                return b.words;
        return std::string("none");
    };
    EXPECT_EQ(words(0u, QUICK_LOCK), "Place Locked");
    EXPECT_EQ(words(LOOK_FREE, QUICK_LOCK), "Place Free");
    EXPECT_EQ(words(0u, QUICK_SIDE), "< Left");
    EXPECT_EQ(words(LOOK_LEFT, QUICK_SIDE), "Right >");
    const char *const sizes[] = {"Size Normal", "Size 2x", "Full- screen"}, *const gains[] = {"Gain 1x", "Gain 2x", "Gain 4x"};
    for (uint32_t i = 0u; i < 3u; ++i)
        for (const auto &[kind, row] : {std::pair<uint32_t, uint32_t>{0u, QUICK_WAVEFORM}, {LOOK_VECTOR, QUICK_VECTOR}}) {
            EXPECT_EQ(words(kind | i << LOOK_SIZE_AT | 1u << LOOK_GAIN_AT, QUICK_SIZE), sizes[i]);
            EXPECT_EQ(words(kind | i << LOOK_GAIN_AT | 1u << LOOK_SIZE_AT, QUICK_GAIN, row), gains[i]);
        }
}

/* ---- which one is bright ---- */
TEST(QuickRowItems, WhatIsOnIsBrightOnTheRearScreen)
{
    const std::pair<uint32_t, std::vector<std::string>> cases[] = {
        {QUICK_FIRST, {"WFM Off"}},
        {QUICK_FIRST | LOOK_VECTOR, {"WFM Off"}},
        {QUICK_FIRST | LOOK_ON, {"Wave- form"}},
        {QUICK_FIRST | LOOK_ON | LOOK_VECTOR, {"Vector- scope"}},
        {QUICK_FIRST | LOOK_ON | LOOK_MARKS, row({"Wave- form", "Marks"})},
        {QUICK_FIRST | LOOK_ON | LOOK_FREE, {"Wave- form", "Place Free"}},
        {QUICK_WAVEFORM | 0u << LOOK_TYPE_AT, {"Line"}},
        {QUICK_WAVEFORM | 1u << LOOK_TYPE_AT, {"Line +Spot"}},
        {QUICK_WAVEFORM | 2u << LOOK_TYPE_AT, {"Select Line"}},
        {QUICK_WAVEFORM | 3u << LOOK_TYPE_AT, {"RGB"}},
        {QUICK_WAVEFORM | 4u << LOOK_TYPE_AT, {"YPbPr"}},
        {QUICK_VECTOR, {"Normal"}},
        {QUICK_VECTOR | LOOK_SPOT, {"Spot"}},
        {QUICK_VECTOR | LOOK_LINES, {"Normal", "Lines"}},
    };
    for (const auto &c : cases) {
        const Picture p = picture(REAR, c.first);
        EXPECT_THAT(p.bright(), ElementsAreArray(c.second)) << std::hex << c.first;
        EXPECT_THAT(p.marked(), IsEmpty());
        /* In the viewfinder the bar says it, and the bright one is the focus */
        for (uint32_t place = 0u; place < quick_row_places(c.first | FOCUS); ++place) {
            const uint32_t look = c.first | (place + 1u) << LOOK_FOCUS_AT;
            const Picture finder = picture(FINDER, look);
            if (!(look & LOOK_FREE)) {
                EXPECT_THAT(finder.marked(), ElementsAreArray(c.second));
            }
            const uint32_t button = quick_row_button(look, place);
            ASSERT_EQ(finder.bright().size(), button == QUICK_NONE ? 0u : 1u);
            for (const Button &b : finder.buttons)
                EXPECT_EQ(b.colour == LIVE_BUTTON_CHOSEN, b.button == button) << b.words;
        }
    }
}

/* ---- the black ground ---- */
TEST(QuickRowItems, WhereADiagramCanLieUnderTheRowItHasAGround)
{
    Picture p = picture(REAR, QUICK_FIRST | LOOK_ON | LOOK_SOLID);
    const Rect symbol = {488u, 422u, 73u, 54u}, line = {104u, 368u, 504u, 52u};
    if (WITH_MARKS) {
        EXPECT_THAT(p.grounds, ElementsAre(symbol, line, Rect{536u, 314u, 72u, 52u}));
    } else {
        EXPECT_THAT(p.grounds, ElementsAre(symbol, line));
    }
    EXPECT_EQ(p.symbol_colour, static_cast<uint32_t>(LIVE_BUTTON_SOLID));
    for (const Button &b : p.buttons)
        EXPECT_EQ(b.colour, static_cast<uint32_t>(b.button == QUICK_WAVE ? LIVE_BUTTON_CHOSEN : LIVE_BUTTON_SOLID)) << b.words;
    EXPECT_THAT(picture(REAR, QUICK_VECTOR | LOOK_SOLID).grounds, ElementsAre(symbol, Rect{608u - 6u * 72u, 368u, 6u * 72u, 52u}));
    p = picture(FINDER, QUICK_WAVEFORM | LOOK_SOLID | FOCUS);
    EXPECT_THAT(p.grounds, ElementsAre(Rect{123u, 328u, 553u, 57u})) << "with room for the yellow bar";
    EXPECT_THAT(picture(REAR, QUICK_FIRST | LOOK_ON).grounds, IsEmpty());
    EXPECT_THAT(picture(REAR, LOOK_SOLID).grounds, IsEmpty()) << "closed";
}

/* ---- each look that the row can have ---- */
TEST(QuickRowItems, NoTwoButtonsShareAPlaceAndAllCanBePressed)
{
    const uint32_t each = LOOK_ROW | LOOK_ON | LOOK_VECTOR | LOOK_FULL | LOOK_CLIP | LOOK_SOLID | 3u << LOOK_GAIN_AT; /* those that change a place or how many items there are */
    const uint32_t changing = each | 15u << LOOK_FOCUS_AT;
    /* Each number that has no other bits: the next one after "look" */
    for (uint32_t look = 1u; look; look = ((look | ~changing) + 1u) & changing) {
        const uint32_t focus = look >> LOOK_FOCUS_AT & 15u, open = look & LOOK_ROW;
        if (!open || open > QUICK_LINE_NUMBER || focus > quick_row_places(look) || (look >> LOOK_GAIN_AT & 3u) == 3u)
            continue;
        const Rect whole = focus ? Rect{123u, 0u, 553u, 540u} : Rect{104u, 0u, 504u, 480u};
        std::set<std::pair<uint32_t, uint32_t>> seen;
        for (const Button &b : picture(focus ? FINDER : REAR, look).buttons) {
            EXPECT_TRUE(seen.insert({b.at.x, b.at.y}).second) << std::hex << look;
            EXPECT_TRUE(inside(b.at, whole)) << std::hex << look;
        }
    }
}

} // namespace
