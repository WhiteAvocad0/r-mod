/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Hardware driver. single_pass_units_driver.c: opens, fills, links, stops and closes the parts of the hardware, see single_pass_units.h.
 *
 * The picture goes: memory, reader, port, cutter, scaler, counter, writer, memory. The four in the middle are units of the same kind and share one table of
 * registers, "all_units". This file knows the order of the writes, and in struct pass_units it notes what it has written, so that a look can be compared
 * with it. It does not decide when a step is due: that is single_pass_run.c. Every write goes through single_pass_units_put(), one after the other in the
 * order of the text.
 */
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_units.h"

#define RESET_WRITES 15u                  /* a unit that may still run: so often 0, a longer pulse (INFERRED). Kept as it ran */
#define OF_WRITER (1u << PASS_RECEIVER_WRITER_END | 1u << PASS_RECEIVER_WRITER_ANSWER)        /* bits of pass_units.receivers */
#define EVENT_WAIT_US 1000u               /* own choice: so long an event of the writer may wait for its receiver before we end it ourselves */
#define READER_END_WAIT_US 1000u          /* own choice: so long the interrupt of a reader that has read all may be on its way */

/* The registers that the four units have in common. hold 0: this unit has none */
struct pass_unit {
    uint32_t part, clock, pulse, reset, hold, hold_during, hold_after, trigger, control, input_mode, source, source_value;
};

static const struct pass_unit all_units[PASS_UNITS_COUNT] = {
    {PASS_OPEN_CUTTER, CUTTER_CLOCK, CUTTER_PULSE, CUTTER_RESET, CUTTER_HOLD, 1u, 0u, CUTTER_TRIGGER, CUTTER_CONTROL,
     CUTTER_INPUT_MODE, CUTTER_SOURCE, CUTTER_SOURCE_PORT},
    {PASS_OPEN_SCALER, SCALER_CLOCK, SCALER_PULSE, SCALER_RESET, SCALER_HOLD, SCALER_HOLD_VALUE, 0u, SCALER_TRIGGER,
     SCALER_CONTROL, SCALER_INPUT_MODE, SCALER_SOURCE, SCALER_SOURCE_CUTTER},
    {PASS_OPEN_COUNTER, COUNTER_CLOCK, COUNTER_PULSE, COUNTER_RESET, COUNTER_HOLD, 0u, 1u, COUNTER_TRIGGER,
     COUNTER_CONTROL, COUNTER_INPUT_MODE, COUNTER_SOURCE, COUNTER_SOURCE_SCALER},
    {PASS_OPEN_WRITER, WRITER_CLOCK, WRITER_PULSE, WRITER_RESET, 0u, 0u, 0u, WRITER_TRIGGER, WRITER_CONTROL,
     WRITER_INPUT_MODE, WRITER_SOURCE, WRITER_SOURCE_COUNTER}
};
enum { UNIT_CUTTER, UNIT_SCALER, UNIT_COUNTER, UNIT_WRITER };

/* Writes one register */
static void single_pass_units_put(uint32_t address, uint32_t value)
{
    single_pass_door_register_write(address, value);
}

/* Registers that stand one behind the other */
static void single_pass_units_row_put(uint32_t first, const uint32_t *values, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
        single_pass_units_put(first + 4u * i, values[i]);
}

/* Only the lowest two bits are ours */
static void single_pass_units_control_set(uint32_t address, uint32_t control)
{
    uint32_t others = single_pass_door_register_read(address) & ~UNIT_CONTROL_BITS;
    single_pass_units_put(address, others | control);
}

/* Throws away what a unit has taken in; its numbers stay. The hold ends before the release for the scaler and after it for the others: ending it twice
 * would do no harm, but this is what ran */
static void single_pass_units_unit_reset(const struct pass_unit *unit, uint32_t writes)
{
    uint32_t early = unit->part == PASS_OPEN_SCALER;
    if (unit->hold)
        single_pass_units_put(unit->hold, unit->hold_during);
    for (uint32_t i = 0; i < writes; i++)
        single_pass_units_put(unit->reset, 0u);
    if (unit->hold && early)
        single_pass_units_put(unit->hold, unit->hold_after);
    single_pass_units_put(unit->reset, UNIT_PULSE);
    if (unit->hold && !early)
        single_pass_units_put(unit->hold, unit->hold_after);
}

/* The same for the port, with the pulse that it shares with others */
static void single_pass_units_port_reset(void)
{
    single_pass_units_put(PORT_ON, 0u);
    single_pass_units_put(PORT_RESET, UNIT_PULSE);
    single_pass_units_put(PORT_RESET_SHARED, UNIT_PULSE);
    single_pass_units_put(PORT_RESET_SHARED, 0u);
    single_pass_units_put(PORT_RESET, 0u);
    single_pass_units_put(PORT_ON, 1u);
    single_pass_units_put(PORT_UNIT_RESET, 0u);
    single_pass_units_put(PORT_UNIT_RESET, UNIT_PULSE);
}

