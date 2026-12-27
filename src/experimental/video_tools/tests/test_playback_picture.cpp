/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Which image playback shows, and where it lies in memory (playback_picture.c). Each word of Canon's is wrong for a long time and then right again.
 * Real: playback_picture.c.
 * Mocks: Canon's memory (support/canon_memory.h), the settings and the check of a pointer.
 * Limits: 256 columns and 128 lines and less, the largest image at its highest place, places that are no multiple of 32 bytes, the words that decide wrong
 * for long and then right again. */
#include "support/canon_memory.h"

extern "C" {
#include "counted_picture.h"
#include "scopes.h"
#include "video_settings.h"
}

namespace {

constexpr uint32_t OBJECT = 0x50000u, MANAGERS[] = {0x60000u, 0x61000u}, PLAYER = 0x70000u, REAR = 0u, FINDER = 1u;
constexpr uint32_t RECORDS[] = {OBJECT + 0x1C8u, OBJECT + 0x390u}, NOTHING = OBJECT + 0xB4u, STATE = PLAYER + 0x1Cu, IMAGE = 0x91180003u;
bool wanted[2]; /* WFM: LCD and WFM: VF */

} // namespace

extern "C" {
static uint32_t read_word(uint32_t address) { return canon_memory().read(address); }
static struct scopes_api only_read()
{
    struct scopes_api api = {};
    api.read = read_word;
    return api;
}
extern const struct scopes_api scopes_api = only_read();
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return !(pointer & 3u) && pointer >= 0x1000u && pointer <= 0x80000000u - bytes; }
uint32_t video_setting_is(uint32_t setting, uint32_t value)
{
    EXPECT_TRUE(setting == VIDEO_SET_SCOPE_REAR || setting == VIDEO_SET_SCOPE_FINDER);
    return wanted[setting == VIDEO_SET_SCOPE_FINDER] == (value == VIDEO_ON);
}
}

namespace {

class Playback : public ::testing::Test {
protected:
    Playback()
    {
        auto &m = canon_memory();
        m.clear();
        wanted[0] = wanted[1] = true;
        m[CANON_GUI_MODE] = CANON_GUI_MODE_IS_PLAYBACK;
        m[CANON_PLAYBACK_VIEW] = m[CANON_PLAYBACK_IMAGES] = 1u;
        m[CANON_PLAYBACK_IMAGE] = IMAGE;
        m[CANON_DVCTRL] = OBJECT;
        m[CANON_PLAYBACK_BLOCK] = 1024u;
        m[CANON_PLAYBACK_BLOCK + 4u] = 684u;
        drawn(0u, 0u, 1024u, 682u);
        for (const uint32_t finder : {REAR, FINDER}) {
            m[CANON_DISPLAY_MEMORIES + 4u * finder] = MANAGERS[finder];
            word(finder, 0u) = 1u;
            word(finder, 1u) = finder;
            place(finder, 0x02000000u + 0x1000000u * finder, 3u);
            size(finder, finder ? 1600u : 1024u, finder ? 1080u : 684u, finder ? 1600u : 1024u, finder ? 1068u : 684u);
            word(finder, 13u) = PICTURE_601;
            word(finder, 14u) = PICTURE_0_255;
            word(finder, 25u) = PICTURE_SRGB;
        }
    }
    static uint32_t &word(uint32_t finder, uint32_t n) { return canon_memory()[RECORDS[finder] + 4u * n]; }
    static void place(uint32_t finder, uint32_t low, uint32_t high)
    {
        word(finder, 2u) = canon_memory()[MANAGERS[finder] + 0x68u] = low;
        word(finder, 3u) = canon_memory()[MANAGERS[finder] + 0x6Cu] = high;
    }
    static void size(uint32_t finder, uint32_t memory_width, uint32_t memory_height, uint32_t width, uint32_t height)
    {
        word(finder, 5u) = memory_width;
        word(finder, 6u) = memory_height;
        word(finder, 11u) = width;
        word(finder, 12u) = height;
    }
    static void drawn(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
    {
        const uint32_t all[] = {x, y, width, height};
        for (uint32_t i = 0u; i < 4u; ++i)
            canon_memory()[CANON_PLAYBACK_DRAWN + 4u * i] = all[i];
    }
    static uint32_t find(uint32_t finder = REAR)
    {
        picture = {};
        return playback_picture(finder, &picture);
    }
    static inline struct counted_picture picture;
};

/* ---- playback_view() ---- */

TEST_F(Playback, OneImageOnTheDisplayInUse)
{
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE);
    canon_memory()[CANON_DISPLAY_DEVICE] = FINDER;
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE | SCOPES_ON_FINDER);
}

