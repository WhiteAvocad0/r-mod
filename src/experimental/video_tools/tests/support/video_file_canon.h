/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The SD card for a test: Canon's file functions behind video_file_api as a gmock object, with a small card behind it. A file can be missing, damaged, not to be
 * read or refused; the card can be out or full; and anything can happen while the C code is in one of the functions. One file of a test program includes this. */
#ifndef VIDEO_TOOLS_VIDEO_FILE_CANON_H
#define VIDEO_TOOLS_VIDEO_FILE_CANON_H
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

extern "C" {
#include "video_menu.h"
extern const uint32_t *const video_file_host; /* the buffer that Canon writes to the card */
}

using CardFile = std::vector<uint8_t>;
constexpr uint32_t CARD_WORDS = VIDEO_FILE_BYTES / 4u;
using CardWords = std::array<uint32_t, CARD_WORDS>;

/* A whole file of these words: the last one is the sum over the others */
inline CardFile card_file(CardWords words)
{
    uint32_t sum = VIDEO_FILE_MAGIC;
    for (uint32_t i = 0u; i < CARD_WORDS - 1u; ++i)
        sum = (sum << 5 | sum >> 27) ^ words[i];
    words[CARD_WORDS - 1u] = sum;
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(words.data());
    return CardFile(bytes, bytes + VIDEO_FILE_BYTES);
}
inline CardWords card_words(uint32_t choice)
{
    return {VIDEO_FILE_MAGIC, VIDEO_FILE_VERSION, choice};
}

class MemoryCard {
public:
    enum Step { MOUNT, OPEN, READ, CLOSE, REMOVE, CREATE, MAP, WRITE, UNMAP, FLUSH };
    MOCK_METHOD(uint32_t, idle, ());
    MOCK_METHOD(uint32_t, choosing, ());
    MOCK_METHOD(int32_t, mount, (std::string drive));
    MOCK_METHOD(int32_t, open, (std::string path, uint32_t mode));
    MOCK_METHOD(int32_t, read_file, (int32_t fd, void *buffer, uint32_t bytes));
    MOCK_METHOD(int32_t, close, (int32_t fd));
    MOCK_METHOD(int32_t, remove, (std::string path));
    MOCK_METHOD(int32_t, create, (std::string path));
    MOCK_METHOD(int32_t, map, (uint32_t *out, uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode));
    MOCK_METHOD(int32_t, write64, (int32_t fd, uint32_t unused, uint32_t lo, uint32_t hi, uint32_t bytes));
    MOCK_METHOD(int32_t, unmap, (uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode));
    MOCK_METHOD(int32_t, flush, (std::string drive));

    std::map<std::string, CardFile> files; /* by path */
    bool ready = true, full = false;       /* full: only a part of a file is written */
    bool at_rest = true;                   /* false: a clip runs, or a photo is in work */
    bool menu_open = true;                 /* the user still chooses */
    std::set<Step> refuse;                 /* these functions fail */
    std::map<std::string, uint32_t> unreadable; /* so many reads of this file fail from now on, though it is there */
    std::map<Step, std::function<void()>> during; /* what comes on the other core, once, while the C code is in this function */
    std::vector<Step> steps;               /* all calls so far */
    std::vector<std::string> removed;      /* the files that were removed, in this order */
    std::function<void()> before_each;     /* at each step, before it does anything */
    size_t count(Step step) const { return static_cast<size_t>(std::count(steps.begin(), steps.end(), step)); }
    bool is_open() const { return fd_ != 0; }

