/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Fields and words in the form in which Canon's window system keeps a dialog (live_dialog.h).
 *
 * A dialog has a head, its window, and then its items one after the other. An item is a kind with four numbers for number and place, and
 * behind them its properties: number, form and value. The properties are those that Canon gives the same kinds in its own dialogs.
 * Items are numbered from 2 on, as Canon does it. */
#include "live_dialog.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define ROM_START 0xE0000000u
#define ROM_BYTES 0x04000000u
#define HEAD_WORDS (LIVE_DIALOG_HEAD_BYTES / 4u)
#define FIRST_ITEM 2u

#define KIND_RECTANGLE 10u
#define KIND_TEXT 14u
#define FIELD_PROPERTIES 7u
#define WORD_PROPERTIES 9u
/* Forms of a value */
#define FLAG 0u
#define NUMBER 1u
#define LETTERS 2u
#define COLOUR 3u
#define SMALL 10u
/* Colours: this bit and a number in Canon's table */
#define COLOURS 0x40000000u
#define WHITE (COLOURS | 1u)
#define BLACK (COLOURS | 2u)

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

/* Two numbers of 16 bits in one word */
CODE static uint32_t pair(uint32_t low, uint32_t high)
{
    return (low & 0xFFFFu) | high << 16;
}

CODE static uint32_t *property(uint32_t *out, uint32_t number, uint32_t form, uint32_t value)
{
    *out++ = number << 8 | form << 16 | 4u << 24; /* 4: the bytes of the value */
    *out++ = value;
    return out;
}

CODE static uint32_t *head(uint32_t *out, uint32_t kind, uint32_t properties, uint32_t number, const struct live_dialog_item *item)
{
    *out++ = pair(kind, properties);
    *out++ = number;
    *out++ = pair((uint16_t)item->x, (uint16_t)item->y);
    *out++ = pair(item->w, item->h);
    out = property(out, 0x03, FLAG, 0u); /* two things that Canon switches off in each of these items */
    return property(out, 0x04, FLAG, 0u);
}

CODE static uint32_t *rectangle(uint32_t *out, uint32_t number, const struct live_dialog_item *item, uint32_t inside, uint32_t edge)
{
    out = head(out, KIND_RECTANGLE, FIELD_PROPERTIES, number, item);
    out = property(out, 0x09, FLAG, 1u);   /* filled */
    out = property(out, 0x0B, NUMBER, 1u); /* width of the edge */
    out = property(out, 0x10, COLOUR, inside);
    out = property(out, 0x11, COLOUR, edge); /* left and top, right and bottom */
    return property(out, 0x12, COLOUR, edge);
}

CODE static uint32_t *text(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    uint32_t letters[2] = {0u, 0u}, end = 0u;
    for (uint32_t i = 0u; i < 7u && !end; ++i) {
        letters[i / 4u] |= (uint32_t)(uint8_t)item->word[i] << (8u * (i % 4u));
        end = !item->word[i];
    }
    out = head(out, KIND_TEXT, WORD_PROPERTIES, number, item);
    out = property(out, 0x08, COLOUR, WHITE);
    *out++ = 0x09u << 8 | LETTERS << 16 | sizeof letters << 24;
    *out++ = letters[0];
    *out++ = letters[1];
    out = property(out, 0x0D, NUMBER, 1u); /* in the middle */
    out = property(out, 0x0F, SMALL, 3u);  /* with an edge */
    out = property(out, 0x15, COLOUR, BLACK);
    out = property(out, 0x16, FLAG, 1u); /* the size is given in points */
    return property(out, 0x17, SMALL, item->points);
}

CODE static uint32_t properties_of(uint32_t kind)
{
    switch (kind) {
    case LIVE_ITEM_WORD: return WORD_PROPERTIES;
    default: return FIELD_PROPERTIES;
    }
}
/* 16 bytes in front, 8 for each property, and the letters are 4 longer */
#define BYTES_OF(properties, word) (16u + 8u * (properties) + ((word) ? 4u : 0u))
_Static_assert(BYTES_OF(FIELD_PROPERTIES, 0) == LIVE_FIELD_BYTES && BYTES_OF(WORD_PROPERTIES, 1) == LIVE_WORD_BYTES, "live_dialog.h");

CODE static uint32_t *write_item(uint32_t *out, uint32_t number, const struct live_dialog_item *item)
{
    switch (item->kind) {
    case LIVE_ITEM_WORD: return text(out, number, item);
    default: return rectangle(out, number, item, COLOURS | item->colour, WHITE);
    }
}

CODE static uint32_t model_of(uint32_t canon)
{
    return canon + word(canon + 4u * LIVE_DIALOG_MODEL);
}

CODE uint32_t live_dialog_model_ok(uint32_t canon)
{
    const uint32_t model = model_of(canon);
    if ((model & 3u) || model - ROM_START > ROM_BYTES - LIVE_DIALOG_HEAD_BYTES) /* also for an address in front of the ROM */
        return 0u;
    return word(model) == 1u && (word(model + 4u) & 0xFFFFu) == 1u && !(word(model + 8u) >> 16) && word(model + 28u) == 52u &&
           word(model + 32u) == pair(0u, 720u) && (word(model + 36u) & 0xFFFFu) == 480u;
}

CODE uint32_t live_dialog_write(uint32_t canon, const struct live_dialog_item *item, uint32_t count, uint32_t *out, uint32_t room)
{
    const uint32_t model = model_of(canon);
    uint32_t bytes = LIVE_DIALOG_HEAD_BYTES, properties = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        const uint32_t of_this = properties_of(item[i].kind);
        bytes += BYTES_OF(of_this, item[i].kind == LIVE_ITEM_WORD);
        properties += of_this;
    }
    if (bytes > room || !live_dialog_model_ok(canon))
        return 0u;
    for (uint32_t i = 0u; i < HEAD_WORDS; ++i)
        out[i] = word(model + 4u * i);
    out[1] = pair(1u, count);
    out[2] = properties;
    uint32_t *next = out + HEAD_WORDS;
    for (uint32_t i = 0u; i < count; ++i)
        next = write_item(next, FIRST_ITEM + i, &item[i]);
    return bytes;
}
