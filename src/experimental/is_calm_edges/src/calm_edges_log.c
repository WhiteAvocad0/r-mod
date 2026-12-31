/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges log: after each clip its numbers go to the SD card, one new text file for each: CEDGE001.CSV, CEDGE002.CSV and so on. And the
 * clips take turns, the first one after a start with Canon's words, the next one with ours, so that both can be compared.
 *
 * What may stand in the file is a fixed list, head_write() and the table of columns below, because people send it in public. Never in it: serial
 * numbers, names, date, time of day, file names of clips, position, and no calibration of one camera.
 *
 * A file that is on the card is never opened: Canon's file system looks for the name and makes the new file in one go (OPEN_NEW). It is written
 * through the number that Canon gave for it, and that number ends with its card. Right before each call that can reach the card it is asked again
 * whether the camera is idle and the card is there, so nothing begins while a clip is recorded or a photo is stored: closing waits too.
 *
 * While the camera records nobody can look whether the card is exchanged. So a file that was not finished before is given up then, and the whole
 * clip, which is still in the memory, goes into a new one afterwards. */
#include "calm_edges_camera.h"
#if CE_LOG
#include "../inc/calm_edges_log_canon.h"
#include "calm_edges_part.h"
#ifdef OBSERVER_FIRMWARE
#include "observer-source.h"
#else
#define OBSERVER_SOURCE_ID "test"
#endif
#define A ce_log_api

#define SHORTEST 980000u /* us: a clip of less than a second tells nothing. Our calls come some ms early or late */
#define QUIET 3u       /* ticks after a recording that are left to Canon's own work */
#define BLIND 500000u  /* us: nobody exchanges a card in less */
#define BLINDS 3u      /* so often a file may be given up for that, then the log is */
#define NAMES 999u
#define PROBES 8u      /* names that are tried in one tick */
#define PIECE 4096u
#define SECTOR 512u    /* a file ends on a whole one */
#define LINE_MOST SECTOR
/* Make the file (0x100) and write to it (1), but only when there is none with this name (0x400), and look for one first (0x8000: without it
 * Canon does not look, and makes a second one of the same name) */
#define OPEN_NEW 0x8501u
#define ERROR_TAKEN 0x8011u /* Canon: the name is there already */
#define ERROR_FULL 0x1001u  /* Canon: no room on the card */
#define TO_RATE 91659  /* 1144 = 1 degree/s -> 0.01 degree/s, times 2^20 */
#define TO_ANGLE 916732 /* 1/65536 rad -> 0.001 degree, times 2^20 */

static struct {
    uint32_t own;                       /* 1: this turn is for our words */
    uint32_t quiet, runs, wanted;       /* ticks without a recording; 1: one runs or has just ended; 1: it should have a log */
    uint32_t begun, before, clip;       /* recordings that the hook had seen: at the last tick without one, and when this one began; the one of the last event */
    uint32_t told, misses;              /* recordings without a log that were said, of the high half of .missed; so many the last event is about */
    uint32_t unseen;                    /* recordings that should have a log and had no picture at the hook */
    uint32_t writes, waits;             /* 1: the clip goes to the card; 1: there is no card */
    int32_t file;                       /* Canon's number of the file, 0: none is open */
    uint32_t closed, flushed;           /* 1: all is written and the file is closed; 1: and Canon has written out its own memory */
    uint32_t trouble;                   /* event that ends this file */
    uint32_t seen, blind, blinds;       /* the clock when the card was there for sure; 1: it may be another one since then; how often that has cost a file */
    uint32_t number, looked;            /* the last name; names in a row that were taken */
    uint32_t line, filled, whole;       /* next line; letters in .piece; 1: all lines are in it or written */
    struct ce_stack stack;              /* of Canon's task, when the clip was over */
    struct ce_change change;            /* as it was at the end of the clip in the memory, */
    uint32_t ended;                     /* and the clock then */
} L;
static uint8_t piece[PIECE + SECTOR] __attribute__((aligned(64)));
static const char drive[] DATA = "B:/", name[] DATA = "CEDGE000.CSV";

