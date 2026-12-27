// SPDX-License-Identifier: GPL-2.0-or-later
//
// One piece out of the borrowed memory: does it notice each word that has not arrived, and does it leave alone what is only unusual?
// Real: single_pass_fetch.c.
// Mocks: the door to the camera with an engine that refuses or brings nothing (support/single_pass_invented_unit.h).
// Limits: two bad tries and a good one, three bad ones, each single word of a piece, content that looks like the marks.
#include "support/single_pass_invented_unit.h"
extern "C" {
#include "single_pass_fetch.h"
}

namespace {
using namespace invented;
constexpr U Bytes = 1280, Words = Bytes / 4, Tick = 10000;

struct Piece {
    Camera camera;
    alignas(32) std::array<U, Words> buffer{};

    Piece()
    {
        camera.area_ours = true;
        fill([](U word) { return word; });
    }
    void fill(const std::function<U(U)> &content)
    {
        for (U word = 0; word < Words; word++) {
            const U value = content(word);
            std::memcpy(&camera.area[size_t(word) * 4], &value, 4);
        }
    }
    pass_fetched last{};                  // what came of the newest one

    bool fetch(U first = 0, U new_bytes = PASS_FETCH_ROW_BYTES)
    {
        camera.reads = 0;
        last = single_pass_fetch_piece(buffer.data(), window(3, AreaLow), Bytes, first, new_bytes);
        return last.step == PASS_FETCH_GOOD;
    }
    bool is_there() const { return !std::memcmp(buffer.data(), camera.area.data(), Bytes); }
};

TEST(PassFetch, RefusedOrMissedUpToTwice)
{
    for (Read bad : {Read::Refused, Read::Missed, Read::LastBytesMissed})
        for (U times = 0; times <= 4; times++) {
            Piece p;
            p.camera.read_how = [&](U read) { return read <= times ? bad : Read::Good; };
            const U begin = p.camera.now;
            EXPECT_EQ(p.fetch(), times < 3) << times;
            EXPECT_EQ(p.camera.reads, std::min(times + 1, 3u));
            EXPECT_EQ((p.camera.now - begin) / Tick, std::min(times, 2u)) << "a tick apart, and none after the last";
            EXPECT_TRUE(times >= 3 || p.is_there());
            EXPECT_TRUE(p.camera.faults.empty());
            const pass_fetch_step no = bad == Read::Refused ? PASS_FETCH_COPY : PASS_FETCH_MISSED;
            const int said = bad == Read::Refused ? -5 : bad == Read::Missed ? 0 : int(Bytes) - 32;
            EXPECT_EQ(p.last.step, times < 3 ? PASS_FETCH_GOOD : no);
            EXPECT_EQ(p.last.answer, times < 3 ? 0 : said) << "refused: what the engine said. Missed: the first word that did not come";
        }
}

TEST(PassFetch, TheLastTryCounts)
{
    Piece p;
    p.camera.read_how = [](U read) { return read < 3 ? Read::Refused : Read::LastBytesMissed; };
    EXPECT_FALSE(p.fetch());
    EXPECT_TRUE(p.last.step == PASS_FETCH_MISSED && p.last.answer == int(Bytes) - 32);
    p.camera.read_how = [](U read) { return read < 3 ? Read::Missed : Read::Refused; };
    EXPECT_FALSE(p.fetch());
    EXPECT_TRUE(p.last.step == PASS_FETCH_COPY && p.last.answer == -5);
}

// An engine that brings all but one word: whichever it is
TEST(PassFetch, EachWordThatMustBeNew)
{
    for (U new_bytes : {480u, 640u})
        for (U first : {0u, 32u, 81280u, 4096u}) {
            Piece p;
            for (U word = 0; word < Words; word++) {
                p.fill([&](U n) { return n == word ? 0xFFFFFFFF : n; });
                const bool must = (first + word * 4) % PASS_FETCH_ROW_BYTES < new_bytes;
                EXPECT_TRUE(p.fetch(first, new_bytes));
                EXPECT_TRUE(p.is_there());
                EXPECT_EQ(p.camera.reads, must ? 2u : 1u) << "a word that only looks missed is decided by the next copy: " << first << " " << word;
            }
        }
}

// In a picture every word is possible, also the ones that stand in the buffer before a copy: two of them beside each other are still read
TEST(PassFetch, APictureOfMarks)
{
    std::set<U> marks;                    // seen in the buffer after a copy that brings nothing
    for (U read = 1; read <= 3; read++) {
        Piece p;
        p.camera.read_how = [&](U now) { return now < read ? Read::Refused : Read::Missed; };
        EXPECT_FALSE(p.fetch());
        marks.insert(p.buffer[0]);
        p.camera.read_how = [&](U) { marks.insert(p.buffer[Words - 1]); return Read::Missed; };
        EXPECT_FALSE(p.fetch());
    }
    ASSERT_EQ(marks.size(), 3u) << "another word for each try";
    for (U left_out : marks) {
        std::vector<U> two;
        std::copy_if(marks.begin(), marks.end(), std::back_inserter(two), [&](U m) { return m != left_out; });
        Piece p;
        p.fill([&](U word) { return two[word % 2]; });
        EXPECT_TRUE(p.fetch());
        EXPECT_TRUE(p.is_there());
    }
}
} // namespace