/* The trigger before the control: a unit that still listened to Canon's would begin with the live picture */
static void single_pass_units_unit_open(struct pass_units *units, const struct pass_unit *unit)
{
    /* The clock first: without it none of the unit's own registers may be touched. The note follows at once, so that a close after a break switches it off */
    single_pass_units_put(unit->clock, 1u);
    units->clocks |= unit->part;
    single_pass_units_put(unit->pulse, UNIT_PULSE);
    single_pass_units_put(unit->input_mode, 0u);
    single_pass_units_put(unit->trigger, 0u);
    single_pass_units_unit_reset(unit, 1u);
    single_pass_units_control_set(unit->control, UNIT_CONTROL_RUNS);
}

static void single_pass_units_port_open(void)
{
    single_pass_units_put(PORT_TRIGGER, 0u);
    single_pass_units_put(PORT_PULSE_OPENING, UNIT_PULSE);
    single_pass_units_port_reset();
    single_pass_units_control_set(PORT_UNIT_CONTROL, UNIT_CONTROL_RUNS);
}

/* Opens the port or one of the units if nobody feeds it. @pre in a claim. @return 0: it has a source, so somebody has it */
static int single_pass_units_claim(struct pass_units *units, uint32_t part)
{
    if (part == PASS_OPEN_PORT) {
        if (single_pass_door_register_read(PORT_SELECTOR))
            return 0;
        single_pass_units_port_open();
        return 1;
    }
    const struct pass_unit *unit = all_units;
    while (unit->part != part)
        unit++;
    /* The writer has a mark more: Canon closes its control behind it */
    if (single_pass_door_register_read(unit->source) ||
        (part == PASS_OPEN_WRITER && (single_pass_door_register_read(unit->control) & UNIT_CONTROL_BITS) != UNIT_CONTROL_CLOSED))
        return 0;
    single_pass_units_unit_open(units, unit);
    return 1;
}

int single_pass_units_part_open(struct pass_units *units, uint32_t part)
{
    if (part == PASS_OPEN_READER) {       /* Canon's services do this, with the interrupts on */
        single_pass_door_reader_open(&units->words);
        return 1;
    }
    const uint32_t before = single_pass_door_claim_begin();
    const int free = single_pass_units_claim(units, part);
    single_pass_door_claim_end(before);
    return free;
}

void single_pass_units_empty_prepare(void)
{
    /* An old end is acknowledged before the interrupt is let through, or it would count as the end of this emptying */
    single_pass_units_put(COUNTER_EVENT_DONE, 1u);
    single_pass_units_put(COUNTER_EVENT_MASK, 0u);              /* it may have been lost with the power of the unit */
    single_pass_units_put(COUNTER_HOLD, 0u);
}

void single_pass_units_empty_start(void)
{
    single_pass_units_put(COUNTER_EMPTY, 1u);
}

void single_pass_units_empty_finish(void)
{
    single_pass_units_put(COUNTER_HOLD, 1u);
    single_pass_units_put(COUNTER_EVENT_DONE, 1u);
}

/* The cutter lets everything through: only the outer borders, no strips */
static void single_pass_units_cutter_write(const struct pass_words *words)
{
    const uint32_t none = CUTTER_NO_BORDER;
    const uint32_t borders[6] = {none, none, words->cutter.last_column, none, none, words->cutter.last_line};
    single_pass_units_put(CUTTER_SETTING, CUTTER_SETTING_VALUE);
    single_pass_units_put(CUTTER_SIZE, words->cutter.size);
    single_pass_units_row_put(CUTTER_BORDERS, borders, 6u);
    single_pass_units_row_put(CUTTER_BORDERS_AGAIN, borders, 6u);
}

/* The scaler makes lines wider when the diagram has 256 columns; it never changes their number */
static void single_pass_units_scaler_write(const struct pass_words *words, const uint32_t gaps[3])
{
    const uint32_t down[3] = {0x00010001u, SCALER_STEP_ONE, 1u};         /* 1:1 */
    single_pass_units_put(SCALER_ACROSS, words->scaler.across->ratio);
    single_pass_units_put(SCALER_ACROSS + 4u, words->scaler.across->step);
    single_pass_units_row_put(SCALER_ACROSS + 8u, words->scaler.across->filter, 4u);
    single_pass_units_row_put(SCALER_DOWN, down, 3u);
    single_pass_units_put(SCALER_SIZE_IN, words->scaler.size_in);
    single_pass_units_put(SCALER_LAST_COLUMN, words->scaler.last_column);
    single_pass_units_put(SCALER_SIZE_OUT, words->scaler.size_out);
    single_pass_units_put(SCALER_SIZE_OUT_AGAIN, words->scaler.size_out);
    single_pass_units_put(SCALER_LAST_LINE, words->scaler.last_line);
    single_pass_units_row_put(SCALER_GAPS, gaps, 3u);
}

/* Nine factors, row by row */
static void single_pass_units_matrix_write(uint32_t first, const struct pass_matrix *matrix)
{
    for (uint32_t row = 0; row < 3u; row++)
        for (uint32_t column = 0; column < 3u; column++)
            single_pass_units_put(first + 4u * (3u * row + column), matrix->factor[row][column]);
}

