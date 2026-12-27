// SPDX-License-Identifier: GPL-2.0-or-later
//
// The borrowed memory of a count: whose answer it is, what has to fit, a picture that moves on during its copy, and a border that is painted over.
// Real: single_pass_area.c, with single_pass_fetch.c, single_pass_plan.c and the other files of a count.
// Mocks: the door to the camera, with an invented unit and memory behind it (support/single_pass_invented_unit.h).
// Limits: the last place that fits into the window, an old answer with the handle of today, one word that is left, for ever or once, a picture that moves on
// in each copy.
#include "support/single_pass_invented_unit.h"
extern "C" {
#include "single_pass_area.h"
}

namespace {
using namespace invented;

struct Memory {
    Camera camera;
    pass_area area{};
    pass_order order{360, 1, 0, PASS_BRIGHTNESS, 0, PASS_LEVELS_ALL};
    pass_words words{};
    alignas(32) std::array<U, 256> buffer{};

    bool take()
    {
        EXPECT_TRUE(single_pass_area_ask(&area));
        camera.time_pass(camera.grant_after);
        return single_pass_area_grant_receive(&area) != 0;
    }
    pass_picture_copy picture{};

    pass_refused fill()
    {
        picture = {};
        return single_pass_area_fill(&area, &order, buffer.data(), &words, &picture);
    }
};

TEST(PassArea, WhoseAnswerIsIt)
{
    Memory m;
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area));
    ASSERT_TRUE(m.take());
    const pass_grant ours = m.area.grant;
    m.camera.grants.push_back(ours);
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area)) << "the same answer once more";
    EXPECT_TRUE(m.camera.area_ours);
    pass_grant other = ours;
    other.handle++;
    m.camera.grants.push_back(other);
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area)) << "a second memory goes back at once";
    EXPECT_FALSE(m.camera.area_ours);
    EXPECT_EQ(m.area.grant.handle, ours.handle);
    m.camera.area_ours = true;
    single_pass_area_return(&m.area);
    EXPECT_EQ(m.area.grant.bytes, 0u);
    m.camera.grants.push_back(ours);
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area)) << "again, after it went back";
    EXPECT_TRUE(single_pass_area_ask(&m.area));
    m.camera.area_ours = true;
    m.camera.grants.push_back(other);     // for the question before this one
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area));
    EXPECT_FALSE(m.camera.area_ours);
    m.camera.time_pass(GrantAfter);
    EXPECT_TRUE(single_pass_area_grant_receive(&m.area));
    EXPECT_TRUE(m.camera.faults.empty());
}

// The last place that fits below the end of the window is taken: only the refused copy ends it there
TEST(PassArea, TheLastPlaceOfTheWindowIsGood)
{
    Memory m;
    ASSERT_TRUE(m.take());
    m.camera.copy_refused = true;
    m.area.grant.address = window(3, (0u - (3 * PASS_BORDER_BYTES + 640 * 720 + PASS_MAP_BYTES)) & ~0xFFFu);
    EXPECT_EQ(m.fill(), PASS_REFUSED_PAINT);
}

// Canon gives the same handle again for a new question, and then the old answer comes once more: what is ours now is not given back
TEST(PassArea, AnOldAnswerWithTheHandleOfToday)
{
    Memory m;
    ASSERT_TRUE(m.take());
    const pass_grant old = m.area.grant;
    single_pass_area_return(&m.area);
    ASSERT_TRUE(m.take());
    ASSERT_NE(m.area.grant.question, old.question);
    m.camera.grants.push_back(old);
    EXPECT_FALSE(single_pass_area_grant_receive(&m.area));
    EXPECT_TRUE(m.camera.area_ours && m.area.grant.bytes);
}

TEST(PassArea, WhatHasToFit)
{
    const U needed = 3 * PASS_BORDER_BYTES + 640 * 720 + PASS_MAP_BYTES;
    Memory m;
    ASSERT_TRUE(m.take());
    const pass_grant good = m.area.grant;
    EXPECT_EQ(m.fill(), PASS_REFUSED_NOT);
    EXPECT_EQ(m.words.reader.address, AreaLow + PASS_BORDER_BYTES);
    EXPECT_EQ(m.words.writer.start, AreaLow + 2 * PASS_BORDER_BYTES + 640 * 720);
    m.area.grant.bytes = needed;
    EXPECT_EQ(m.fill(), PASS_REFUSED_NOT);
    const U calls = m.camera.calls;
    m.area.grant.bytes = needed - 1;
    EXPECT_EQ(m.fill(), PASS_REFUSED_AREA);
    m.area.grant = good;
    m.area.grant.address = window(2, AreaLow);
    EXPECT_EQ(m.fill(), PASS_REFUSED_AREA);
    m.area.grant.address = window(3, AreaLow + 16);
    EXPECT_EQ(m.fill(), PASS_REFUSED_AREA);
    m.area.grant.address = window(3, ((0u - needed) | 0xFFFu) + 1u); // its end lies in the next window
    EXPECT_EQ(m.fill(), PASS_REFUSED_AREA);
    m.area.grant = good;
    m.order.kind = PASS_KINDS;
    EXPECT_EQ(m.fill(), PASS_REFUSED_AREA);
    EXPECT_EQ(m.camera.calls, calls) << "no copy into a memory that does not fit";
    EXPECT_TRUE(m.camera.faults.empty());
}

