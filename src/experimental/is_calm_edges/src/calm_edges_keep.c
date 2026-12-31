/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: the choice is still there after power off, in B:/CALMEDGE.CFG on the SD card, 512 bytes (calm_edges_choice.h).
 *
 * On R Mod's worker only, in the way of the picture formats of --crop-ratio (xpan/crop_store.h). READ: from a second after the start on, as soon as
 * the card is there and the camera does nothing with it. Without a good file it looks again for four seconds, because a card may not be quite
 * ready, and then Calm Edges is not chosen: Enhanced is Canon's. Without a card it goes on waiting for one. What the user chooses before counts
 * more than the file. WRITTEN: half a second after the last change. A card that takes nothing is tried three times and then left alone until the next
 * change. No setting of Canon's is written.
 *
 * Right before each call that can reach the card it is asked again whether the camera is idle and the card is there, as the log does it. When a clip
 * begins in between, the rest waits for its end: then a file that is still open is closed, and all of it begins anew. That is no failed try. */
#include "calm_edges_choice.h"

#define BYTES 512u
#define WORDS (BYTES / 4u)
#define MAGIC 0x47444543u /* "CEDG" */
#define VERSION 1u
#define SUM_START 0x43453031u
#define FILE_FIRST 3 /* Canon's own files use 0 to 2 */
/* Ticks of the worker, 20 ms */
#define FIRST 50u
#define EVERY 8u    /* a power of 2 */
#define LOOKS 25u   /* four seconds of looks at a card that is there */
#define QUIET 25u
#define TRIES 3u
#define NOTHING 2u  /* neither 0 nor 1: no good file */
#define LATER 3u    /* the camera has something else to do, or the card is gone */

static const char path[] DATA = "B:/CALMEDGE.CFG", drive[] DATA = "B:/";
static uint32_t file[WORDS] __attribute__((aligned(64)));
static struct {
    uint32_t ticks, looks, read, wanted, since, tries;
    uint32_t stored; /* what the card has, and 1 more. 0: nobody knows */
    int32_t open;    /* Canon's number of the file, 0: none is open */
} K;

CODE static uint32_t sum(const volatile uint32_t *from)
{
    uint32_t s = SUM_START;
    for (uint32_t i = 0u; i < WORDS - 1u; ++i)
        s = (s << 5 | s >> 27) ^ from[i];
    return s;
}

/* May the card be used now? The look at it takes a moment, so a clip can begin in it */
CODE static uint32_t may(void) { return ce_keep_api.idle() && ce_keep_api.mount(drive) == 1 && ce_keep_api.idle(); }

/* 1: no file of ours is open any more. The card may be gone: Canon then only takes its number back */
CODE static uint32_t file_leave(void)
{
    if (K.open) {
        if (!ce_keep_api.idle())
            return 0u;
        (void)ce_keep_api.close(K.open);
        K.open = 0;
    }
    return 1u;
}

/* The choice in the file, NOTHING or LATER */
CODE static uint32_t file_read(void)
{
    const int32_t handle = ce_keep_api.open(path, 0u);
    if (handle < FILE_FIRST)
        return NOTHING;
    K.open = handle;
    if (!may())
        return LATER;
    volatile uint32_t *from = ce_keep_api.uncached(file, BYTES);
    const int32_t bytes = ce_keep_api.read(handle, (uint32_t *)from, BYTES);
    (void)file_leave(); /* or with the next visit: what was read counts */
    return bytes == (int32_t)BYTES && from[0] == MAGIC && from[1] == VERSION && from[2] <= 1u && from[WORDS - 1u] == sum(from) ? from[2] : NOTHING;
}

