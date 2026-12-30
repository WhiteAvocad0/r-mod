/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: the choice, and what list and buttons have to know before they show anything of ours (calm_edges_choice.h). */
#include "calm_edges_choice.h"
#ifdef OBSERVER_FIRMWARE
#include "root_native.h"
#else
unsigned root_mod_active(void);
#endif

/* Canon's record of a task */
#define TASK_STACK 0x1Cu /* lowest address, then the bytes */
#define TASK_NAME 0x24u
#define ROM 0xE0000000u
#define ROM_BYTES 0x04000000u
#define RAM_FIRST 0x1000u
#define RAM_END 0x80000000u
#define CTRL 0x6C727443u /* "Ctrl" */
#define SRV 0x00767253u  /* "Srv" and its zero */
/* CANON_GUI_SETTINGS: property 0x80000055, [Digital IS] */
#define AT_DIGITAL_IS 0x1C48u

/* CtrlSrv writes .wanted and .changes, the worker .kept */
static struct { volatile uint32_t wanted, changes, kept; } C;
struct ce_refused ce_refused;

CODE uint32_t ce_choice_read(void) { return C.changes ? C.wanted : C.kept; }
CODE uint32_t ce_choice_changes(void) { return C.changes; }
CODE void ce_choice_give(uint32_t kept)
{
    C.kept = kept;
    CE_BARRIER();
    ce_signs_forget(); /* Canon may have drawn them already */
}

CODE void ce_choice_set(uint32_t wanted)
{
    C.wanted = wanted;
    CE_BARRIER();
    const uint32_t changes = C.changes + 1u;
    C.changes = changes ? changes : 1u;
}

CODE uint32_t ce_choice_now(void)
{
    const uint32_t settings = CE_READ(CANON_GUI_SETTINGS);
    return ce_choice_read() && ce_ram_ok(settings, AT_DIGITAL_IS + 4u) && CE_READ(settings + AT_DIGITAL_IS) == CE_CANONS_ENHANCED;
}

/* ---- what can be read ---- */
CODE uint32_t ce_rom_ok(uint32_t address) { return address - ROM < ROM_BYTES - 12u; }
CODE uint32_t ce_ram_ok(uint32_t address, uint32_t bytes)
{
    return !(address & 3u) && address >= RAM_FIRST && address < RAM_END && bytes <= RAM_END - address;
}
CODE uint32_t ce_letters_ok(uint32_t address) { return ce_ram_ok(address & ~3u, 12u) || ce_rom_ok(address); }
CODE uint32_t ce_letters_read(uint32_t address)
{
    uint32_t word = 0u;
    for (uint32_t i = 0u; i < 4u; ++i, ++address)
        word |= ce_byte(address & ~3u, address & 3u) << (8u * i);
    return word;
}

CODE uint32_t ce_sum(uint32_t address, uint32_t words)
{
    uint32_t sum = 0x811C9DC5u;
    for (uint32_t i = 0u; i < words; ++i)
        sum = (sum ^ CE_READ(address + 4u * i)) * 0x01000193u;
    return sum;
}

/* ---- who calls us ---- */
CODE static struct ce_no task_ask(uint32_t task)
{
    if (!ce_ram_ok(task, TASK_NAME + 4u))
        return (struct ce_no){CE_NO_TASK, task};
    const uint32_t name = CE_READ(task + TASK_NAME);
    if (!ce_letters_ok(name))
        return (struct ce_no){CE_NO_TASK, name};
    const uint32_t first = ce_letters_read(name);
    return first == CTRL && ce_letters_read(name + 4u) == SRV ? CE_YES : (struct ce_no){CE_NO_TASK, first};
}

CODE struct ce_no ce_caller_ask(void)
{
    if (!root_mod_active())
        return (struct ce_no){CE_NO_START, 0u};
    const uint32_t task = CE_READ(CANON_KERNEL_CURRENT_TASK);
    const struct ce_no no = task_ask(task);
    if (no.why)
        return no;
    const uint32_t free = CE_STACK_NOW() - CE_READ(task + TASK_STACK);
    if (free > CE_READ(task + TASK_STACK + 4u))
        return (struct ce_no){CE_NO_STACK, 0u};
    return free >= CE_CTRL_STACK ? CE_YES : (struct ce_no){CE_NO_STACK, free};
}

CODE void ce_refuse(enum ce_place place, struct ce_no no)
{
    ce_refused.place = place, ce_refused.why = no.why, ce_refused.value = no.value;
    CE_BARRIER();
    ++ce_refused.count;
}

/* ---- our text ---- */
CODE uint32_t ce_texts_find(void)
{
    const uint32_t texts = CE_READ(CANON_TEXTS);
    return CE_READ(CANON_TEXTS_COUNT) == CANON_TEXT_COUNT && ce_ram_ok(texts, 4u * CANON_TEXT_COUNT) ? texts : 0u;
}

/* Only a text that Canon has deleted, or ours from before. "put": Canon may have exchanged its table since the question, so the very place that is
 * written is looked at right before it */
CODE static struct ce_no text_look(uint32_t put)
{
    const uint32_t texts = ce_texts_find(), at = texts + 4u * CE_TEXT, text = texts ? CE_READ(at) : 0u;
    if (text != CANON_TEXT_DELETED)
        return (struct ce_no){text == ce_own.text ? CE_FINE : CE_NO_TEXT, text};
    if (put)
        CE_WRITE(at, ce_own.text);
    return CE_YES;
}
CODE struct ce_no ce_text_ask(void) { return text_look(0u); }
CODE struct ce_no ce_text_put(void) { return text_look(1u); }

#ifdef OBSERVER_FIRMWARE
/* Canon's texts stand one behind the other, one for each of its 29 languages, and it steps over so many ends as the number of the language is */
#define TEXT "Calm Edges\0"
#define FIVE TEXT TEXT TEXT TEXT TEXT
static const char text[] DATA = FIVE FIVE FIVE FIVE FIVE TEXT TEXT TEXT TEXT;
/* 48 bytes, at an address that ends with C: Canon's records do too, and only such ones can be reached from its table (calm_edges_list.c) */
static uint32_t record[3u + 12u] __attribute__((aligned(16)));
static uint32_t table[CE_TABLE_WORDS], symbol[CE_IMAGE_WORDS], values[4];
#define AT(what) ((uint32_t)(uintptr_t)(what))
const struct ce_own ce_own DATA = {AT(text), AT(&record[3]), AT(ce_list_get_entry), AT(ce_list_set_entry), AT(ce_list_help_entry), AT(ce_images_entry),
                                   AT(table), AT(symbol), AT(values)};
const struct ce_choice_api ce_choice_api DATA = {
    (uint32_t(*)(void))CANON_DIGITAL_IS_GET, (uint32_t(*)(uint32_t))CANON_DIGITAL_IS_SET,
    (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DIALOG_SET_TEXT, (uint32_t(*)(uint32_t))CANON_TEXT_FIND,
    (void (*)(uint32_t *, uint32_t *, uint32_t *))CANON_DIGITAL_IS_HELP, (void (*)(uint32_t, uint32_t))CANON_DCACHE_CLEAN,
};
#endif