/* How a pixel becomes a level. The type has to be in before, for the window depends on it */
static void single_pass_units_colours_write(const struct pass_colours *colours)
{
    single_pass_units_put(COUNTER_LIMITS_IN, colours->limits_in);
    single_pass_units_put(COUNTER_FIRST_LEVEL, colours->first_level);
    single_pass_units_put(COUNTER_LIMITS_OUT, colours->limits_out);
    single_pass_units_put(COUNTER_HIGHEST, COUNTER_HIGHEST_VALUE);
    single_pass_units_matrix_write(COUNTER_TO_RGB, colours->to_rgb);
    single_pass_units_matrix_write(COUNTER_TO_LEVELS, colours->to_levels);
    single_pass_units_put(COUNTER_WINDOW, colours->window);
}

/* Size, type and levels of the counter */
static void single_pass_units_counter_write(const struct pass_words *words, const uint32_t gaps[3])
{
    single_pass_units_put(COUNTER_SIZE, words->counter.size);
    single_pass_units_put(COUNTER_SETTING, COUNTER_SETTING_VALUE);
    single_pass_units_put(COUNTER_TYPE, words->counter.type);
    single_pass_units_put(COUNTER_ZERO, 0u);
    single_pass_units_put(COUNTER_UP_TO_2048, 1u);
    single_pass_units_put(COUNTER_UP_TO_2048_AGAIN, 1u);
    single_pass_units_row_put(COUNTER_GAPS, gaps, 3u);
    single_pass_units_colours_write(&words->counter.colours);
}

/* From the end of a block to the next one; the vectorscope goes back up for it */
static void single_pass_units_block_ways_write(const uint32_t ways[3])
{
    single_pass_units_put(WRITER_NEXT_BLOCK, ways[0]);
    single_pass_units_put(WRITER_NEXT_BLOCK_ACROSS, ways[1]);
    single_pass_units_put(WRITER_NEXT_BLOCK_ROW, ways[2]);
}

/* Where the map goes, and the ways from block to block */
static void single_pass_units_writer_write(const struct pass_words *words)
{
    single_pass_units_put(WRITER_SETTING, WRITER_SETTING_VALUE);
    single_pass_units_put(WRITER_CELLS, words->writer.cells);
    single_pass_units_put(WRITER_SHAPE, WRITER_SHAPE_VALUE);
    single_pass_units_put(WRITER_BLOCK_BYTES, words->writer.block_bytes);
    single_pass_units_put(WRITER_BLOCK_BYTES_AGAIN, words->writer.block_bytes & 0xFFFFu);
    single_pass_units_put(WRITER_LINES, words->writer.lines);
    single_pass_units_put(WRITER_LINES_AGAIN, 127u);            /* the last line of a block */
    single_pass_units_put(WRITER_BLOCKS, words->writer.blocks);
    single_pass_units_put(WRITER_ADDRESS, words->writer.start);
    single_pass_units_row_put(WRITER_NEXT_LINE, words->writer.next_line, 3u);
    single_pass_units_block_ways_write(words->writer.next_block);
    single_pass_units_row_put(WRITER_BLOCK_BACK, words->writer.block_back, 3u);
    single_pass_units_put(WRITER_LINE_BACK, words->writer.line_back);
    single_pass_units_put(WRITER_WINDOW, 3u);
}

/* The size of the picture that comes in */
static void single_pass_units_port_write(const struct pass_words *words, const uint32_t gaps[3])
{
    static const uint32_t zeros[2];
    single_pass_units_put(PORT_SIZE, words->port.size);
    single_pass_units_put(PORT_ZERO, 0u);
    single_pass_units_row_put(PORT_ZEROS, zeros, 2u);
    single_pass_units_row_put(PORT_STARTS, zeros, 2u);
    single_pass_units_row_put(PORT_GAPS, gaps, 3u);
}

void single_pass_units_numbers_write(struct pass_units *units)
{
    static const uint32_t gaps[3] = UNIT_GAPS;
    single_pass_units_port_write(&units->words, gaps);
    single_pass_units_cutter_write(&units->words);
    single_pass_units_scaler_write(&units->words, gaps);
    single_pass_units_counter_write(&units->words, gaps);
    single_pass_units_writer_write(&units->words);
    units->numbers = 1u;
}

int single_pass_units_numbers_compare(const struct pass_units *units)
{
    const struct pass_words *words = &units->words;
    const uint32_t pairs[][2] = {
        {SCALER_LAST_COLUMN, words->scaler.last_column}, {WRITER_ADDRESS, words->writer.start}, {WRITER_BLOCKS, words->writer.blocks},
        {WRITER_NEXT_LINE, words->writer.next_line[0]}, {WRITER_NEXT_LINE + 4u, words->writer.next_line[1]},
        {WRITER_NEXT_LINE + 8u, words->writer.next_line[2]}, {WRITER_NEXT_BLOCK, words->writer.next_block[0]},
        {WRITER_NEXT_BLOCK_ACROSS, words->writer.next_block[1]}, {WRITER_NEXT_BLOCK_ROW, words->writer.next_block[2]},
        {WRITER_WINDOW, 3u}
    };                                    /* all of them were read back on a camera */
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < sizeof pairs / sizeof pairs[0]; i++)
        wrong |= single_pass_door_register_read(pairs[i][0]) ^ pairs[i][1];
    return !wrong;
}

/* Notes how often the receiver was called, then puts it in */
static void single_pass_units_receiver_enter(struct pass_units *units, enum pass_receiver which)
{
    units->counts[which] = single_pass_door_receiver_count(which);
    units->receivers |= 1u << which;
    single_pass_door_receiver_enter(which);
}