/* The file has its name but nothing in it yet. 1: all of it is on the card, 0: it takes nothing, or LATER */
CODE static uint32_t file_fill(void)
{
    const uint32_t address = (uint32_t)(uintptr_t)file;
    uint32_t bus[2] = {0u, 0u}, result = LATER;
    if (ce_keep_api.map(bus, address, BYTES, 0u, 1u))
        return 0u;
    if (may())
        result = ce_keep_api.write(K.open, 0u, bus[0], bus[1], BYTES) == (int32_t)BYTES;
    (void)ce_keep_api.unmap(address, BYTES, 0u, 1u);
    if (result != 1u)
        return result; /* file_leave() closes it */
    if (!may())
        return LATER;
    const int32_t closed = ce_keep_api.close(K.open);
    K.open = 0;
    if (closed < 0)
        return 0u;
    return may() ? ce_keep_api.flush(drive) >= 0 : LATER;
}

/* As file_fill(). A power off in between loses the file: then Enhanced is Canon's at the next start */
CODE static uint32_t file_write(uint32_t choice)
{
    volatile uint32_t *to = file; /* volatile: no memset is linked */
    for (uint32_t i = 0u; i < WORDS; ++i)
        to[i] = 0u;
    to[0] = MAGIC, to[1] = VERSION, to[2] = choice;
    to[WORDS - 1u] = sum(to);
    (void)ce_keep_api.remove(path); /* there may be none */
    if (!may())
        return LATER;
    const int32_t handle = ce_keep_api.create(path);
    if (handle < FILE_FIRST)
        return 0u;
    K.open = handle;
    return file_fill();
}

CODE static void read_step(void)
{
    if (K.ticks < FIRST || !may())
        return;
    const uint32_t found = file_read();
    if (found == LATER || (found == NOTHING && ++K.looks < LOOKS))
        return;
    K.read = 1u;
    K.wanted = found == NOTHING ? 0u : found; /* no file means Canon's Enhanced */
    K.stored = K.wanted + 1u;
    ce_choice_give(K.wanted);
}

CODE void ce_keep_step(void)
{
    ++K.ticks;
    const uint32_t visit = !(K.ticks & (EVERY - 1u)) && file_leave();
    if (!ce_choice_changes()) {
        if (!K.read && visit)
            read_step();
        return;
    }
    const uint32_t wanted = ce_choice_read();
    if (!K.read || wanted != K.wanted) {
        K.read = 1u; /* the user was quicker than the file */
        K.wanted = wanted;
        K.since = K.ticks;
        K.tries = 0u;
    }
    if (wanted + 1u == K.stored || K.tries >= TRIES || K.ticks - K.since < QUIET || !visit || !may())
        return;
    K.stored = 0u; /* the old file may be gone */
    const uint32_t written = file_write(wanted);
    if (written == 1u)
        K.stored = wanted + 1u;
    if (written)
        return;
    K.since = K.ticks;
    ++K.tries;
}

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_idle(void)
{
    return !(CE_READ(CANON_JOB_STATE_MAIN) | CE_READ(CANON_JOB_STATE_SUB) | CE_READ(CANON_RECORDING_STATE) | CE_READ(CANON_GUI_DEVELOP_STATE));
}
/* Canon stops the camera when it is to read into memory that the cache may hold (Err 70) */
CODE static uint32_t *native_uncached(uint32_t *buffer, uint32_t bytes)
{
    ((void (*)(uint32_t *, uint32_t))CANON_DCACHE_INVALIDATE)(buffer, bytes);
    return ((uint32_t *(*)(uint32_t *))CANON_TO_UNCACHED)(buffer);
}
const struct ce_keep_api ce_keep_api DATA = {
    native_idle, (int32_t(*)(const char *))CANON_FIO_MOUNT_CHECK, (int32_t(*)(const char *, uint32_t))CANON_FIO_OPEN, native_uncached,
    (int32_t(*)(int32_t, uint32_t *, uint32_t))CANON_FIO_READ, (int32_t(*)(int32_t))CANON_FIO_CLOSE,
    (int32_t(*)(const char *))CANON_FIO_REMOVE, (int32_t(*)(const char *))CANON_FIO_CREATE,
    (int32_t(*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MAP_CPU_BUFFER,
    (int32_t(*)(int32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_FIO_WRITE_LARGE,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_UNMAP_CPU_BUFFER, (int32_t(*)(const char *))CANON_FIO_FLUSH,
};
#endif
