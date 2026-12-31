/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The file with what was chosen for the video tools: 512 bytes on the SD card, read whole and written whole (video_menu.h). Included by
 * video_choice.c, or in an image with R Mod's page in the menu by video_settings_file.c.
 *
 * Reading takes nothing but a whole file with the right sum. Writing: remove, create, one write of 512 bytes, close, flush, the same calls as
 * for the presets of the crop ratio (crop_store.c). No step begins while a clip runs or a photo is in work: the file is only closed then, and
 * written once more later. A clip that begins during the one write does not stop it. The includer reads the file again, and only the right
 * content counts as written. */
#include "video_menu.h"
#ifdef OBSERVER_FIRMWARE
#ifdef R5_VIDEO_MENU
#include "video_page.h"
#endif
#ifdef R5_QUICK_ROW
#include "quick_row.h"
#endif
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

#define A video_file_api
#define INLINE static inline __attribute__((always_inline))
#define FILE_FIRST 3 /* Canon's own files have the numbers 0 to 2 */
#define WORDS (VIDEO_FILE_BYTES / 4u)

static const char drive[] DATA = VIDEO_FILE_DRIVE;
/* Canon's file functions read and write memory past the cache, so the buffer has its cache lines for itself */
static uint32_t file[WORDS] __attribute__((aligned(64)));
#ifndef OBSERVER_FIRMWARE
const uint32_t *const video_file_host = file;
#endif

CODE static uint32_t sum(const volatile uint32_t *words)
{
    uint32_t s = VIDEO_FILE_MAGIC;
    for (uint32_t i = 0u; i < WORDS - 1u; ++i)
        s = (s << 5 | s >> 27) ^ words[i];
    return s;
}

/* The words of the file, past the cache, or 0: there is no whole one. "unread" becomes 1 when a file is there and was not read, because Canon could not or
 * a clip has begun: then nobody knows what it holds */
INLINE const volatile uint32_t *file_read(const char *path, uint32_t *unread)
{
    const int32_t fd = A.open(path, 0u);
    if (fd < FILE_FIRST)
        return 0;
    volatile uint32_t *words = A.uncached(file, VIDEO_FILE_BYTES); /* a buffer in the cache would stop the camera with Err 70 */
    words[0] = 0u; /* what file_write() has left there must not count as read */
    const int32_t got = A.idle() ? A.read_file(fd, (void *)(uintptr_t)words, VIDEO_FILE_BYTES) : -1; /* a clip that has begun goes first */
    (void)A.close(fd);
    *unread |= got < 0;
    if (got != (int32_t)VIDEO_FILE_BYTES || words[0] != VIDEO_FILE_MAGIC || words[1] != VIDEO_FILE_VERSION || words[WORDS - 1u] != sum(words))
        return 0;
    return words;
}

/* After a look that found no good file. 1: there is none, and the looking is over */
INLINE uint32_t file_is_none(uint32_t unread)
{
    video_choice_state.looked += unread ? 1u : VIDEO_LOOKS / 2u; /* no file, or the card was not quite ready: two such looks */
    if (video_choice_state.looked >= VIDEO_LOOKS)
        return 1u;
    video_choice_state.pause = unread ? VIDEO_LATE_EVERY : VIDEO_SECOND_LOOK;
    return 0u;
}

/* A change is written as soon as the menu, the page or the quick row has closed. While it stays open the two quiet seconds count, so that a power off takes no more than a change of
 * that time. The long pauses after a failed write stay as they are. */
INLINE void file_after_a_change(void)
{
    if (!video_choice_state.fresh || A.choosing())
        return;
    video_choice_state.fresh = 0u;
    if (video_choice_state.pause > VIDEO_CLOSED)
        video_choice_state.pause = VIDEO_CLOSED;
}

/* An empty file in memory, for the includer to fill from word 2 on */
INLINE volatile uint32_t *file_begin(void)
{
    volatile uint32_t *words = file; /* volatile: the image has no memset */
    for (uint32_t i = 0u; i < WORDS; ++i)
        words[i] = 0u;
    words[0] = VIDEO_FILE_MAGIC;
    words[1] = VIDEO_FILE_VERSION;
    return words;
}