int single_pass_units_counter_receiver_enter(struct pass_units *units, int first)
{
    if (!single_pass_door_counter_receiver_enter(first))
        return 0;
    units->receivers |= 1u << PASS_RECEIVER_COUNTER_EMPTY;
    return 1;
}

void single_pass_units_counter_receiver_forget(struct pass_units *units)
{
    units->receivers &= ~(1u << PASS_RECEIVER_COUNTER_EMPTY);
}

int single_pass_units_has_come(const struct pass_units *units, enum pass_receiver which)
{
    return single_pass_door_receiver_count(which) != units->counts[which];
}

/* A source over another one stops the camera: look and write are one piece. @return 0: there is one */
static int single_pass_units_source_set(uint32_t address, uint32_t value, uint32_t *note)
{
    const uint32_t before = single_pass_door_claim_begin();
    const int free = !single_pass_door_register_read(address);
    if (free) {
        single_pass_units_put(address, value);
        *note = value;
    }
    single_pass_door_claim_end(before);
    return free;
}

/* Gives a unit its source. @return 0: it had one */
static int single_pass_units_unit_feed(struct pass_units *units, uint32_t unit)
{
    return single_pass_units_source_set(all_units[unit].source, all_units[unit].source_value, &units->sources[unit]);
}

int single_pass_units_link(struct pass_units *units)
{
    /* The cutter last: it is the joint, nothing flows before it has a source. Each && ends the row at a unit that has a source already: somebody has it */
    int linked = single_pass_units_unit_feed(units, UNIT_COUNTER) && single_pass_units_unit_feed(units, UNIT_SCALER) &&
                 single_pass_units_source_set(PORT_SELECTOR, PORT_SELECTOR_READER, &units->selector) &&
                 single_pass_units_unit_feed(units, UNIT_WRITER) && single_pass_units_unit_feed(units, UNIT_CUTTER);
    if (!linked)
        return 0;
    /* The receivers before anything can run: an event that comes without its receiver stops the camera */
    single_pass_units_receiver_enter(units, PASS_RECEIVER_WRITER_END);
    single_pass_units_receiver_enter(units, PASS_RECEIVER_READER_END);
    for (const struct pass_unit *unit = all_units; unit < all_units + PASS_UNITS_COUNT; unit++)
        single_pass_units_control_set(unit->control, UNIT_CONTROL_RUNS);
    single_pass_units_put(COUNTER_COUNT, 1u);
    /* Now that the numbers and the way are in: every part throws away what it has taken in before. After this only the reader's start is missing */
    for (const struct pass_unit *unit = all_units; unit < all_units + PASS_UNITS_COUNT; unit++)
        single_pass_units_unit_reset(unit, 1u);
    single_pass_units_port_reset();
    single_pass_door_reader_reset();
    return 1;
}

/* No reader feeds the port, no unit has a source: from the cutter to the writer. A unit without a clock was closed before */
static void single_pass_units_supply_end(struct pass_units *units, uint32_t open)
{
    if (open & PASS_OPEN_PORT) {
        single_pass_units_put(PORT_SELECTOR, 0u);
        units->selector = 0u;
    }
    for (uint32_t unit = 0; unit < PASS_UNITS_COUNT; unit++)
        if (open & units->clocks & all_units[unit].part) {
            single_pass_units_put(all_units[unit].source, 0u);
            units->sources[unit] = 0u;
        }
}

/* What stands between reader and writer is held in reset, also when it still runs */
static void single_pass_units_middle_hold(const struct pass_units *units, uint32_t open)
{
    if (open & PASS_OPEN_PORT)
        single_pass_units_put(PORT_ON, 0u);
    for (uint32_t i = 0; i < RESET_WRITES; i++) {
        if (open & PASS_OPEN_PORT)
            single_pass_units_put(PORT_UNIT_RESET, 0u);
        for (uint32_t unit = UNIT_CUTTER; unit < UNIT_WRITER; unit++)
            if (open & units->clocks & all_units[unit].part)
                single_pass_units_put(all_units[unit].reset, 0u);
    }
}

/* Those whose own end has come since the start have finished. @param parts bits of reader and writer: which of them to look at */
static void single_pass_units_finished_note(struct pass_units *units, uint32_t parts)
{
    if (parts & PASS_OPEN_READER && single_pass_units_has_come(units, PASS_RECEIVER_READER_END))
        units->finished |= PASS_OPEN_READER;
    if (parts & PASS_OPEN_WRITER && single_pass_units_has_come(units, PASS_RECEIVER_WRITER_END))
        units->finished |= PASS_OPEN_WRITER;
}

int single_pass_units_has_untold_end(const struct pass_units *units, const struct pass_look *look, uint32_t open)
{
    /* The reader's own word stands at the end of the picture, but neither its end nor an answer has been told to us */
    uint32_t end = units->words.reader.address + units->words.reader.line_bytes * (units->words.reader.last_line + 1u);
    return open & PASS_OPEN_READER & ~(units->finished | units->asked) && look->registers.reader_picture_end == end &&
           !single_pass_units_has_come(units, PASS_RECEIVER_READER_END);
}