CODE uint32_t ce_log_own(void) { return L.own; }
CODE uint32_t ce_log_number(void) { return L.number; }
CODE uint32_t ce_log_clip(void) { return L.clip; }
CODE uint32_t ce_log_misses(void) { return L.misses; }
CODE uint32_t ce_log_doing(void) { return !L.writes ? CE_DOING_NOTHING : L.waits ? CE_DOING_WAITS : CE_DOING_WRITES; }

CODE void ce_log_name(char *to, uint32_t number)
{
    for (uint32_t i = 0u; i < sizeof name; ++i)
        ((volatile char *)to)[i] = name[i];
    for (uint32_t i = 7u; i >= 5u; --i) {
        const uint32_t tenth = calm_edges_divide(number, 10u);
        to[i] = (char)('0' + (number - tenth * 10u));
        number = tenth;
    }
}

/* ---- the text ---- */
struct text { char *at; uint32_t count; };

CODE static void letter(struct text *to, char c)
{
    if (to->count < LINE_MOST)
        to->at[to->count++] = c;
}
CODE static void add(struct text *to, const char *text)
{
    while (*text)
        letter(to, *text++);
}
/* A number with so many digits behind the point: 1234 with 2 is 12.34 */
CODE static void number_add(struct text *to, int32_t number, uint32_t behind)
{
    char digit[10];
    uint32_t n = 0u, left = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    while (left || n <= behind) {
        const uint32_t tenth = calm_edges_divide(left, 10u);
        digit[n++] = (char)('0' + (left - tenth * 10u));
        left = tenth;
    }
    if (number < 0)
        letter(to, '-');
    while (n) {
        letter(to, digit[--n]);
        if (n == behind && n)
            letter(to, '.');
    }
}
CODE static void pair_add(struct text *to, const char *text, uint32_t number)
{
    add(to, text);
    number_add(to, (int32_t)number, 0u);
}
CODE static int32_t scaled(int32_t number, int32_t scale) { return (int32_t)(((int64_t)number * scale + (1 << 19)) >> 20); }
CODE static void strength_add(struct text *to, uint32_t own) { number_add(to, (int32_t)((own * 100u + 128u) >> 8), 2u); } /* 0.00 to 1.00 */

CODE static void lens_write(struct text *to)
{
    const uint32_t state = ce_clip.first.state, stabilizer = state & CE_LENS_STABILIZER;
    pair_add(to, "# at the begin: lens model ", ce_clip.first.lens >> 16);
    pair_add(to, ", ", ce_clip.focal);
    add(to, state & CE_LENS_SHARES ? " mm, Lens IS with body IS" : stabilizer ? " mm, Lens IS on its own" : " mm, Lens without IS");
    add(to, !stabilizer ? ", its stabilizer: none" : state & CE_LENS_SWITCH ? ", its stabilizer: on" : ", its stabilizer: off");
}
CODE static void strength_write(struct text *to)
{
    add(to, "# at the begin: strength ");
    strength_add(to, (uint32_t)calm_edges_strength_find(ce_clip.first.strength, ce_clip.focal).own);
    add(to, ce_clip.first.strength ? " (measured)" : " (calculated, not measured)");
    const int32_t ours = calm_edges_limit_find(ce_clip.focal);
    pair_add(to, ", our limit side ", (uint32_t)ce_limit_find(ce_clip.first.strength, ours, (int32_t)ce_clip.limit[0]));
    pair_add(to, " up ", (uint32_t)ce_limit_find(ce_clip.first.strength, ours, (int32_t)ce_clip.limit[1]));
    pair_add(to, ", Canon's limit side ", ce_clip.limit[0]);
    pair_add(to, " up ", ce_clip.limit[1]);
    add(to, " counts");
}
CODE static void movie_write(struct text *to)
{
    const uint32_t pictures = ce_clip.frame - ce_clip.row[0].frame; /* by their numbers: Canon may ask twice for one, or leave one out */
    uint32_t source[2], output[2]; /* found anew: the ones in .first may be a little larger, for the corners */
    (void)ce_area_find(ce_clip.first.mode >> 8, source, output);
    pair_add(to, "# at the begin: movie mode ", ce_clip.first.mode >> 8);
    pair_add(to, " (before it ", ce_clip.first.before >> 8);
    letter(to, ')');
    add(to, ce_clip.first.mode & 0xFFu ? ", movie cropping on" : ", movie cropping off");
    pair_add(to, ", shown ", 2u * output[0]);
    pair_add(to, " x ", 2u * output[1]);
    pair_add(to, " of ", 2u * source[0]);
    pair_add(to, " x ", 2u * source[1]);
    pair_add(to, " points, us from picture to picture ", ce_clip.first.period);
    if (pictures) /* measured: the standby before it may have had another rate */
        pair_add(to, ", in the clip ", calm_edges_divide(ce_clip.frame_at - ce_clip.began, pictures));
}
/* Did this REC change the movie mode, and did ours go on then? A change of another clip, or one without a clip, is not said here.
 * The times are counted back from the end of the clip, without a sign: so they are right up to 71 minutes, when the clock begins anew */
