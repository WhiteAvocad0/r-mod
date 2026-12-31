/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * CIE diagram (--cie-diagram, counted_picture.h): which colours a picture has, as the CIE 1931 chart shows them, whatever the camera records.
 *
 * Each two points of the picture go this way: Cb, Y and Cr to red, green and blue; the curve of the recording taken back, which gives light; from the
 * primaries of the recording to X, Y and Z; x = X / (X + Y + Z) to the right, y = Y / (X + Y + Z) up. All numbers come from published formulas (ITU-R
 * BT.601, BT.709, BT.2020 and SMPTE ST 2084, sRGB, Adobe RGB, Canon's papers on Canon Log and Cinema Gamut, and the CIE 1931 table for 2 degrees). */
#include "counted.h"
#include "counted_picture.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct counted_cie_state counted_cie_state;
#define S counted_cie_state
#define LINES 256u /* and cells of a line */
/* x = y = 0 stands in this cell, and 0.1 is 28 cells. So the whole chart fits: it ends at 0.884 */
#define COLUMN_OF_0 8
#define LINE_OF_0 247
#define CELLS_OF_1 280
#define FRACTION 12     /* bits of a code behind the point */
#define CODE_MOST 1023
#define LIGHT_MOST 254u
#define LINES_AT 5u     /* in the colours of the plan: that of the lines, behind the display and the background */
#define LINE_LIGHT 255u /* these cells have the colour of the lines (scopes_plan.c) */

/* Light at code 8 n, 2^24 at code 1023, none below black. PQ: 10,000 nit. In the two Canon Logs black is code 128, as these cameras record them, so
 * their range is in the curve */
#define LIGHTS 129u
enum { LIGHT_SRGB, LIGHT_ADOBE_RGB, LIGHT_CANON_LOG, LIGHT_PQ, LIGHT_CANON_LOG_3, LIGHT_CURVES };
#define LIGHT_NONE LIGHT_CURVES
static const uint32_t lights[LIGHT_CURVES][LIGHTS] DATA = {
    { /* sRGB */
        0, 10155, 20310, 30464, 40619, 50774, 61482, 73417, 86606, 101082, 116879, 134029, 152564, 172514, 193909, 216776, 241143, 267038, 294486,
        323513, 354144, 386403, 420314, 455900, 493185, 532190, 572938, 615450, 659747, 705851, 753781, 803558, 855201, 908731, 964165, 1021524,
        1080825, 1142087, 1205329, 1270567, 1337820, 1407105, 1478439, 1551839, 1627323, 1704905, 1784604, 1866434, 1950412, 2036555, 2124876,
        2215393, 2308120, 2403072, 2500264, 2599712, 2701430, 2805432, 2911733, 3020347, 3131289, 3244572, 3360211, 3478218, 3598609, 3721396,
        3846592, 3974212, 4104268, 4236774, 4371742, 4509185, 4649116, 4791549, 4936494, 5083966, 5233976, 5386537, 5541661, 5699360, 5859647,
        6022532, 6188029, 6356148, 6526902, 6700303, 6876362, 7055089, 7236498, 7420599, 7607404, 7796924, 7989169, 8184151, 8381882, 8582371,
        8785630, 8991671, 9200502, 9412136, 9626582, 9843852, 10063956, 10286905, 10512708, 10741376, 10972920, 11207349, 11444674, 11684906,
        11928053, 12174127, 12423136, 12675092, 12930003, 13187880, 13448733, 13712571, 13979404, 14249241, 14522092, 14797968, 15076876, 15358827,
        15643830, 15931894, 16223029, 16517244, 16814548,
    },
    { /* Adobe RGB */
        0, 390, 1793, 4373, 8232, 13447, 20080, 28183, 37803, 48981, 61753, 76153, 92213, 109962, 129427, 150633, 173604, 198364, 224935, 253336,
        283587, 315709, 349718, 385634, 423471, 463248, 504979, 548680, 594367, 642052, 691752, 743478, 797244, 853064, 910950, 970914, 1032968,
        1097125, 1163395, 1231790, 1302320, 1374997, 1449832, 1526834, 1606014, 1687382, 1770947, 1856720, 1944709, 2034925, 2127375, 2222070,
        2319018, 2418228, 2519708, 2623467, 2729514, 2837856, 2948501, 3061458, 3176735, 3294339, 3414277, 3536559, 3661190, 3788179, 3917532,
        4049257, 4183361, 4319851, 4458734, 4600017, 4743707, 4889810, 5038333, 5189282, 5342665, 5498487, 5656754, 5817474, 5980653, 6146296,
        6314409, 6484999, 6658072, 6833633, 7011689, 7192246, 7375308, 7560882, 7748973, 7939588, 8132731, 8328408, 8526625, 8727387, 8930699,
        9136567, 9344996, 9555991, 9769558, 9985701, 10204425, 10425737, 10649640, 10876140, 11105242, 11336951, 11571271, 11808207, 12047764,
        12289948, 12534762, 12782212, 13032301, 13285036, 13540419, 13798457, 14059153, 14322512, 14588538, 14857237, 15128611, 15402666, 15679407,
        15958836, 16240960, 16525781, 16813304,
    },
    { /* Canon Log */
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8070, 16467, 25204, 34296, 43756, 53600, 63843, 74502, 85592, 97132, 109140, 121634,
        134635, 148163, 162240, 176887, 192128, 207987, 224489, 241660, 259527, 278119, 297464, 317593, 338539, 360333, 383012, 406609, 431163,
        456713, 483299, 510962, 539747, 569698, 600864, 633294, 667038, 702150, 738686, 776703, 816261, 857423, 900253, 944820, 991194, 1039448,
        1089658, 1141904, 1196267, 1252835, 1311696, 1372943, 1436673, 1502987, 1571989, 1643789, 1718499, 1796239, 1877130, 1961300, 2048883,
        2140016, 2234844, 2333516, 2436189, 2543024, 2654190, 2769863, 2890225, 3015467, 3145787, 3281390, 3422490, 3569310, 3722083, 3881049,
        4046460, 4218577, 4397671, 4584026, 4777936, 4979708, 5189659, 5408122, 5635442, 5871977, 6118102, 6374204, 6640690, 6917979, 7206509,
        7506737, 7819136, 8144200, 8482442, 8834397, 9200621, 9581691, 9978211, 10390806, 10820127, 11266854, 11731691, 12215373, 12718664, 13242359,
        13787285, 14354303, 14944308, 15558232, 16197045, 16861757,
    },
    { /* PQ */
        0, 2, 9, 20, 36, 58, 87, 124, 169, 224, 291, 369, 461, 569, 693, 836, 999, 1185, 1396, 1633, 1901, 2201, 2536, 2910, 3326, 3788, 4299, 4865,
        5489, 6177, 6934, 7765, 8677, 9676, 10770, 11965, 13270, 14694, 16245, 17935, 19773, 21771, 23941, 26297, 28852, 31622, 34623, 37872, 41388,
        45190, 49301, 53742, 58539, 63717, 69305, 75333, 81832, 88838, 96387, 104520, 113277, 122706, 132854, 143774, 155522, 168158, 181745, 196354,
        212057, 228934, 247070, 266556, 287489, 309974, 334124, 360058, 387907, 417809, 449913, 484378, 521377, 561094, 603727, 649489, 698608,
        751329, 807918, 868657, 933852, 1003831, 1078947, 1159580, 1246140, 1339066, 1438833, 1545950, 1660969, 1784481, 1917126, 2059592, 2212623,
        2377019, 2553646, 2743436, 2947399, 3166622, 3402281, 3655649, 3928098, 4221115, 4536308, 4875417, 5240327, 5633076, 6055876, 6511122,
        7001412, 7529564, 8098634, 8711941, 9373090, 10085997, 10854918, 11684481, 12579722, 13546121, 14589647, 15716800, 16934668,
    },
    { /* Canon Log 3 */
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4075, 8150, 12225, 16321, 20594, 25081, 29794, 34743, 39941, 45401, 51135, 57156, 63481,
        70123, 77099, 84426, 92120, 100202, 108689, 117603, 126965, 136798, 147124, 157969, 169360, 181322, 193886, 207081, 220939, 235494, 250780,
        266834, 283695, 301403, 320000, 339533, 360047, 381591, 404219, 427983, 452941, 479154, 506684, 535597, 565963, 597855, 631350, 666527,
        703473, 742275, 783026, 825826, 870776, 917985, 967566, 1019638, 1074327, 1131765, 1192088, 1255443, 1321981, 1391863, 1465257, 1542338,
        1623293, 1708316, 1797611, 1891394, 1989889, 2093333, 2201975, 2316077, 2435912, 2561769, 2693950, 2832774, 2978573, 3131699, 3292519,
        3461420, 3638809, 3825112, 4020776, 4226273, 4442095, 4668763, 4906821, 5156841, 5419425, 5695203, 5984839, 6289030, 6608506, 6944036,
        7296427, 7666525, 8055220, 8463447, 8892188, 9342473, 9815385, 10312060, 10833694, 11381540, 11956915, 12561202, 13195855, 13862400, 14562438,
        15297653, 16069813, 16880774,
    },
};
static const uint8_t light_of[PICTURE_CURVES] DATA = {LIGHT_SRGB, LIGHT_ADOBE_RGB, LIGHT_CANON_LOG, LIGHT_PQ, LIGHT_NONE, LIGHT_CANON_LOG_3};
/* A hundredth of a white wall, with PQ 1 nit: below it the noise makes the colour */
static const uint32_t darks[LIGHT_CURVES] DATA = {167772u, 167772u, 20223u, 1678u, 10294u};

/* Of red, green and blue: X, then Y, then X + Y + Z, 4096 is 1. White is D65 for all */
enum { GAMUT_709, GAMUT_2020, GAMUT_CINEMA, GAMUT_ADOBE_RGB, GAMUTS };
static const int16_t primaries[GAMUTS][9] DATA = {
    {1689, 1465, 739, 871, 2929, 296, 2639, 4882, 4928},        /* BT.709, sRGB */
    {2609, 592, 692, 1076, 2777, 243, 3685, 3484, 5280},        /* BT.2020 */
    {2933, 531, 429, 1070, 3562, -536, 3963, 3125, 5362},       /* Cinema Gamut */
    {2362, 760, 771, 1218, 2570, 308, 3691, 3619, 5140},        /* Adobe RGB */
};
static const uint8_t gamuts[PICTURE_MATRICES] DATA = {GAMUT_709, GAMUT_709, GAMUT_2020, GAMUT_CINEMA};

/* Cr for red, Cb and Cr for green, Cb for blue, 4096 is 1; for BT.709, BT.601 and BT.2020. Cinema Gamut is coded as BT.709 */
enum { CODES_FULL, CODES_LOG, CODES_NARROW, CODES };
static const int16_t from_colours[CODES][3][4] __attribute__((aligned(4))) DATA = {
    {{6450, -767, -1917, 7601}, {5743, -1410, -2925, 7258}, {6040, -674, -2340, 7706}},     /* 0 to 1023 */
    {{6306, -750, -1875, 7431}, {5614, -1378, -2860, 7096}, {5905, -659, -2288, 7534}},     /* Log: 896 codes for Cb and Cr, 876 for Y */
    {{7365, -876, -2189, 8678}, {6557, -1609, -3340, 8287}, {6896, -770, -2672, 8799}},     /* 64 to 940, made to 0 to 1023 */
};

#define FACTOR_BITS 14u
#define POINTS_LEAST 32768u /* with fewer the light of a cell would run over */

CODE uint32_t counted_cie_begin(const struct counted_picture *picture, uint32_t points)
{
    if (picture->matrix >= PICTURE_MATRICES || picture->range >= PICTURE_RANGES || picture->curve >= PICTURE_CURVES || points < POINTS_LEAST ||
        light_of[picture->curve] == LIGHT_NONE)
        return 0u;
    const uint32_t light = light_of[picture->curve], log = light == LIGHT_CANON_LOG || light == LIGHT_CANON_LOG_3;
    const uint32_t narrow = !log && picture->range != PICTURE_0_255 && picture->range != PICTURE_0_1023;
    S.light = lights[light];
    S.dark = darks[light];
    S.xyz = primaries[light == LIGHT_ADOBE_RGB ? (uint32_t)GAMUT_ADOBE_RGB : gamuts[picture->matrix]];
    S.colours = from_colours[log ? CODES_LOG : narrow ? CODES_NARROW : CODES_FULL][picture->matrix == PICTURE_CINEMA_GAMUT ? PICTURE_709 : picture->matrix];
    S.black = narrow ? 64 : 0;
    S.gain = narrow ? 4783 : 4096; /* 64 to 940 becomes 0 to 1023 */
    S.factor = counted_quotient(UNIT_POINTS << FACTOR_BITS, points, 17u);
    return 1u;
}

/* The light of a code, straight between two numbers of the curve */
CODE static uint32_t light(int32_t code)
{
    code = code < 0 ? 0 : code > CODE_MOST << FRACTION ? CODE_MOST << FRACTION : code;
    const uint32_t at = (uint32_t)code >> (FRACTION + 3), part = (uint32_t)code >> (FRACTION - 4) & 127u;
    return S.light[at] + ((S.light[at + 1u] - S.light[at]) * part >> 7);
}

/* Where part / all stands on an axis that begins in the cell "zero" and goes up or down; rounded. 512 more keep the number positive on its way */
CODE static uint32_t on_axis(int32_t part, int32_t all, int32_t zero)
{
    return counted_quotient((uint32_t)((512 + zero) * all + (all >> 1) + part), (uint32_t)all, 11u) - 512u;
}

CODE uint32_t counted_cie_cell(uint32_t y, uint32_t cb, uint32_t cr)
{
    const int32_t level = ((int32_t)y - S.black) * S.gain, u = (int32_t)cb - 512, v = (int32_t)cr - 512;
    uint32_t r = light(level + S.colours[0] * v), g = light(level + S.colours[1] * u + S.colours[2] * v), b = light(level + S.colours[3] * u);
    if (r < S.dark && g < S.dark && b < S.dark)
        return COUNTED_NO_CELL;
    while ((r | g | b) >> 17) { /* only their shares count, and so the products below fit */
        r >>= 1;
        g >>= 1;
        b >>= 1;
    }
    const int16_t *const m = S.xyz;
    const int32_t red = (int32_t)r, green = (int32_t)g, blue = (int32_t)b;
    const int32_t x = (m[0] * red + m[1] * green + m[2] * blue) >> 10, up = (m[3] * red + m[4] * green + m[5] * blue) >> 10;
    const int32_t all = (m[6] * red + m[7] * green + m[8] * blue) >> 10; /* never 0: one of the three is not dark */
    const uint32_t column = on_axis(CELLS_OF_1 * x, all, COLUMN_OF_0), line = on_axis(-CELLS_OF_1 * up, all, LINE_OF_0);
    return column < LINES && line < LINES ? line * LINES + column : COUNTED_NO_CELL; /* Cinema Gamut has colours beyond the chart */
}

/* The mean of both brightnesses with their common colour. Two for each pair, as many as it has points */
CODE void counted_cie_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const half[2])
{
    for (const uint8_t *p = points; pairs; --pairs, p += 5) {
        struct counted_pair pair;
        counted_pair_read(&pair, p);
        const uint32_t cell = counted_cie_cell((pair.y[0] + pair.y[1]) >> 1, pair.cb, pair.cr);
        if (cell != COUNTED_NO_CELL)
            counts_add(half, cell);
    }
}

