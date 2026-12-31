/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_door_driver.c on a PC: the file itself with its static variables, and behind single_pass_api a function for each of Canon's that writes down how
 * it was called. The interrupts are a word. In a program of its own: the other tests have the invented unit behind the same door. */
#include <string.h>
#include "../../src/single_pass_door_driver.c"
#include "support/single_pass_memory.h"
#include "support/single_pass_door_host.h"

struct door_call door_calls[64];
unsigned door_calls_made;
struct door_answers door_answers;
struct door_memory door_memory;
unsigned door_interrupts_off, door_triggered_with_interrupts_off, door_camera_stops;
uint32_t door_reader_sizes[12];
void (*door_granted)(uint32_t argument, uint32_t handle);
uint32_t door_granted_argument;
void (*door_receiver)(uint32_t argument);

void (*door_on_call)(const struct door_call *call);

static void note(const char *name, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g)
{
    const struct door_call call = {name, {a, b, c, d, e, f, g, 0}};
    if (door_calls_made < 64u)
        door_calls[door_calls_made++] = call;
    if (door_on_call)
        door_on_call(&call);
}

static void users_add_host(const uint32_t *units) { note("PowerOn", (uintptr_t)units, 0, 0, 0, 0, 0, 0); }
static void users_remove_host(const uint32_t *units) { note("PowerOff", (uintptr_t)units, 0, 0, 0, 0, 0, 0); }
static void area_ask_host(uint32_t area, void (*granted)(uint32_t, uint32_t), uint32_t argument)
{
    door_granted = granted;
    door_granted_argument = argument;
    note("RequestArea", area, granted != 0, argument, 0, 0, 0, 0);
}
static void area_return_host(uint32_t handle, void (*returned)(uint32_t), uint32_t argument)
{
    returned(argument);
    note("ReturnArea", handle, 1, argument, 0, 0, 0, 0);
}
static uint64_t area_address_host(uint32_t handle, uint32_t part, uint32_t wanted_bytes)
{
    (void)wanted_bytes;
    return door_memory.area_address ? door_memory.area_address + part : 0x300000000u + (uint64_t)handle * 96u + part;
}
static uint32_t area_size_host(uint32_t handle, uint32_t part) { return door_memory.area_address ? door_memory.area_bytes + part : handle * 2u + part; }
static void writer_receiver_set_host(uint32_t unit, uint32_t events, void (*receiver)(uint32_t), uint32_t argument)
{
    door_receiver = receiver;
    note("WriterReceiverIn", unit, events, receiver != 0, argument, 0, 0, 0);
}
static void writer_receiver_remove_host(uint32_t unit, uint32_t events)
{
    door_camera_stops += !door_interrupts_off;
    note("WriterReceiverOut", unit, events, 0, 0, 0, 0, 0);
}
static void counter_receiver_set_host(uint32_t unit, uint32_t bit, uint32_t function, uint32_t argument)
{
    note("CounterReceiverIn", unit, bit, function & 1u, argument, 0, 0, 0);
    *fake_ram_word(0x3A814u) = door_answers.breaks_receiver ? 0u : function;
    *fake_ram_word(0x3A818u) = argument;
}
static uint32_t semaphore_make_host(const char *name, uint32_t full) { note("Semaphore", name != 0, full, 0, 0, 0, 0, 0); return door_answers.semaphore; }
static int semaphore_take_host(uint32_t semaphore, uint32_t ms)
{
    door_camera_stops += !semaphore;
    note("Take", semaphore, ms, 0, 0, 0, 0, 0);
    return door_answers.take;
}
static int semaphore_give_host(uint32_t semaphore)
{
    door_camera_stops += !semaphore;
    note("Give", semaphore, 0, 0, 0, 0, 0, 0);
    return door_answers.give;
}
static void sleep_host(uint32_t ms) { note("Sleep", ms, 0, 0, 0, 0, 0, 0); }
/* Where a piece of the buffer begins, counted from its first byte. Without a buffer 0, and OUTSIDE when it is not wholly in the buffer: then no byte may move */
#define OUTSIDE UINT32_MAX
static uint32_t buffer_offset(uint32_t address, uint32_t bytes)
{
    uint32_t offset = door_memory.buffer ? address - (uint32_t)(uintptr_t)door_memory.buffer : 0u;
    int outside = door_memory.buffer && (offset > door_memory.buffer_bytes || bytes > door_memory.buffer_bytes - offset);
    door_camera_stops += address % 32u || bytes % 32u || outside;
    return outside ? OUTSIDE : offset;
}
/* The cache is written back to the memory */
static void cache_write_back(uint32_t offset, uint32_t bytes)
{
    if (door_memory.buffer)
        memcpy(door_memory.behind + offset, door_memory.buffer + offset, bytes);
}
/* The cache is thrown out: the processor gets its next words out of the memory, and what it had written is gone */
static void cache_throw_out(uint32_t offset, uint32_t bytes)
{
    if (door_memory.buffer)
        memcpy(door_memory.buffer + offset, door_memory.behind + offset, bytes);
}
static int32_t buffer_begin_host(uint32_t bus[2], uint32_t address, uint32_t bytes, uint32_t operation, uint32_t mode)
{
    uint32_t offset = buffer_offset(address, bytes);
    note("Map", address, bytes, operation, mode, 0, 0, 0);
    if (door_answers.map[operation])
        return door_answers.map[operation];
    if (offset == OUTSIDE)
        return -9;
    if (operation == 1u)
        cache_throw_out(offset, bytes);
    else
        cache_write_back(offset, bytes);
    bus[0] = PORT_BUS_LOW + offset;
    bus[1] = door_answers.bus_window;
    return 0;
}
static int32_t buffer_end_host(uint32_t address, uint32_t bytes, uint32_t operation, uint32_t mode)
{
    uint32_t offset = buffer_offset(address, bytes);
    note("Unmap", address, bytes, operation, mode, 0, 0, 0);
    if (door_answers.unmap[operation])
        return door_answers.unmap[operation];
    if (offset == OUTSIDE)
        return -9;
    if (operation != 0u)
        cache_throw_out(offset, bytes);
    return 0;
}
/* What the engine reaches under an address: the buffer behind the cache, the borrowed area, or Canon's pictures. 0: neither */
static unsigned char *memory_find(uint32_t low, uint32_t high, uint32_t bytes)
{
    uint64_t address = (uint64_t)high << 32 | low;
    if (high == door_answers.bus_window && low - PORT_BUS_LOW < door_memory.buffer_bytes && bytes <= door_memory.buffer_bytes - (low - PORT_BUS_LOW))
        return door_memory.behind + (low - PORT_BUS_LOW);
    if (address >= door_memory.area_address && address + bytes <= door_memory.area_address + door_memory.area_bytes)
        return door_memory.area + (address - door_memory.area_address);
    if (address >= door_memory.pictures_address && address + bytes <= door_memory.pictures_address + door_memory.pictures_bytes)
        return door_memory.pictures + (address - door_memory.pictures_address);
    return 0;
}
/* Does the engine take these places and this length? Target and length at multiples of 32, the source at one of 16, and the two do not overlap */
static int engine_takes(uint64_t to, uint64_t from, uint32_t bytes, uint32_t channel, uint32_t mode)
{
    uint64_t between = to > from ? to - from : from - to;
    return bytes && !(to % 32u) && !(bytes % 32u) && !(from % 16u) && between >= bytes && channel == 1u && mode == 2u;
}
static int32_t copy_host(uint32_t to_low, uint32_t to_high, uint32_t from_low, uint32_t from_high, uint32_t bytes, uint32_t channel, uint32_t mode)
{
    door_camera_stops += to_high - 1u > 4u || from_high - 1u > 4u;
    note("Copy", to_low, to_high, from_low, from_high, bytes, channel, mode);
    if (!engine_takes((uint64_t)to_high << 32 | to_low, (uint64_t)from_high << 32 | from_low, bytes, channel, mode))
        return -3;
    if (door_answers.copy || !door_memory.buffer)
        return door_answers.copy;
    if (door_memory.copies_missed) {
        door_memory.copies_missed--;
        return 0;
    }
    unsigned char *to = memory_find(to_low, to_high, bytes);
    const unsigned char *from = memory_find(from_low, from_high, bytes);
    if (!to || !from)
        return -9;
    memcpy(to, from, bytes);
    return 0;
}
int door_host_one_direction_read(void *buffer, uint64_t source, uint32_t bytes, uint32_t direction)
{
    uint32_t bus[2] = {0u, 0u}, address = (uint32_t)(uintptr_t)buffer;
    int32_t begin = buffer_begin_host(bus, address, bytes, direction, 1u);
    int32_t copied = copy_host(bus[0], bus[1], (uint32_t)source, (uint32_t)(source >> 32), bytes, 1u, 2u);
    int32_t end = buffer_end_host(address, bytes, direction, 1u);
    return begin || copied || end;
}
static void reader_prepare_host(uint32_t channel) { note("Prepare", channel, 0, 0, 0, 0, 0, 0); }
static void reader_end_receiver_set_host(uint32_t channel, void (*receiver)(uint32_t), uint32_t argument)
{
    door_receiver = receiver;
    note("ReaderReceiverIn", channel, receiver != 0, argument, 0, 0, 0, 0);
}
static void reader_receivers_remove_host(uint32_t channel)
{
    door_camera_stops += door_interrupts_off;
    note("ReaderReceiverOut", channel, 0, 0, 0, 0, 0, 0);
}
static void reader_address_host(uint32_t channel, uint32_t zero, uint32_t low, uint32_t window) { note("Address", channel, zero, low, window, 0, 0, 0); }
static void reader_sizes_host(uint32_t channel, uint32_t format, uint32_t columns, const uint32_t *sizes)
{
    for (unsigned i = 0; i < 12u; i++)
        door_reader_sizes[i] = sizes[i];
    note("Size", channel, format, columns, 0, 0, 0, 0);
}
static void reader_mode_host(uint32_t channel, uint32_t mode) { note("Mode", channel, mode, 0, 0, 0, 0, 0); }
static void reader_format_host(uint32_t channel, uint32_t format, uint32_t neutral)
{
    door_camera_stops += neutral > 1u;
    note("Format", channel, format, neutral, 0, 0, 0, 0);
}
static void reader_reset_host(uint32_t channel) { note("Reset", channel, 0, 0, 0, 0, 0, 0); }
static void reader_start_host(uint32_t channel)
{
    door_triggered_with_interrupts_off = door_interrupts_off;
    note("Start", channel, 0, 0, 0, 0, 0, 0);
}
static void reader_after_end_host(uint32_t channel) { note("Finish", channel, 0, 0, 0, 0, 0, 0); }
static void reader_stop_host(uint32_t channel, void (*receiver)(uint32_t), uint32_t argument) { door_receiver = receiver; note("Stop", channel, receiver != 0, argument, 0, 0, 0, 0); }
static void reader_control_off_host(uint32_t channel) { note("Clear", channel, 0, 0, 0, 0, 0, 0); }

