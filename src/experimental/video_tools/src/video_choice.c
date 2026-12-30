/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * What was chosen for the video tools, and its file on the SD card (video_menu.h).
 *
 * Worker task, every 20 ms.
 *
 * Reading: from a second after the start on, as soon as the card is ready. A card that is ready but shows no valid file is asked once
 * more four seconds later, and then there is none. A card that is not ready is looked for as long as the camera runs. The default
 * counts from the fifth second on until the file is read.
 *
 * Writing: two seconds after the last change, and only when the choice is another one than in the file: remove, create, one write of
 * 512 bytes, close, flush, the same calls as for the presets of the crop ratio (crop_store.c). Then the file is read again, and only
 * the right content counts as written. Else the next try comes after a minute, and the pauses get longer, so a locked or full card is
 * not written to over and over. Until power off the choice counts all the same.
 *
 * No step begins while a clip runs or a photo is in work. A clip that begins during the one write of 512 bytes does not stop it.
 *
 * A file that is missing, damaged or of another version counts as none. When the power goes between "remove" and the write, the next
 * start has the default. */
#include "video_file.inc"

struct video_choice_state video_choice_state;
#define S video_choice_state
static const char path[] DATA = VIDEO_FILE_PATH;

CODE uint32_t video_choice(void)
{
    const uint32_t choice = S.choice & VIDEO_STORED;
    /* A camera that is never idle, or a card that is never ready, must not hide the tools for ever */
    return choice || S.ticks < VIDEO_NO_LONGER ? choice : VIDEO_DEFAULT;
}

/* 1: a word that this program can have written */
CODE static uint32_t valid(uint32_t choice)
{
    return (choice & VIDEO_CHOSEN) && !(choice & ~VIDEO_STORED);
}

/* The choice in the file, or 0 */
CODE static uint32_t load(uint32_t *unread)
{
    const volatile uint32_t *words = file_read(path, unread);
    return words && valid(words[2]) ? words[2] : 0u;
}

/* Returns 1 when the file holds the choice now */
CODE static uint32_t save(uint32_t choice)
{
    uint32_t unread = 0u;
    file_begin()[2] = choice;
    return file_write(path) && load(&unread) == choice;
}

/* What SET has changed since the start stays, the rest is that of the file */
CODE static uint32_t merged(uint32_t found, uint32_t now)
{
    const uint32_t set = (now & VIDEO_SCOPE_SET ? VIDEO_SCOPE : 0u) | (now & VIDEO_MARKERS_SET ? VIDEO_MARKERS : 0u);
    return (found & ~set) | (now & (set | VIDEO_SCOPE_SET | VIDEO_MARKERS_SET));
}

/* The choice of the file counts from now on. In one step, because SET can change the choice at the same moment */
CODE static void move_in(uint32_t found)
{
    uint32_t now = S.choice;
    while (!__atomic_compare_exchange_n(&S.choice, &now, merged(found, now), 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
        ;
    S.saved = S.seen = found;
}

/* Until the file was read, or a card that is ready has none */
CODE static void look_for_file(void)
{
    if (S.pause) {
        --S.pause;
        return;
    }
    S.pause = S.ticks < VIDEO_NO_LONGER ? VIDEO_LOOK_EVERY : VIDEO_LATE_EVERY;
    if (S.ticks < VIDEO_FIRST_LOOK || !A.idle() || A.mount(drive) != 1)
        return;
    uint32_t unread = 0u;
    const uint32_t found = load(&unread);
    if (!found && !file_is_none(unread))
        return;
    move_in(found ? found : VIDEO_DEFAULT); /* no file means this */
    S.loaded = found ? VIDEO_FILE_READ : VIDEO_NO_FILE;
    S.pause = 0u;
}

/* 1: the file has turned up after all, and its choice counts, but for what SET has changed */
CODE static uint32_t file_after_all(void)
{
    uint32_t unread = 0u;
    const uint32_t found = S.loaded == VIDEO_NO_FILE ? load(&unread) : 0u;
    if (found)
        move_in(found);
    S.loaded = VIDEO_FILE_READ;
    return found != 0u;
}

CODE void video_choice_step(void)
{
    S.ticks += S.ticks < VIDEO_NO_LONGER;
    if (!S.loaded) {
        look_for_file();
        return;
    }
    const uint32_t choice = S.choice & VIDEO_STORED;
    if (choice != S.seen) {
        S.seen = choice;
        S.pause = VIDEO_QUIET;
        S.failed = 0u;
    }
    if (S.pause) {
        --S.pause;
        return;
    }
    if (choice == S.saved || !A.idle())
        return;
    if (A.mount(drive) == 1) {
        if (file_after_all()) /* what SET has changed is written two seconds later */
            return;
        S.saved = 0u; /* from here on nobody knows what the card holds, so going back to the old choice writes it again */
        if (save(choice)) {
            S.saved = choice;
            S.failed = 0u;
            return;
        }
    }
    S.pause = VIDEO_AGAIN << S.failed;
    S.failed += S.failed < VIDEO_AGAIN_DOUBLED;
}
