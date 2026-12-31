// SPDX-License-Identifier: GPL-2.0-or-later
//
// How the hardware counts one picture, by the exact models of the description: reader, cutter, scaler, counter and writer. Both invented cameras of the
// tests use it: that behind the door single_pass_door.h (single_pass_invented_unit.cpp) and that behind Canon's services and registers (single_pass_live_camera.cpp).
#ifndef SINGLE_PASS_COUNTING_MODEL_H
#define SINGLE_PASS_COUNTING_MODEL_H
#include "support/single_pass_gtest.h"
extern "C" {
#include "single_pass_canon.h"
}

namespace counting {
using U = uint32_t;

// What the units are given
struct Wiring {
    std::function<U(U)> value;            // a register of theirs
    std::function<uint8_t *(uint64_t, U)> memory;           // this address, so many bytes. nullptr: not a place that a count may touch
    U picture, line_bytes;                // the reader: low half of its address in window 3, and its line
    bool signed_colours;                  // the reader takes Cb and Cr as numbers with a sign
};

inline int limited(int v) { return std::clamp(v, 0, 1023); }
// A number with a sign in the low bits of a register. What somebody else has left in the bits above does not belong to it
inline int with_sign(U word, int bits)
{
    const int number = int(word & ((1u << bits) - 1));
    return number >> (bits - 1) & 1 ? number - (1 << bits) : number;
}
using Pixel = std::array<int, 3>;         // Y, Cb, Cr or R, G, B

// One line of the picture as levels of 10 bits. Wider at the output: linear, beginning 3/16 of a pixel before the pixel, rounded
inline std::vector<Pixel> line_read(const uint8_t *line, U width_in, U width_out, bool signed_colours)
{
    std::vector<Pixel> in(width_in), out(width_out);
    const auto colour = [&](uint8_t b) { return signed_colours ? 4 * int(int8_t(b)) : 4 * int(b) - 512; };
    for (U x = 0; x < width_in; x++) {
        const uint8_t *pair = line + size_t(x / 2) * 4;
        in[x] = {4 * int(pair[x % 2 ? 3 : 1]), colour(pair[0]), colour(pair[2])};
    }
    if (width_in == width_out)
        return in;
    for (U x = 0; x < width_out; x++) {
        const U at = x ? x * (16 * width_in / width_out) - 3 : 0, first = at / 16, part = at % 16;
        const Pixel &a = in[first], &b = in[std::min(first + 1, width_in - 1)];
        for (size_t i = 0; i < 3; i++)
            out[x][i] = (a[i] * int(16 - part) + b[i] * int(part) + 8) >> 4;
    }
    return out;
}

// How three colours side by side are counted is not described: a made pattern, so that no type looks like another one and no cell like its neighbour
inline std::vector<U> pattern_make(U type)
{
    std::vector<U> cells(512 * 128);
    for (U i = 0; i < cells.size(); i++)
        cells[i] = 16 * ((i * 7 + i / 512 * 3 + type * 31) % 255);
    return cells;
}
// The two matrices of the counter, as they stand in its registers
struct Matrices {
    int rgb[3][3]{}, levels[3][3]{};

    explicit Matrices(const Wiring &c)
    {
        for (U i = 0; i < 9; i++) {
            rgb[i / 3][i % 3] = with_sign(c.value(COUNTER_TO_RGB + 4 * i), 15);
            levels[i / 3][i % 3] = with_sign(c.value(COUNTER_TO_LEVELS + 4 * i), 13);
        }
    }
    Pixel counted(const Pixel &p) const
    {
        Pixel c{}, out{};
        for (size_t i = 0; i < 3; i++)
            c[i] = limited((rgb[i][0] * p[0] + rgb[i][1] * p[1] + rgb[i][2] * p[2] + 2048) >> 12);
        for (size_t i = 0; i < 3; i++)
            out[i] = limited(((levels[i][0] * c[1] + levels[i][1] * c[2] + levels[i][2] * c[0] + 512) >> 10) + (i ? 512 : 0));
        return out;
    }
};

// A window of the levels, or all of them. A quarter: the matrices halve the picture before it and double it behind it, so the numbers in the registers
// for its lowest and its first level are halves too
struct Window {
    int size, lowest = 0, first = 0;      // levels
    U shift;                              // from the sum of a pair to the row