// One thing goes wrong at one use of the door: three borders, the place of the map in eight copies, find, copy, find, second copy
struct Mishap {
    const char *name;
    U at;                                 // which use
    std::function<void(Camera &)> happens;
    pass_refused why;
    U lines_after;                        // of the picture, as it was found after its copy. 0: nobody looked
    U frames_on;                          // so many further was its frame then
    U tries = 1;                          // how often a picture was looked for
};
const Mishap mishaps[] = {
    {"nothing", 1, [](Camera &) {}, PASS_REFUSED_NOT, 360, 0},
    {"first border refused", 1, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_PAINT, 0, 0},
    {"last border refused", 3, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_PAINT, 0, 0},
    {"first row of the map refused", 4, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_PAINT, 0, 0},
    {"last half of the map refused", 11, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_PAINT, 0, 0},
    {"not whole", 12, [](Camera &c) { c.picture_whole = false; }, PASS_REFUSED_NO_PICTURE, 0, 0},
    {"copy refused", 13, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_COPY, 0, 0},
    {"not whole after the copy", 14, [](Camera &c) { c.picture_whole = false; }, PASS_REFUSED_NO_PICTURE, 0, 0, 2},
    {"next copy refused", 14, [](Camera &c) { c.picture_frame++; c.copy_refused = true; }, PASS_REFUSED_COPY, 0, 0, 2},
    {"second copy refused", 15, [](Camera &c) { c.copy_refused = true; }, PASS_REFUSED_COPY, 360, 0}
};

TEST(PassArea, EachMishapHasItsOwnReason)
{
    for (const Mishap &mishap : mishaps) {
        Memory m;
        m.order.copies = 2;
        ASSERT_TRUE(m.take());
        m.camera.at_call[m.camera.calls + mishap.at] = [&] { mishap.happens(m.camera); };
        EXPECT_EQ(m.fill(), mishap.why) << mishap.name;
        EXPECT_TRUE(m.camera.faults.empty()) << mishap.name;
        const bool looked = mishap.at > 11 || mishap.why == PASS_REFUSED_NOT, refused = m.camera.copy_refused;
        EXPECT_EQ(m.picture.address_low, looked ? PictureLow : 0) << mishap.name;
        EXPECT_EQ(m.picture.address_high, looked ? 1u : 0u) << mishap.name;
        EXPECT_EQ(m.picture.lines_before, looked ? 360u : 0u) << mishap.name;
        EXPECT_EQ(m.picture.frame_before, looked ? m.camera.picture_frame - mishap.frames_on : 0) << mishap.name;
        EXPECT_EQ(m.picture.tries, looked ? mishap.tries : 0) << mishap.name;
        EXPECT_EQ(m.picture.lines_after, mishap.lines_after) << mishap.name;
        EXPECT_EQ(m.picture.frame_after, mishap.lines_after ? FirstFrame + mishap.frames_on : 0) << mishap.name;
        EXPECT_EQ(m.picture.copy.step, refused ? PASS_FETCH_COPY : PASS_FETCH_GOOD) << mishap.name;
        EXPECT_EQ(m.picture.copy.answer, refused ? -1 : 0) << mishap.name;
    }
}

// Its place is full of ones, which no map can hold, and nothing beside it
TEST(PassArea, ThePlaceOfTheMapIsClearedBeforeACount)
{
    for (U copies : {1u, 2u, 4u}) {
        Memory m;
        m.order.copies = uint16_t(copies);
        ASSERT_TRUE(m.take());
        std::fill(m.camera.area.begin(), m.camera.area.end(), uint8_t(0x5B));             // an old map
        ASSERT_EQ(m.fill(), PASS_REFUSED_NOT);
        const auto map = m.camera.area.begin() + long(m.words.writer.start - AreaLow);
        EXPECT_EQ(std::count(map, map + PASS_MAP_BYTES, uint8_t(0xFF)), long(PASS_MAP_BYTES));
        pass_spoiled spoiled{};
        EXPECT_TRUE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled)) << "the borders stand";
        EXPECT_EQ(map[PASS_MAP_BYTES + PASS_BORDER_BYTES], 0x5B) << "behind the last one";
    }
}