/* Index, enlarged, a dialog, the page with Canon's histogram, a menu, an error, a display on a cable: each for long, and then not any more */
TEST_F(Playback, IsAwayForAsLongAsSomethingElseIsThere)
{
    const struct { uint32_t address, wrong; } all[] = {
        {CANON_GUI_MODE, 0u}, {CANON_GUI_MODE, CANON_GUI_MODE_IS_PLAYBACK + 1u}, {CANON_ERROR_NUMBER, 70u}, {CANON_PLAYBACK_VIEW, 0u}, {CANON_PLAYBACK_VIEW, 2u},
        {CANON_PLAYBACK_IMAGES, 4u}, {CANON_PLAYBACK_IMAGES, 0u}, {CANON_PLAYBACK_WAITS, 1u}, {CANON_PLAYBACK_ENLARGED, 1u}, {CANON_PLAYBACK_INFO_PAGE, 2u},
        {CANON_PLAYBACK_DIALOG, 0x91u}, {CANON_DISPLAY_OUTPUT, 2u}, {CANON_DISPLAY_MEMORY_USE, 4u}, {CANON_DISPLAY_DEVICE, 2u}, {CANON_DISPLAY_DEVICE, 0xFFFFFFFFu},
    };
    for (const auto &one : all) {
        const uint32_t right = canon_memory()[one.address];
        canon_memory()[one.address] = one.wrong;
        for (int n = 0; n < 50; ++n)
            ASSERT_EQ(playback_view(), 0u) << std::hex << one.address << " " << one.wrong;
        canon_memory()[one.address] = right;
        ASSERT_EQ(playback_view(), SCOPES_VISIBLE) << std::hex << one.address;
    }
    canon_memory()[CANON_DISPLAY_OUTPUT] = 1u;
    canon_memory()[CANON_DISPLAY_MEMORY_USE] = 0xFFFFFFFBu;
    canon_memory()[CANON_PLAYBACK_INFO_PAGE] = 3u;
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE);
}

TEST_F(Playback, EachDisplayHasItsSetting)
{
    for (const uint32_t display : {REAR, FINDER}) {
        canon_memory()[CANON_DISPLAY_DEVICE] = display;
        wanted[display] = false;
        EXPECT_EQ(playback_view(), 0u);
        wanted[display] = true;
        wanted[!display] = false;
        EXPECT_NE(playback_view(), 0u);
        wanted[!display] = true;
    }
}

TEST_F(Playback, AClipCountsWhileItStands)
{
    canon_memory()[CANON_PLAYBACK_PLAYER] = PLAYER;
    canon_memory()[CANON_PLAYBACK_CLIP_OPEN] = 1u;
    canon_memory()[CANON_PLAYBACK_DIALOG] = 5u; /* what it holds here is not known */
    for (const uint32_t state : {0u, 1u, 2u, 3u, 1u, 7u, 0xFFFFFFFFu, 1u}) {
        canon_memory()[STATE] = state;
        for (int n = 0; n < 50; ++n)
            ASSERT_EQ(playback_view(), state == 1u ? SCOPES_VISIBLE : 0u) << state;
    }
    canon_memory()[CANON_PLAYBACK_PLAYER] = 0u; /* without its player nobody knows whether it runs */
    EXPECT_EQ(playback_view(), 0u);
    canon_memory()[CANON_PLAYBACK_PLAYER] = PLAYER;
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE);
}

/* Over a photo there may be no player, and a pointer that is none is not followed */
TEST_F(Playback, APhotoNeedsNoPlayer)
{
    for (const uint32_t player : {0u, PLAYER + 1u, 0xFFFFFFFCu}) {
        canon_memory()[CANON_PLAYBACK_PLAYER] = player;
        EXPECT_EQ(playback_view(), SCOPES_VISIBLE) << player;
    }
    canon_memory()[CANON_PLAYBACK_PLAYER] = PLAYER;
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE);
    canon_memory()[STATE] = 2u; /* it runs, whatever the word of the open clip says */
    EXPECT_EQ(playback_view(), 0u);
    canon_memory()[STATE] = 0u;
    EXPECT_EQ(playback_view(), SCOPES_VISIBLE);
    canon_memory()[CANON_PLAYBACK_DIALOG] = 5u;
    EXPECT_EQ(playback_view(), 0u);
}

/* ---- playback_picture() ---- */

