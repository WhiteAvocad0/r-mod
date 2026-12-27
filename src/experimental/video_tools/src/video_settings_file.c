/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * What was chosen on R Mod's page in Canon's menu, on the SD card (video_settings.h). In an image with --video-menu this takes the place of
 * video_choice.c, with the same names for the rest of R Mod.
 *
 * Worker task, every 20 ms.
 *
 * Reading: from a second after the start on, as soon as the card is ready and the page is closed. A card that is ready but shows no valid
 * file is asked once more four seconds later, and then there is none. A card that is not ready is looked for as long as the camera runs.
 * What the user has chosen before the reading stays, the rest comes from the file.
 *
 * A file that is there and cannot be read is not a file without settings: it can hold the newest ones. So it is asked for again once a second, before the
 * other file counts and before anything is written: four times when the other one has settings, else for half a minute. Then the other one counts, and the
 * unreadable one is written first. When neither can be read, the start values count and nothing is written, until one of them is read, or found missing or
 * damaged.
 *
 * Writing: as soon as the page or the quick row has closed, or two seconds after the last change while it stays open, into both files, one after the other. Each is
 * read again, and only the right content counts as written. Else the next try comes after a minute, and the pauses get longer, so a locked or full card is not written to over and over.
 * Until power off the values count all the same. Both files get the same values, taken once: what is chosen while they are written comes with the next write.
 *
 * What was found on the card holds until power off: another card cannot come in before, because Canon switches the camera off when the card cover opens. */
#include "video_file.inc"
#include "video_page.h"
#include "video_settings.h"

struct video_choice_state video_choice_state;
#define S video_choice_state
#define V video_settings_state
static const char paths[VIDEO_FILES][sizeof VIDEO_FILE_PATH] DATA = {VIDEO_FILE_PATH, VIDEO_FILE_PATH_2};
_Static_assert(sizeof VIDEO_FILE_PATH_2 == sizeof VIDEO_FILE_PATH, "both names have the same length");
#define WORD_CHOICE 2u
#define WORD_SETTINGS 3u       /* video_settings_to_file() */
#define WORD_TURN (WORDS - 2u) /* goes up by 1 with each change that is written */
#define SETTINGS_WORDS VIDEO_SETTINGS_WORDS
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

CODE uint32_t video_choice(void)
{
    const uint32_t choice = S.choice;
    /* A camera that is never idle, or a card that is never ready, must not hide the tools for ever */
    return choice || S.ticks < VIDEO_NO_LONGER ? choice : VIDEO_DEFAULT;
}

/* What the files say, until it can go into its place */
struct found {
    uint32_t settings[SETTINGS_WORDS]; /* of the newest file that has them; the first word is 0: none has */
    uint32_t turn; /* its number */
    uint32_t choice; /* of an image without the pages, 0: none */
    uint32_t before; /* the choice that stands beside the settings: what such an image has found */
    uint32_t unread; /* 1: one of the files is there and could not be read */
};
enum { FILES_NONE, FILES_READ, FILES_LATER, FILES_UNREAD }; /* UNREAD: none was good, and one of them still cannot be read */

/* 1: "a" was written after "b". As a difference, so it holds when the number runs over */
CODE static uint32_t later(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) > 0;
}

/* After a look at which a file could not be read. 1: it is asked for again in a second. 0: that was often enough */
CODE static uint32_t ask_again(uint32_t other_has_settings)
{
    S.looked += other_has_settings ? VIDEO_LOOKS / 4u : 0u; /* four looks, so the settings are there before the start values would count */
    return !file_is_none(1u);
}

CODE static void take(struct found *found, const volatile uint32_t *words)
{
    if (!words[WORD_SETTINGS]) { /* written by an image without the pages */
        found->choice = words[WORD_CHOICE];
        return;
    }
    if (found->settings[0] && !later(words[WORD_TURN], found->turn))
        return;
    for (uint32_t i = 0u; i < SETTINGS_WORDS; ++i)
        found->settings[i] = words[WORD_SETTINGS + i];
    found->turn = words[WORD_TURN];
    found->before = words[WORD_CHOICE];
}