// A map that the writer has put down, for the question whether it is whole
struct Written : Memory {
    alignas(32) std::array<U, 160> row{};
    U map = 0;                            // where it stands in the area

    explicit Written(pass_kind kind = PASS_BRIGHTNESS)
    {
        order.kind = uint8_t(kind);
        EXPECT_TRUE(take());
        EXPECT_EQ(fill(), PASS_REFUSED_NOT);
        map = 2 * PASS_BORDER_BYTES + area.picture_bytes;
        std::fill_n(camera.area.begin() + long(map), PASS_MAP_BYTES, uint8_t(0xFE));
    }
    void word_put(U place, U value) { std::memcpy(&camera.area[size_t(map) + place], &value, 4); }
    bool is_whole()
    {
        camera.reads = 0;
        return single_pass_area_is_map_written(&area, row.data()) != 0;
    }
};

// Whichever word is left. Of the types with three colours the unit never writes the last 160 bytes of a line: there the ones stay
TEST(PassArea, AWordThatTheWriterHasNotPutDown)
{
    const struct { pass_kind kind; U bytes; } kinds[] = {{PASS_BRIGHTNESS, 640}, {PASS_VECTORSCOPE, 640}, {PASS_RGB, 480}, {PASS_YPBPR, 480}};
    for (const auto &k : kinds) {
        Written w(k.kind);
        EXPECT_TRUE(w.is_whole());
        EXPECT_EQ(w.camera.reads, 128u);
        for (U row : {0u, 1u, 64u, 127u})
            for (U place = 0; place < 640; place += 4) {
                w.word_put(row * 640 + place, 0xFFFFFFFF);
                EXPECT_EQ(w.is_whole(), place >= k.bytes) << U(k.kind) << " " << row << " " << place;
                w.word_put(row * 640 + place, 0xFEFEFEFE);
            }
        for (U almost : {0xFFFFFFFEu, 0x7FFFFFFFu, 0xFFFF7FFFu, 0u}) {
            w.word_put(4, almost);
            EXPECT_TRUE(w.is_whole()) << "a word of a map";
        }
        EXPECT_TRUE(w.camera.faults.empty());
    }
}

// Left at the first try and put down before the second: whole. Never put down: not, and that is found without an endless wait
TEST(PassArea, AWordThatComesALittleLater)
{
    for (bool comes : {true, false}) {
        Written w;
        w.word_put(81916, 0xFFFFFFFF);
        w.camera.read_how = [&](U read) {
            if (comes && read == 129)
                w.word_put(81916, 0x12345678);
            return Read::Good;
        };
        const U before = w.camera.now;
        EXPECT_EQ(w.is_whole(), comes);
        EXPECT_EQ(w.camera.reads, 129u);
        EXPECT_LT(w.camera.now - before, 30000u);
    }
}

// A piece that does not come proves nothing, and no copy is made while the camera switches off
TEST(PassArea, AMapThatCannotBeRead)
{
    for (Read bad : {Read::Refused, Read::Missed, Read::LastBytesMissed})
        for (U times : {1u, 2u, 3u}) {
            Written w;
            w.camera.read_how = [&](U read) { return read >= 5 && read < 5 + times ? bad : Read::Good; };
            EXPECT_EQ(w.is_whole(), times < 3) << times;
            EXPECT_EQ(w.camera.reads, times < 3 ? 128 + times : 7u);
        }
    Written w;
    w.camera.read_how = [&](U read) {
        w.camera.calm.power_off = read == 5;
        return Read::Good;
    };
    EXPECT_FALSE(w.is_whole());
    EXPECT_EQ(w.camera.reads, 5u);
}