/* The window of the vectorscope with the whole chart in it, also when only the middle of the vectorscope was chosen. A spot has no meaning here */
#define ONCE 0u
#define TWICE 3u
CODE void counted_cie_plan(uint32_t finder)
{
    struct scopes_plan *const plan = &scopes_state.plan;
    uint32_t *const layer = plan->layer, lines[3];
    (void)scopes_plan_make(SCOPES_VECTORSCOPE, 2048u, 1080u, plan); /* the size is for the unit only, and this one it knows */
    for (uint32_t i = 0u; i < 3u; ++i)
        lines[i] = plan->colour[LINES_AT + i];
    scopes_look(plan, SCOPES_VECTORSCOPE, finder);
    for (uint32_t i = 0u; i < 3u; ++i)
        plan->colour[LINES_AT + i] = lines[i];
    plan->spot = 0u;
    layer[6] = layer[7] = 0u;
    layer[10] = layer[11] = LINES;
    layer[12] = video_setting_used(VIDEO_SET_VECTOR_SIZE) == VIDEO_NORMAL ? ONCE : TWICE;
    scopes_look_place(plan, SCOPES_VECTORSCOPE);
}

/* ---- the lines ---- */

/* The light of a cell with this count */
CODE static uint32_t seen(uint32_t count)
{
    const uint32_t light = (count & ~COUNTS_LINE) * S.factor >> FACTOR_BITS;
    return light < LIGHT_MOST ? light : LIGHT_MOST;
}