/* Reads both files. When a clip begins meanwhile, all of it is done later: half of it could be the older file. */
CODE static uint32_t load(struct found *found)
{
    found->settings[0] = found->turn = found->choice = found->before = 0u;
    for (uint32_t i = 1u; i < SETTINGS_WORDS; ++i)
        ((volatile uint32_t *)found->settings)[i] = 0u; /* volatile: the image has no memset */
    found->unread = 0u;
    for (uint32_t n = 0u; n < VIDEO_FILES; ++n) {
        if (!A.idle())
            return FILES_LATER;
        const volatile uint32_t *words = file_read(paths[n], &found->unread);
        if (words)
            take(found, words);
    }
    if (found->unread && ask_again(found->settings[0]))
        return FILES_LATER;
    return found->settings[0] || found->choice ? FILES_READ : found->unread ? FILES_UNREAD : FILES_NONE;
}

/* The values of the files count from now on. Returns 0 when a page is open or just opening: its rows must not change under the user's hand. Reading
 * takes a while, so this is asked here once more. First this side says what it does, then it looks at the other one, as open_first() does. */
CODE static uint32_t move_in(const struct found *found)
{
    V.moving = 1u;
    BARRIER();
    const uint32_t free = !video_page_busy();
    if (free) {
        video_settings_from_file(found->settings);
        if (found->choice)
            video_settings_from_choice(found->choice, found->before);
        V.turn = found->turn;
    }
    BARRIER();
    V.moving = 0u;
    return free;
}

/* What goes into both files. The user can choose something else at any moment, also between the two: then one number must not stand for two contents */
struct values {
    uint32_t choice, turn;
    uint32_t settings[SETTINGS_WORDS];
};

/* 1: this file holds these values */
CODE static uint32_t save_one(uint32_t n, const volatile struct values *values)
{
    volatile uint32_t *words = file_begin();
    words[WORD_CHOICE] = values->choice;
    for (uint32_t i = 0u; i < SETTINGS_WORDS; ++i)
        words[WORD_SETTINGS + i] = values->settings[i];
    words[WORD_TURN] = values->turn;
    const uint32_t want = sum(words);
    if (!file_write(paths[n]))
        return 0u;
    uint32_t unread = 0u;
    const volatile uint32_t *there = file_read(paths[n], &unread);
    return there && there[WORDS - 1u] == want;
}

/* What a file is worth, the least first. NOTHING: missing or damaged. CHOICE: of an image without the pages */
enum { HOLDS_NOTHING, HOLDS_UNREAD, HOLDS_CHOICE, HOLDS_SETTINGS };
enum { SAVE_FAILED, SAVE_DONE, SAVE_LATER };

/* DONE when both files hold them. The one that is worth more is written last: it keeps the old settings until the other one is whole, so the settings are
 * never without a file. The card is asked, and nothing is remembered: whatever has happened to the files, this is what they hold now. */
CODE static uint32_t save(void)
{
    uint32_t holds[VIDEO_FILES], turns[VIDEO_FILES], newest = V.turn;
    for (uint32_t n = 0u; n < VIDEO_FILES; ++n) {
        uint32_t unread = 0u;
        if (!A.idle())
            return SAVE_LATER;
        const volatile uint32_t *words = file_read(paths[n], &unread);
        holds[n] = unread ? HOLDS_UNREAD : !words ? HOLDS_NOTHING : words[WORD_SETTINGS] ? HOLDS_SETTINGS : words[WORD_CHOICE] ? HOLDS_CHOICE : HOLDS_NOTHING;
        turns[n] = holds[n] == HOLDS_SETTINGS ? words[WORD_TURN] : V.turn;
        newest = later(turns[n], newest) ? turns[n] : newest;
    }
    if (S.loaded == VIDEO_NO_FILE && (holds[0] > HOLDS_UNREAD || holds[1] > HOLDS_UNREAD)) { /* it can be read now: still_no_file() takes it in first */
        S.looked = 0u;
        S.pause = VIDEO_LATE_EVERY;
        return SAVE_LATER;
    }
    if ((holds[0] == HOLDS_UNREAD || holds[1] == HOLDS_UNREAD) && ask_again(holds[0] == HOLDS_SETTINGS || holds[1] == HOLDS_SETTINGS))
        return SAVE_LATER;
    if (holds[0] == HOLDS_UNREAD && holds[1] == HOLDS_UNREAD)
        return SAVE_FAILED; /* each of them may be the only one with the settings */
    const uint32_t last = holds[0] == holds[1] ? later(turns[1], turns[0]) : holds[1] > holds[0];
    volatile struct values values; /* volatile: the image has no memcpy */
    values.choice = S.choice;
    values.turn = newest + 1u;
    for (uint32_t i = 0u; i < SETTINGS_WORDS; ++i) /* a word without a setting is 0 in the file */
        values.settings[i] = 0u;
    video_settings_to_file(values.settings);
    if (!save_one(last ^ 1u, &values))
        return SAVE_FAILED;
    V.turn = values.turn;
    return save_one(last, &values) ? SAVE_DONE : SAVE_FAILED;
}

