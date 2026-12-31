/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Sizes and places of the markers, as the user has typed them (video_marker_numbers.h). */
#include "video_marker_numbers.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct video_marker_state video_marker_state;
#define S video_marker_state

#if defined(R5_MARKERS) && R5_MARKERS
static const struct { int16_t lowest, highest, start; uint8_t step, point; } ranges[VIDEO_MARKER_USER_2] DATA = {
    [VIDEO_MARKER_WIDE] = {1, 999, 100, 1u, 1u},          [VIDEO_MARKER_HIGH] = {1, 999, 100, 1u, 1u},
    [VIDEO_MARKER_WIDTH] = {2, 2048, 100, 2u, 0u},        [VIDEO_MARKER_HEIGHT] = {2, 1080, 100, 2u, 0u},
    [VIDEO_MARKER_MAGNIFICATION] = {50, 150, 95, 1u, 0u},
    [VIDEO_MARKER_USER_WIDE] = {1, 999, 100, 1u, 1u},     [VIDEO_MARKER_USER_HIGH] = {1, 999, 100, 1u, 1u},
    [VIDEO_MARKER_X] = {-1024, 1024, 0, 1u, 0u},          [VIDEO_MARKER_Y] = {-540, 540, 0, 1u, 0u},
    [VIDEO_MARKER_LEFT] = {0, 2048, 0, 1u, 0u},           [VIDEO_MARKER_TOP] = {0, 1080, 0, 1u, 0u},
};
#define SIZE_OF_3 1000 /* user marker 3 starts large, as a frame around the other two */

/* The same number of user marker 1 */
CODE static uint32_t in_first(uint32_t number)
{
    while (number >= VIDEO_MARKER_USER_2)
        number -= VIDEO_MARKER_OF_USER;
    return number;
}

CODE static int32_t start_of(uint32_t number)
{
    const uint32_t of_3 = VIDEO_MARKER_USER + 2u * VIDEO_MARKER_OF_USER;
    const uint32_t size = number == of_3 + VIDEO_MARKER_WIDTH - VIDEO_MARKER_USER || number == of_3 + VIDEO_MARKER_HEIGHT - VIDEO_MARKER_USER;
    return size ? SIZE_OF_3 : ranges[in_first(number)].start;
}

/* A number that cannot be, from a damaged file or another version, counts as the start value: this one alone */
CODE static int32_t value_of(uint32_t number, uint32_t kept)
{
    const uint32_t n = in_first(number), from_lowest = kept - 1u;
    if (!kept || from_lowest > (uint32_t)(ranges[n].highest - ranges[n].lowest) || (from_lowest & (ranges[n].step - 1u)))
        return start_of(number);
    return ranges[n].lowest + (int32_t)from_lowest;
}

/* What the menu has chosen since the start goes before what the file says */
CODE static uint32_t raw(uint32_t number)
{
    const uint32_t chosen = S.menu[number];
    return chosen ? chosen : S.stored[number];
}

CODE struct video_number video_marker_range(uint32_t number)
{
    const uint32_t n = in_first(number);
    return (struct video_number){ranges[n].lowest, ranges[n].highest, ranges[n].step, ranges[n].point};
}

CODE int32_t video_marker_chosen(uint32_t number)
{
    return value_of(number, raw(number));
}

CODE int32_t video_marker_used(uint32_t number)
{
    return value_of(number, S.used[number]);
}

CODE void video_marker_choose(uint32_t number, int32_t value)
{
    const uint32_t n = in_first(number);
    if (value < ranges[n].lowest || value > ranges[n].highest || value == video_marker_chosen(number))
        return;
    S.menu[number] = (uint16_t)(value - ranges[n].lowest + 1);
    __atomic_thread_fence(__ATOMIC_SEQ_CST); /* the number before the count */
    video_settings_state.count = video_settings_state.count + 1u;
}
#endif

CODE void video_marker_use(void)
{
#if defined(R5_MARKERS) && R5_MARKERS
    for (uint32_t i = 0u; i < VIDEO_MARKER_NUMBERS; ++i)
        S.used[i] = (uint16_t)raw(i);
#endif
}

CODE void video_marker_to_file(volatile uint32_t *words)
{
    for (uint32_t i = 0u; i < VIDEO_MARKER_WORDS; ++i)
#if defined(R5_MARKERS) && R5_MARKERS
        words[i] = raw(2u * i) | raw(2u * i + 1u) << 16;
#else
        words[i] = S.stored[2u * i] | (uint32_t)S.stored[2u * i + 1u] << 16;
#endif
}

CODE void video_marker_from_file(const uint32_t *words)
{
    for (uint32_t i = 0u; i < VIDEO_MARKER_WORDS; ++i) {
        S.stored[2u * i] = (uint16_t)words[i];
        S.stored[2u * i + 1u] = (uint16_t)(words[i] >> 16);
    }
}
