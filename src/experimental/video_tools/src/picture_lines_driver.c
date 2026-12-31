/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: Canon's copy unit, which brings one line of a picture into the memory of the processor (counted_picture.h).
 *
 * The processor cannot read the memory where Canon keeps its pictures. Canon's own function copies from there, on a channel that Canon has for copies in
 * memory. It waits until the unit is ready, a few microseconds for a line, and it stops the camera when a place has a high word that no memory has, or
 * one of a part of the memory that sleeps (picture_high_ok()). So the high words are looked at before each call, and the channel too. The picture is
 * only read. */
#include "counted_picture.h"
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct picture_lines_state picture_lines_state;
#define S picture_lines_state
#define USE 5u     /* Canon's number for copies from memory to memory, */
#define CHANNEL 1u /* and the channel that it has for them */
#define MODE 2u    /* as Canon's own copies of pictures */
#define CHANNEL_BYTES 0x20u /* of Canon's record of a channel, */
#define CHANNEL_SET_UP 0x10u /* and in it: not 0 when it can be used */
#define TO_MEMORY 1u /* direction and flags of a buffer that the unit writes */
#define FLAGS 1u
#define UNIT 32u /* bytes: all places and lengths are multiples */
#define BUFFER_HIGH_FIRST 1u /* the buffer is in use, so its part of the memory does not sleep */
#define BUFFER_HIGH_LAST 5u

#ifdef OBSERVER_FIRMWARE
const struct picture_lines_api picture_lines_api DATA = {
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MEMORY_COPY,
    (uint32_t(*)(uint32_t))CANON_MEMORY_COPY_CHANNEL,
    (int32_t(*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MAP_CPU_BUFFER,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_UNMAP_CPU_BUFFER,
};
#endif

CODE static uint32_t buffer_high_ok(uint32_t high)
{
    return high >= BUFFER_HIGH_FIRST && high <= BUFFER_HIGH_LAST;
}

CODE uint32_t picture_lines_ready(void)
{
    return picture_lines_api.channel(USE) == CHANNEL && scopes_api.read(CANON_MEMORY_COPY_CHANNELS + CHANNEL * CHANNEL_BYTES + CHANNEL_SET_UP);
}

/* 0: good. The buffer is given back in any case */
CODE static int32_t copy(uint32_t low, uint32_t high, uint32_t bytes)
{
    const uint32_t line = (uint32_t)(uintptr_t)S.line;
    uint32_t bus[2] = {0u, 0u};
    int32_t fault = picture_lines_api.map(bus, line, bytes, TO_MEMORY, FLAGS);
    if (fault)
        return fault;
    fault = buffer_high_ok(bus[1]) ? picture_lines_api.copy(bus[0], bus[1], low, high, bytes, CHANNEL, MODE) : -1;
    const int32_t unmapped = picture_lines_api.unmap(line, bytes, TO_MEMORY, FLAGS); /* also takes old words of these places out of the cache */
    return fault ? fault : unmapped;
}

CODE const uint8_t *picture_lines_copy(const struct counted_picture *picture, uint32_t line)
{
    const uint32_t first = picture->x / 2u * 5u, before = first & (UNIT - 1u);
    const uint32_t bytes = (before + picture->width / 2u * 5u + UNIT - 1u) & ~(UNIT - 1u);
    if (!picture_high_ok(picture->high) || (picture->low & (UNIT - 1u)) || (picture->pitch & (UNIT - 1u)) || bytes > sizeof S.line ||
        first - before + bytes > picture->pitch || !picture_lines_ready())
        return 0;
    const int32_t fault = copy(picture->low + picture->pitch * (picture->y + line) + first - before, picture->high, bytes);
    if (fault) {
        S.fault = fault;
        return 0;
    }
    return (const uint8_t *)S.line + before;
}
