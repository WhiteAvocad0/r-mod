/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Only calculation. single_pass_look.c: may we count a picture now, see single_pass_look.h.
 *
 * Most conditions say "this word, or these bits of it, must have this value": they stand in two lists, one for words in memory and one for registers.
 * The few with a choice are functions.
 *
 * Nothing is read from the camera here: a look is a copy of all words (single_pass_read_driver.c), and it is only judged. The first condition
 * that is broken is the answer, with the place of the word, so that a log can say what stood there. A word that we do not understand counts as a no. */
#include <stddef.h>
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_look.h"
#include "single_pass_door.h"                    /* only the numbers of our receivers */

#define PLACE(field) offsetof(struct pass_look, field)          /* a macro, because a field is no value that a function could take */
#define ALL_BITS 0xFFFFFFFFu
#define PICTURES_WANTED 2u                /* new ones between the two looks */

_Static_assert(sizeof(struct pass_look) % sizeof(uint32_t) == 0u && sizeof(struct pass_look) < 0x10000u, "words only, a place fits into 16 bits");

struct pass_rule {
    uint16_t place, why;                  /* why: enum pass_why */
    uint32_t bits, wanted;
};

static const struct pass_rule memory_rules[] = {
    {PLACE(power_off), PASS_WHY_POWER_OFF, ALL_BITS, 0u},
    {PLACE(live_view.movie), PASS_WHY_NO_LIVE_VIEW, ALL_BITS, 1u},
    {PLACE(memory.configuration), PASS_WHY_MEMORY, ALL_BITS, MEMORY_MOVIE},
    {PLACE(memory.configuration_second), PASS_WHY_MEMORY, ALL_BITS, MEMORY_MOVIE},
    {PLACE(memory.list_loaded), PASS_WHY_MEMORY, ALL_BITS, 1u},
    {PLACE(memory.right_reader), PASS_WHY_MEMORY, ALL_BITS, 1u},
    {PLACE(memory.right_live_reader), PASS_WHY_MEMORY, ALL_BITS, 1u},           /* not used by us; without it this is not the list of live view */
    {PLACE(memory.right_writer), PASS_WHY_MEMORY, ALL_BITS, 1u},
    {PLACE(memory.right_copy_own), PASS_WHY_MEMORY, ALL_BITS, 1u},
    {PLACE(memory.right_copy_picture), PASS_WHY_MEMORY, ALL_BITS, 1u},
    {PLACE(memory.regions_in_use), PASS_WHY_AREA, ALL_BITS, 0u},
    {PLACE(memory.waiting), PASS_WHY_AREA, ALL_BITS, 0u},
    {PLACE(memory.display_flags), PASS_WHY_HDMI, DISPLAY_FLAG_HDMI, 0u},
    {PLACE(reader.hold), PASS_WHY_READER, ALL_BITS, 0u},
    {PLACE(reader.end_argument), PASS_WHY_READER, ALL_BITS, 0u},
    {PLACE(reader.partner), PASS_WHY_READER, ALL_BITS, READER_PARTNER_VALUE},
    {PLACE(reader.partner_channels), PASS_WHY_READER, ALL_BITS, 1u},             /* two channels with one partner would stop each other */
    {PLACE(reader.interrupt.cores), PASS_WHY_INTERRUPT, ALL_BITS, 0u},
    {PLACE(reader.interrupt.handler), PASS_WHY_INTERRUPT, ALL_BITS, 0u},
    {PLACE(live_path.entry_state), PASS_WHY_LIVE_PATH, ALL_BITS, LIVE_PATH_ENTRY_RUNS},
    {PLACE(live_path.flags), PASS_WHY_LIVE_PATH, 1u, 1u},
    {PLACE(live_path.ending), PASS_WHY_LIVE_PATH, ALL_BITS, 0u},
    {PLACE(live_path.sign_2), PASS_WHY_LIVE_PATH, ALL_BITS, 2u},
    {PLACE(live_path.sign_1), PASS_WHY_LIVE_PATH, ALL_BITS, 1u},
    {PLACE(live_path.sign_1_again), PASS_WHY_LIVE_PATH, ALL_BITS, 1u},
    {PLACE(outputs.units_in_use), PASS_WHY_CANON_WAVEFORM, LIVE_UNITS_WAVEFORM, 0u},
    {PLACE(outputs.place), PASS_WHY_OUTPUTS, ALL_BITS, LIVE_OUTPUT_PLACE_VALUE},
    {PLACE(live_reader_receiver), PASS_WHY_LIVE_READER, ALL_BITS, READER_LIVE_END_FUNCTION},
    {PLACE(writer.colour_job[0]), PASS_WHY_WRITER, ALL_BITS, 0u},
    {PLACE(writer.colour_job[1]), PASS_WHY_WRITER, ALL_BITS, 0u}
};

