/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Hardware driver. single_pass_read_driver.c: where each word of a look stands, see single_pass_read.h.
 *
 * Reads only. The words are read one after the other while Canon works on, so two of them can be of different moments: that is why a start looks twice and
 * compares. A pointer of Canon's is checked before anything behind it is read. The registers of the units come last, and only when the memory has said
 * that the units have power.
 */
#include <stddef.h>
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_read.h"

#define OWN_REGIONS_LAST 34u              /* of the shared regions the first four, 31 to 34, are our own area */

/* A word of Canon's that has only one byte */
static uint32_t single_pass_read_byte_read(uint32_t address)
{
    /* The whole word that it lies in, then the byte: the lowest address is the lowest byte */
    return WORD(address & ~3u) >> 8u * (address & 3u) & 0xFFu;
}

/* A word behind a pointer of Canon's. @return 0 when the pointer is no address in RAM */
static uint32_t single_pass_read_word_behind(uint32_t pointer, uint32_t offset)
{
    uint32_t base = WORD(pointer);
    return single_pass_is_ram(base, offset + 4u) ? WORD(base + offset) : 0u;
}

struct pass_interrupt single_pass_read_interrupt_find(uint32_t number)
{
    uint32_t owners = WORD(INTERRUPT_OWNERS + 4u * (number / 16u));          /* two bits for each interrupt, one for each core */
    return (struct pass_interrupt){.handler = WORD(INTERRUPTS + 8u * number), .cores = owners >> 2u * (number % 16u) & 3u};
}

/* Address of the record of the newest whole picture. @return 0: none */
static uint32_t single_pass_read_record_find(void)
{
    uint32_t context = WORD(LIVE_PICTURE_CONTEXT);
    if (!single_pass_is_ram(context, LIVE_PICTURE_NEXT + 4u))
        return 0u;
    uint32_t next = WORD(context + LIVE_PICTURE_NEXT) >> 16u & 0xFFu;
    if (next >= LIVE_PICTURE_BUFFERS)
        return 0u;
    /* Canon's word names the buffer that is filled next. The one directly before it may not be whole yet, so the newest that surely is lies two before */
    uint32_t newest = (next + LIVE_PICTURE_BUFFERS - 2u) % LIVE_PICTURE_BUFFERS;
    return context + LIVE_PICTURE_RECORDS + newest * (uint32_t)sizeof(struct live_picture_record);
}

/* One word of the record. member: its offset */
static uint32_t single_pass_read_record_read(uint32_t record, uint32_t member)
{
    return record ? WORD(record + member) : 0u;
}

int single_pass_read_picture_find(struct pass_picture *picture)
{
    uint32_t record = single_pass_read_record_find();
    uint32_t low = single_pass_read_record_read(record, offsetof(struct live_picture_record, address_low));
    uint32_t high = single_pass_read_record_read(record, offsetof(struct live_picture_record, address_high));
    *picture = (struct pass_picture){
        .address = (uint64_t)high << 32 | low,
        .frame = single_pass_read_record_read(record, offsetof(struct live_picture_record, frame)),
        .lines = single_pass_read_record_read(record, offsetof(struct live_picture_record, lines))
    };
    return single_pass_read_record_read(record, offsetof(struct live_picture_record, whole)) == 1u &&
           single_pass_read_record_read(record, offsetof(struct live_picture_record, width)) == LIVE_PICTURE_WIDTH &&
           single_pass_read_record_read(record, offsetof(struct live_picture_record, width_again)) == LIVE_PICTURE_WIDTH;
}

/* What kind of live view runs */
static void single_pass_read_view_fill(struct pass_look *look)
{
    look->live_view.movie = single_pass_read_word_behind(GUI_SETTINGS_POINTER, GUI_STATE_MOVIE_SELECT);
    look->live_view.state = single_pass_read_word_behind(CONDUCTOR_POINTER, CONDUCTOR_SHOOTING_TYPE);
    look->live_view.pictures = WORD(LIVE_FRAME_COUNT);
    look->view.drive_mode = WORD(LIVE_DRIVE_MODE);
    look->view.recording = WORD(RECORDER_STATE);
    look->view.lines = single_pass_read_record_read(single_pass_read_record_find(), offsetof(struct live_picture_record, lines));
}