CODE static void change_write(struct text *to)
{
    const uint32_t broke = L.change.broke, state = L.change.number == ce_clip.number ? L.change.state : (uint32_t)CE_CHANGE_NONE;
    const uint32_t since = L.ended - L.change.broke_at, length = L.ended - ce_clip.began;
    add(to, "# change of the movie mode by this REC: ");
    if (state == CE_CHANGE_NONE)
        add(to, "none");
    else {
        pair_add(to, state == CE_CHANGE_ACCEPTED ? "accepted after looks " : state == CE_CHANGE_REFUSED ? "refused after looks " : "waiting after looks ", L.change.looks);
        if (L.change.odd)
            pair_add(to, ", wrong us from picture to picture meanwhile ", L.change.odd);
    }
    if (!broke) {
        add(to, ". Calm Edges never began anew");
        return;
    }
    pair_add(to, since < length ? ". Calm Edges began anew ms after the begin of the clip " : ". Calm Edges began anew ms before the clip ",
             calm_edges_divide(since < length ? length - since : since - length, 1000u));
    add(to, " because of:");
    if (broke & CE_BROKE_LENS)
        add(to, " lens");
    if (broke & CE_BROKE_MODE)
        add(to, " movie mode");
    if (broke & CE_BROKE_NO_REC)
        add(to, " no recording");
    if (broke & CE_BROKE_RATE)
        add(to, " picture rate");
    if (broke & CE_BROKE_REASON)
        add(to, " a reason that lasted");
}
/* The seconds are right up to 71 minutes, when the clock begins anew */
CODE static void sleep_write(struct text *to)
{
    pair_add(to, "# start of Calm Edges in s before the clip ", calm_edges_divide(ce_clip.began - ce_clip.sleep.started, 1000000u));
    pair_add(to, ", since then the motion sensors slept times ", ce_clip.sleep.times);
    if (!ce_clip.sleep.times)
        return;
    pair_add(to, ", the last time for s ", calm_edges_divide(ce_clip.sleep.until - ce_clip.sleep.from, 1000000u));
    pair_add(to, " until s before the clip ", calm_edges_divide(ce_clip.began - ce_clip.sleep.until, 1000000u));
}
CODE static void pictures_write(struct text *to)
{
    pair_add(to, "# pictures ", ce_clip.count);
    pair_add(to, ", without room at the end ", ce_clip.lost);
    pair_add(to, ", longest calculation in us ", ce_clip.longest);
    pair_add(to, ", since the start of the camera ", ce_clip.longest_ever);
    pair_add(to, ", pictures with more than 200 us ", ce_clip.slow);
    pair_add(to, ", latest end in us after the angle ", ce_clip.latest);
}
CODE static void stack_write(struct text *to)
{
    pair_add(to, "# stack of Canon's task in bytes ", L.stack.bytes);
    pair_add(to, ", free when it calls us ", L.stack.free);
    pair_add(to, ", never used by anybody ", L.stack.never);
}