static const struct pass_rule register_rules[] = {
    {PLACE(registers.taken), PASS_WHY_UNPOWERED, ALL_BITS, 1u},
    {PLACE(registers.reader_status), PASS_WHY_READER, ALL_BITS, 0u},
    {PLACE(registers.reader_enable), PASS_WHY_READER, ALL_BITS, 0u},
    {PLACE(registers.reader_sign), PASS_WHY_READER, ~READER_SIGN_BITS, 0u},
    {PLACE(registers.port_selector), PASS_WHY_PORT, ALL_BITS, 0u},
    {PLACE(registers.port_selector_beside), PASS_WHY_PORT, ALL_BITS, 0u},
    {PLACE(registers.port_control), PASS_WHY_PORT, ALL_BITS, UNIT_CONTROL_CLOSED},
    {PLACE(registers.port_trigger), PASS_WHY_PORT, ALL_BITS, 0u},
    {PLACE(registers.live_selector), PASS_WHY_PORT, ALL_BITS, LIVE_PORT_SELECTOR_LIVE_VIEW},
    {PLACE(registers.writer_clock), PASS_WHY_WRITER, ALL_BITS, 0u},
    {PLACE(registers.writer_control), PASS_WHY_WRITER, ALL_BITS, UNIT_CONTROL_CLOSED},
    {PLACE(registers.writer_source), PASS_WHY_WRITER, ALL_BITS, 0u},
    {PLACE(registers.writer_events), PASS_WHY_WRITER, WRITER_EVENT_BITS, 0u},
    {PLACE(registers.cutter_source), PASS_WHY_UNITS, ALL_BITS, 0u},
    {PLACE(registers.scaler_source), PASS_WHY_UNITS, ALL_BITS, 0u},
    {PLACE(registers.counter_source), PASS_WHY_UNITS, ALL_BITS, 0u},
    {PLACE(registers.counter_input_mode), PASS_WHY_UNITS, ALL_BITS, 0u}
};

/* After our own close. The numbers in the units may be ours, nobody reads them */
static const struct pass_rule closed_rules[] = {
    {PLACE(registers.taken), PASS_WHY_UNPOWERED, ALL_BITS, 1u},
    {PLACE(reader.hold), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.reader_status), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.reader_enable), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.port_selector), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.port_control), PASS_WHY_NOT_CLOSED, UNIT_CONTROL_BITS, UNIT_CONTROL_CLOSED},
    {PLACE(registers.writer_events), PASS_WHY_NOT_CLOSED, WRITER_EVENT_BITS, 0u},
    {PLACE(registers.writer_control), PASS_WHY_NOT_CLOSED, UNIT_CONTROL_BITS, UNIT_CONTROL_CLOSED},
    {PLACE(registers.writer_source), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.cutter_source), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.scaler_source), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.counter_source), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.writer_clock), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.cutter_clock), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.scaler_clock), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u},
    {PLACE(registers.counter_clock), PASS_WHY_NOT_CLOSED, ALL_BITS, 0u}
};

static const uint8_t users_needed[ENGINE_UNITS] = ENGINE_USERS_LIVE_VIEW;
static const uint8_t users_own[ENGINE_UNITS] = ENGINE_USERS_OWN;

/* The word of a look at this place */
static uint32_t single_pass_look_word_read(const struct pass_look *look, uint32_t place)
{
    return ((const uint32_t *)look)[place / sizeof(uint32_t)];
}

