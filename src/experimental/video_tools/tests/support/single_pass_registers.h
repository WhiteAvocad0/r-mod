// SPDX-License-Identifier: GPL-2.0-or-later
//
// Every register that a plan fills, for the tests: from the words of the plan and from the values that are the same for every plan.
#ifndef SINGLE_PASS_PLAN_REGISTERS_H
#define SINGLE_PASS_PLAN_REGISTERS_H
#include "support/single_pass_gtest.h"
extern "C" {
#include "single_pass_canon.h"
#include "single_pass_plan.h"
}

namespace plan_registers {
using U = uint32_t;
using Registers = std::map<U, U>;

inline void row_put(Registers &r, U first, std::initializer_list<U> values)
{
    for (U v : values) {
        r[first] = v;
        first += 4;
    }
}
inline void matrix_put(Registers &r, U first, const pass_matrix &m)
{
    for (const auto &row : m.factor)
        for (uint16_t factor : row) {
            r[first] = factor;
            first += 4;
        }
}

// Every register of the four units and the port, from the plan and from the values that are the same for every plan
inline Registers written(const pass_words &w)
{
    Registers r;
    r[CUTTER_SETTING] = CUTTER_SETTING_VALUE;
    r[CUTTER_SIZE] = w.cutter.size;
    const U none = CUTTER_NO_BORDER, gaps[] = UNIT_GAPS;
    for (U borders : {CUTTER_BORDERS, CUTTER_BORDERS_AGAIN})
        row_put(r, borders, {none, none, w.cutter.last_column, none, none, w.cutter.last_line});
    const pass_ratio &a = *w.scaler.across;
    row_put(r, SCALER_ACROSS, {a.ratio, a.step, a.filter[0], a.filter[1], a.filter[2], a.filter[3]});
    row_put(r, SCALER_DOWN, {0x00010001, SCALER_STEP_ONE, 1});
    r[SCALER_SIZE_IN] = w.scaler.size_in;
    r[SCALER_LAST_COLUMN] = w.scaler.last_column;
    r[SCALER_SIZE_OUT] = r[SCALER_SIZE_OUT_AGAIN] = w.scaler.size_out;
    r[SCALER_LAST_LINE] = w.scaler.last_line;
    for (U at : {SCALER_GAPS, COUNTER_GAPS, PORT_GAPS})
        row_put(r, at, {gaps[0], gaps[1], gaps[2]});
    const pass_colours &c = w.counter.colours;
    r[COUNTER_SIZE] = w.counter.size;
    r[COUNTER_SETTING] = COUNTER_SETTING_VALUE;
    r[COUNTER_TYPE] = w.counter.type;
    r[COUNTER_ZERO] = 0;
    r[COUNTER_UP_TO_2048] = r[COUNTER_UP_TO_2048_AGAIN] = 1;
    r[COUNTER_LIMITS_IN] = c.limits_in;
    r[COUNTER_FIRST_LEVEL] = c.first_level;
    r[COUNTER_LIMITS_OUT] = c.limits_out;
    r[COUNTER_HIGHEST] = COUNTER_HIGHEST_VALUE;
    r[COUNTER_WINDOW] = c.window;
    matrix_put(r, COUNTER_TO_RGB, *c.to_rgb);
    matrix_put(r, COUNTER_TO_LEVELS, *c.to_levels);
    r[WRITER_SETTING] = WRITER_SETTING_VALUE;
    r[WRITER_CELLS] = w.writer.cells;
    r[WRITER_SHAPE] = WRITER_SHAPE_VALUE;
    r[WRITER_BLOCK_BYTES] = w.writer.block_bytes;
    r[WRITER_BLOCK_BYTES_AGAIN] = 160;
    r[WRITER_LINES] = w.writer.lines;
    r[WRITER_LINES_AGAIN] = 127;
    r[WRITER_BLOCKS] = w.writer.blocks;
    r[WRITER_ADDRESS] = w.writer.start;
    row_put(r, WRITER_NEXT_LINE, {w.writer.next_line[0], w.writer.next_line[1], w.writer.next_line[2]});
    r[WRITER_NEXT_BLOCK] = w.writer.next_block[0];
    r[WRITER_NEXT_BLOCK_ACROSS] = w.writer.next_block[1];
    r[WRITER_NEXT_BLOCK_ROW] = w.writer.next_block[2];
    row_put(r, WRITER_BLOCK_BACK, {w.writer.block_back[0], w.writer.block_back[1], w.writer.block_back[2]});
    r[WRITER_LINE_BACK] = w.writer.line_back;
    r[WRITER_WINDOW] = 3;
    r[PORT_SIZE] = w.port.size;
    r[PORT_ZERO] = 0;
    row_put(r, PORT_ZEROS, {0, 0});
    row_put(r, PORT_STARTS, {0, 0});
    return r;
}
} // namespace plan_registers
#endif