TEST_F(Playback, SaysWhereTheImageLiesAndHowItIsCoded)
{
    ASSERT_EQ(find(), 1u);
    EXPECT_EQ(picture.low, 0x02000000u);
    EXPECT_EQ(picture.high, 3u);
    EXPECT_EQ(picture.pitch, 2560u);
    EXPECT_EQ(picture.x, 0u);
    EXPECT_EQ(picture.y, 0u);
    EXPECT_EQ(picture.width, 1024u);
    EXPECT_EQ(picture.height, 682u);
    EXPECT_EQ(picture.matrix, uint32_t{PICTURE_601});
    EXPECT_EQ(picture.range, uint32_t{PICTURE_0_255});
    EXPECT_EQ(picture.curve, uint32_t{PICTURE_SRGB});
    EXPECT_EQ(picture.image, IMAGE);
    ASSERT_EQ(find(FINDER), 1u); /* not the size of the block */
    EXPECT_EQ(picture.low, 0x03000000u);
    EXPECT_EQ(picture.pitch, 4000u);
    EXPECT_EQ(picture.width, 1600u);
    EXPECT_EQ(picture.height, 1068u);
}

/* A photo that was taken upright, and other ratios: the black sides do not count */
TEST_F(Playback, WithoutTheBlackSides)
{
    drawn(285u, 0u, 454u, 682u);
    ASSERT_EQ(find(), 1u);
    EXPECT_EQ(picture.x, 288u);
    EXPECT_EQ(picture.width, 448u); /* 288 to 736, inside 285 to 739 */
    drawn(0u, 54u, 1024u, 576u);
    ASSERT_EQ(find(), 1u);
    EXPECT_EQ(picture.y, 54u);
    EXPECT_EQ(picture.height, 576u);
    size(REAR, 1024u, 576u, 1024u, 576u); /* a clip that has run fills its memory, and the rectangle is an old one */
    drawn(285u, 0u, 454u, 682u);
    ASSERT_EQ(find(), 1u);
    EXPECT_EQ(picture.x, 0u);
    EXPECT_EQ(picture.width, 1024u);
    size(REAR, 1024u, 684u, 1024u, 683u); /* one of the two sizes is not enough */
    ASSERT_EQ(find(), 1u);
    EXPECT_EQ(picture.x, 0u);
}

/* Rectangles that do not lie in the block, or leave too little to count */
TEST_F(Playback, ARectangleThatCannotBe)
{
    const uint32_t all[][4] = {{0u, 0u, 1025u, 682u}, {1u, 0u, 1024u, 682u}, {0xFFFFFFFFu, 0u, 1024u, 682u}, {0u, 0u, 1024u, 685u}, {0u, 3u, 1024u, 682u},
                               {0u, 0xFFFFFFF0u, 1024u, 682u}, {0u, 0u, 255u, 682u}, {0u, 0u, 1024u, 127u}, {0u, 0u, 0u, 0u}, {1021u, 0u, 2u, 682u}};
    for (const auto &r : all) {
        drawn(r[0], r[1], r[2], r[3]);
        for (int n = 0; n < 50; ++n)
            ASSERT_EQ(find(), 0u) << r[0] << " " << r[1] << " " << r[2] << " " << r[3];
        drawn(0u, 0u, 256u, 128u);
        ASSERT_EQ(find(), 1u);
    }
}

/* The first and the last column of the rectangle, cut to whole groups of 8 inside it. At least 256 columns and 128 lines have to be left */
TEST_F(Playback, TheEdgesOfTheRectangle)
{
    for (uint32_t x = 0u; x <= 9u; ++x)
        for (const uint32_t width : {255u, 256u, 257u, 263u, 264u, 265u, 271u}) {
            drawn(x, 0u, width, 128u);
            uint32_t from = x, to = x + width;
            while (from % 8u)
                ++from;
            while ((to - from) % 8u)
                --to;
            ASSERT_EQ(find(), to - from >= 256u ? 1u : 0u) << x << " " << width;
            if (to - from >= 256u) {
                EXPECT_EQ(picture.x, from);
                EXPECT_EQ(picture.width, to - from);
            }
        }
    const struct { uint32_t x, y, ok; } corners[] = {{768u, 556u, 1u}, {769u, 556u, 0u}, {768u, 557u, 0u}, {0xFFFFFFFFu, 0u, 0u}, {0u, 0xFFFFFFFFu, 0u}};
    for (const auto &one : corners) {
        drawn(one.x, one.y, 256u, 128u);
        EXPECT_EQ(find(), one.ok) << one.x << " " << one.y;
    }
    for (const uint32_t left : {1013u, 1021u}) /* so narrow that no group of 8 lies in it, up to the last column */
        for (uint32_t width = 1u; width <= 1024u - left; ++width) {
            drawn(left, 0u, width, 682u);
            EXPECT_EQ(find(), 0u) << left << " " << width;
        }
}