/* Notes the word that did not fit. @return why, so that the caller can end with it */
static enum pass_why single_pass_look_misfit_write(struct pass_misfit *misfit, const struct pass_look *look, uint32_t place, uint32_t wanted,
                                                            enum pass_why why)
{
    *misfit = (struct pass_misfit){place, wanted, single_pass_look_word_read(look, place)};
    return why;
}

/* The first rule of a list that is broken */
static enum pass_why single_pass_look_rules_compare(const struct pass_look *look, const struct pass_rule *rules, uint32_t count,
                                                             struct pass_misfit *misfit)
{
    for (const struct pass_rule *rule = rules; rule < rules + count; rule++)
        if ((single_pass_look_word_read(look, rule->place) & rule->bits) != rule->wanted)
            return single_pass_look_misfit_write(misfit, look, rule->place, rule->wanted, (enum pass_why)rule->why);
    return PASS_FREE;
}

/* The rules about Canon's own words alone: reader, writer and interrupts may be ours at this moment */
static enum pass_why single_pass_look_canon_rules_compare(const struct pass_look *look, struct pass_misfit *misfit)
{
    enum pass_why why = PASS_FREE;
    for (uint32_t i = 0; i < sizeof memory_rules / sizeof memory_rules[0] && !why; i++)
        if (memory_rules[i].why != PASS_WHY_READER && memory_rules[i].why != PASS_WHY_WRITER && memory_rules[i].why != PASS_WHY_INTERRUPT)
            why = single_pass_look_rules_compare(look, &memory_rules[i], 1u, misfit);
    return why;
}

/* The words in memory where more than one value is good */
static enum pass_why single_pass_look_why_no_live_view(const struct pass_look *look, struct pass_misfit *misfit)
{
    if (look->live_view.state != LIVE_VIEW_STANDBY && look->live_view.state != LIVE_VIEW_CLIP)
        return single_pass_look_misfit_write(misfit, look, PLACE(live_view.state), LIVE_VIEW_STANDBY, PASS_WHY_NO_LIVE_VIEW);
    if (look->view.drive_mode == DRIVE_MODE_HDR || look->view.drive_mode == DRIVE_MODE_HDR_SECOND)
        return single_pass_look_misfit_write(misfit, look, PLACE(view.drive_mode), 0u, PASS_WHY_DRIVE_MODE);
    if (look->memory.display > DISPLAY_VIEWFINDER)
        return single_pass_look_misfit_write(misfit, look, PLACE(memory.display), 0u, PASS_WHY_HDMI);
    if (!look->memory.semaphore)
        return single_pass_look_misfit_write(misfit, look, PLACE(memory.semaphore), 1u, PASS_WHY_SEMAPHORE);
    if (!look->live_path.entry)
        return single_pass_look_misfit_write(misfit, look, PLACE(live_path.entry), 1u, PASS_WHY_LIVE_PATH);
    return PASS_FREE;
}

/* How many outputs has the live picture? Two in 8K and in 4K 100P and 120P. @return 1, 2, or 0: neither, somebody is changing it */
static uint32_t single_pass_look_outputs_count(const struct pass_look *look)
{
    if (look->outputs.one == 1u && !look->outputs.one_zero && !look->outputs.one_zero_second)
        return 1u;
    return look->outputs.one == 0u && look->outputs.resize_mode == LIVE_TWO_OUTPUTS_MODE && look->outputs.parts ? 2u : 0u;
}

/* Is the live picture on a way that we know, and does the port allow it? */
static enum pass_why single_pass_look_why_outputs(const struct pass_look *look, struct pass_misfit *misfit)
{
    uint32_t mode = look->outputs.port_mode;
    if (!single_pass_look_outputs_count(look))
        return single_pass_look_misfit_write(misfit, look, PLACE(outputs.one), 1u, PASS_WHY_OUTPUTS);
    /* Modes 0 and 3 of the port are always good, 1 and 2 only while no parts of a second output are in */
    if (mode != 0u && mode != 3u && (mode > 3u || look->outputs.parts))
        return single_pass_look_misfit_write(misfit, look, PLACE(outputs.port_mode), 0u, PASS_WHY_PORT);
    return PASS_FREE;
}