enum { HEAD_TITLE, HEAD_VERSION, HEAD_CLIP, HEAD_LENS, HEAD_STRENGTH, HEAD_MOVIE, HEAD_CHANGE, HEAD_PICTURES, HEAD_STACK, HEAD_SLEEP, HEAD_1, HEAD_2, HEAD_3, HEAD_COLUMNS, HEADS };
CODE static void head_write(struct text *to, uint32_t line)
{
    switch (line) {
    case HEAD_TITLE: add(to, "# Calm Edges test log, format 6. Movement and bending of each picture, nothing about you or your camera"); break;
    case HEAD_VERSION: add(to, "# version " OBSERVER_SOURCE_ID ", EOS R5 firmware 2.2.1"); break;
    case HEAD_CLIP:
        pair_add(to, "# clip ", ce_clip.number);
        add(to, " since the start of the camera, at the begin: Calm Edges ");
        add(to, ce_clip.row[0].flags & CE_CHOSEN ? "ON, Digital IS Enhanced" : "OFF, Digital IS Enhanced");
        add(to, ce_clip.first.rated ? ", turn from the turning rate" : ", turn from Canon's angle");
        break;
    case HEAD_LENS: lens_write(to); break;
    case HEAD_STRENGTH: strength_write(to); break;
    case HEAD_MOVIE: movie_write(to); break;
    case HEAD_CHANGE: change_write(to); break;
    case HEAD_SLEEP: sleep_write(to); break;
    case HEAD_PICTURES: pictures_write(to); break;
    case HEAD_STACK: stack_write(to); break;
    case HEAD_1: add(to, "# side: left/right, up: up/down. turn: degree/s of the camera, mean since the picture before; turn_mark: 1 good, else why not. angle: degree, Canon's"); break;
    case HEAD_2: add(to, "# share: part of the body, 255 all. lens: degree that the lens holds. canon, ours: how far the picture is bent, counts. shown: whose bending is in the clip"); break;
    default: add(to, "# choice: Calm Edges on or off. lens_model: for this picture. strength: what really counted, it follows a zoom softly. why: what speaks against our bending"); break;
    }
}

/* Everything that can stand in a column. A new one is a new line in the test of the list as well */
enum cell { PICTURE, TIME, FOCAL, TURN, MARK, ANGLE, SHARE, LENS, BEND_CANON, BEND_OURS, SHOWN, CHOICE, LENS_MODEL, STRENGTH, WHY };
struct column { char name[12]; uint8_t cell, side; }; /* side: 1 left/right, 0 up/down */
static const struct column columns[] DATA = {
    {"picture", PICTURE, 0u}, {"time_ms", TIME, 0u}, {"focal_mm", FOCAL, 0u}, {"turn_side", TURN, 1u}, {"turn_up", TURN, 0u}, {"turn_mark", MARK, 0u},
    {"angle_side", ANGLE, 1u}, {"angle_up", ANGLE, 0u}, {"share_side", SHARE, 1u}, {"share_up", SHARE, 0u}, {"lens_side", LENS, 1u}, {"lens_up", LENS, 0u},
    {"canon_side", BEND_CANON, 1u}, {"canon_up", BEND_CANON, 0u}, {"ours_side", BEND_OURS, 1u}, {"ours_up", BEND_OURS, 0u}, {"shown", SHOWN, 0u},
    {"choice", CHOICE, 0u}, {"lens_model", LENS_MODEL, 0u}, {"strength", STRENGTH, 0u}, {"why", WHY, 0u},
};
#define COLUMNS (sizeof columns / sizeof *columns)

CODE static int32_t half(uint32_t two, uint32_t side) { return side ? (int32_t)two >> 16 : (int16_t)(two & 0xFFFFu); }
CODE static void angle_add(struct text *to, uint32_t two, uint32_t side) { number_add(to, scaled(half(two, side), TO_ANGLE), 3u); }
CODE static void count_add(struct text *to, uint32_t two, uint32_t side) { number_add(to, (half(two, side) * 10 + 128) >> 8, 1u); } /* 1/256 -> 0.1 */

/* Time since the begin of the clip. The first picture may have none: then the first one that has it is 0 */
CODE static void time_add(struct text *to, const struct ce_row *p)
{
    const struct ce_row *first = ce_clip.row;
    if (!(p->flags & CE_ANGLED))
        return;
    while (!(first->flags & CE_ANGLED))
        ++first;
    number_add(to, (int32_t)calm_edges_divide(p->time - first->time, 1000u), 0u);
}

