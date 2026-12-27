/* SPDX-License-Identifier: GPL-2.0-or-later */

/* A table of words by their address, see single_pass_memory.h. */
#include "support/single_pass_memory.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define FAKE_SLOTS 4096u
#define PLACES (4u * FAKE_SLOTS)
static struct { uint32_t address, value; } slots[FAKE_SLOTS];
static uint32_t slots_used;
static uint16_t slot_at[PLACES];                     /* by address: 1 + its slot, 0 free. The next place when another address has it */
static uint32_t poison = 0xDEADBEEFu;
unsigned fake_ram_unexpected;
unsigned door_interrupts_before = 0x13u;
void (*fake_ram_on_read)(uint32_t address);

void fake_ram_reset(void)
{
    memset(slot_at, 0, sizeof slot_at);
    slots_used = 0;
    fake_ram_unexpected = 0;
    door_interrupts_before = 0x13u;
    fake_ram_on_read = 0;
}

static uint16_t *place_of(uint32_t address)
{
    uint32_t i = (address >> 2) * 2654435761u >> 18;
    while (slot_at[i] && slots[slot_at[i] - 1u].address != address)
        i = (i + 1u) % PLACES;
    return &slot_at[i];
}

void fake_ram_set(unsigned address, unsigned value)
{
    uint16_t *place = place_of(address);
    if (!*place) {
        if (slots_used == FAKE_SLOTS) {
            fprintf(stderr, "fake_ram: table full\n");
            abort();
        }
        slots[slots_used].address = address;
        *place = (uint16_t)++slots_used;
    }
    slots[*place - 1u].value = value;
}

uint32_t *fake_ram_word(uint32_t address)
{
    if (address & 3u) {
        fprintf(stderr, "fake_ram: unaligned read 0x%08x\n", (unsigned)address);
        abort();
    }
    if (fake_ram_on_read)
        fake_ram_on_read(address);
    uint32_t slot = *place_of(address);
    if (slot)
        return &slots[slot - 1u].value;
    fake_ram_unexpected++;
    poison = 0xDEADBEEFu;
    return &poison;
}