/* Is the interrupt nobody's (0), our core's with Canon's function (1), or neither (2)? One without the other is neither */
static uint32_t single_pass_look_interrupt_compare(const struct pass_interrupt *interrupt, uint32_t handler, uint32_t core)
{
    if (!interrupt->cores && !interrupt->handler)
        return 0u;
    return interrupt->cores == 1u << core && interrupt->handler == handler ? 1u : 2u;
}

enum pass_counter_state single_pass_look_counter_state_find(const struct pass_look *look, const struct pass_known *known)
{
    /* Four pictures: never used; ours; left by Canon's own waveform after its close; and anything else, which belongs to somebody */
    uint32_t interrupt = single_pass_look_interrupt_compare(&look->counter.interrupt, COUNTER_HANDLER, known->core);
    if (interrupt == 0u && !look->counter.receiver && !look->counter.argument)
        return PASS_COUNTER_OF_NOBODY;
    if (interrupt != 1u)
        return PASS_COUNTER_OF_OTHERS;
    if (look->counter.receiver == known->counter_receiver && look->counter.argument == known->counter_argument)
        return PASS_COUNTER_OF_OURS;
    if (look->counter.receiver == COUNTER_RECEIVER_CANONS && look->counter.argument == COUNTER_RECEIVER_CANONS_ARGUMENT && !look->counter.canon_waits)
        return PASS_COUNTER_LEFT_BY_CANON;
    return PASS_COUNTER_OF_OTHERS;
}

/* Who listens at the reader? Nobody: no receiver, or Canon's function that does nothing. The number of the channel may stay behind after any use. Our own
 * receiver of a stop may stand there still, when Canon has closed the reader before it answered: no service takes it out, and the next stop replaces it */
static enum pass_why single_pass_look_why_reader(const struct pass_look *look, struct pass_misfit *misfit)
{
    const uint32_t idle = READER_NOBODY;
    if (look->reader.end_receiver && look->reader.end_receiver != idle)
        return single_pass_look_misfit_write(misfit, look, PLACE(reader.end_receiver), idle, PASS_WHY_READER);
    if (!(look->own.receivers & 1u << PASS_RECEIVER_READER_ANSWER)) {
        if (look->reader.stop_receiver && look->reader.stop_receiver != idle)
            return single_pass_look_misfit_write(misfit, look, PLACE(reader.stop_receiver), idle, PASS_WHY_READER);
        if (look->reader.stop_argument)
            return single_pass_look_misfit_write(misfit, look, PLACE(reader.stop_argument), 0u, PASS_WHY_READER);
    }
    if (look->reader.interrupt_argument && look->reader.interrupt_argument != READER_CHANNEL)
        return single_pass_look_misfit_write(misfit, look, PLACE(reader.interrupt_argument), READER_CHANNEL, PASS_WHY_INTERRUPT);
    return PASS_FREE;
}

/* Does an interrupt belong to us or to nobody? place: that of its struct pass_interrupt */
static enum pass_why single_pass_look_why_interrupt(const struct pass_look *look, uint32_t place, uint32_t handler, uint32_t core,
                                                             struct pass_misfit *misfit)
{
    uint32_t cores_place = place + (uint32_t)offsetof(struct pass_interrupt, cores);
    const struct pass_interrupt interrupt = {.handler = single_pass_look_word_read(look, place),
                                             .cores = single_pass_look_word_read(look, cores_place)};
    if (single_pass_look_interrupt_compare(&interrupt, handler, core) <= 1u)
        return PASS_FREE;
    if (interrupt.handler != handler)
        return single_pass_look_misfit_write(misfit, look, place, handler, PASS_WHY_INTERRUPT);
    return single_pass_look_misfit_write(misfit, look, cores_place, 1u << core, PASS_WHY_INTERRUPT);
}

/* Do the interrupts of writer and counter belong to us or to nobody? */
static enum pass_why single_pass_look_why_interrupts(const struct pass_look *look, const struct pass_known *known, struct pass_misfit *misfit)
{
    enum pass_why why = single_pass_look_why_interrupt(look, PLACE(writer.interrupt), WRITER_HANDLER, known->core, misfit);
    return why ? why : single_pass_look_why_interrupt(look, PLACE(counter.interrupt), COUNTER_HANDLER, known->core, misfit);
}