/* Another number is another content. 0: nobody knows what the card holds */
CODE static uint32_t content(void)
{
    return V.count + 1u;
}

/* Reads the files, and what they say counts from now on */
CODE static uint32_t load_and_move_in(void)
{
    struct found found;
    const uint32_t files = load(&found);
    return files == FILES_READ && !move_in(&found) ? FILES_LATER : files;
}

/* Until a file was read, or a card that is ready has none */
CODE static void look_for_file(void)
{
    if (S.pause) {
        --S.pause;
        return;
    }
    S.pause = S.ticks < VIDEO_NO_LONGER ? VIDEO_LOOK_EVERY : VIDEO_LATE_EVERY;
    if (video_page_busy() || S.ticks < VIDEO_FIRST_LOOK || !A.idle() || A.mount(drive) != 1)
        return;
    const uint32_t files = load_and_move_in();
    if (files == FILES_LATER || (files == FILES_NONE && !file_is_none(0u)))
        return;
    S.loaded = files == FILES_READ ? VIDEO_FILE_READ : VIDEO_NO_FILE;
    S.saved = S.seen = 1u; /* content() before the first choice: what was chosen before the reading is still to be written */
    S.pause = 0u;
}

/* 1: write now. Before the first write of a card that had no good file it is looked for once more. If one has turned up after all, its values count, but for
 * what the user has chosen since the start, and all of it is written at the next tick */
CODE static uint32_t still_no_file(void)
{
    if (S.loaded != VIDEO_NO_FILE)
        return 1u;
    const uint32_t files = video_page_busy() ? FILES_LATER : load_and_move_in();
    if (files == FILES_LATER)
        return 0u;
    if (files == FILES_READ) /* else save() asks what may be written, and before the next write it is looked for again */
        S.loaded = VIDEO_FILE_READ;
    return files != FILES_READ;
}

/* Writes a change as soon as the page or the quick row has closed, or when it is two seconds old */
CODE static void keep(void)
{
    const uint32_t now = content();
    if (now != S.seen) {
        S.seen = now;
        S.pause = VIDEO_QUIET;
        S.failed = S.looked = 0u;
        S.fresh = 1u;
    }
    file_after_a_change();
    if (S.pause) {
        --S.pause;
        return;
    }
    S.fresh = 0u;
    if (now == S.saved || !A.idle())
        return;
    if (A.mount(drive) == 1) {
        if (!still_no_file())
            return;
        S.saved = 0u;
        const uint32_t saved = save();
        if (saved == SAVE_LATER)
            return;
        if (saved == SAVE_DONE) {
            S.saved = now;
            S.failed = 0u;
            S.loaded = VIDEO_FILE_READ;
            return;
        }
    }
    S.pause = VIDEO_AGAIN << S.failed;
    S.failed += S.failed < VIDEO_AGAIN_DOUBLED;
}

CODE void video_choice_step(void)
{
    S.ticks += S.ticks < VIDEO_NO_LONGER;
    if (S.loaded)
        keep();
    else
        look_for_file();
    /* Not before the file was read, or the start values would be seen for a moment. Then at every tick, so that the hook of the next live view
     * finds what was chosen just now. */
    if (S.loaded || S.ticks >= VIDEO_NO_LONGER || V.count)
        video_settings_use();
}