/* Who uses the memory that we would borrow. Our own area is not counted while it is ours */
static void single_pass_read_regions_fill(struct pass_look *look, uint32_t own_area)
{
    static const uint32_t regions[] = MEMORY_AREA_REGIONS; /* whole words: the start of the camera can put another number into them */
    for (uint32_t i = 0; i < sizeof regions / sizeof regions[0]; i++) {
        uint32_t region = regions[i], own = own_area && region <= OWN_REGIONS_LAST;
        /* One bit for each region: in use. And a word for each region: does somebody wait for it? */
        look->memory.regions_in_use += !own && WORD(MEMORY_REGIONS_IN_USE + 4u * (region / 32u)) >> region % 32u & 1u;
        look->memory.waiting += single_pass_read_word_behind(MEMORY_WAITING_POINTER, 4u * region) != 0u;
    }
}

void single_pass_read_rights_fill(struct pass_look *look)
{
    look->power_off = WORD(POWER_OFF_STATE);
    look->memory.configuration = WORD(MEMORY_CONFIG);
    look->memory.configuration_second = WORD(MEMORY_CONFIG_SECOND);
    look->memory.list_loaded = single_pass_read_byte_read(MEMORY_LIST_LOADED);
    look->memory.right_reader = single_pass_read_byte_read(MEMORY_RIGHT_READER);
    look->memory.right_live_reader = single_pass_read_byte_read(MEMORY_RIGHT_LIVE_READER);
    look->memory.right_writer = single_pass_read_byte_read(MEMORY_RIGHT_WRITER);
    look->memory.right_copy_own = single_pass_read_byte_read(MEMORY_RIGHT_COPY_OWN);
    look->memory.right_copy_picture = single_pass_read_byte_read(MEMORY_RIGHT_COPY_PICTURE);
}

/* Configuration, rights and the display */
static void single_pass_read_memory_fill(struct pass_look *look, uint32_t own_area)
{
    single_pass_read_rights_fill(look);
    look->memory.semaphore = WORD(MEMORY_SEMAPHORE);
    look->memory.display = WORD(DISPLAY_TYPE);
    look->memory.display_flags = WORD(DISPLAY_AREAS_USED);
    single_pass_read_regions_fill(look, own_area);
}

/* How many channels have the partner of our reader. Good is 1, our reader itself */
static uint32_t single_pass_read_partner_channels_count(void)
{
    uint32_t found = 0u;
    for (uint32_t channel = 0; channel < READER_CHANNELS; channel++)
        found += WORD(READER_PARTNERS + 4u * channel) == READER_PARTNER_VALUE;
    return found;
}

/* Canon's books on our reader. @param partner_channels counted a moment ago, 0: count them now. The word of our own reader is read in any case */
static void single_pass_read_reader_fill(struct pass_look *look, uint32_t partner_channels)
{
    look->reader.hold = WORD(READER_HOLD);
    look->reader.end_receiver = WORD(READER_END_RECEIVER);
    look->reader.end_argument = WORD(READER_END_RECEIVER + 4u);
    look->reader.stop_receiver = WORD(READER_STOP_RECEIVER);
    look->reader.stop_argument = WORD(READER_STOP_RECEIVER + 4u);
    look->reader.partner = WORD(READER_PARTNER);
    look->reader.partner_channels = partner_channels ? partner_channels : single_pass_read_partner_channels_count();
    look->reader.interrupt = single_pass_read_interrupt_find(INTERRUPT_READER);
    look->reader.interrupt_argument = WORD(INTERRUPTS + 8u * INTERRUPT_READER + 4u);
}

