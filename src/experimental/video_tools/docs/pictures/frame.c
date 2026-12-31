/* SPDX-License-Identifier: GPL-2.0-or-later */
/* For the pictures of the user guide, on a computer: a still becomes a frame of the camera, and each of its points is counted.
 *
 *   still_*    reads a JPEG file into light, in linear numbers
 *   develop    light -> exposure, noise of a sensor, clipping, tone curve -> 10 bits for each color, as the camera's waveform unit gets them
 *   count      the rule of the waveform, the parade and the vectorscope
 *   shrink, blend_row   what is seen of it on a display
 *   jpeg_write the finished picture as a file
 *
 * The same numbers on each computer: only whole numbers and the basic operations of IEEE 754, no function of a math library. */
#include <stdint.h>
#include <string.h>
#define U uint32_t

/* ---- numbers ---- */
static double log2_of(double x) /* x > 0 */
{
    double whole = 0.0, y, square, power, sum = 0.0;
    for (; x >= 1.5; x /= 2.0)
        whole += 1.0;
    for (; x < 0.75; x *= 2.0)
        whole -= 1.0;
    y = (x - 1.0) / (x + 1.0);
    square = y * y;
    power = y;
    for (int n = 1; n < 40; n += 2, power *= square)
        sum += power / n;
    return whole + 2.0 * sum / 0.69314718055994530942;
}

static double power_of(double x, double exponent)
{
    if (x <= 0.0)
        return 0.0;
    double e = log2_of(x) * exponent, scale = 1.0, term = 1.0, sum = 1.0;
    for (; e >= 1.0; e -= 1.0)
        scale *= 2.0;
    for (; e < 0.0; e += 1.0)
        scale /= 2.0;
    for (int n = 1; n < 25; ++n)
        sum += term *= e * 0.69314718055994530942 / n;
    return scale * sum;
}

/* ---- JPEG: baseline, three colors, each with all its points ---- */
static const uint8_t zigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                   35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

/* cosine[u][x]: half of cos((2x + 1) u pi / 16), the first row divided by the root of 2; 4096 is 1 */
static int32_t cosine[8][8];
static void make_cosine(void)
{
    static const int32_t eighth[9] = {2048, 2009, 1892, 1703, 1448, 1138, 784, 400, 0}; /* 0, 1, ... 8 sixteenths of pi */
    for (int u = 0; u < 8; ++u)
        for (int x = 0; x < 8; ++x) {
            int k = (2 * x + 1) * u % 32;
            k = k > 16 ? 32 - k : k;
            cosine[u][x] = u == 0 ? 1448 : k > 8 ? -eighth[16 - k] : eighth[k];
        }
}

struct codes {
    int32_t last[17]; /* the highest code with so many bits, -1: none */
    int32_t first[17], at[17];
    uint8_t value[256];
};
struct reader {
    const uint8_t *at, *end;
    U bits, count;
    int bad;
};

/* v / 2^n, rounded down; C leaves ">>" of a negative number to the compiler */
static int32_t down(int32_t v, U n)
{
    return v >= 0 ? v >> n : -(int32_t)(((U)-v + (1u << n) - 1u) >> n);
}

static U bit(struct reader *r)
{
    if (!r->count) {
        if (r->at >= r->end) {
            r->bad = 1;
            return 0u;
        }
        r->bits = *r->at++;
        r->count = 8u;
        if (r->bits == 0xFFu) {
            if (r->at < r->end && *r->at == 0u)
                ++r->at;
            else
                r->bad = 1;
        }
    }
    return r->bits >> --r->count & 1u;
}

static int32_t number(struct reader *r, U size)
{
    int32_t v = 0;
    for (U i = 0u; i < size; ++i)
        v = v << 1 | (int32_t)bit(r);
    return size && v < 1 << (size - 1u) ? v - (1 << size) + 1 : v;
}

static U symbol(struct reader *r, const struct codes *c)
{
    int32_t code = 0;
    for (U n = 1u; n <= 16u; ++n) {
        code = code << 1 | (int32_t)bit(r);
        if (c->last[n] >= 0 && code <= c->last[n])
            return c->value[c->at[n] + code - c->first[n]];
    }
    r->bad = 1;
    return 0u;
}