void single_pass_units_reader_end_await(const struct pass_units *units)
{
    uint32_t since = single_pass_door_time_read();
    while (!units->reader_waits && !single_pass_units_has_come(units, PASS_RECEIVER_READER_END))
        if (single_pass_door_time_read() - since >= READER_END_WAIT_US)
            return;
}

void single_pass_units_untold_end_note(struct pass_units *units, const struct pass_look *look)
{
    units->reader_waits = look->registers.reader_status != 0u;
    if (!units->reader_waits)
        units->finished |= PASS_OPEN_READER;
}

int single_pass_units_has_request(const struct pass_units *units, uint32_t open)
{
    return open & PASS_OPEN_WRITER && units->request;
}

/* The request is over when the answer was served: our receiver was called, and the handler has taken the request back */
static void single_pass_units_request_note(struct pass_units *units)
{
    if (units->request && single_pass_units_has_come(units, PASS_RECEIVER_WRITER_ANSWER) && single_pass_door_is_request_over())
        units->request = 0u;
}

int single_pass_units_is_writer_silent(const struct pass_units *units, uint32_t open)
{
    int is_reading = open & PASS_OPEN_READER & ~units->finished && !units->reader_waits;
    return !is_reading && open & PASS_OPEN_WRITER & ~(units->finished | units->asked);
}

void single_pass_units_written_map_note(struct pass_units *units)
{
    units->finished |= PASS_OPEN_WRITER;
}

int single_pass_units_has_writer_event(const struct pass_look *look, uint32_t open)
{
    return open & PASS_OPEN_WRITER && look->registers.writer_events & WRITER_EVENT_BITS;
}

int single_pass_units_has_new_event(struct pass_units *units, const struct pass_look *look, uint32_t open)
{
    uint32_t before = units->events;
    units->events = open & PASS_OPEN_WRITER ? look->registers.writer_events & WRITER_EVENT_BITS : 0u;
    return (units->events & ~before) != 0u;
}

/* The same as the door function, and notes which of our receivers are out. @return 1: done, or no event waited. 0: the writer is somebody else's */
static int single_pass_units_events_end(struct pass_units *units, uint32_t events)
{
    uint32_t ended = single_pass_door_writer_events_end(units->words.writer.start, events);
    if (ended >> WRITER_EVENT_END & 1u)
        units->receivers &= ~(1u << PASS_RECEIVER_WRITER_END);
    if (ended >> WRITER_EVENT_STOPPED & 1u)
        units->receivers &= ~(1u << PASS_RECEIVER_WRITER_ANSWER);
    return ended || !events;
}

void single_pass_units_old_events_await(void)
{
    uint32_t since = single_pass_door_time_read();
    while (single_pass_door_register_read(WRITER_EVENTS) & WRITER_EVENT_BITS)
        if (single_pass_door_time_read() - since >= EVENT_WAIT_US)
            return;
}

void single_pass_units_old_events_end(struct pass_units *units)
{
    (void)single_pass_units_events_end(units, 0u);
}

int single_pass_units_answer_end(struct pass_units *units)
{
    if (!single_pass_units_events_end(units, 1u << WRITER_EVENT_STOPPED))
        return 0;
    units->request = 0u;
    units->finished |= PASS_OPEN_WRITER;
    return 1;
}

/* Asks the reader to stop. @return 0: Canon's service would stop the camera now */
static int single_pass_units_reader_ask(struct pass_units *units)
{
    units->counts[PASS_RECEIVER_READER_ANSWER] = single_pass_door_receiver_count(PASS_RECEIVER_READER_ANSWER);    /* before the question */
    if (!single_pass_door_reader_stop())
        return 0;
    units->asked |= PASS_OPEN_READER;
    units->receivers |= 1u << PASS_RECEIVER_READER_ANSWER;
    return 1;
}

/* The same for the writer. @pre nothing comes in any more. @return 0: it was not asked, a later try may do it */
static int single_pass_units_writer_ask(struct pass_units *units)
{
    if (!(units->receivers & 1u << PASS_RECEIVER_WRITER_END))                 /* out with an event that nobody served */
        single_pass_units_receiver_enter(units, PASS_RECEIVER_WRITER_END);
    if (!(units->receivers & 1u << PASS_RECEIVER_WRITER_ANSWER))              /* else it is still in from a try before */
        single_pass_units_receiver_enter(units, PASS_RECEIVER_WRITER_ANSWER);
    units->counts[PASS_RECEIVER_WRITER_ANSWER] = single_pass_door_receiver_count(PASS_RECEIVER_WRITER_ANSWER);
    enum pass_question question = single_pass_door_writer_ask(units->words.writer.start, &units->answer_us);
    if (question == PASS_QUESTION_NOT_ASKED)
        return 0;
    units->question = question;
    units->request = question == PASS_QUESTION_ANSWERED;
    units->asked |= PASS_OPEN_WRITER;
    return 1;
}

int single_pass_units_supply_cut(struct pass_units *units, uint32_t open)
{
    const uint32_t both = PASS_OPEN_READER | PASS_OPEN_WRITER;
    /* Ends count only while the way is whole. When both have finished and no request stands, there is nothing to stop */
    if (!units->cut)
        single_pass_units_finished_note(units, both);
    if (!(open & both & ~units->finished) && !single_pass_units_has_request(units, open))
        return 0;
    if (!units->cut)
        single_pass_units_supply_end(units, open);
    units->cut = 1u;
    return 1;
}

