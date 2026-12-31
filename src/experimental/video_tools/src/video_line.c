/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Numbers that are set digit by digit, and the line of the picture for Select Line (video_line.h). */
#include "video_line.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define EVEN_LINES_FROM 2160u
#define HALF (VIDEO_LINE_PARTS / 2u)

CODE uint32_t video_line_number(uint32_t part, uint32_t lines)
{
    const uint32_t even = lines >= EVEN_LINES_FROM, place = part * lines; /* 4320 lines at the most, so it fits into a word */
    const uint32_t line = even ? ((place >> 16) + 1u) & ~1u : (place + HALF) >> 16, last = lines - 1u - even;
    return line < last ? line : last;
}

/* line x 65536 / lines, rounded, one bit after the other: the image has no division */
CODE uint32_t video_line_part(uint32_t line, uint32_t lines)
{
    uint32_t part = 0u, rest = line;
    for (uint32_t i = 0u; i < 17u; ++i) { /* 16 bits, and one to round with */
        rest <<= 1;
        part = part << 1 | (rest >= lines);
        if (rest >= lines)
            rest -= lines;
    }
    return (part + 1u) >> 1; /* a line below the last one, so it is less than VIDEO_LINE_PARTS */
}

static const uint16_t worth[VIDEO_DIGITS] DATA = {1000u, 100u, 10u, 1u};

/* The digit, and the number without those behind it */
CODE static uint32_t take(uint32_t number, uint32_t digit, uint32_t *front)
{
    uint32_t count = 0u, rest = number;
    for (uint32_t i = 0u; i <= digit; ++i)
        for (count = 0u; rest >= worth[i]; ++count)
            rest -= worth[i];
    *front = number - rest;
    return count;
}

CODE uint32_t video_number_digit(uint32_t number, uint32_t digit)
{
    uint32_t front;
    return take(number, digit, &front);
}

CODE uint32_t video_number_text(uint32_t number, char *out)
{
    uint32_t letters = 0u;
    for (uint32_t i = 0u; i < VIDEO_DIGITS; ++i) {
        const uint32_t digit = video_number_digit(number, i);
        if (digit || letters || i == VIDEO_DIGITS - 1u)
            out[letters++] = (char)('0' + digit);
    }
    out[letters] = 0;
    return letters;
}

CODE uint32_t video_number_words(int32_t number, uint32_t point, char *out)
{
    uint32_t at = 0u;
    if (number < 0)
        out[at++] = '-';
    const uint32_t size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    if (!point)
        return at + video_number_text(size, out + at);
    if (video_number_digit(size, 0u))
        out[at++] = (char)('0' + video_number_digit(size, 0u));
    out[at++] = (char)('0' + video_number_digit(size, 1u));
    out[at++] = '.';
    out[at++] = (char)('0' + video_number_digit(size, 2u));
    out[at++] = (char)('0' + video_number_digit(size, 3u));
    out[at] = 0;
    return at;
}

/* The number without the digits behind this one: -157 up to the tens is -150 */
CODE static int32_t up_to(int32_t number, uint32_t digit)
{
    uint32_t front;
    (void)take(number < 0 ? 0u - (uint32_t)number : (uint32_t)number, digit, &front);
    return number < 0 ? -(int32_t)front : (int32_t)front;
}

/* Up works while the number up to this digit is smaller than that of the highest one: with 1079 the hundreds go from 999 to 1079, and stay at 1000. Down
 * is the mirror of it. */
CODE int32_t video_number_step(const struct video_number *of, int32_t number, uint32_t digit, uint32_t up)
{
    const int32_t step = (int32_t)(digit == VIDEO_DIGITS - 1u ? of->step : worth[digit]), front = up_to(number, digit);
    if (up)
        return front >= up_to(of->highest, digit) ? number : number + step < of->highest ? number + step : of->highest;
    return front <= up_to(of->lowest, digit) ? number : number - step > of->lowest ? number - step : of->lowest;
}