/* An empty cell: there is no such value for this picture or this lens */
CODE static void cell_write(struct text *to, const struct ce_row *p, uint32_t cell, uint32_t side)
{
    switch (cell) {
    case PICTURE: number_add(to, (int32_t)(p->frame - ce_clip.row[0].frame), 0u); break;
    case TIME: time_add(to, p); break;
    case FOCAL: number_add(to, p->focal, 0u); break;
    case TURN: if (p->quality) number_add(to, scaled(p->rate[side], TO_RATE), 2u); break;
    case MARK: number_add(to, p->quality, 0u); break;
    case ANGLE: if (p->flags & CE_ANGLED) angle_add(to, p->angle, side); break;
    case SHARE: number_add(to, p->share[side], 0u); break;
    case LENS: if (p->flags & CE_SHARES) angle_add(to, p->lens, side); break;
    case BEND_CANON: count_add(to, p->canon, side); break;
    case BEND_OURS: count_add(to, p->ours, side); break;
    case SHOWN: add(to, p->flags & CE_USED ? "ours" : "canon"); break;
    case CHOICE: add(to, p->flags & CE_CHOSEN ? "on" : "off"); break;
    case LENS_MODEL: number_add(to, p->model, 0u); break;
    case STRENGTH: if (p->strength) strength_add(to, p->strength); break;
    default: add(to, ce_why_text(p->why)); break;
    }
}

/* 0: there is no such line */
CODE static uint32_t line_write(struct text *to, uint32_t line)
{
    const uint32_t end = HEADS + ce_clip.count;
    if (line > end)
        return 0u;
    if (line == end)
        add(to, "# end of the clip");
    else if (line < HEAD_COLUMNS)
        head_write(to, line);
    else
        for (uint32_t c = 0u; c < COLUMNS; ++c) {
            if (c)
                letter(to, ',');
            if (line == HEAD_COLUMNS)
                add(to, columns[c].name);
            else
                cell_write(to, &ce_clip.row[line - HEADS], columns[c].cell, columns[c].side);
        }
    letter(to, '\n');
    return 1u;
}

/* Lines until the piece is full, or until the clip ends: then blanks up to a whole sector */
CODE static void piece_fill(void)
{
    while (!L.whole && L.filled < PIECE) {
        struct text text = {(char *)piece + L.filled, 0u};
        L.whole = !line_write(&text, L.line);
        ++L.line;
        L.filled += text.count;
    }
    for (; L.whole && L.filled % SECTOR; ++L.filled)
        piece[L.filled] = (L.filled + 1u) % 64u ? ' ' : '\n';
}

/* ---- the card ---- */
/* Something went wrong: this file will not become whole. To be called right after a call of Canon that failed, as the next one changes the error */
CODE static void trouble(void) { L.trouble = A.error() == ERROR_FULL ? CE_EVENT_FULL : CE_EVENT_ERROR; }

/* A call to the card went well, so it is still the same one. The time that such a call takes is no time in which nobody looked */
CODE static void card_seen(void) { L.seen = ce_clock(); }

/* May the card be used now? Asked right before each call that opens, writes, closes or flushes. The look takes a moment, so a clip can begin in it.
 * The clock says how long nobody has looked, not the number of our visits: the worker may have been held up itself */
CODE static uint32_t may(void)
{
    if (!A.idle())
        return 0u;
    const uint32_t there = A.mount(drive) == 1, now = ce_clock();
    if (!A.idle())
        return 0u;
    if (L.file || L.closed) {
        const uint32_t late = !L.blind && now - L.seen >= BLIND;
        L.blinds += late;
        L.blind |= late;
        if (L.blind)
            return 0u; /* clip_step() gives the file up */
    }
    L.blind = 0u;
    L.seen = now;
    L.waits = !there && !L.file && !L.closed;
    if (!there && !L.waits)
        L.trouble = CE_EVENT_GONE;
    return there;
}

