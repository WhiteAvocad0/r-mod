/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's memory and registers for a test on a PC: a table of words by address. The C code reads them through the "read" of its struct of
 * functions, which each test program binds to canon_memory().read().
 *
 * A word that no test has set is 0, as most of the camera's are. A read or a write of a place at which no word can be fails the test: an address that is
 * not a multiple of four, below 0x1000, or from 0x80000000 on, where Canon's memory ends, up to its registers and its ROM at 0xC0000000. So does a
 * read or a write in the part that a test has closed with close().
 * Every program of CMakeLists.txt has canon_memory.cpp with these functions. */
#ifndef VIDEO_TOOLS_CANON_MEMORY_H
#define VIDEO_TOOLS_CANON_MEMORY_H
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

class CanonMemory {
public:
    /* Called before each read and each write, so that a test can change a word between two looks, as Canon's other tasks do */
    std::function<void(uint32_t address)> before_read;
    std::function<void(uint32_t address, uint32_t value)> before_write;
    /* What the C code has written, in this order. The table has it too */
    std::vector<std::pair<uint32_t, uint32_t>> written;

    uint32_t &operator[](uint32_t address);
    uint32_t read(uint32_t address);
    void write(uint32_t address, uint32_t value);
    /* Nothing in this part may be read or written: a wrong address is refused before the first word behind it is read, not after it. The part that was
     * closed before is open again; no bytes: nothing is closed */
    void close(uint32_t from, uint32_t bytes) { closed_ = {from, bytes}; }
    void clear() { *this = CanonMemory(); }

private:
    void check(uint32_t address) const;
    std::map<uint32_t, uint32_t> words_;
    std::pair<uint32_t, uint32_t> closed_; /* its first byte, and how many */
};

CanonMemory &canon_memory();

/* The words behind a pointer are these */
MATCHER_P(WordsAre, expected, "has the words " + ::testing::PrintToString(expected))
{
    for (size_t i = 0; i < expected.size(); ++i)
        if (arg[i] != expected[i]) {
            *result_listener << "word " << i << " is " << arg[i] << " and not " << expected[i];
            return false;
        }
    return true;
}
inline std::vector<uint32_t> words(std::initializer_list<uint32_t> list)
{
    return list;
}
#endif
