#ifndef R5_SHUTTER_COUNT_H
#define R5_SHUTTER_COUNT_H
#include <stdint.h>
/* Issue #42, opt-in --shutter-count: the camera's lifetime counters in the Setup menu.
 *
 *     "Total shots: 113,356"          in place of "Manual/software URL"        (string id 0x150A)
 *     "Mechanical shutter: 95,595"    in place of "Certification Logo Display" (string id 0x0899)
 *
 * R5_SHUTTER_COUNT is 1 (--shutter-count total, the first line only) or 2 (both lines).
 *
 * READ-ONLY. The counters are Canon properties PROP_RELEASE_COUNTER 0x12000003 (u32 pictures taken, literal
 * E082D6B8 of GetReleaseCounter E082D302) and PROP_MECHA_COUNTER 0x12000001 (u32 shutter, u32 mirror, literal
 * E0282D24). They are read with the getter GetReleaseCounter itself uses, E07F265E (id, &ptr, &len): it posts
 * event 7 to PropertyMgr, whose handler E05BC1DC looks the value up, stores only into the request and gives the
 * request's semaphore. The getter asserts when PropertyMgr is absent ([0x513C] == 0), so that word is read first.
 * Like every Canon caller it also asserts when the post fails or no answer comes within 10 s; nothing here can
 * rule that out. When the boot checks refused the mod (stock mapping), the getter is never called.
 * Nothing here stores outside this module's own state: no property setter (E07F2098), no po.relcount.* event
 * procedure, no scsWriteReleaseCount, no file, no NVRAM. The builder refuses an image holding one of those entries.
 *
 * Worker task (sound_worker.c, every 20 ms): shutter_count_step polls while Canon is idle (not recording, no
 * capture job, no develop, no screenshot in progress), formats into the text set that is not published, then
 * publishes it with one store. It publishes at most once per SC_PUBLISH_TICKS, so a pointer handed to Canon keeps
 * its text at least that long; the last byte of every buffer is never written and stays 0.
 *
 * Canon's string getter E0B5D22C (the window the XPan Q label already owns; without the crop,
 * shutter_label_hook.S owns it) calls shutter_count_text for the two ids. It returns the mod's line only when
 * Canon returned the pinned English string and a value has been read. Any other language, and the time before the
 * first read, keep Canon's text. Both menu items keep their function.
 *
 * Lengths: Canon's own translations of the two ids reach 30 (0x150A) and 32 (0x0899) Latin characters; the lines
 * stay within those counts. */
#define SC_ID_TOTAL 0x150a
#define SC_ID_MECH 0x0899
#define SC_ENGLISH_TOTAL UINT32_C(0xe368a9d9) /* compared, never read */
#define SC_ENGLISH_MECH UINT32_C(0xe35b07bc)
#define SC_LABEL_TOTAL "Total shots: "
#define SC_LABEL_MECH "Mechanical shutter: "
#define SC_MAX_TOTAL 30u
#define SC_MAX_MECH 32u
#define SC_TEXT_BYTES 40u

#define SC_PROP_RELEASE UINT32_C(0x12000003)
#define SC_PROP_MECHA UINT32_C(0x12000001)
#define SC_PROP_GET UINT32_C(0xe07f265f)
#define SC_PROPMGR_SLOT UINT32_C(0x0000513c)
/* Canon's busy words, aligned single-word reads: RecState (rec_state.h), the capture job's main and sub bits
 * (combo_capture.h) and the GUI develop state (hw_jpeg_inject.h). */
#define SC_REC_STATE UINT32_C(0x00016dd4)
#define SC_JOB_MAIN UINT32_C(0x0000a0d4)
#define SC_JOB_SUB UINT32_C(0x0000a0d8)
#define SC_DEVELOP_STATE UINT32_C(0x00017454)
#define SC_RAM_MIN UINT32_C(0x00001000) /* the getter returns a pointer into Canon RAM */
#define SC_RAM_END UINT32_C(0x80000000)

#define SC_BOOT_TICKS 400u    /* worker ticks (20 ms): no read in the first 8 s */
#define SC_POLL_TICKS 250u    /* then at most one read of each counter every 5 s */
#define SC_PUBLISH_TICKS 50u  /* at least 1 s between publications */

enum { SC_TOTAL, SC_MECH, SC_LINES };

struct shutter_count_api {
    uint32_t (*read)(uint32_t address);
    int32_t (*get)(uint32_t id, const uint8_t **pointer, uint32_t *length);
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed and the mod's pages are mapped */
};
extern const struct shutter_count_api shutter_count_api;

struct shutter_count_state {
    uint32_t ticks, polled, poll_tick; /* worker */
    uint32_t seen, value[SC_LINES];    /* worker: bit n set once line n's counter has been read */
    uint32_t shown_seen, shown[SC_LINES], publish_tick;
    uint32_t active; /* 0: nothing published; n: text[n - 1] is */
    char text[2][SC_LINES][SC_TEXT_BYTES];
};
extern struct shutter_count_state shutter_count_state;

void shutter_count_step(void);                                /* worker, every tick */
uintptr_t shutter_count_text(uint32_t id, uintptr_t canon);   /* the string getter's result for id */
uint32_t shutter_count_format(char *out, const char *label, uint32_t value, uint32_t max_chars); /* length, 0: none */
#endif