CODE static void file_make(void)
{
    char path[3u + sizeof name];
    for (uint32_t i = 0u; i < PROBES; ++i) {
        if (L.looked >= NAMES) {
            L.trouble = CE_EVENT_NAMES;
            return;
        }
        if (!may())
            return;
        L.number = L.number < NAMES ? L.number + 1u : 1u;
        for (uint32_t k = 0u; k < 3u; ++k)
            path[k] = drive[k];
        ce_log_name(path + 3, L.number);
        const int32_t file = A.open(path, OPEN_NEW);
        if (file >= 3) { /* Canon's own ones are 0 to 2 */
            card_seen();
            L.file = file;
            return;
        }
        if (A.error() != ERROR_TAKEN) {
            trouble();
            return;
        }
        ++L.looked;
    }
}

/* What cannot be written now stays for the next tick */
CODE static void piece_write(void)
{
    const uint32_t count = L.filled < PIECE ? L.filled : PIECE, address = (uint32_t)(uintptr_t)piece;
    uint32_t bus[2] = {0u, 0u}, written = 0u;
    if (A.map(bus, address, count, 0u, 1u) != 0) {
        L.trouble = CE_EVENT_ERROR;
        return;
    }
    if (may()) {
        written = A.write(L.file, 0u, bus[0], bus[1], count) == (int32_t)count;
        if (written)
            card_seen(); /* at once: when we are held up in what follows, the card may be exchanged meanwhile */
        else
            trouble();
    }
    (void)A.unmap(address, count, 0u, 1u);
    if (!written)
        return;
    L.filled -= count;
    for (uint32_t i = 0u; i < L.filled; ++i)
        piece[i] = ((volatile uint8_t *)piece)[PIECE + i];
}

CODE static void file_close(void)
{
    if (!may())
        return;
    const int32_t closed = A.close(L.file);
    L.file = 0;
    L.closed = closed >= 0;
    if (closed < 0)
        trouble();
    else
        card_seen();
}

/* The next step of the file. 1: all of it is on the card, and the card was there before and after */
CODE static uint32_t file_step(void)
{
    if (L.flushed)
        return may();
    if (L.closed) {
        if (may()) {
            L.flushed = A.flush(drive) >= 0;
            if (!L.flushed)
                trouble();
            else
                card_seen();
        }
        return 0u;
    }
    if (!L.file) {
        file_make();
        return 0u;
    }
    piece_fill();
    if (L.filled)
        piece_write();
    else
        file_close();
    return 0u;
}

/* Canon's number of the file is given back; the file stays as it is. 0: not now. The card may be gone: Canon then only frees the number */
CODE static uint32_t file_leave(void)
{
    if (L.file) {
        if (!A.idle())
            return 0u;
        (void)A.close(L.file);
        L.file = 0;
    }
    L.closed = L.flushed = L.trouble = L.line = L.filled = L.whole = L.looked = L.waits = 0u;
    return 1u;
}

/* ---- the clips ---- */
CODE static uint32_t event_give(uint32_t event, uint32_t clip, uint32_t misses)
{
    L.clip = clip;
    L.misses = misses;
    return event;
}

/* The buffer is the hook's again */
CODE static uint32_t clip_free(uint32_t event)
{
    const uint32_t clip = ce_clip.number;
    L.writes = L.blinds = 0u;
    CE_BARRIER();
    ce_clip.state = CE_CLIP_FREE;
    return event_give(event, clip, 0u);
}

CODE static void recording_follow(uint32_t state, uint32_t chosen)
{
    if (state) {
        L.quiet = 0u;
        L.blind = 1u;
        if (state == CE_RECORDS && !L.runs) {
            L.runs = 1u;
            L.wanted = chosen;
            L.before = L.begun;
        }
        return;
    }
    if (!L.quiet && L.runs) {
        ce_clip.stops = ce_clip.stops + 1u;
        if (ce_clip.state == CE_CLIP_RUNS && ce_clip.begun == ce_clip.number) { /* not the end of a later one while this clip still waits */
            L.change = ce_change;
            L.ended = ce_clock();
        }
    }
    if (L.quiet < QUIET)
        ++L.quiet;
    if (L.runs && L.quiet >= QUIET) {
        L.unseen += L.wanted && ce_clip.begun == L.before;
        L.runs = 0u;
    }
    if (!L.runs)
        L.begun = ce_clip.begun;
}