/* 1: all steps were done; whether the card has it, only reading says. Before each step on the card idle() is asked again: a clip that begins
 * meanwhile goes first, and the file is written later. Only what is open is closed all the same. */
INLINE uint32_t file_write(const char *path)
{
    ((volatile uint32_t *)file)[WORDS - 1u] = sum(file);
    if (!A.idle()) /* the caller has asked before A.mount(), which takes a while */
        return 0u;
    (void)A.remove(path); /* that there is none is fine */
    if (!A.idle())
        return 0u;
    const int32_t fd = A.create(path);
    if (fd < FILE_FIRST)
        return 0u;
    uint32_t bus[2] = {0u, 0u};
    const uint32_t from = (uint32_t)(uintptr_t)file;
    if (A.idle() && A.map(bus, from, VIDEO_FILE_BYTES, 0u, 1u) == 0) {
        if (A.idle())
            (void)A.write64(fd, 0u, bus[0], bus[1], VIDEO_FILE_BYTES); /* a file that is too short counts as none */
        (void)A.unmap(from, VIDEO_FILE_BYTES, 0u, 1u);
    }
    (void)A.close(fd);
    if (!A.idle())
        return 0u;
    (void)A.flush(drive);
    return A.idle();
}

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t word(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}

CODE static uint32_t native_idle(void)
{
#if defined(R5_SCREENSHOT) && R5_SCREENSHOT
    /* The screenshot writes files too */
    const uint32_t job = __atomic_load_n(&one_press_state.state, __ATOMIC_ACQUIRE);
    if (job == OP_STARTED || job == OP_ENDING || __atomic_load_n(&inject_guard.capture, __ATOMIC_ACQUIRE) ||
        __atomic_load_n(&inject_guard.busy, __ATOMIC_ACQUIRE))
        return 0u;
#endif
    return root_mod_active() && word(CANON_GUI_SETTINGS) &&
           !(word(CANON_JOB_STATE_MAIN) | word(CANON_JOB_STATE_SUB) | word(CANON_RECORDING_STATE) | word(CANON_GUI_DEVELOP_STATE));
}

/* The live picture is back when Canon's menu has closed. In another mode that never has it, the two seconds count. R Mod's own page says itself
 * whether it is open; behind it Canon's menu goes on, and no clip can begin there. The quick row stands over the live picture and closes by itself
 * after 8 seconds without an input. */
CODE static uint32_t native_choosing(void)
{
#if defined(R5_QUICK_ROW)
    return video_page_busy() || quick_row_state.row != QUICK_CLOSED;
#elif defined(R5_VIDEO_MENU)
    return video_page_busy();
#else
    return word(CANON_GUI_MODE) != 0u;
#endif
}

/* The same memory, read past the cache */
CODE static void *native_uncached(void *buffer, uint32_t bytes)
{
    ((void (*)(void *, uint32_t))CANON_DCACHE_INVALIDATE)(buffer, bytes);
    return (void *)((uintptr_t)buffer | INJECT_UNCACHED_ALIAS);
}

const struct video_file_api video_file_api DATA = {
    native_idle,
    native_choosing,
    (int32_t(*)(const char *))CANON_FIO_MOUNT_CHECK,
    (int32_t(*)(const char *, uint32_t))CANON_FIO_OPEN,
    native_uncached,
    (int32_t(*)(int32_t, void *, uint32_t))CANON_FIO_READ,
    (int32_t(*)(int32_t))CANON_FIO_CLOSE,
    (int32_t(*)(const char *))CANON_FIO_REMOVE,
    (int32_t(*)(const char *))CANON_FIO_CREATE,
    (int32_t(*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MAP_CPU_BUFFER,
    (int32_t(*)(int32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_FIO_WRITE_LARGE,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_UNMAP_CPU_BUFFER,
    (int32_t(*)(const char *))CANON_FIO_FLUSH,
};
#endif