/* Canon's own way of the live picture */
static void single_pass_read_path_fill(struct pass_look *look)
{
    /* The pointer itself is compared later: another entry is another live view. One that leads nowhere counts as none */
    uint32_t entry = WORD(LIVE_PATH_ENTRY);
    look->live_path.entry = single_pass_is_ram(entry, LIVE_PATH_ENTRY_STATE + 4u) ? entry : 0u;
    look->live_path.entry_state = single_pass_read_word_behind(LIVE_PATH_ENTRY, LIVE_PATH_ENTRY_STATE);
    look->live_path.number = WORD(LIVE_PATH_NUMBER);
    look->live_path.flags = WORD(LIVE_PATH_FLAGS);
    look->live_path.ending = WORD(LIVE_PATH_ENDING);
    look->live_path.sign_2 = WORD(LIVE_PATH_SIGN_2);
    look->live_path.sign_1 = WORD(LIVE_PATH_SIGN_1);
    look->live_path.sign_1_again = WORD(LIVE_PATH_SIGN_1_AGAIN);
    look->outputs.units_in_use = WORD(LIVE_UNITS_USED);
    look->outputs.resize_mode = WORD(LIVE_OUTPUTS_MODE);
    look->outputs.parts = WORD(LIVE_TWO_OUTPUTS_PARTS);
    look->outputs.place = WORD(LIVE_OUTPUT_PLACE);
    look->outputs.one = WORD(LIVE_ONE_OUTPUT);
    look->outputs.one_zero = WORD(LIVE_ONE_OUTPUT_ZERO);
    look->outputs.one_zero_second = WORD(LIVE_ONE_OUTPUT_ZERO_SECOND);
    look->outputs.port_mode = WORD(PORTS_MODE);
    look->live_reader_receiver = WORD(READER_LIVE_END_RECEIVER);
}

/* Who keeps the units on */
static void single_pass_read_users_fill(struct pass_look *look)
{
    for (uint32_t unit = 0; unit < ENGINE_UNITS; unit++)
        look->users[unit] = WORD(ENGINE_USERS + 4u * unit);
}

/* Who waits for writer and counter, and who keeps the units on */
static void single_pass_read_units_fill(struct pass_look *look)
{
    look->writer.interrupt = single_pass_read_interrupt_find(INTERRUPT_WRITER);
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++)
        look->writer.receivers[event] = WORD(WRITER_RECEIVERS + 4u * event);
    look->writer.colour_job[0] = WORD(COLOUR_JOBS);
    look->writer.colour_job[1] = WORD(COLOUR_JOBS + 4u);
    look->counter.interrupt = single_pass_read_interrupt_find(INTERRUPT_COUNTER);
    look->counter.receiver = WORD(COUNTER_RECEIVER_IN);
    look->counter.argument = WORD(COUNTER_RECEIVER_ARGUMENT);
    look->counter.canon_waits = WORD(COUNTER_RECEIVER_CANONS_ARGUMENT);
    single_pass_read_users_fill(look);
}

/* In which places our receiver stands. @pre the receivers of reader, writer and counter are filled */
static uint32_t single_pass_read_own_receivers_find(const struct pass_look *look, uint32_t receiver)
{
    uint32_t end = look->writer.receivers[WRITER_EVENT_END] == receiver, stopped = look->writer.receivers[WRITER_EVENT_STOPPED] == receiver;
    uint32_t reader_end = look->reader.end_receiver == receiver && look->reader.end_argument == PASS_RECEIVER_READER_END;
    uint32_t reader_answer = look->reader.stop_receiver == receiver && look->reader.stop_argument == PASS_RECEIVER_READER_ANSWER;
    uint32_t counter = look->counter.receiver == receiver && look->counter.argument == PASS_RECEIVER_COUNTER_EMPTY;
    return end << PASS_RECEIVER_WRITER_END | stopped << PASS_RECEIVER_WRITER_ANSWER | reader_end << PASS_RECEIVER_READER_END |
           reader_answer << PASS_RECEIVER_READER_ANSWER | counter << PASS_RECEIVER_COUNTER_EMPTY;
}

/* A register inside of a unit's block. @return 0 while the unit has no clock */
static uint32_t single_pass_read_unit_read(uint32_t clock, uint32_t address)
{
    return clock & 1u ? WORD(address) : 0u;
}