enum pass_why single_pass_units_stop_ask(struct pass_units *units, uint32_t open)
{
    /* The reader may have come to its end since the look. With the interrupts on: Canon's handler has to serve that end at once */
    single_pass_units_finished_note(units, PASS_OPEN_READER & ~units->asked);
    uint32_t ask = open & (PASS_OPEN_READER | PASS_OPEN_WRITER) & ~(units->finished | units->asked);
    if (units->reader_waits)
        ask &= ~(uint32_t)PASS_OPEN_READER;                                   /* it has read all, there is nothing to stop */
    if (ask & PASS_OPEN_READER && !single_pass_units_reader_ask(units))
        return PASS_WHY_READER;
    /* Between the two questions: the middle goes into reset, so that nothing comes to the writer any more when it is asked */
    if (ask)
        single_pass_units_middle_hold(units, open);
    if (ask & PASS_OPEN_WRITER && !single_pass_units_writer_ask(units))
        return PASS_WHY_WRITER;
    return PASS_FREE;
}

int single_pass_units_late_end_note(struct pass_units *units)
{
    uint32_t before = units->finished;
    if (units->cut)
        single_pass_units_finished_note(units, PASS_OPEN_WRITER);
    return units->finished != before;
}

int single_pass_units_have_answered(struct pass_units *units, uint32_t open)
{
    single_pass_units_finished_note(units, PASS_OPEN_READER & ~units->asked);           /* an end that waited may be served by now */
    /* Only an answer to a question of this count: that of an earlier one is still in the number of answers */
    int is_reader_over = units->finished & PASS_OPEN_READER || (units->asked & PASS_OPEN_READER && single_pass_units_has_come(units, PASS_RECEIVER_READER_ANSWER));
    single_pass_units_request_note(units);
    if (single_pass_units_has_request(units, open))
        return 0;
    return (!(open & PASS_OPEN_READER) || is_reader_over) && !(open & PASS_OPEN_WRITER & ~(units->finished | units->asked));
}

/* Out while no event of the writer waits. One that does gets some time to be served, with the receiver still in; then it is ended with them. @return 0: the
 * writer is somebody else's now */
static int single_pass_units_writer_receivers_remove(struct pass_units *units)
{
    uint32_t since = single_pass_door_time_read();
    while (!single_pass_door_writer_receivers_remove())
        if (single_pass_door_time_read() - since >= EVENT_WAIT_US)
            return single_pass_units_events_end(units, 1u << WRITER_EVENT_END | 1u << WRITER_EVENT_STOPPED);
    units->receivers &= ~OF_WRITER;
    return 1;
}

/* First the writer's, then the reader's, that of a reader that stays open left out. That of the counter stays. @return 0: one has to stay for now */
static int single_pass_units_receivers_remove(struct pass_units *units, uint32_t open)
{
    if (units->receivers & OF_WRITER && !single_pass_units_writer_receivers_remove(units))
        return 0;
    if (!(open & PASS_OPEN_READER))
        return 1;
    if (units->receivers & 1u << PASS_RECEIVER_READER_END) {
        if (!single_pass_door_reader_receiver_remove())
            return 0;
        units->receivers &= ~(1u << PASS_RECEIVER_READER_END);
    }
    units->receivers &= ~(1u << PASS_RECEIVER_READER_ANSWER);  /* it went with the answer */
    return 1;
}

/* What the next user of counter and writer must not find. @pre both have no source; without a clock a unit is left alone */
static void single_pass_units_numbers_restore(struct pass_units *units, uint32_t open)
{
    static const uint32_t no_way[3];
    if (!units->numbers)
        return;
    if (open & units->clocks & PASS_OPEN_COUNTER) {
        struct pass_colours colours;
        single_pass_plan_canon_colours_fill(&colours);
        single_pass_units_colours_write(&colours);
    }
    if (open & units->clocks & PASS_OPEN_WRITER && units->words.counter.type == COUNTER_TYPE_VECTORSCOPE)
        single_pass_units_block_ways_write(no_way);
}

/* Control, pulse and clock of one unit, last of all */
static void single_pass_units_unit_close(struct pass_units *units, const struct pass_unit *unit)
{
    single_pass_units_control_set(unit->control, UNIT_CONTROL_CLOSED);
    single_pass_units_put(unit->pulse, UNIT_PULSE);
    single_pass_units_put(unit->clock, 0u);
    units->clocks &= ~unit->part;
}

/* Resets of what is open and still has a clock; port first, as the picture flows */
static void single_pass_units_resets_write(const struct pass_units *units, uint32_t open)
{
    if (open & PASS_OPEN_PORT) {
        if (units->started)
            single_pass_units_put(PORT_PULSE, UNIT_PULSE);
        single_pass_units_port_reset();
    }
    for (const struct pass_unit *unit = all_units; unit < all_units + PASS_UNITS_COUNT; unit++)
        if (open & units->clocks & unit->part)
            single_pass_units_unit_reset(unit, RESET_WRITES);
}