/* Does nobody listen at the writer, and is the counter's receiver one that we know? */
static enum pass_why single_pass_look_why_receivers(const struct pass_look *look, const struct pass_known *known, struct pass_misfit *misfit)
{
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++)
        if (look->writer.receivers[event])
            return single_pass_look_misfit_write(misfit, look, (uint32_t)(PLACE(writer.receivers) + event * sizeof(uint32_t)), 0u,
                                                          PASS_WHY_WRITER);
    enum pass_why why = single_pass_look_why_interrupts(look, known, misfit);
    if (why)
        return why;
    if (single_pass_look_counter_state_find(look, known) == PASS_COUNTER_OF_OTHERS)
        return single_pass_look_misfit_write(misfit, look, PLACE(counter.receiver), known->counter_receiver, PASS_WHY_COUNTER_RECEIVER);
    return PASS_FREE;
}

/* Does a unit have too few users? More is fine, but above a limit the word is no count any more */
static enum pass_why single_pass_look_why_unit_unpowered(const struct pass_look *look, uint32_t unit, uint32_t least, struct pass_misfit *misfit)
{
    if (look->users[unit] >= least && look->users[unit] <= ENGINE_USERS_MOST)
        return PASS_FREE;
    return single_pass_look_misfit_write(misfit, look, (uint32_t)(PLACE(users) + unit * sizeof look->users[0]), least, PASS_WHY_UNPOWERED);
}

/* Does each unit have as many users as live view needs, and ours beside them while it is in? Only enough is asked for: Canon lets users in and out while
 * the live picture goes on (seen as a clip with two outputs began), so another number than before says nothing */
static enum pass_why single_pass_look_why_unpowered(const struct pass_look *look, struct pass_misfit *misfit)
{
    enum pass_why why = PASS_FREE;
    for (uint32_t unit = 0; unit < ENGINE_UNITS && !why; unit++)
        why = single_pass_look_why_unit_unpowered(look, unit, users_needed[unit] + users_own[unit] * look->own_power, misfit);
    return why;
}

/* While our own user is in, one user is enough to read and to close, and only the units of our own list are asked: all registers of a count lie in two of
 * them. Units 0 and 7 have no user in playback. To ask for them too would hold what a count has open, and with it Canon's memory, until the next live view */
static int single_pass_look_is_power_kept(const struct pass_look *look)
{
    struct pass_misfit misfit;
    enum pass_why why = PASS_FREE;
    for (uint32_t unit = 0; unit < ENGINE_UNITS && !why; unit++)
        if (users_own[unit])
            why = single_pass_look_why_unit_unpowered(look, unit, 1u, &misfit);
    return !why;
}

/* Does the reader still hold what our last count left? The sign may also be 0, from a count that ended before its format was set */
static enum pass_why single_pass_look_why_own_trace(const struct pass_look *look, const struct pass_known *known, struct pass_misfit *misfit)
{
    uint32_t sign = look->registers.reader_sign & READER_SIGN_BITS;
    if (!known->counted)
        return PASS_FREE;                 /* playback leaves other values there, they say nothing */
    if (look->registers.reader_picture_end != known->picture_end)
        return single_pass_look_misfit_write(misfit, look, PLACE(registers.reader_picture_end), known->picture_end, PASS_WHY_OWN_TRACE);
    if (sign && sign != known->sign)
        return single_pass_look_misfit_write(misfit, look, PLACE(registers.reader_sign), known->sign, PASS_WHY_OWN_TRACE);
    return PASS_FREE;
}

int single_pass_look_may_read_registers(const struct pass_look *look)
{
    /* A unit without a user loses its power, and reading a register of it would stop the processor. Canon may take its own user out at any moment, on the other
     * core too, so only ours keeps them on: without it no register is read, whatever the numbers say now */
    return look->own_power && single_pass_look_is_power_kept(look);
}