static unsigned interrupts_depth; /* one piece without interrupts may stand in another one: the inner one finds them off */
static uint32_t interrupts_stop_host(void)
{
    door_interrupts_off = 1u;
    return interrupts_depth++ ? door_interrupts_before | 0x80u : door_interrupts_before;
}
static void interrupts_restore_host(uint32_t before)
{
    --interrupts_depth;
    if (!(before & 0x80u))
        door_interrupts_off = 0u;
}
static uint32_t read_host(uint32_t address) { return *fake_ram_word(address); }
static void write_host(uint32_t address, uint32_t value) { *fake_ram_word(address) = value; }
static uint32_t numbers_known_host(void) { return !door_answers.unknown; }
static uint32_t core_host(void) { return door_answers.core; }
static void to_core_host(uint32_t core) { note("ToCore", core, 0, 0, 0, 0, 0, 0); }

const struct single_pass_api single_pass_api = {read_host, write_host, core_host, to_core_host, interrupts_stop_host, interrupts_restore_host, sleep_host,
    semaphore_make_host, semaphore_take_host, semaphore_give_host, area_ask_host, area_return_host, area_address_host,
    area_size_host, copy_host, buffer_begin_host, buffer_end_host, users_add_host, users_remove_host, reader_prepare_host,
    reader_address_host, reader_sizes_host, reader_mode_host, reader_format_host, reader_reset_host, reader_start_host, reader_after_end_host,
    reader_stop_host, reader_control_off_host, reader_end_receiver_set_host, reader_receivers_remove_host, writer_receiver_set_host,
    writer_receiver_remove_host, counter_receiver_set_host, numbers_known_host};
