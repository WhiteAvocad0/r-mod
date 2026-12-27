/* SPDX-License-Identifier: GPL-2.0-or-later */
/* What Canon's copy unit is told (picture_lines_driver.c): only places that exist, whole groups of 32 bytes, and the buffer given back each time.
 * Real: picture_lines_driver.c.
 * Mocks: Canon's copy unit; memory in support/counted_outside.h.
 * Limits: each place in a group of 32 bytes that a word can have, the longest line, a line that ends 128 bytes below 4 GB, two reasons why the channel is
 * busy and their end, a refusal. */
#include "support/counted_outside.h"

extern "C" {
#include "counted_picture.h"
}

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

class Canon {
public:
    MOCK_METHOD(int32_t, copy, (uint32_t to_low, uint32_t to_high, uint32_t low, uint32_t high, uint32_t bytes, uint32_t channel, uint32_t mode));
    MOCK_METHOD(uint32_t, channel, (uint32_t use));
    MOCK_METHOD(int32_t, map, (uint32_t * bus, uint32_t address, uint32_t bytes, uint32_t direction, uint32_t flags));
    MOCK_METHOD(int32_t, unmap, (uint32_t address, uint32_t bytes, uint32_t direction, uint32_t flags));
    static inline Canon *now = nullptr;
};
constexpr uint32_t CHANNEL_1 = CANON_MEMORY_COPY_CHANNELS + 0x20u + 0x10u, BUS = 0x30000000u;

} // namespace

extern "C" const struct picture_lines_api picture_lines_api = {
    [](uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g) { return Canon::now->copy(a, b, c, d, e, f, g); },
    [](uint32_t use) { return Canon::now->channel(use); },
    [](uint32_t *a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return Canon::now->map(a, b, c, d, e); },
    [](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return Canon::now->unmap(a, b, c, d); },
};

namespace {

class PictureLines : public ::testing::Test {
protected:
    NiceMock<Canon> canon;
    struct counted_picture picture = {0x01000000u, 2u, 2560u, 0u, 10u, 1024u, 500u, 0u, 0u, 0u, 0u, 0u};
    uint32_t bus_high = 3u;
    const uint32_t buffer = uint32_t(uintptr_t(picture_lines_state.line));
    const uint8_t *const bytes = reinterpret_cast<const uint8_t *>(picture_lines_state.line);