enum pass_why single_pass_look_why_memory_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit)
{
    *misfit = (struct pass_misfit){0};
    enum pass_why why = single_pass_look_rules_compare(now, memory_rules, sizeof memory_rules / sizeof memory_rules[0], misfit);
    why = why ? why : single_pass_look_why_no_live_view(now, misfit);
    why = why ? why : single_pass_look_why_outputs(now, misfit);
    why = why ? why : single_pass_look_why_reader(now, misfit);
    why = why ? why : single_pass_look_why_receivers(now, known, misfit);
    return why ? why : single_pass_look_why_unpowered(now, misfit);
}

enum pass_why single_pass_look_why_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit)
{
    /* Memory first, registers last, and the trace of our own at the end: the reason that is told is the one that says most */
    enum pass_why why = single_pass_look_why_memory_refused(now, known, misfit);
    why = why ? why : single_pass_look_rules_compare(now, register_rules, sizeof register_rules / sizeof register_rules[0], misfit);
    return why ? why : single_pass_look_why_own_trace(now, known, misfit);
}

/* Is it still the same live view? @param reader_open 1: the reader may be ours, then the picture it had last says nothing */
static enum pass_why single_pass_look_live_view_compare(const struct pass_look *now, const struct pass_look *before, uint32_t reader_open,
                                                                 struct pass_misfit *misfit)
{
    /* With two outputs also the words of the outputs: there they stand still as long as Canon does not rebuild the way */
    static const struct { uint16_t place, only_two_outputs; } same[] = {
        {PLACE(memory.semaphore), 0u}, {PLACE(live_path.entry), 0u}, {PLACE(live_path.number), 0u},
        {PLACE(view.drive_mode), 0u}, {PLACE(view.recording), 0u}, {PLACE(view.lines), 0u}, {PLACE(registers.reader_picture_end), 0u},
        {PLACE(outputs.one), 0u}, {PLACE(outputs.one_zero), 0u}, {PLACE(outputs.resize_mode), 1u}, {PLACE(outputs.parts), 1u}
    };
    uint32_t two_outputs = single_pass_look_outputs_count(now) == 2u;
    *misfit = (struct pass_misfit){0};
    for (uint32_t i = 0; i < sizeof same / sizeof same[0]; i++) {
        uint32_t wanted = single_pass_look_word_read(before, same[i].place);
        if (reader_open && same[i].place == PLACE(registers.reader_picture_end))
            continue;
        if ((two_outputs || !same[i].only_two_outputs) && single_pass_look_word_read(now, same[i].place) != wanted)
            return single_pass_look_misfit_write(misfit, now, same[i].place, wanted, PASS_WHY_CHANGED);
    }
    return PASS_FREE;
}

enum pass_why single_pass_look_why_changed(const struct pass_look *now, const struct pass_look *before, struct pass_misfit *misfit)
{
    return single_pass_look_live_view_compare(now, before, 0u, misfit);
}

enum pass_why single_pass_look_why_path_lost(const struct pass_look *now, const struct pass_look *before, struct pass_misfit *misfit)
{
    static const struct pass_rule live_port = {PLACE(registers.live_selector), PASS_WHY_PORT, ALL_BITS, LIVE_PORT_SELECTOR_LIVE_VIEW};
    *misfit = (struct pass_misfit){0};
    enum pass_why why = single_pass_look_canon_rules_compare(now, misfit);
    why = why ? why : single_pass_look_why_no_live_view(now, misfit);
    why = why ? why : single_pass_look_why_outputs(now, misfit);
    why = why ? why : single_pass_look_why_unpowered(now, misfit);
    why = why ? why : single_pass_look_rules_compare(now, &live_port, 1u, misfit);
    return why ? why : single_pass_look_live_view_compare(now, before, 1u, misfit);
}

int single_pass_look_may_copy(const struct pass_look *now)
{
    struct pass_misfit misfit;
    enum pass_why why = PASS_FREE;
    for (uint32_t i = 0; i < sizeof memory_rules / sizeof memory_rules[0] && !why; i++)
        if (memory_rules[i].why == PASS_WHY_POWER_OFF || memory_rules[i].why == PASS_WHY_MEMORY)
            why = single_pass_look_rules_compare(now, &memory_rules[i], 1u, &misfit);
    return !why;
}