static void read_block(const int32_t *in, uint16_t out[64]) /* 0 to 4080: sixteenths of a step stay */
{
    int64_t half[64];
    for (int v = 0; v < 8; ++v)
        for (int x = 0; x < 8; ++x) {
            int64_t sum = 0;
            for (int u = 0; u < 8; ++u)
                sum += (int64_t)in[8 * v + u] * cosine[u][x];
            half[8 * v + x] = sum;
        }
    for (int x = 0; x < 8; ++x)
        for (int y = 0; y < 8; ++y) {
            int64_t sum = (int64_t)(128 * 16 * 2 + 1) << 19; /* the middle, and a half to round */
            for (int v = 0; v < 8; ++v)
                sum += half[8 * v + x] * cosine[v][y];
            out[8 * y + x] = (uint16_t)(sum < 0 ? 0 : sum >> 20 > 4080 ? 4080 : sum >> 20);
        }
}

static uint16_t clamp12(int32_t v)
{
    return (uint16_t)(v < 0 ? 0 : v > 4080 ? 4080 : v);
}

static U word(const uint8_t *p)
{
    return (U)p[0] << 8 | p[1];
}

#define SIDE_MOST 8192u
#define DC_MOST 4096 /* more than any picture has; so nothing below can overflow */
/* size: width and height. rgb: 0 to 4080, with room for "room" numbers, or 0 when only the size is wanted. Returns 0 for a file that is damaged or not
 * of this kind */
U still_read(const uint8_t *file, U bytes, U size[2], uint16_t *rgb, U room)
{
    struct codes codes[2][4];
    int32_t quant[4][64] = {{0}}, before[3] = {0, 0, 0};
    U table_of[3] = {0u, 0u, 0u}, dc[3], ac[3], at_marker = 2u;
    make_cosine();
    memset(codes, 0xFF, sizeof codes); /* no code yet */
    size[0] = size[1] = 0u;
    if (bytes < 4u || file[0] != 0xFFu || file[1] != 0xD8u)
        return 0u;
    for (;;) {
        if (bytes - at_marker < 4u || file[at_marker] != 0xFFu)
            return 0u;
        const uint8_t *const p = file + at_marker, *d = p + 4;
        const U whole = word(p + 2);
        if (whole < 2u || whole > bytes - at_marker - 2u)
            return 0u;
        U left = whole - 2u;
        at_marker += 2u + whole;
        if (p[1] == 0xDBu)
            for (; left >= 65u; d += 65, left -= 65u) {
                if (*d > 3u)
                    return 0u;
                for (int i = 0; i < 64; ++i)
                    quant[*d][zigzag[i]] = d[1 + i];
            }
        if (p[1] == 0xC4u)
            while (left >= 17u) {
                struct codes *c = &codes[d[0] >> 4 & 1u][d[0] & 3u];
                int32_t code = 0, at = 0;
                for (U n = 1u; n <= 16u; ++n, code <<= 1) {
                    c->first[n] = code;
                    c->at[n] = at;
                    code += d[n];
                    at += d[n];
                    c->last[n] = d[n] ? code - 1 : -1;
                }
                if (at > 256 || (U)at > left - 17u)
                    return 0u;
                memcpy(c->value, d + 17, (size_t)at);
                d += 17 + at;
                left -= 17u + (U)at;
            }
        if (p[1] == 0xC0u) {
            if (left != 15u || size[0] || d[0] != 8u || d[5] != 3u || d[7] != 0x11u || d[10] != 0x11u || d[13] != 0x11u)
                return 0u;
            size[1] = word(d + 1);
            size[0] = word(d + 3);
            if (!size[0] || !size[1] || size[0] > SIDE_MOST || size[1] > SIDE_MOST)
                return 0u;
            for (U i = 0u; i < 3u; ++i)
                table_of[i] = d[8u + 3u * i] & 3u;
            if (!rgb)
                return 1u;
        } else if (p[1] > 0xC0u && p[1] < 0xD0u && p[1] != 0xC4u)
            return 0u;
        if (p[1] == 0xDAu) {
            if (left != 10u || d[0] != 3u)
                return 0u;
            for (U i = 0u; i < 3u; ++i) {
                dc[i] = d[2u + 2u * i] >> 4 & 3u;
                ac[i] = d[2u + 2u * i] & 3u;
            }
            break;
        }
    }
    if (!size[0] || 3u * size[0] * size[1] > room)
        return 0u;
    struct reader r = {file + at_marker, file + bytes, 0u, 0u, 0};
    for (U top = 0u; top < size[1]; top += 8u)
        for (U left = 0u; left < size[0]; left += 8u) {
            uint16_t part[3][64];
            for (U c = 0u; c < 3u; ++c) {
                int32_t block[64] = {0};
                before[c] += number(&r, symbol(&r, &codes[0][dc[c]]) & 15u);
                if (before[c] > DC_MOST || before[c] < -DC_MOST)
                    return 0u;
                block[0] = before[c] * quant[table_of[c]][0];
                for (U i = 1u; i < 64u; ++i) {
                    const U s = symbol(&r, &codes[1][ac[c]]);
                    if (!(s & 15u) && s != 0xF0u)
                        break;
                    i += s >> 4;
                    if (i > 63u)
                        return 0u;
                    block[zigzag[i]] = number(&r, s & 15u) * quant[table_of[c]][zigzag[i]];
                }
                read_block(block, part[c]);
            }
            if (r.bad)
                return 0u;
            for (U y = 0u; y < 8u && top + y < size[1]; ++y)
                for (U x = 0u; x < 8u && left + x < size[0]; ++x) {
                    const int32_t l = part[0][8u * y + x], b = part[1][8u * y + x] - 2048, d = part[2][8u * y + x] - 2048;
                    uint16_t *out = rgb + 3u * ((top + y) * size[0] + left + x);
                    out[0] = clamp12(l + down(d * 91881, 16u));
                    out[1] = clamp12(l - down(b * 22554 + d * 46802, 16u));
                    out[2] = clamp12(l + down(b * 116130, 16u));
                }
        }
    return 1u;
}