/* Column and line of each corner: the triangles of BT.709 and of BT.2020, and the colours of the rainbow from 390 to 700 nm with the straight line
 * between its ends. Between two of these corners the true line is never a cell away */
static const uint8_t corners[][2] DATA = {
    {187, 155}, {92, 79}, {50, 230}, {187, 155},
    {206, 165}, {56, 24}, {45, 234}, {206, 165},
    {57, 246}, {45, 235}, {32, 207}, {19, 158}, {10, 96}, {9, 58}, {13, 33}, {17, 22}, {23, 16}, {31, 13}, {47, 19}, {74, 37}, {116, 76},
    {214, 173}, {57, 246},
};
#define TRIANGLE 4u /* corners, the first one again at the end */
#define RAINBOW_LIGHT 64u

/* From one corner to the other, one cell wide. A cell in which a point of the picture is seen stays */
CODE static void stroke(const uint8_t from[2], const uint8_t to[2], uint32_t count, volatile uint16_t *const half[2])
{
    int32_t dx = to[0] - from[0], dy = to[1] - from[1], cell = from[1] * (int32_t)LINES + from[0];
    const int32_t right = dx < 0 ? -1 : 1, down = dy < 0 ? -(int32_t)LINES : (int32_t)LINES;
    dx *= right;
    dy = dy < 0 ? -dy : dy;
    int32_t off = dx - dy;
    for (int32_t left = dx > dy ? dx : dy; left >= 0; --left) {
        volatile uint16_t *const at = &half[(uint32_t)cell / COUNTS_HALF][(uint32_t)cell % COUNTS_HALF];
        const uint32_t there = *at;
        if (!(there & COUNTS_LINE) && !seen(there)) /* the corners of BT.2020 lie on the rainbow */
            *at = (uint16_t)count;
        const int32_t twice = 2 * off;
        if (twice > -dy) {
            off -= dy;
            cell += right;
        }
        if (twice < dx) {
            off += dx;
            cell += down;
        }
    }
}

CODE void counted_cie_lines(volatile uint16_t *const half[2])
{
    uint32_t weak = 0u; /* a count with the light of the rainbow: how large it is, the size of the picture says */
    while (seen(weak) < RAINBOW_LIGHT)
        ++weak;
    for (uint32_t i = 1u; i < sizeof corners / sizeof *corners; ++i)
        if (i != TRIANGLE && i != 2u * TRIANGLE)
            stroke(corners[i - 1u], corners[i], i < 2u * TRIANGLE ? COUNTS_LINE : weak, half);
}

CODE void counted_cie_row(uint32_t row, volatile uint16_t *const half[2], volatile uint32_t *map)
{
    struct counted_cells cells = {map, 0u, 0u};
    const uint32_t first = row * 2u * LINES;
    for (uint32_t x = 0u; x < 2u * LINES; ++x) {
        const uint32_t cell = first + x, count = half[cell / COUNTS_HALF][cell % COUNTS_HALF];
        counted_put(&cells, (count & COUNTS_LINE ? LINE_LIGHT : seen(count)) << 2 | (x / 128u & 1u));
    }
}