uint32_t single_pass_units_receivers_gone_find(const struct pass_units *units, uint32_t open)
{
    uint32_t answer = units->asked & open & PASS_OPEN_READER ? 1u << PASS_RECEIVER_READER_ANSWER : 0u;
    return 1u << PASS_RECEIVER_READER_END | answer;
}

int single_pass_units_close(struct pass_units *units, uint32_t open)
{
    /* A reader that came to its end by itself owes Canon's own work after an end. One that was asked to stop does not */
    if (units->started && !(units->asked & PASS_OPEN_READER) && open & PASS_OPEN_READER && units->receivers & 1u << PASS_RECEIVER_READER_END)
        single_pass_door_reader_end_finish();
    /* Resets first, so that nothing runs and no new event can come; then the receivers out; then the sources; the clocks last of all. When a receiver has to
     * stay, the rest stays as it is, and the next call goes on here: each of these writes may be done twice */
    single_pass_units_resets_write(units, open);
    if (open & PASS_OPEN_RECEIVERS && !single_pass_units_receivers_remove(units, open))
        return 0;
    single_pass_units_supply_end(units, open);
    single_pass_units_numbers_restore(units, open);
    if (open & PASS_OPEN_PORT)
        single_pass_units_control_set(PORT_UNIT_CONTROL, UNIT_CONTROL_CLOSED);
    if (open & PASS_OPEN_READER)
        single_pass_door_reader_close();
    for (const struct pass_unit *unit = all_units; unit < all_units + PASS_UNITS_COUNT; unit++)
        if (open & units->clocks & unit->part)
            single_pass_units_unit_close(units, unit);
    return 1;
}

/* Clock and source of each unit, as a look has them */
struct pass_unit_seen {
    uint32_t clock, source;
};

/* The words of one unit, for loops over all four */
static struct pass_unit_seen single_pass_units_seen_find(const struct pass_look *look, uint32_t unit)
{
    const struct pass_unit_seen seen[PASS_UNITS_COUNT] = {
        {look->registers.cutter_clock, look->registers.cutter_source}, {look->registers.scaler_clock, look->registers.scaler_source},
        {look->registers.counter_clock, look->registers.counter_source}, {look->registers.writer_clock, look->registers.writer_source}
    };
    return seen[unit];
}

/* Is a receiver at the writer that is not ours? */
static int single_pass_units_has_writer_other(const struct pass_look *look)
{
    uint32_t ours = 0u;
    if (look->own.receivers & 1u << PASS_RECEIVER_WRITER_END)
        ours |= 1u << WRITER_EVENT_END;
    if (look->own.receivers & 1u << PASS_RECEIVER_WRITER_ANSWER)
        ours |= 1u << WRITER_EVENT_STOPPED;
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++)
        if (look->writer.receivers[event] && !(ours & 1u << event))
            return 1;
    return 0;
}

/* Does somebody else listen at the reader? Its place may be empty, or hold Canon's function that does nothing */
static int single_pass_units_has_reader_other(const struct pass_look *look)
{
    uint32_t end = look->reader.end_receiver, stop = look->reader.stop_receiver, ours = look->own.receivers;
    return (!(ours & 1u << PASS_RECEIVER_READER_END) && end && end != READER_NOBODY) ||
           (!(ours & 1u << PASS_RECEIVER_READER_ANSWER) && stop && stop != READER_NOBODY);
}

/* Is the work of the writer over, so that no event of it can come any more? Before the start it had none */
static int single_pass_units_is_writer_done(const struct pass_units *units)
{
    return !units->started || single_pass_units_has_come(units, PASS_RECEIVER_WRITER_END) || units->question == PASS_QUESTION_ANSWERED;
}

/* Which receivers of ours must stand in this look? That of the reader's stop is good for one answer: Canon's handler calls it and then empties the
 * place, so an empty place always means that the answer is counted already. Those of a writer without a source are needed only while it may still work */
static uint32_t single_pass_units_receivers_wanted_find(const struct pass_units *units, const struct pass_look *look, int held)
{
    uint32_t wanted = units->receivers;
    if (single_pass_units_has_come(units, PASS_RECEIVER_READER_ANSWER))
        wanted &= ~(1u << PASS_RECEIVER_READER_ANSWER);
    if (held && !look->registers.writer_source && single_pass_units_is_writer_done(units))
        wanted &= ~OF_WRITER;
    return wanted;
}

/* Is every receiver of ours there that has to be, and nobody else's? */
static int single_pass_units_are_receivers_ours(const struct pass_units *units, const struct pass_look *look, uint32_t open, int held)
{
    uint32_t wanted = single_pass_units_receivers_wanted_find(units, look, held);
    if ((look->own.receivers & wanted) != wanted)
        return 0;
    if (open & PASS_OPEN_WRITER && single_pass_units_has_writer_other(look))
        return 0;
    return !(open & PASS_OPEN_READER) || !single_pass_units_has_reader_other(look);
}

/* A unit with a clock and without a source: has somebody else opened it meanwhile? Then another word of it has changed too: one of our numbers, or
 * before they were written its control. @return 1: all is as we left it */