/* The largest image that the memory of the viewfinder can have, and its highest place */
TEST_F(Playback, TheLargestImage)
{
    const uint32_t beyond = 0u - 4000u * 4096u;
    const struct { uint32_t width, height, low, ok; } all[] = {
        {1600u, 4096u, 0x02000000u, 1u}, {1600u, 4097u, 0x02000000u, 0u}, {1601u, 4096u, 0x02000000u, 0u}, {1600u, 4096u, beyond - 32u, 1u}, {1600u, 4096u, beyond + 32u, 0u},
    };
    for (const auto &one : all) {
        size(FINDER, one.width, 5000u, 1600u, one.height);
        place(FINDER, one.low, 3u);
        EXPECT_EQ(find(FINDER), one.ok) << one.width << " " << one.height << " " << std::hex << one.low;
    }
}

TEST_F(Playback, EachWordWrongForLongAndThenRight)
{
    const struct { uint32_t address, wrong; } all[] = {
        {CANON_PLAYBACK_IMAGE, 0u}, {CANON_DVCTRL, 0u}, {CANON_DVCTRL, OBJECT + 2u}, {CANON_DISPLAY_MEMORIES, 0u}, {CANON_DISPLAY_MEMORIES, 0xF0000000u},
        {NOTHING, 1u}, {RECORDS[0], 0u}, {RECORDS[0], 2u}, {RECORDS[0] + 4u, 1u}, {RECORDS[0] + 16u, 1u}, {RECORDS[0] + 52u, 4u}, {RECORDS[0] + 52u, 0xFFFFFFFFu},
        {MANAGERS[0] + 0x68u, 0x02000020u}, {MANAGERS[0] + 0x6Cu, 2u}, {RECORDS[0] + 8u, 0x02000020u}, {RECORDS[0] + 12u, 2u},
        {RECORDS[0] + 20u, 1000u}, {RECORDS[0] + 20u, 1664u}, {RECORDS[0] + 20u, 0xFFFFFFFFu}, {RECORDS[0] + 20u, 960u}, {RECORDS[0] + 20u, 0u},
        {RECORDS[0] + 24u, 683u}, {RECORDS[0] + 44u, 1032u}, {RECORDS[0] + 44u, 248u}, {RECORDS[0] + 48u, 685u}, {RECORDS[0] + 48u, 127u},
        {RECORDS[0] + 48u, 0xFFFFFFFFu},
    };
    for (const auto &one : all) {
        const uint32_t right = canon_memory()[one.address];
        canon_memory()[one.address] = one.wrong;
        for (int n = 0; n < 50; ++n)
            ASSERT_EQ(find(), 0u) << std::hex << one.address << " " << one.wrong;
        canon_memory()[one.address] = right;
        ASSERT_EQ(find(), 1u) << std::hex << one.address;
    }
}

/* What the copy unit must not get: a part of memory that is not there or can sleep, no multiple of 32 bytes, a picture that runs over the end */
TEST_F(Playback, PlacesThatTheCopyUnitCannotRead)
{
    const uint32_t last = 0u - 2560u * 684u;
    const struct { uint32_t low, high, ok; } all[] = {
        {0x02000000u, 1u, 1u}, {0u, 3u, 1u},
        {0x02000000u, 0u, 0u}, {0x02000000u, 4u, 0u}, {0x02000000u, 5u, 0u}, {0x02000000u, 6u, 0u}, {0x02000010u, 3u, 0u}, {0x02000001u, 3u, 0u},
        {last - 32u, 3u, 1u}, {last + 32u, 3u, 0u}, {0xFFFFFFE0u, 3u, 0u},
    };
    for (const auto &one : all) {
        place(REAR, one.low, one.high);
        EXPECT_EQ(find(), one.ok) << std::hex << one.low << " " << one.high;
    }
    place(REAR, 0x02000000u, 3u);
    size(REAR, 1024u, 5000u, 1024u, 4097u);
    EXPECT_EQ(find(), 0u);
}

/* Canon goes on to the next image between two looks: the record is new, and the display has the old one */
TEST_F(Playback, ARecordInTheMiddleOfAChangeDoesNotCount)
{
    canon_memory().before_read = [](uint32_t address) {
        if (address == RECORDS[REAR] + 12u)
            word(REAR, 2u) = 0x04000000u; /* the low word was read before, so it is the old one; */
        if (address == MANAGERS[REAR] + 0x68u)
            canon_memory()[address] = 0x04000000u; /* the display goes on too */
    };
    EXPECT_EQ(find(), 0u);
    canon_memory().before_read = nullptr;
    EXPECT_EQ(find(), 1u);
}

} // namespace