// Canon goes on during so many copies in a row, to another frame in the same place, to another place, or to both. Each picture has its own content
TEST(PassArea, ThePictureThatHasJustBegunIsTakenAtOnce)
{
    const struct { U frames, bytes; } steps[] = {{1, 0}, {2, 0}, {0, 0x96000}, {1, 0x96000}};
    for (const auto &step : steps)
        for (U changes : {0u, 1u, 2u, 1000u}) {
            Memory m;
            m.order.copies = 2;
            ASSERT_TRUE(m.take());
            U left = changes, shown = 0;
            const auto show = [&] { std::fill(m.camera.picture.begin(), m.camera.picture.end(), uint8_t(++shown)); };
            show();
            m.camera.at_copy = [&] {
                if (!left)
                    return;
                left--;
                m.camera.picture_frame += step.frames, m.camera.picture_moved += step.bytes;
                show();
            };
            const U before = m.camera.now;
            EXPECT_EQ(m.fill(), changes < 2 ? PASS_REFUSED_NOT : PASS_REFUSED_MOVED) << changes;
            EXPECT_EQ(m.picture.tries, changes ? 2u : 1u);
            EXPECT_LT(m.camera.now - before, 1000u) << "two copies at most, and no wait";
            const U looked_at = std::min(changes, 1u), after = std::min(changes, 2u);
            EXPECT_EQ(m.picture.frame_before, FirstFrame + looked_at * step.frames);
            EXPECT_EQ(m.picture.frame_after, FirstFrame + after * step.frames);
            EXPECT_EQ(m.picture.address_low, PictureLow + looked_at * step.bytes);
            if (changes < 2) {
                const auto first = m.camera.area.begin() + PASS_BORDER_BYTES;
                EXPECT_EQ(std::count(first, first + long(m.area.picture_bytes), uint8_t(shown)), long(m.area.picture_bytes)) << "both copies show the new one";
            }
            EXPECT_TRUE(m.camera.faults.empty());
        }
}

// The new picture has other lines: Canon has changed its mode. That is said, not that it moved
TEST(PassArea, TheNextPictureHasOtherLines)
{
    Memory m;
    ASSERT_TRUE(m.take());
    m.camera.at_copy = [&] { m.camera.picture_frame++; m.camera.picture.resize(338 * PASS_PICTURE_LINE_BYTES); };
    EXPECT_EQ(m.fill(), PASS_REFUSED_LINES);
    EXPECT_TRUE(m.picture.tries == 2 && m.picture.lines_before == 338 && !m.picture.lines_after && !m.picture.frame_after);
}

TEST(PassArea, ThePictureHasOtherLinesThanTheOrder)
{
    for (U lines : {338u, 361u}) {
        Memory m;
        ASSERT_TRUE(m.take());
        m.camera.picture.resize(size_t(lines) * PASS_PICTURE_LINE_BYTES);
        EXPECT_EQ(m.fill(), PASS_REFUSED_LINES);
        EXPECT_TRUE(m.picture.lines_before == lines && !m.picture.lines_after);
        m.order.lines = uint16_t(lines);
        EXPECT_EQ(m.fill(), lines == 338 ? PASS_REFUSED_NOT : PASS_REFUSED_AREA) << "no order has 361 lines";
    }
}

// Canon's live picture stands at multiples of 16, also at odd ones, as the four of the first row. At an odd multiple of 8 it was never seen
TEST(PassArea, WhereThePictureMayStand)
{
    const struct { U low, high; pass_refused why; } places[] = {
        {0x132A6B70, 1, PASS_REFUSED_NOT}, {0x1333CB70, 1, PASS_REFUSED_NOT}, {0x133D2B70, 1, PASS_REFUSED_NOT}, {0x13468B70, 1, PASS_REFUSED_NOT},
        {0x132A6B60, 1, PASS_REFUSED_NOT}, {0x132A6B68, 1, PASS_REFUSED_ADDRESS}, {0x132A6B78, 1, PASS_REFUSED_ADDRESS}, {0x132A6B74, 1, PASS_REFUSED_ADDRESS},
        {0x132A6B71, 1, PASS_REFUSED_ADDRESS}, {0x132A6B70, 0, PASS_REFUSED_ADDRESS}, {0x132A6B70, 2, PASS_REFUSED_ADDRESS}, {0x132A6B70, 3, PASS_REFUSED_ADDRESS}
    };
    for (const auto &place : places) {
        Memory m;
        ASSERT_TRUE(m.take());
        for (size_t i = 0; i < m.camera.picture.size(); i++)
            m.camera.picture[i] = uint8_t(i * 13 + i / 1280);
        m.camera.picture_moved = place.low - PictureLow;
        m.camera.picture_window = place.high;
        EXPECT_EQ(m.fill(), place.why) << std::hex << place.high << " " << place.low;
        EXPECT_TRUE(m.picture.address_low == place.low && m.picture.address_high == place.high && m.picture.lines_before == 360) << std::hex << place.low;
        EXPECT_TRUE(m.camera.faults.empty()) << "refused before the copy, or a copy that the engine takes";
        const bool copied = std::equal(m.camera.picture.begin(), m.camera.picture.end(), m.camera.area.begin() + PASS_BORDER_BYTES);
        EXPECT_EQ(copied, place.why == PASS_REFUSED_NOT) << std::hex << place.low;
    }
}