void door_host_misuse(unsigned way)
{
    if (way == 0u)
        reader_format_host(0x56u, 5u, 2u);
    if (way == 1u)
        writer_receiver_remove_host(0u, 2u);
    if (way == 2u) {
        door_interrupts_off = 1u;
        reader_receivers_remove_host(0x56u);
    }
    if (way == 3u)
        (void)semaphore_take_host(0u, 1u);
    if (way == 4u)
        (void)semaphore_give_host(0u);
    if (way == 5u)
        (void)copy_host(0u, 6u, 0u, 1u, 32u, 1u, 2u);
    if (way == 6u)
        (void)buffer_end_host(32u, 48u, 0u, 1u);
}
uint32_t door_host_own_receiver(void) { return single_pass_door_own_receiver_find(); }
void door_host_end_deliver(uint32_t which) { single_pass_door_end_receive(which); }

void door_host_reset(void)
{
    door_calls_made = 0u;
    door_on_call = 0;
    door_answers = (struct door_answers){0};
    door_memory = (struct door_memory){0};
    door_answers.semaphore = 0xA7003Au;
    door_answers.bus_window = 5u;
    door_interrupts_off = door_triggered_with_interrupts_off = door_camera_stops = interrupts_depth = 0u;
    door_grants.read = door_grants.written;
    door_area = door_power = door_wake = 0u;
}