static int single_pass_units_is_left_ours(const struct pass_units *units, const struct pass_look *look, uint32_t unit)
{
    const uint32_t controls[PASS_UNITS_COUNT] = {look->registers.cutter_control, look->registers.scaler_control, look->registers.counter_control,
                                                 look->registers.writer_control};
    const uint32_t numbers[PASS_UNITS_COUNT] = {look->registers.cutter_size, look->registers.scaler_last_column, look->registers.counter_factor,
                                                look->registers.writer_address};
    if (!units->numbers)
        return (controls[unit] & UNIT_CONTROL_BITS) == UNIT_CONTROL_RUNS;
    const uint32_t wanted[PASS_UNITS_COUNT] = {units->words.cutter.size, units->words.scaler.last_column,
                                               units->words.counter.colours.to_rgb->factor[0][2], units->words.writer.start};
    return numbers[unit] == wanted[unit];
}

/* Clock and source of one open unit. @param held 1: a source that is gone does no harm any more */
static int single_pass_units_is_unit_ours(const struct pass_units *units, const struct pass_look *look, uint32_t unit, int held)
{
    struct pass_unit_seen seen = single_pass_units_seen_find(look, unit);
    uint32_t clock = !!(units->clocks & all_units[unit].part);
    if (seen.clock != clock)
        return 0;
    if (held && clock && !seen.source)
        return single_pass_units_is_left_ours(units, look, unit);
    return seen.source == units->sources[unit];
}

/* Both questions of the header: are all open parts as we left them? */
static int single_pass_units_compare(const struct pass_units *units, const struct pass_look *look, uint32_t open, int held)
{
    if (!(open & PASS_OPEN_HARDWARE))
        return 1;
    if (!look->registers.taken || (open & PASS_OPEN_PORT && look->registers.port_selector != units->selector))
        return 0;
    for (uint32_t unit = 0; unit < PASS_UNITS_COUNT; unit++)
        if (open & all_units[unit].part && !single_pass_units_is_unit_ours(units, look, unit, held))
            return 0;
    /* Where the map goes and how wide the picture is, as we wrote them: another number says that somebody has opened the unit anew */
    if (units->numbers && open & units->clocks & PASS_OPEN_WRITER && look->registers.writer_address != units->words.writer.start)
        return 0;
    if (units->numbers && open & units->clocks & PASS_OPEN_SCALER && look->registers.scaler_last_column != units->words.scaler.last_column)
        return 0;
    return single_pass_units_are_receivers_ours(units, look, open, held);
}

int single_pass_units_are_ours(const struct pass_units *units, const struct pass_look *look, uint32_t open)
{
    return single_pass_units_compare(units, look, open, 0);
}

int single_pass_units_may_close(const struct pass_units *units, const struct pass_look *look, uint32_t open)
{
    return single_pass_units_compare(units, look, open, 1);
}

/* Nobody's receiver there, and the reader does nothing */
static int single_pass_units_is_reader_idle(const struct pass_look *look)
{
    uint32_t receiver = look->reader.end_receiver;
    return (!receiver || receiver == READER_NOBODY) && !look->reader.hold && !look->registers.reader_status &&
           !look->registers.reader_enable;
}

/* A receiver of ours that somebody has taken out does not come back. It is expected no more when its part is closed too */
static void single_pass_units_receivers_forget(struct pass_units *units, uint32_t in, uint32_t open)
{
    uint32_t gone = units->receivers & ~in;
    if (open & PASS_OPEN_WRITER)
        gone &= ~OF_WRITER;
    if (open & PASS_OPEN_READER)
        gone &= ~(1u << PASS_RECEIVER_READER_END | 1u << PASS_RECEIVER_READER_ANSWER);
    if (open & PASS_OPEN_COUNTER)
        gone &= ~(1u << PASS_RECEIVER_COUNTER_EMPTY);
    units->receivers &= ~gone;
}

uint32_t single_pass_units_closed_find(struct pass_units *units, const struct pass_look *look, uint32_t open)
{
    const uint32_t of_reader = 1u << PASS_RECEIVER_READER_END;
    uint32_t closed = 0u, in = look->own.receivers;
    if (!look->registers.taken)
        return 0u;                        /* the registers were not read, so nothing is proven */
    /* A unit without a source and without a clock is closed, whoever has closed it */
    for (uint32_t unit = 0; unit < PASS_UNITS_COUNT; unit++) {
        struct pass_unit_seen seen = single_pass_units_seen_find(look, unit);
        if (!seen.source && !seen.clock)
            closed |= all_units[unit].part;
    }
    /* Our own receivers there are an entry of their own in the list: we take them out also when Canon has switched the unit off */
    if (single_pass_units_has_writer_other(look))
        closed &= ~(uint32_t)PASS_OPEN_WRITER;
    if (!look->registers.port_selector && (look->registers.port_control & UNIT_CONTROL_BITS) == UNIT_CONTROL_CLOSED)
        closed |= PASS_OPEN_PORT;
    if (!(in & (OF_WRITER | of_reader)))
        closed |= PASS_OPEN_RECEIVERS;
    /* A reader that was only opened looks like one at rest: it counts as closed only when somebody has taken our receiver out */
    if (units->receivers & of_reader && !(in & of_reader) && single_pass_units_is_reader_idle(look))
        closed |= PASS_OPEN_READER;
    single_pass_units_receivers_forget(units, in, open & ~closed);
    return closed & open;
}