TEST(PassArea, BordersAndMap)
{
    Memory m;
    ASSERT_TRUE(m.take());
    ASSERT_EQ(m.fill(), PASS_REFUSED_NOT);
    pass_spoiled spoiled{PASS_SPOIL_UNREAD, PASS_PART_LINES, 7, 7, 7, PASS_FETCH_COPY, 7};
    EXPECT_TRUE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled));
    EXPECT_EQ(spoiled.place, 7u) << "written only with a no";
    const U map = 2 * PASS_BORDER_BYTES + 640 * 720;
    const U begins[] = {0u, map - PASS_BORDER_BYTES, map + PASS_MAP_BYTES};
    std::set<U> words;                    // no two words of the borders are the same: a border that lies on another one is seen
    for (U part = 0; part < 3; part++)
        for (U at = 0; at < PASS_BORDER_BYTES; at += 4) {
            const U border = begins[part];
            U word = 0;
            std::memcpy(&word, &m.camera.area[border + at], 4);
            words.insert(word);
            m.camera.area[border + at + 3] ^= 0x80;
            EXPECT_FALSE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled)) << border << " " << at;
            EXPECT_TRUE(spoiled.how == PASS_SPOIL_PAINTED && U(spoiled.part) == part && spoiled.place == at) << border << " " << at;
            EXPECT_TRUE(spoiled.wanted == word && spoiled.found == (word ^ 0x80000000)) << border << " " << at;
            EXPECT_TRUE(spoiled.step == PASS_FETCH_GOOD && spoiled.answer == 0) << "it was read";
            m.camera.area[border + at + 3] ^= 0x80;
        }
    EXPECT_EQ(words.size(), 3 * PASS_BORDER_BYTES / 4);
    const auto nothing = [](void *count, const void *, uint32_t, uint32_t) { ++*static_cast<U *>(count); };
    U pieces = 0;
    std::fill(m.camera.area.begin() + map, m.camera.area.begin() + map + PASS_MAP_BYTES, uint8_t(3));
    const pass_taker taker{m.buffer.data(), sizeof m.buffer, nothing, &pieces};
    EXPECT_TRUE(single_pass_area_map_read(&m.area, &taker, &spoiled));
    EXPECT_EQ(pieces, PASS_MAP_BYTES / sizeof m.buffer);
    m.camera.copy_refused = true;
    EXPECT_FALSE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled));
    EXPECT_TRUE(spoiled.how == PASS_SPOIL_UNREAD && spoiled.part == PASS_PART_BORDER_FIRST);
    EXPECT_FALSE(single_pass_area_map_read(&m.area, &taker, &spoiled));
    EXPECT_TRUE(spoiled.how == PASS_SPOIL_UNREAD && spoiled.part == PASS_PART_MAP && spoiled.place == 0);
    EXPECT_TRUE(spoiled.step == PASS_FETCH_COPY && spoiled.answer == -1);
    EXPECT_EQ(pieces, PASS_MAP_BYTES / sizeof m.buffer) << "no piece that was not copied";
}

// A painted border is the worse news: it is told also when one before it could not be read
TEST(PassArea, ABorderThatIsNotReadAndOneThatIsPainted)
{
    Memory m;
    ASSERT_TRUE(m.take());
    ASSERT_EQ(m.fill(), PASS_REFUSED_NOT);
    pass_spoiled spoiled{};
    m.camera.read_how = [&](U read) { return read <= 3 ? Read::Refused : Read::Good; };
    EXPECT_FALSE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled));
    EXPECT_TRUE(spoiled.how == PASS_SPOIL_UNREAD && spoiled.part == PASS_PART_BORDER_FIRST);
    EXPECT_EQ(m.camera.reads, 5u) << "the other two are looked at all the same";
    const U last = 2 * PASS_BORDER_BYTES + 640 * 720 + PASS_MAP_BYTES;
    std::fill_n(m.camera.area.begin() + last + 8, 4, uint8_t(0xFF));      // the very word that stands in the buffer before a copy
    m.camera.reads = 0;
    EXPECT_FALSE(single_pass_area_borders_compare(&m.area, m.buffer.data(), &spoiled));
    EXPECT_TRUE(spoiled.how == PASS_SPOIL_PAINTED && spoiled.part == PASS_PART_BORDER_LAST && spoiled.place == 8 && spoiled.found == 0xFFFFFFFF);
    EXPECT_TRUE(m.camera.faults.empty());
}
} // namespace