    PictureLines()
    {
        Canon::now = &canon;
        canon_memory().clear();
        canon_memory()[CHANNEL_1] = 0x1234u;
        picture_lines_state = {};
        ON_CALL(canon, channel(5u)).WillByDefault(Return(1u));
        ON_CALL(canon, map(_, _, _, _, _)).WillByDefault([this](uint32_t *bus, uint32_t, uint32_t, uint32_t, uint32_t) {
            bus[0] = BUS;
            bus[1] = bus_high;
            return 0;
        });
    }
    ~PictureLines() override { Canon::now = nullptr; }
    void nothing_is_copied()
    {
        EXPECT_CALL(canon, copy(_, _, _, _, _, _, _)).Times(0);
        EXPECT_CALL(canon, map(_, _, _, _, _)).Times(0);
        EXPECT_EQ(picture_lines_copy(&picture, 0u), nullptr);
        ::testing::Mock::VerifyAndClearExpectations(&canon);
    }
};

TEST_F(PictureLines, BringsAWholeLine)
{
    InSequence order;
    EXPECT_CALL(canon, map(_, buffer, 2560u, 1u, 1u));
    EXPECT_CALL(canon, copy(BUS, 3u, 0x01000000u + 2560u * 17u, 2u, 2560u, 1u, 2u)).WillOnce([](auto, auto, auto, auto, uint32_t count, auto, auto) {
        for (uint32_t i = 0u; i < count; ++i)
            reinterpret_cast<uint8_t *>(picture_lines_state.line)[i] = uint8_t(i * 7u);
        return 0;
    });
    EXPECT_CALL(canon, unmap(buffer, 2560u, 1u, 1u));
    ASSERT_EQ(picture_lines_copy(&picture, 7u), bytes);
    for (uint32_t i = 0u; i < 2560u; ++i)
        ASSERT_EQ(bytes[i], uint8_t(i * 7u)); /* and nobody has touched it on its way back */
    EXPECT_EQ(buffer % 32u, 0u);
}

/* The part begins in the middle of a group of 32 bytes: the group comes whole */
TEST_F(PictureLines, BringsAPartOfALine)
{
    picture.x = 24u; /* byte 60 */
    picture.width = 992u;
    EXPECT_CALL(canon, copy(BUS, 3u, 0x01000000u + 2560u * 10u + 32u, 2u, 2528u, 1u, 2u));
    EXPECT_EQ(picture_lines_copy(&picture, 0u), bytes + 28);
}

/* 8 points are 20 bytes. For each place in a group of 32 bytes and for lengths around a whole group: all bytes of the part come, no group that is not
 * needed, and nothing behind the line */
TEST_F(PictureLines, EachPlaceInAGroupOf32Bytes)
{
    for (uint32_t x = 0u; x <= 64u; x += 8u)
        for (const uint32_t width : {248u, 256u, 264u, 1024u - x}) {
            picture.x = x;
            picture.width = width;
            const uint32_t first = x / 8u * 20u, end = (x + width) / 8u * 20u, from = first / 32u * 32u, to = (end + 31u) / 32u * 32u;
            ASSERT_LE(to, 2560u);
            EXPECT_CALL(canon, copy(BUS, 3u, 0x01000000u + 2560u * 10u + from, 2u, to - from, 1u, 2u));
            EXPECT_EQ(picture_lines_copy(&picture, 0u), bytes + first - from) << x << " " << width;
            ::testing::Mock::VerifyAndClearExpectations(&canon);
        }
}

/* The last line of the largest image, at the highest place that playback_picture.c lets through: its end is still below 4 GB */
TEST_F(PictureLines, TheHighestPlace)
{
    picture = {0u - 4000u * 4096u - 128u, 3u, 4000u, 0u, 0u, 1600u, 4096u, 0u, 0u, 0u, 0u, 0u};
    EXPECT_CALL(canon, copy(BUS, 3u, 0u - 4000u - 128u, 3u, 4000u, 1u, 2u));
    EXPECT_EQ(picture_lines_copy(&picture, 4095u), bytes);
}

TEST_F(PictureLines, EachPartOfTheMemory)
{
    for (const uint32_t high : {1u, 2u, 3u}) {
        picture.high = high;
        EXPECT_CALL(canon, copy(_, _, _, high, _, _, _));
        EXPECT_NE(picture_lines_copy(&picture, 0u), nullptr);
        ::testing::Mock::VerifyAndClearExpectations(&canon);
    }
    for (const uint32_t high : {0u, 4u, 0xFFFFFFFFu}) {
        picture.high = high;
        nothing_is_copied();
    }
    picture.high = 3u;
    for (uint32_t high = 0u; high <= 6u; ++high) { /* and of the buffer */
        bus_high = high;
        EXPECT_CALL(canon, unmap(_, _, _, _)).Times(1);
        EXPECT_EQ(picture_lines_copy(&picture, 0u) != nullptr, high >= 1u && high <= 5u) << high;
        ::testing::Mock::VerifyAndClearExpectations(&canon);
    }
}

TEST_F(PictureLines, TheLongestLineOfTheViewfinder)
{
    picture.width = 1600u;
    picture.pitch = 4000u;
    EXPECT_CALL(canon, copy(_, _, 0x01000000u + 4000u * 10u, 2u, 4000u, 1u, 2u));
    EXPECT_EQ(picture_lines_copy(&picture, 0u), bytes);
}

/* With one of these Canon's function would stop the camera, or write behind the buffer */
TEST_F(PictureLines, NeverAsksForWhatTheUnitDoesNotTake)
{
    const struct counted_picture good = picture;
    for (const auto &[word, wrong] : std::vector<std::pair<uint32_t counted_picture::*, uint32_t>>{
             {&counted_picture::high, 0u}, {&counted_picture::high, 4u}, {&counted_picture::high, 5u},
             {&counted_picture::high, 6u}, {&counted_picture::low, 0x01000010u}, {&counted_picture::pitch, 2568u},
             {&counted_picture::pitch, 2528u}, {&counted_picture::width, 1664u}, {&counted_picture::x, 8u}}) {
        picture = good;
        picture.*word = wrong;
        nothing_is_copied();
    }
    picture = good;
    EXPECT_NE(picture_lines_copy(&picture, 0u), nullptr);
}

TEST_F(PictureLines, WaitsForTheChannelAndGoesOnWhenItIsThere)
{
    EXPECT_EQ(picture_lines_ready(), 1u);
    ON_CALL(canon, channel(5u)).WillByDefault(Return(2u));
    EXPECT_EQ(picture_lines_ready(), 0u);
    nothing_is_copied();
    ON_CALL(canon, channel(5u)).WillByDefault(Return(1u));
    canon_memory()[CHANNEL_1] = 0u;
    EXPECT_EQ(picture_lines_ready(), 0u);
    nothing_is_copied();
    canon_memory()[CHANNEL_1] = 1u;
    EXPECT_NE(picture_lines_copy(&picture, 0u), nullptr);
}

TEST_F(PictureLines, ARefusalIsNotedAndTheBufferIsGivenBack)
{
    EXPECT_CALL(canon, map(_, _, _, _, _)).WillOnce(Return(-7)).WillRepeatedly(::testing::DoDefault());
    EXPECT_CALL(canon, unmap(_, _, _, _)).Times(0);
    EXPECT_EQ(picture_lines_copy(&picture, 0u), nullptr);
    EXPECT_EQ(picture_lines_state.fault, -7);
    ::testing::Mock::VerifyAndClearExpectations(&canon);

    ON_CALL(canon, copy(_, _, _, _, _, _, _)).WillByDefault(Return(9));
    EXPECT_CALL(canon, unmap(buffer, 2560u, 1u, 1u)).Times(1);
    EXPECT_EQ(picture_lines_copy(&picture, 0u), nullptr);
    EXPECT_EQ(picture_lines_state.fault, 9);
    ::testing::Mock::VerifyAndClearExpectations(&canon);

    for (const uint32_t high : {0u, 6u}) { /* a place for the buffer that the unit does not take */
        bus_high = high;
        EXPECT_CALL(canon, copy(_, _, _, _, _, _, _)).Times(0);
        EXPECT_CALL(canon, unmap(buffer, 2560u, 1u, 1u)).Times(1);
        EXPECT_EQ(picture_lines_copy(&picture, 0u), nullptr);
        EXPECT_EQ(picture_lines_state.fault, -1);
        ::testing::Mock::VerifyAndClearExpectations(&canon);
    }
    bus_high = 3u;
    ON_CALL(canon, copy(_, _, _, _, _, _, _)).WillByDefault(Return(0));
    EXPECT_CALL(canon, unmap(_, _, _, _)).WillOnce(Return(4)).WillOnce(Return(0));
    EXPECT_EQ(picture_lines_copy(&picture, 0u), nullptr);
    EXPECT_EQ(picture_lines_state.fault, 4);
    EXPECT_NE(picture_lines_copy(&picture, 0u), nullptr); /* and the next line is asked for as usual */
}

} // namespace