    explicit Window(const Wiring &c)
    {
        const U code = c.value(COUNTER_WINDOW) & 3, scale = code == 2 ? 2 : 1;
        size = code ? int(c.value(COUNTER_LIMITS_OUT) >> 16) : 1024;
        shift = 4 - code;
        if (code) {
            lowest = int((c.value(COUNTER_LIMITS_IN) & 0x3FF) * scale);
            first = int((c.value(COUNTER_FIRST_LEVEL) >> 16) * scale);
        }
    }
    // What lies below the window counts as its lowest level, what lies above it as the first level behind it
    U level(int l) const { return U(std::max(0, std::clamp(l, lowest, first + size) - first)); }
    U up(int a, int b) const { return (level(a) + level(b)) >> shift; }
};

// The counts of one picture: brightness, or the vectorscope with its square raster
inline std::vector<U> cells_count(const Wiring &c, const uint8_t *from, U lines, U width_in, U width_out)
{
    const Matrices matrices(c);
    const Window levels(c);
    const bool square = c.value(COUNTER_TYPE) == COUNTER_TYPE_VECTORSCOPE;
    const U columns = square ? 256 : 512, rows = square ? 256 : 128;
    std::vector<U> cells(size_t(columns) * rows);
    for (U n = 0; n < lines; n++) {
        const auto line = line_read(from + size_t(n) * width_in * 2, width_in, width_out, c.signed_colours);
        for (U x = 0; x + 1 < width_out; x += 2) {
            const Pixel a = matrices.counted(line[x]), b = matrices.counted(line[x + 1]);
            const U column = square ? U(b[1]) >> 2 : x >> 2;
            const U up = square ? U(b[2]) >> 2 : levels.up(a[0], b[0]);
            if (up < rows)
                cells[size_t(rows - 1 - up) * columns + column] += 2;
            else if (column >= 128)       // above a window: left out in the first block, in the lowest row of the others
                cells[size_t(rows - 1) * columns + column] += 2;
        }
    }
    return cells;
}

// One line of a block, 128 cells: four cells of 10 bits in 5 bytes, lowest bits first. The upper 8 bits are the count, the others the number of the block
inline void cells_pack(uint8_t *to, const U *line, U block)
{
    for (U group = 0; group < 32; group++) {
        uint64_t bits = 0;
        for (U i = 0; i < 4; i++)
            bits |= uint64_t(std::min(line[group * 4 + i] >> 4, 254u) << 2 | (block & 3)) << (10 * i);
        for (U i = 0; i < 5; i++)
            to[group * 5 + i] = uint8_t(bits >> (8 * i));
    }
}

// The writer: block after block, with the ways that stand in its registers. @return false: a line would lie outside of the memory
inline bool map_write(const Wiring &c, const std::vector<U> &cells, U columns, bool square)
{
    const U blocks = c.value(WRITER_BLOCKS), across = (blocks & 0xFF) + 1, down = (blocks >> 8) + 1, number = c.value(WRITER_WINDOW) & 7;
    U at = c.value(WRITER_ADDRESS);
    for (U block = 0; block < across * down; block++) {
        const U first_row = square && block < 2 ? 128 : 0;
        for (U row = 0; row < 128; row++) {
            uint8_t *to = c.memory(uint64_t(number) << 32 | at, 160);
            if (!to)
                return false;
            cells_pack(to, &cells[size_t(first_row + row) * columns + size_t(block % across) * 128], block);
            at += 160 + (row < 127 ? c.value(WRITER_NEXT_LINE) : 0);
        }
        at += c.value(block % across + 1 < across ? U(WRITER_NEXT_BLOCK_ACROSS) : U(WRITER_NEXT_BLOCK_ROW));
    }
    return true;
}

/** @brief One whole picture, from the memory into the map. @return false: the reader's lines are not those of the cutter, or a place is outside of the memory */
inline bool picture_count(const Wiring &c)
{
    const U size_out = c.value(COUNTER_SIZE), type = c.value(COUNTER_TYPE), width_out = (size_out & 0xFFFF) + 1, lines = (size_out >> 16) + 1;
    const U width_in = (c.value(CUTTER_SIZE) & 0xFFFF) + 1;
    const bool square = type == COUNTER_TYPE_VECTORSCOPE, known = square || type == COUNTER_TYPE_BRIGHTNESS;
    const uint8_t *from = c.memory(uint64_t(3) << 32 | c.picture, width_in * 2 * lines);
    if (!from)
        return false;
    return map_write(c, known ? cells_count(c, from, lines, width_in, width_out) : pattern_make(type), square ? 256 : 512, square) &&
           c.line_bytes == width_in * 2;
}
} // namespace counting
#endif
