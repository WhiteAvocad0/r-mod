/* Opt-in --crop-ratio camera: the ratio after power-off (crop_store.h). */
#include "crop_store.h"
#include "crop_ratio.h"
#ifdef OBSERVER_FIRMWARE
#include "hw_jpeg_inject.h"
#include "root_native.h"
#if defined(R5_SCREENSHOT) && R5_SCREENSHOT
#include "one_press.h"
#endif
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif
#define A crop_store_api
#define FD_MIN 3 /* Canon's own files use 0..2 */

static const char path[] DATA = CROP_STORE_PATH, drive[] DATA = CROP_STORE_DRIVE;
static uint32_t file[CROP_STORE_BYTES / 4u] __attribute__((aligned(64)));
#ifdef CROP_RATIO_HOST
const uint32_t *const crop_store_host_file = file;
#endif
static uint32_t ticks, loaded, changed_tick;
static uint32_t pending; /* read from the card, not in use yet */
static uint32_t seen, saved; /* VALUE of the newest and of the stored setting */
/* The active height and the typed one, in one word. */
#define VALUE(height, kept) ((height) | (kept) << 16)

CODE static uint32_t sum(const volatile uint32_t *f)
{
    uint32_t s = UINT32_C(0x52353231);
    for (uint32_t i = 0u; i < CROP_STORE_BYTES / 4u - 1u; ++i)
        s = (s << 5 | s >> 27) ^ f[i];
    return s;
}

CODE static void load(void)
{
    int32_t fd = A.open(path, 0u);
    if (fd < FD_MIN)
        return;
    const volatile uint32_t *f = A.uncached(file, CROP_STORE_BYTES);
    int32_t got = A.read_file(fd, (void *)(uintptr_t)f, CROP_STORE_BYTES);
    (void)A.close(fd);
    if (got != (int32_t)CROP_STORE_BYTES || f[0] != CROP_STORE_MAGIC || f[1] != CROP_STORE_VERSION || f[3] != ~f[2] ||
        f[CROP_STORE_BYTES / 4u - 1u] != sum(f))
        return;
    uint32_t height = f[2] & 0xffffu, kept = f[2] >> 16;
    if (!crop_ratio_height_ok(height) || (kept && !crop_ratio_height_ok(kept)))
        return;
    saved = pending = f[2];
}

CODE static void save(uint32_t value)
{
    volatile uint32_t *f = file; /* volatile: no memset is linked */
    for (uint32_t i = 0u; i < CROP_STORE_BYTES / 4u; ++i)
        f[i] = 0u;
    f[0] = CROP_STORE_MAGIC;
    f[1] = CROP_STORE_VERSION;
    f[2] = value;
    f[3] = ~value;
    f[CROP_STORE_BYTES / 4u - 1u] = sum(f);
    (void)A.remove(path); /* absent is fine */
    int32_t fd = A.create(path);
    if (fd < FD_MIN)
        return;
    uint32_t phys[2] = {0u, 0u}, va = (uint32_t)(uintptr_t)file;
    if (A.map(phys, va, CROP_STORE_BYTES, 0u, 1u) == 0) {
        (void)A.write64(fd, 0u, phys[0], phys[1], CROP_STORE_BYTES); /* a short file is not ours at the next start */
        (void)A.unmap(va, CROP_STORE_BYTES, 0u, 1u);
    }
    (void)A.close(fd);
    (void)A.flush(drive);
}

CODE void crop_store_step(void)
{
    uint32_t now = ++ticks;
    if (!loaded) {
        if (now < CROP_STORE_BOOT_TICKS || !A.idle())
            return;
        saved = VALUE(XPAN_LARGE_HEIGHT, 0u); /* no file means this */
        loaded = 1u;
        load();
    }
    if (pending) { /* a busy camera must not lose it, or the save below would store the start value */
        if (!crop_ratio_restore(pending & 0xffffu, pending >> 16))
            return;
        pending = 0u;
    }
    uint32_t value = VALUE(crop_ratio_active()->height, crop_ratio_kept());
    if (value != seen) {
        seen = value;
        changed_tick = now;
    }
    if (value == saved || now - changed_tick < CROP_STORE_QUIET_TICKS || !A.idle())
        return;
    saved = value; /* also after a failure: the next change tries again */
    save(value);
}

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t word(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE static uint32_t native_idle(void)
{
#if defined(R5_SCREENSHOT) && R5_SCREENSHOT
    uint32_t job = __atomic_load_n(&one_press_state.state, __ATOMIC_ACQUIRE);
    if (job == OP_STARTED || job == OP_ENDING || __atomic_load_n(&inject_guard.capture, __ATOMIC_ACQUIRE) ||
        __atomic_load_n(&inject_guard.busy, __ATOMIC_ACQUIRE))
        return 0u;
#endif
    return root_mod_active() && !(word(CROP_RATIO_JOB_MAIN) | word(CROP_RATIO_JOB_SUB) | word(CROP_RATIO_REC_STATE) |
                                  word(CROP_RATIO_DEVELOP));
}
CODE static void *native_uncached(void *buffer, uint32_t bytes)
{
    ((void (*)(void *, uint32_t))INJECT_DCACHE_INVALIDATE)(buffer, bytes);
    return (void *)((uintptr_t)buffer | INJECT_UNCACHED_ALIAS);
}
const struct crop_store_api crop_store_api DATA = {
    native_idle, (int32_t (*)(const char *, uint32_t))INJECT_FIO_OPEN, native_uncached,
    (int32_t (*)(int32_t, void *, uint32_t))INJECT_FIO_READ, (int32_t (*)(int32_t))INJECT_FIO_CLOSE,
    (int32_t (*)(const char *))INJECT_FIO_REMOVE, (int32_t (*)(const char *))INJECT_FIO_CREATE,
    (int32_t (*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))INJECT_MAP_CPU_BUFFER,
    (int32_t (*)(int32_t, uint32_t, uint32_t, uint32_t, uint32_t))INJECT_FIO_WRITE64,
    (int32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))INJECT_UNMAP_CPU_BUFFER,
    (int32_t (*)(const char *))INJECT_FIO_FLUSH,
};
#endif