struct writer {
    uint8_t *file;
    U room, many; /* bytes, also those for which there was no room */
    U bits, count;
};
static void put(struct writer *w, U byte)
{
    if (w->many < w->room)
        w->file[w->many] = (uint8_t)byte;
    ++w->many;
}
static void put_all(struct writer *w, const uint8_t *bytes, U many)
{
    for (U i = 0u; i < many; ++i)
        put(w, bytes[i]);
}
static void put_bits(struct writer *w, U code, U size)
{
    for (U i = size; i-- > 0u;) {
        w->bits = w->bits << 1 | (code >> i & 1u);
        if (++w->count == 8u) {
            put(w, w->bits & 255u);
            if ((w->bits & 255u) == 255u)
                put(w, 0u);
            w->count = 0u;
        }
    }
}

/* The usual tables of ITU-T T.81, annex K: for brightness, then for color */
static const uint8_t coarse[2][64] = {
    {16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,  14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
     18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,  49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99},
    {17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
     99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99}};
static const uint8_t lengths[2][2][16] = {{{0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, {0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}},
                                          {{0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D}, {0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77}}};
static const uint8_t dc_values[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
static const uint8_t ac_values[2][162] = {
    {0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
     0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
     0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
     0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
     0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
     0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
     0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA},
    {0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
     0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
     0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
     0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
     0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
     0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
     0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA}};

static U size_of(int32_t v)
{
    U size = 0u;
    for (v = v < 0 ? -v : v; v; v >>= 1)
        ++size;
    return size;
}

static void put_number(struct writer *w, int32_t v, U size)
{
    put_bits(w, (U)(v < 0 ? v + (1 << size) - 1 : v), size);
}

struct sent {
    U code[256], size[256];
};
static struct sent put_codes(struct writer *w, U kind, U t)
{
    const U many = kind ? 162u : 12u;
    const uint8_t *values = kind ? ac_values[t] : dc_values, head[] = {0xFF, 0xC4, 0, (uint8_t)(19u + many), (uint8_t)(kind << 4 | t)};
    struct sent s = {{0u}, {0u}};
    U at = 0u, next = 0u;
    put_all(w, head, sizeof head);
    put_all(w, lengths[kind][t], 16u);
    put_all(w, values, many);
    for (U n = 0u; n < 16u; ++n, next <<= 1)
        for (U i = 0u; i < lengths[kind][t][n]; ++i, ++at) {
            s.code[values[at]] = next++;
            s.size[values[at]] = n + 1u;
        }
    return s;
}

/* 8 x 8 points, 16 is one step, into whole steps of "quant" */
static void write_block(const int32_t in[64], const U quant[64], int32_t out[64])
{
    int64_t half[64];
    for (int y = 0; y < 8; ++y)
        for (int u = 0; u < 8; ++u) {
            half[8 * y + u] = 0;
            for (int x = 0; x < 8; ++x)
                half[8 * y + u] += (int64_t)in[8 * y + x] * cosine[u][x];
        }
    for (int v = 0; v < 8; ++v)
        for (int u = 0; u < 8; ++u) {
            int64_t sum = 0;
            for (int y = 0; y < 8; ++y)
                sum += half[8 * y + u] * cosine[v][y];
            const int64_t step = (int64_t)quant[8 * v + u] << 28; /* 4096 x 4096 x 16 */
            out[8 * v + u] = (int32_t)(sum < 0 ? -((-sum + step / 2) / step) : (sum + step / 2) / step);
        }
}

/* rgb: 8 bits each. quality: 1 to 100. Returns how long the file is; when that is more than "room", nothing useful was written */
U jpeg_write(const uint8_t *rgb, U wide, U high, U quality, uint8_t *file, U room)
{
    static const uint8_t head[] = {0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0};
    static const uint8_t scan[] = {0xFF, 0xDA, 0, 12, 3, 1, 0, 2, 0x11, 3, 0x11, 0, 63, 0};
    const uint8_t frame[] = {0xFF, 0xC0, 0, 17, 8, (uint8_t)(high >> 8), (uint8_t)high, (uint8_t)(wide >> 8), (uint8_t)wide, 3, 1, 0x11, 0, 2, 0x11, 1, 3, 0x11, 1};
    struct writer w = {file, room, 0u, 0u, 0u};
    U quant[2][64];
    int32_t before[3] = {0, 0, 0};
    if (!wide || !high || wide > SIDE_MOST || high > SIDE_MOST || !quality || quality > 100u)
        return 0u;
    make_cosine();
    put_all(&w, head, sizeof head);
    const U scale = quality < 50u ? 5000u / quality : 200u - 2u * quality;
    for (U t = 0u; t < 2u; ++t) {
        const uint8_t start[] = {0xFF, 0xDB, 0, 67, (uint8_t)t};
        put_all(&w, start, sizeof start);
        for (U i = 0u; i < 64u; ++i) {
            const U q = (coarse[t][zigzag[i]] * scale + 50u) / 100u;
            quant[t][zigzag[i]] = q < 1u ? 1u : q > 255u ? 255u : q;
            put(&w, quant[t][zigzag[i]]);
        }
    }
    put_all(&w, frame, sizeof frame);
    struct sent codes[2][2];
    for (U kind = 0u; kind < 2u; ++kind)
        for (U t = 0u; t < 2u; ++t)
            codes[kind][t] = put_codes(&w, kind, t);
    put_all(&w, scan, sizeof scan);
    for (U top = 0u; top < high; top += 8u)
        for (U left = 0u; left < wide; left += 8u) {
            int32_t part[3][64];
            for (U y = 0u; y < 8u; ++y)
                for (U x = 0u; x < 8u; ++x) { /* behind the edge: the last point again */
                    const uint8_t *in = rgb + 3u * ((top + y < high ? top + y : high - 1u) * wide + (left + x < wide ? left + x : wide - 1u));
                    const int32_t r = in[0], g = in[1], b = in[2];
                    part[0][8u * y + x] = down(19595 * r + 38470 * g + 7471 * b - (128 << 16), 12u);
                    part[1][8u * y + x] = down(-11059 * r - 21709 * g + 32768 * b, 12u);
                    part[2][8u * y + x] = down(32768 * r - 27439 * g - 5329 * b, 12u);
                }
            for (U c = 0u; c < 3u; ++c) {
                const struct sent *dc = &codes[0][c > 0u], *ac = &codes[1][c > 0u];
                int32_t out[64];
                write_block(part[c], quant[c > 0u], out);
                const int32_t change = out[0] - before[c];
                before[c] = out[0];
                put_bits(&w, dc->code[size_of(change)], dc->size[size_of(change)]);
                put_number(&w, change, size_of(change));
                U zeros = 0u;
                for (U i = 1u; i < 64u; ++i) {
                    const int32_t v = out[zigzag[i]];
                    if (!v) {
                        ++zeros;
                        continue;
                    }
                    for (; zeros > 15u; zeros -= 16u)
                        put_bits(&w, ac->code[0xF0], ac->size[0xF0]);
                    put_bits(&w, ac->code[zeros << 4 | size_of(v)], ac->size[zeros << 4 | size_of(v)]);
                    put_number(&w, v, size_of(v));
                    zeros = 0u;
                }
                if (zeros)
                    put_bits(&w, ac->code[0], ac->size[0]);
            }
        }
    if (w.count)
        put_bits(&w, 0x7Fu, 8u - w.count);
    put(&w, 0xFFu);
    put(&w, 0xD9u);
    return w.many;
}

/* ---- light ----
 * 1 is a white of 100 % reflection in the light of the scene; a gray card is 0.18. */
void still_light(const uint16_t *rgb, U many, double *light) /* the curve of sRGB, IEC 61966-2-1, backward */
{
    static double table[4081];
    for (U i = 0u; i < 4081u; ++i) {
        const double v = i / 4080.0;
        table[i] = v <= 0.04045 ? v / 12.92 : power_of((v + 0.055) / 1.055, 2.4);
    }
    for (U i = 0u; i < many; ++i)
        light[i] = table[rgb[i]];
}

/* The average in an area: first column and line, then those behind the last */
void light_mean(const double *light, U wide, const U area[4], double out[3])
{
    out[0] = out[1] = out[2] = 0.0;
    for (U y = area[1]; y < area[3]; ++y)
        for (U x = area[0]; x < area[2]; ++x)
            for (U c = 0u; c < 3u; ++c)
                out[c] += light[3u * (y * wide + x) + c];
    for (U c = 0u; c < 3u; ++c)
        out[c] /= (double)(area[2] - area[0]) * (area[3] - area[1]);
}

/* The tone curves, light to 0 ... 1.
 * NORMAL is not Canon's, which is not published: the one of ITU-R BT.709 with a shoulder from 65 % on, so that light clips 3.4 stops above a gray
 * card. The card gets the middle of the green range of false_color_levels.c, one stop more the pink one.
 * LOG3 is Canon Log 3 as published, with 1 at 90 % reflection. It clips at the 16 fold of that.
 * PQ is SMPTE ST 2084. A gray card has 26 nits, the middle of the green range, and light clips at the usual code 732.
 * The colors of LOG3 and PQ are those of BT.2020, as in the camera. */
enum { NORMAL, LOG3, PQ };
#define SHOULDER 0.65
#define NORMAL_CLIP 1.9
#define PQ_NITS (26.0 / 0.18) /* of a white */
#define PQ_CLIP (716.5 / PQ_NITS)
static double pq(double nits)
{
    const double y = power_of(nits / 10000.0, 2610.0 / 16384.0);
    return power_of((3424.0 / 4096.0 + 2413.0 / 128.0 * y) / (1.0 + 2392.0 / 128.0 * y), 2523.0 / 32.0);
}
static double curve(U kind, double light)
{
    if (kind == LOG3) {
        const double x = light / 0.9;
        return x > 0.014 ? 0.36726845 * log2_of(14.98325 * x + 1.0) / 3.32192809488736234787 + 0.12240537 : 1.9754798 * x + 0.12512219;
    }
    if (kind == PQ)
        return pq(light * PQ_NITS);
    const double x = light * 0.96, from = 0.4265448697205788; /* the light at SHOULDER */
    if (x < 0.018)
        return 4.5 * x;
    if (x < from)
        return 1.099 * power_of(x, 0.45) - 0.099;
    const double stops = log2_of(NORMAL_CLIP * 0.96 / from), part = log2_of(x / from) / stops;
    /* 0.2336...: how steep the curve is at SHOULDER, for each stop */
    return part >= 1.0 ? 1.0 : SHOULDER + (1.0 - SHOULDER) * (1.0 - power_of(1.0 - part, 0.23362525720772956 * stops / (1.0 - SHOULDER)));
}
double curve_at(U kind, double light)
{
    return curve(kind, light);
}

/* reading the sensor, and the light itself */
static double noise_width(double light)
{
    return power_of(4e-7 + 2.5e-5 * light, 0.5);
}

static uint64_t state;
static double noise(void) /* nearly a normal distribution with the width 1 */
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    const uint64_t n = state * 0x2545F4914F6CDD1Du;
    const int32_t sum = (int32_t)(n & 0xFFFFu) + (int32_t)(n >> 16 & 0xFFFFu) + (int32_t)(n >> 32 & 0xFFFFu) + (int32_t)(n >> 48) - 131070;
    return sum * (1.7320508075688772 / 65536.0);
}

/* gain: exposure and color of the light, for red, green and blue. above: how much of the light over 0.6 the still has lost; it ends at white, a
 * lamp does not. grain: 1 is the noise of a good sensor, 0 none. out: "wide" x "high" points of 10 bits a color */
#define STEPS 65536u
static const double to_2020[3][3] = {{0.6274, 0.3293, 0.0433}, {0.0691, 0.9195, 0.0114}, {0.0164, 0.0880, 0.8956}}; /* ITU-R BT.2087: light in the colors of BT.709 */
void develop(const double *light, U from_wide, U from_high, const double gain[3], double above, double grain, U kind, uint16_t *out, U wide, U high)
{
    static double level[STEPS + 1u], width[STEPS + 1u]; /* the code of a light, and the width of its noise */
    const double clip = kind == LOG3 ? 16.0 * 0.9 : kind == PQ ? PQ_CLIP : NORMAL_CLIP, most = kind == LOG3 ? 4.0 : clip, step = most / STEPS;
    for (U i = 0u; i <= STEPS; ++i) {
        level[i] = curve(kind, i * step) * 1023.0;
        width[i] = grain * noise_width(i * step);
    }
    state = 0x9E3779B97F4A7C15u;
    for (U y = 0u; y < high; ++y) {
        double line = (y + 0.5) * from_high / high - 0.5;
        line = line < 0.0 ? 0.0 : line > from_high - 1.0 ? from_high - 1.0 : line;
        const U y0 = (U)line, y1 = y0 + 1u < from_high ? y0 + 1u : y0;
        for (U x = 0u; x < wide; ++x) {
            double across = (x + 0.5) * from_wide / wide - 0.5;
            across = across < 0.0 ? 0.0 : across > from_wide - 1.0 ? from_wide - 1.0 : across;
            const U x0 = (U)across, x1 = x0 + 1u < from_wide ? x0 + 1u : x0;
            const double a = across - x0, d = line - y0;
            double from[3], point[3];
            for (U c = 0u; c < 3u; ++c) {
                const double upper = light[3u * (y0 * from_wide + x0) + c] * (1.0 - a) + light[3u * (y0 * from_wide + x1) + c] * a;
                const double lower = light[3u * (y1 * from_wide + x0) + c] * (1.0 - a) + light[3u * (y1 * from_wide + x1) + c] * a;
                double l = upper * (1.0 - d) + lower * d;
                if (l > 0.6)
                    l *= 1.0 + above * (l - 0.6) * (l - 0.6) / 0.16;
                from[c] = point[c] = l * gain[c];
            }
            for (U c = 0u; kind != NORMAL && c < 3u; ++c)
                point[c] = to_2020[c][0] * from[0] + to_2020[c][1] * from[1] + to_2020[c][2] * from[2];
            for (U c = 0u; c < 3u; ++c) {
                double l = point[c];
                l += (l < most ? width[(U)(l / step)] : grain * noise_width(l)) * noise();
                l = l < 0.0 ? 0.0 : l > clip ? clip : l;
                const double v = (l < most ? level[(U)(l / step + 0.5)] : curve(kind, l) * 1023.0) + 0.5;
                *out++ = (uint16_t)(v > 1023.0 ? 1023.0 : v);
            }
        }
    }
}

/* Adds noise to levels of 10 bits that have none. width: in levels */
void roughen(const uint16_t *in, uint16_t *out, U many, double width)
{
    state = 0x9E3779B97F4A7C15u;
    for (U i = 0u; i < many; ++i) {
        const double v = in[i] + width * noise() + 0.5;
        out[i] = (uint16_t)(v < 0.0 ? 0.0 : v > 1023.0 ? 1023.0 : v);
    }
}

/* ---- the diagrams ---- */
#define ONE_LINE 1u
#define YPBPR 2u
#define RGB 4u
#define VECTOR 8u
/* As in scopes_lines.c, 4096 is 1: red, green and blue in Y, then the factors of Cb and Cr. By the curve: BT.709, BT.2020 */
static const int32_t standards[3][5] = {{871, 2929, 296, 2207, 2601}, {1076, 2777, 243, 2227, 2841}, /* Log: color has 896 codes, brightness 876 */
                                        {1076, 2777, 243, 2177, 2778}};
static void signals(U kind, U curve_of, const uint16_t p[3], int32_t out[3])
{
    const int32_t *const s = standards[curve_of], r = p[0], g = p[1], b = p[2], y = (s[0] * r + s[1] * g + s[2] * b + 2048) >> 12;
    if (kind == RGB) {
        out[0] = r, out[1] = g, out[2] = b;
        return;
    }
    out[0] = y;
    out[1] = 512 + down((b - y) * s[3] + 2048, 12u);
    out[2] = 512 + down((r - y) * s[4] + 2048, 12u);
}

/* cells: how many points fall into each cell. second: 1 where one of them lies in the area of the spot: columns edges[0] to [1], lines [2] to [3].
 * only: the one line of the picture that is counted, for ONE_LINE. Returns how many points (for the vectorscope: pairs) were
 * counted; one that is above the range is not. */
U count(const uint16_t *rgb, U wide, U high, U curve_of, U kind, U only, U memory, U gain, U lowest, U spot, const U edges[4], U *cells, uint8_t *second)
{
    const U parts = kind <= ONE_LINE ? 1u : kind == VECTOR ? 0u : 3u, across = memory / (parts == 3u ? 4u : 1u);
    U counted = 0u;
    for (U y = 0u; y < high; ++y)
        for (U x = 0u; x < wide; ++x, rgb += 3) {
            if (kind == ONE_LINE && y != only)
                continue;
            if (kind == VECTOR && (x & 1u))
                continue;
            const U marked = spot && x >= edges[0] && x <= edges[1] && y >= edges[2] && y <= edges[3];
            int32_t s[3];
            uint16_t p[3] = {rgb[0], rgb[1], rgb[2]};
            for (U c = 0u; kind == VECTOR && c < 3u; ++c) /* the live picture is 4:2:2: two points beside each other have one color */
                p[c] = (uint16_t)((rgb[c] + rgb[3u + c] + 1u) >> 1);
            signals(kind, curve_of, p, s);
            if (!parts) {
                const U cell = (255u - ((U)s[2] >> 2)) * memory + ((U)s[1] >> 2);
                ++cells[cell];
                second[cell] |= (uint8_t)marked;
                ++counted;
                continue;
            }
            for (U i = 0u; i < parts; ++i) { /* all that is darker than the lowest level is counted in the lowest line */
                const U up = (U)s[i] < lowest ? 0u : ((U)s[i] - lowest) >> (3u - gain);
                if (up > 127u)
                    continue;
                const U cell = (127u - up) * memory + x * across / wide + i * across;
                ++cells[cell];
                second[cell] |= (uint8_t)marked;
                ++counted;
            }
        }
    return counted;
}

static U code(int32_t v)
{
    return v < 0 ? 0u : v > 1023 ? 1023u : (U)v;
}
/* A frame at half its size, as the camera has a live picture or an image in its memory: Cb, Y, Cr, Y with 10 bits each for two points beside each other
 * (counted_picture.h) */
void pack(const uint16_t *rgb, U wide, U high, U curve_of, uint8_t *out)
{
    for (U y = 0u; y + 1u < high; y += 2u)
        for (U x = 0u; x + 3u < wide; x += 4u, out += 5) {
            const uint16_t *const p = rgb + 3u * (wide * y + x), *const q = p + 3u * wide;
            uint16_t point[2][3], middle[3];
            int32_t first[3], second[3], both[3];
            for (U c = 0u; c < 3u; ++c) {
                for (U i = 0u; i < 2u; ++i)
                    point[i][c] = (uint16_t)((p[6u * i + c] + p[6u * i + 3u + c] + q[6u * i + c] + q[6u * i + 3u + c] + 2u) >> 2);
                middle[c] = (uint16_t)((point[0][c] + point[1][c] + 1u) >> 1);
            }
            signals(0u, curve_of, point[0], first);
            signals(0u, curve_of, point[1], second);
            signals(0u, curve_of, middle, both);
            const uint64_t bits = (uint64_t)code(both[1]) | (uint64_t)code(first[0]) << 10 | (uint64_t)code(both[2]) << 20 | (uint64_t)code(second[0]) << 30;
            for (U i = 0u; i < 5u; ++i)
                out[i] = (uint8_t)(bits >> 8u * i);
        }
}

/* ---- what is seen ----
 * A smaller copy: each point is the average of the area that it covers. ranges: first level, last level (12 bits), red, green, blue; a point whose
 * brightness lies in one of them gets its color. */
void shrink(const uint16_t *rgb, U wide, U high, uint8_t *out, U w, U h, const U *ranges, U many)
{
    for (U y = 0u; y < h; ++y)
        for (U x = 0u; x < w; ++x, out += 3) {
            uint64_t sum[3] = {0u, 0u, 0u};
            for (U j = y * high / h; j * h < (y + 1u) * high; ++j) {
                const U top = j * h > y * high ? j * h : y * high, end = (j + 1u) * h < (y + 1u) * high ? (j + 1u) * h : (y + 1u) * high;
                for (U i = x * wide / w; i * w < (x + 1u) * wide; ++i) {
                    const U left = i * w > x * wide ? i * w : x * wide, right = (i + 1u) * w < (x + 1u) * wide ? (i + 1u) * w : (x + 1u) * wide;
                    const uint16_t *in = rgb + 3u * (j * wide + i);
                    for (U c = 0u; c < 3u; ++c)
                        sum[c] += (uint64_t)in[c] * (end - top) * (right - left);
                }
            }
            uint16_t p[3];
            int32_t s[3];
            for (U c = 0u; c < 3u; ++c) {
                p[c] = (uint16_t)((sum[c] + (uint64_t)wide * high / 2u) / ((uint64_t)wide * high));
                out[c] = (uint8_t)((p[c] * 255u + 511u) / 1023u);
            }
            signals(0u, NORMAL, p, s);
            for (const U *range = ranges; range < ranges + 5u * many; range += 5)
                if (4u * (U)s[0] + 3u >= range[0] && 4u * (U)s[0] <= range[1])
                    for (U c = 0u; c < 3u; ++c)
                        out[c] = (uint8_t)range[2u + c];
        }
}

/* One line of a diagram over a line of the picture. rows: how many lines of cells it stands for. look: for each quarter of a line and each count how
 * much is left of the picture, and what is added (65025 is all). opacity: 0 to 255 */
void blend_row(uint8_t *out, U w, const uint8_t *cells, U memory, U rows, U left, U columns, const U look[4][256][4], U opacity)
{
    for (U x = 0u; x < w; ++x) {
        const U first = left + x * columns / w, end = left + (x + 1u) * columns / w;
        uint64_t sum[4] = {0u, 0u, 0u, 0u};
        U many = 0u;
        for (U y = 0u; y < rows; ++y)
            for (U i = first; i < (end > first ? end : first + 1u); ++i, ++many)
                for (U c = 0u; c < 4u; ++c)
                    sum[c] += look[i / (memory / 4u)][cells[y * memory + i]][c];
        for (U c = 0u; c < 3u; ++c) {
            const int32_t old = out[3u * x + c];
            const int32_t full = (int32_t)((old * sum[0] / many + 255u * (sum[1u + c] / many)) / 65025u);
            out[3u * x + c] = (uint8_t)(old + (full - old) * (int32_t)opacity / 255);
        }
    }
}