    MemoryCard()
    {
        now = this;
        using ::testing::_;
        ON_CALL(*this, idle).WillByDefault([this] { return at_rest; });
        ON_CALL(*this, choosing).WillByDefault([this] { return menu_open; });
        ON_CALL(*this, mount).WillByDefault([this](const std::string &drive) {
            EXPECT_EQ(drive, VIDEO_FILE_DRIVE);
            step(MOUNT);
            return ready ? 1 : -1;
        });
        ON_CALL(*this, open).WillByDefault([this](const std::string &path, uint32_t mode) {
            EXPECT_EQ(mode, 0u);
            return step(OPEN) && files.count(path) ? use(path) : REFUSED;
        });
        ON_CALL(*this, read_file).WillByDefault([this](int32_t fd, void *buffer, uint32_t bytes) {
            EXPECT_EQ(fd, fd_);
            EXPECT_EQ(buffer, uncached_.data()) << "a buffer in the cache stops the camera";
            EXPECT_EQ(bytes, VIDEO_FILE_BYTES);
            if (!step(READ))
                return REFUSED;
            if (unreadable[path_]) {
                --unreadable[path_];
                return REFUSED;
            }
            const CardFile &file = files[path_];
            const size_t got = std::min<size_t>(file.size(), bytes);
            std::copy_n(file.begin(), got, static_cast<uint8_t *>(buffer));
            return static_cast<int32_t>(got);
        });
        ON_CALL(*this, close).WillByDefault([this](int32_t fd) {
            EXPECT_EQ(fd, fd_) << "another file is closed";
            fd_ = 0;
            step(CLOSE);
            return 0;
        });
        ON_CALL(*this, remove).WillByDefault([this](const std::string &path) {
            removed.push_back(path);
            return step(REMOVE) && files.erase(path) ? 0 : REFUSED;
        });
        ON_CALL(*this, create).WillByDefault([this](const std::string &path) {
            if (!step(CREATE))
                return REFUSED;
            files[path].clear();
            return use(path);
        });
        ON_CALL(*this, map).WillByDefault([this](uint32_t *out, uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode) {
            expect_buffer(vaddr, bytes, op, mode);
            if (!step(MAP))
                return REFUSED;
            out[0] = BUS;
            out[1] = 1u;
            mapped_ = true;
            return 0;
        });
        ON_CALL(*this, write64).WillByDefault([this](int32_t fd, uint32_t unused, uint32_t lo, uint32_t hi, uint32_t bytes) {
            EXPECT_EQ(fd, fd_);
            EXPECT_EQ(unused, 0u);
            EXPECT_TRUE(mapped_ && lo == BUS && hi == 1u) << "another memory than the mapped one is written";
            EXPECT_EQ(bytes, VIDEO_FILE_BYTES);
            const uint8_t *from = reinterpret_cast<const uint8_t *>(video_file_host);
            if (!step(WRITE))
                return REFUSED;
            files[path_].assign(from, from + (full ? 100u : bytes));
            return fd;
        });
        ON_CALL(*this, unmap).WillByDefault([this](uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode) {
            expect_buffer(vaddr, bytes, op, mode);
            EXPECT_TRUE(mapped_);
            mapped_ = false;
            step(UNMAP);
            return 0;
        });
        ON_CALL(*this, flush).WillByDefault([this](const std::string &drive) {
            EXPECT_EQ(drive, VIDEO_FILE_DRIVE);
            step(FLUSH);
            return 0;
        });
    }
    ~MemoryCard()
    {
        EXPECT_FALSE(is_open()) << "a file stays open";
        EXPECT_FALSE(mapped_);
        now = nullptr;
    }
    /* The same memory past the cache. Here it is another one, so that a look into the cache is noticed */
    void *uncached(void *buffer, uint32_t bytes)
    {
        EXPECT_EQ(buffer, static_cast<const void *>(video_file_host));
        EXPECT_EQ(bytes, VIDEO_FILE_BYTES);
        std::copy_n(video_file_host, CARD_WORDS, uncached_.begin());
        return uncached_.data();
    }
    static inline MemoryCard *now = nullptr;

private:
    static constexpr int32_t REFUSED = -5;
    static constexpr uint32_t BUS = 0x12340000u;
    bool step(Step step)
    {
        /* What is open is closed all the same, and Canon gets its memory back */
        EXPECT_TRUE(at_rest || step == CLOSE || step == UNMAP) << "a file is used while Canon is at work: " << step;
        steps.push_back(step);
        if (before_each)
            before_each();
        const auto event = during.find(step);
        if (event != during.end()) {
            const auto happens = event->second;
            during.erase(event);
            happens();
        }
        return !refuse.count(step);
    }
    int32_t use(const std::string &path)
    {
        EXPECT_FALSE(is_open()) << "two files at the same time";
        path_ = path;
        return fd_ = 7;
    }
    static void expect_buffer(uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode)
    {
        EXPECT_EQ(vaddr, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(video_file_host)));
        EXPECT_EQ(bytes, VIDEO_FILE_BYTES);
        EXPECT_EQ(op, 0u);
        EXPECT_EQ(mode, 1u);
    }
    std::string path_;
    int32_t fd_ = 0;
    bool mapped_ = false;
    CardWords uncached_{};
};

extern "C" const struct video_file_api video_file_api = {
    [] { return MemoryCard::now->idle(); },
    [] { return MemoryCard::now->choosing(); },
    [](const char *drive) { return MemoryCard::now->mount(drive); },
    [](const char *path, uint32_t mode) { return MemoryCard::now->open(path, mode); },
    [](void *buffer, uint32_t bytes) { return MemoryCard::now->uncached(buffer, bytes); },
    [](int32_t fd, void *buffer, uint32_t bytes) { return MemoryCard::now->read_file(fd, buffer, bytes); },
    [](int32_t fd) { return MemoryCard::now->close(fd); },
    [](const char *path) { return MemoryCard::now->remove(path); },
    [](const char *path) { return MemoryCard::now->create(path); },
    [](uint32_t *out, uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode) { return MemoryCard::now->map(out, vaddr, bytes, op, mode); },
    [](int32_t fd, uint32_t unused, uint32_t lo, uint32_t hi, uint32_t bytes) { return MemoryCard::now->write64(fd, unused, lo, hi, bytes); },
    [](uint32_t vaddr, uint32_t bytes, uint32_t op, uint32_t mode) { return MemoryCard::now->unmap(vaddr, bytes, op, mode); },
    [](const char *drive) { return MemoryCard::now->flush(drive); },
};
#endif
