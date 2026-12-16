/* Issue #34: black bars instead of old memory in the preview and thumbnail of an XPan JPEG (mpf_letterbox.h). */
#include "mpf_letterbox.h"

#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* The whole request E0CD9392 builds for 16:9 Large (record E1D55810), addresses left out. */
static const uint32_t stock[MPF_REQUEST_WORDS] DATA = {
    [8] = MPF_WIDTH, [10] = MPF_WIDTH,
    [15] = 640u, [16] = 640u, [17] = 640u, [18] = 2u, [MPF_READ_ROWS] = MPF_STOCK_ROWS,
    [23] = 1u, [24] = 1u, [25] = 1u, [26] = 1u, [27] = 15u, [28] = 16u,
};
_Static_assert(MPF_STOCK_ROWS * 15u / 16u == MPF_HEIGHT && !(MPF_STOCK_ROWS % 16u), "stock preview geometry");
_Static_assert(XPAN_LARGE_HEIGHT / 4u < MPF_STOCK_ROWS && !(XPAN_LARGE_HEIGHT % 8u), "the crop leaves rows unwritten");
_Static_assert(!(MPF_ROW_BYTES % 32u), "rows are whole bus lines");

/* Step 1 of a buffer always ends before step 2 of the same buffer starts, so one word per buffer is enough. */
static volatile struct {
    uint32_t low, high, height;
} sources[MPF_SLOTS];

CODE uint32_t xpan_mpf_plan(uint32_t height, struct mpf_plan *out)
{
    uint32_t written = height / 4u;
    if ((height & 7u) || written < 16u || written >= MPF_STOCK_ROWS)
        return 0u;
    out->read = written & ~15u;
    out->skip = (written - out->read) / 2u;
    out->rows = out->read / 16u * 15u;
    out->top = (MPF_HEIGHT - out->rows) / 2u & ~1u;
    return 1u;
}

CODE void xpan_mpf_source(uint32_t low, uint32_t high, uint32_t height)
{
    uint32_t use = MPF_SLOTS;
    for (uint32_t i = 0u; i < MPF_SLOTS; ++i) {
        if (sources[i].height && sources[i].low == low && sources[i].high == high) {
            use = i;
            break;
        }
        if (!sources[i].height && use == MPF_SLOTS)
            use = i;
    }
    if (!height) { /* a stock picture now lies there */
        if (use < MPF_SLOTS)
            sources[use].height = 0u;
        return;
    }
    if (use == MPF_SLOTS) /* four photos never reached step 2 */
        use = 0u;
    sources[use].height = 0u;
    sources[use].low = low;
    sources[use].high = high;
    sources[use].height = height;
}

/* The cropped height of that buffer, once. */
CODE static uint32_t take(uint32_t low, uint32_t high)
{
    for (uint32_t i = 0u; i < MPF_SLOTS; ++i) {
        uint32_t height = sources[i].height;
        if (height && sources[i].low == low && sources[i].high == high) {
            sources[i].height = 0u;
            return height;
        }
    }
    return 0u;
}

CODE uint32_t xpan_mpf_apply(uint32_t *request, uint32_t window, void (*fill)(uint32_t, uint32_t))
{
    struct mpf_plan plan;
    uint32_t height = take(request[MPF_IN_LOW], request[MPF_IN_HIGH]), out = request[MPF_OUT_LOW];
    if (!height || !xpan_mpf_plan(height, &plan) || window != MPF_WINDOW_VALUE)
        return 0u;
    for (uint32_t i = 0u; i < MPF_REQUEST_WORDS; ++i)
        if (i != MPF_IN_LOW && i != MPF_IN_HIGH && i != MPF_OUT_LOW && i != MPF_OUT_HIGH && request[i] != stock[i])
            return 0u;
    if (request[MPF_OUT_HIGH] != MPF_OUT_CHANNEL || (out & 31u) || !out ||
        out > MPF_WINDOW_BYTES - MPF_HEIGHT * MPF_ROW_BYTES)
        return 0u;
    uint32_t in = request[MPF_IN_LOW] + plan.skip * MPF_ROW_BYTES;
    if (in < request[MPF_IN_LOW]) /* the address would leave its channel */
        return 0u;
    uint32_t end = plan.top + plan.rows;
    fill(MPF_CPU_WINDOW | out, plan.top * MPF_ROW_BYTES);
    fill((MPF_CPU_WINDOW | out) + end * MPF_ROW_BYTES, (MPF_HEIGHT - end) * MPF_ROW_BYTES);
    request[MPF_IN_LOW] = in;
    request[MPF_OUT_ROW] = plan.top;
    request[MPF_READ_ROWS] = plan.read;
    return 1u;
}

#ifdef OBSERVER_FIRMWARE
_Static_assert(sizeof(uintptr_t) == 4u, "native address ABI");
CODE static void clear(uint32_t address, uint32_t bytes)
{
    volatile uint64_t *p = (volatile uint64_t *)(uintptr_t)address;
    for (uint32_t n = bytes / 8u; n; --n)
        *p++ = 0u;
}

CODE void xpan_mpf_letterbox(uint32_t *request)
{
    /* Canon's own converter reads this register the same way (E091BF50). */
    if (xpan_mpf_apply(request, *(const volatile uint32_t *)(uintptr_t)MPF_WINDOW_REGISTER, clear))
        __asm__ volatile("dsb" ::: "memory"); /* the bars are in memory before the engine starts */
}
#endif