/* What was left behind in a unit that has a clock but no source. @return 0 in any other state */
static uint32_t single_pass_read_left_read(uint32_t clock, uint32_t source, uint32_t address)
{
    return source ? 0u : single_pass_read_unit_read(clock, address);
}

/* The words that say whether a unit without a source is still ours. @pre clocks and sources are filled */
static void single_pass_read_left_fill(struct pass_look *look)
{
    uint32_t cutter = look->registers.cutter_clock, scaler = look->registers.scaler_clock, counter = look->registers.counter_clock;
    look->registers.cutter_control = single_pass_read_left_read(cutter, look->registers.cutter_source, CUTTER_CONTROL);
    look->registers.scaler_control = single_pass_read_left_read(scaler, look->registers.scaler_source, SCALER_CONTROL);
    look->registers.counter_control = single_pass_read_left_read(counter, look->registers.counter_source, COUNTER_CONTROL);
    look->registers.cutter_size = single_pass_read_left_read(cutter, look->registers.cutter_source, CUTTER_SIZE);
    look->registers.counter_factor = single_pass_read_left_read(counter, look->registers.counter_source, COUNTER_TO_RGB + 8u);
}

/* @pre single_pass_look_may_read_registers() has said yes */
static void single_pass_read_registers_fill(struct pass_look *look)
{
    look->registers.taken = 1u;           /* the difference between a register that holds 0 and one that was not read */
    look->registers.reader_status = WORD(READER_STATUS);
    look->registers.reader_enable = WORD(READER_ENABLE);
    look->registers.reader_picture_end = WORD(READER_PICTURE_END);
    look->registers.reader_sign = WORD(READER_SIGN);
    look->registers.port_selector = WORD(PORT_SELECTOR);
    look->registers.port_selector_beside = WORD(PORT_SELECTOR_BESIDE);
    look->registers.port_control = WORD(PORT_UNIT_CONTROL);
    look->registers.port_trigger = WORD(PORT_TRIGGER);
    look->registers.live_selector = WORD(LIVE_PORT_SELECTOR);
    look->registers.writer_clock = WORD(WRITER_CLOCK);
    look->registers.writer_control = WORD(WRITER_CONTROL);
    look->registers.writer_source = WORD(WRITER_SOURCE);
    look->registers.writer_events = WORD(WRITER_EVENTS);
    look->registers.cutter_source = WORD(CUTTER_SOURCE);
    look->registers.scaler_source = WORD(SCALER_SOURCE);
    look->registers.counter_source = WORD(COUNTER_SOURCE);
    look->registers.counter_input_mode = WORD(COUNTER_INPUT_MODE);
    look->registers.cutter_clock = WORD(CUTTER_CLOCK);
    look->registers.scaler_clock = WORD(SCALER_CLOCK);
    look->registers.counter_clock = WORD(COUNTER_CLOCK);
    /* These lie inside of a unit's block and may be read only while it has a clock */
    look->registers.writer_address = single_pass_read_unit_read(look->registers.writer_clock, WRITER_ADDRESS);
    look->registers.scaler_last_column = single_pass_read_unit_read(look->registers.scaler_clock, SCALER_LAST_COLUMN);
    single_pass_read_left_fill(look);
}

void single_pass_read_look_fill(struct pass_look *look, const struct pass_own *own)
{
    single_pass_words_clear(look, sizeof *look);    /* registers that may not be read stay 0 */
    look->own_power = own->power;
    single_pass_read_view_fill(look);
    single_pass_read_memory_fill(look, own->area);
    single_pass_read_reader_fill(look, own->partner_channels);
    single_pass_read_path_fill(look);
    single_pass_read_units_fill(look);
    look->own.receivers = single_pass_read_own_receivers_find(look, own->receiver);
    look->own.ends = own->ends;
}

void single_pass_read_registers_add(struct pass_look *look)
{
    look->power_off = WORD(POWER_OFF_STATE);
    single_pass_read_users_fill(look);
    if (single_pass_look_may_read_registers(look))
        single_pass_read_registers_fill(look);
}