enum pass_why single_pass_look_why_services_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit)
{
    static const struct pass_rule rules[] = {
        {PLACE(writer.colour_job[0]), PASS_WHY_WRITER, ALL_BITS, 0u}, {PLACE(writer.colour_job[1]), PASS_WHY_WRITER, ALL_BITS, 0u},
        {PLACE(reader.partner), PASS_WHY_READER, ALL_BITS, READER_PARTNER_VALUE}, {PLACE(reader.partner_channels), PASS_WHY_READER, ALL_BITS, 1u}
    };
    uint32_t cores = now->reader.interrupt.cores;
    *misfit = (struct pass_misfit){0};
    enum pass_why why = single_pass_look_rules_compare(now, rules, sizeof rules / sizeof rules[0], misfit);
    if (!why && cores && cores != 1u << known->core)
        why = single_pass_look_misfit_write(misfit, now, PLACE(reader.interrupt.cores), 1u << known->core, PASS_WHY_INTERRUPT);
    return why ? why : single_pass_look_why_interrupts(now, known, misfit);
}

int single_pass_look_is_counter_harmless(const struct pass_look *look, const struct pass_known *known)
{
    enum pass_counter_state state = single_pass_look_counter_state_find(look, known);
    return (state == PASS_COUNTER_OF_NOBODY || state == PASS_COUNTER_LEFT_BY_CANON) && !(look->outputs.units_in_use & LIVE_UNITS_WAVEFORM);
}

enum pass_why single_pass_look_why_moved(const struct pass_look *now, const struct pass_look *wanted, struct pass_misfit *misfit)
{
    *misfit = (struct pass_misfit){0};
    /* Every word of the look but one: the number of the picture goes on by itself */
    for (uint32_t place = 0; place < sizeof *now; place += (uint32_t)sizeof(uint32_t)) {
        uint32_t word = single_pass_look_word_read(wanted, place);
        if (place != PLACE(live_view.pictures) && single_pass_look_word_read(now, place) != word)
            return single_pass_look_misfit_write(misfit, now, place, word, PASS_WHY_CHANGED);
    }
    return PASS_FREE;
}

enum pass_why single_pass_look_why_not_closed(const struct pass_look *look, const struct pass_known *known, uint32_t gone, struct pass_misfit *misfit)
{
    *misfit = (struct pass_misfit){0};
    enum pass_why why = single_pass_look_rules_compare(look, closed_rules, sizeof closed_rules / sizeof closed_rules[0], misfit);
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS && !why; event++)
        if (look->writer.receivers[event])
            why = single_pass_look_misfit_write(misfit, look, (uint32_t)(PLACE(writer.receivers) + event * sizeof(uint32_t)), 0u,
                                                         PASS_WHY_NOT_CLOSED);
    if (!why && look->own.receivers & gone)
        why = single_pass_look_misfit_write(misfit, look, PLACE(own.receivers), look->own.receivers & ~gone, PASS_WHY_NOT_CLOSED);
    if (!why && single_pass_look_counter_state_find(look, known) == PASS_COUNTER_OF_OTHERS)
        why = single_pass_look_misfit_write(misfit, look, PLACE(counter.receiver), known->counter_receiver, PASS_WHY_NOT_CLOSED);
    return why;
}

enum pass_why single_pass_look_why_not_free(const struct pass_look *now, const struct pass_look *before, const struct pass_known *known,
                                                     struct pass_misfit *misfit)
{
    uint32_t pictures = now->live_view.pictures - before->live_view.pictures;     /* right also when the number runs over */
    enum pass_why why = single_pass_look_why_refused(before, known, misfit);
    why = why ? why : single_pass_look_why_refused(now, known, misfit);
    why = why ? why : single_pass_look_why_changed(now, before, misfit);
    if (why || pictures >= PICTURES_WANTED)
        return why;
    return single_pass_look_misfit_write(misfit, now, PLACE(live_view.pictures), before->live_view.pictures + PICTURES_WANTED,
                                                  PASS_WHY_NO_NEW_PICTURE);
}