/* The hook begins a clip only while the camera records. So one that runs is over when the camera does not record after that was read,
 * or when a later recording has begun */
CODE static uint32_t clip_over(void)
{
    if (ce_clip.state != CE_CLIP_RUNS)
        return 0u;
    CE_BARRIER();
    return ce_clip.begun != ce_clip.number || (!CE_READ(CANON_RECORDING_STATE) && L.quiet >= QUIET);
}

/* Ended is said first, then the hook is waited for: a call of it that is under way may still write, a later one does not. 1: the clip is ours */
CODE static uint32_t clip_take(void)
{
    if (clip_over()) {
        ce_clip.state = CE_CLIP_ENDED;
        CE_BARRIER();
    }
    if (ce_clip.state != CE_CLIP_ENDED || ce_clip.busy)
        return 0u;
    CE_BARRIER();
    return 1u;
}

/* Recordings without a log: the hook counts them and says the number of the last one, both in one word that is read once. Without any picture only its end shows such a one. While another line stands
 * there several can come together */
CODE static uint32_t missed_find(void)
{
    const uint32_t missed = ce_clip.missed, more = ((missed >> 16) - L.told) & 0xFFFFu, unseen = L.unseen;
    if (more) {
        L.told = missed >> 16;
        return event_give(CE_EVENT_MISSED, missed & 0xFFFFu, more);
    }
    L.unseen = 0u;
    return unseen ? event_give(CE_EVENT_MISSED, 0u, unseen) : (uint32_t)CE_EVENT_NONE;
}

/* A turn is used up only when the log of its clip is on the card. So whose clip is next changes only while none is recorded */
CODE static uint32_t clip_step(uint32_t state)
{
    if (!L.writes) {
        if (!clip_take())
            return CE_EVENT_NONE;
        if (!ce_clip.count || ce_clip.last - ce_clip.began + ce_clip.first.period < SHORTEST) /* the last picture lasts too */
            return clip_free(CE_EVENT_SHORT);
        ce_stack_read(&L.stack);
        L.writes = 1u;
    }
    if (state || L.quiet < QUIET)
        return CE_EVENT_NONE;
    if (!L.trouble && L.blind && (L.file || L.closed)) {
        if (file_leave() && L.blinds > BLINDS) /* the card may be another one: all of it once more, into a new file */
            L.trouble = CE_EVENT_ERROR;
        return CE_EVENT_NONE;
    }
    const uint32_t saved = !L.trouble && file_step(), event = saved ? (uint32_t)CE_EVENT_SAVED : L.trouble;
    if (!event || !file_leave())
        return CE_EVENT_NONE;
    if (saved)
        L.own ^= 1u;
    return clip_free(event);
}

/* "says": the line still shows the event before. A clip without a log is named after that */
CODE uint32_t ce_log_step(uint32_t chosen, uint32_t says)
{
    const uint32_t state = CE_READ(CANON_RECORDING_STATE);
    recording_follow(state, chosen);
    const uint32_t event = clip_step(state);
    return event || says ? event : missed_find();
}

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_idle(void)
{
    return !(CE_READ(CANON_JOB_STATE_MAIN) | CE_READ(CANON_JOB_STATE_SUB) | CE_READ(CANON_RECORDING_STATE) | CE_READ(CANON_GUI_DEVELOP_STATE));
}
const struct ce_log_api ce_log_api DATA = {
    native_idle, (int32_t(*)(const char *))CANON_FIO_MOUNT_CHECK, (int32_t(*)(const char *, uint32_t))CANON_FIO_OPEN,
    (int32_t(*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MAP_CPU_BUFFER,
    (int32_t(*)(int32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_FIO_WRITE_LARGE,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_UNMAP_CPU_BUFFER, (int32_t(*)(int32_t))CANON_FIO_CLOSE,
    (int32_t(*)(const char *))CANON_FIO_FLUSH, (uint32_t(*)(void))CANON_FIO_ERROR,
};
#endif
#endif
