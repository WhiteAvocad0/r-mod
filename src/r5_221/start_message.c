/* SPDX-License-Identifier: GPL-2.0-or-later
 * See start_message.h. Runs from the loaded autoexec.bin on the boot loader's stack, on core 0, interrupts off, caches as the
 * boot loader left them (on). It is a part of the start part, whose checksum was right (firmware_table.c). Nothing here
 * decides whether Canon starts.
 *
 * Canon goes the same way at each update from a card: display on, picture, display off, then the next program starts. */
#include <stdint.h>
#include "start_message.h"
#include "canon_start.h"

#define SHOW_CALLS 2u /* one wait of Canon's can take 6.4 s at most */
#define SHOW_US 4000000u
#define LOOKS 5000000u /* at a state bit, at least 50 ms; the longest wait in use is one picture, 17 ms */
#define COMMAND_TRIES 200u
#define COMMAND_TRY_US 1000u
#define THUMB 1u
#define CACHE_LINE 32u /* bytes */
#define CRC32_POLYNOMIAL 0xEDB88320u /* of the CRC-32 in zip files, lowest bit first */
#define LDR_W_PC_LITERAL 0xF8DFu /* ldr.w Rt, [pc, #imm] */
#define LDR_W_INTO_PC 0xF000u /* its second half: Rt = pc in bits 15:12, imm in bits 11:0 */

/* The pieces of the part that the steps use: distance, bytes */
static const struct { unsigned short from, bytes; } screen_pieces[] = {
    {0x0000u, 0x0020u}, /* the wait */
    {0x0760u, 0x04BCu}, /* the serial unit */
    {0x2606u, 0x0002u}, /* a return that others jump to */
    {0x284Cu, 0x0070u}, /* which way round the picture is */
    {0x2914u, 0x0034u}, /* a command to the panel */
    {0x2A1Cu, 0x1454u}, /* panel, controller, clocks, on and off */
    {0x5454u, 0x008Cu}, /* pins */
};

#ifdef OBSERVER_FIRMWARE
#define MEMORY ((struct screen_memory *)START_MESSAGE_MEMORY)
#define UNIT(address) (*(volatile unsigned *)(address))
#else /* the tests have their own */
extern struct screen_memory *screen_test_memory;
volatile unsigned *screen_test_unit(unsigned address);
#define MEMORY screen_test_memory
#define UNIT(address) (*screen_test_unit(address))
#endif

/* A 32-bit word from its four bytes, the lowest first */
static unsigned word_at(const volatile unsigned char *at)
{
    return at[0] | (unsigned)at[1] << 8 | (unsigned)at[2] << 16 | (unsigned)at[3] << 24;
}

/* The CRC-32 over the pieces of the boot loader that will be used, bit by bit: it is made only once or twice, and a table would
 * need space in the start part. */
static unsigned part_crc32(const volatile unsigned char *part)
{
    unsigned crc = ~0u;

    for (unsigned n = 0u; n < sizeof screen_pieces / sizeof screen_pieces[0]; n++)
        for (unsigned i = 0u; i < screen_pieces[n].bytes; i++) {
            crc ^= part[screen_pieces[n].from + i];
            for (unsigned bit = 0u; bit < 8u; bit++)
                crc = crc >> 1 ^ (CRC32_POLYNOMIAL & (0u - (crc & 1u)));
        }
    return ~crc;
}

/* The checks go from quick to slow, or the search through the whole boot loader would take too long. All of them together make
 * sure that the steps are the known ones: running other code on the display's units could do anything. */
unsigned screen_part_find(const volatile unsigned char *loader, unsigned bytes)
{
    unsigned found = 0u, hits = 0u;

    if (bytes < SCREEN_UNIT_ENTRY + 4u || word_at(loader + SCREEN_UNIT_ENTRY) != SCREEN_UNIT)
        return 0u;
    for (unsigned at = 4u; at + SCREEN_PART_BYTES <= bytes; at += 4u) /* it loads words: only at a multiple of 4 */
        if (word_at(loader + at + SCREEN_ON) == SCREEN_ENTRY && word_at(loader + at + SCREEN_ON + 4u) == SCREEN_ENTRY_NEXT &&
            part_crc32(loader + at) == SCREEN_PART_CRC32) {
            found = at;
            hits++;
        }
    return hits == 1u ? found : 0u;
}

/* "ldr pc, =to" over the first bytes of a function in the copy; the word stands behind it at the next multiple of 4. imm counts
 * from the instruction + 4, rounded down to a multiple of 4: 0, or 4 when the instruction itself is at no multiple of 4. */
static void function_replace(struct screen_memory *memory, unsigned at, unsigned to)
{
    volatile unsigned short *code = (volatile unsigned short *)(volatile void *)memory->part + at / 2u;

    code[0] = LDR_W_PC_LITERAL;
    code[1] = (unsigned short)(LDR_W_INTO_PC | (at % 4u ? 4u : 0u));
    memory->part[(at + 6u) / 4u] = to;
}

/* The steps run from a copy because Canon's own cannot be changed: they are in ROM, and four of their functions would wait for
 * ever when a unit does not answer. The camera would then hang with a message that nobody sees, instead of starting Canon. */
void screen_part_copy(struct screen_memory *memory, const volatile unsigned *part)
{
    for (unsigned i = 0u; i < SCREEN_PART_BYTES / 4u; i++)
        memory->part[i] = part[i];
    function_replace(memory, SCREEN_SERIAL_SEND, (unsigned)(uintptr_t)screen_serial_send);
    function_replace(memory, SCREEN_COMMAND_SEND, (unsigned)(uintptr_t)screen_command_send);
    function_replace(memory, SCREEN_COMMAND_SEND_2, (unsigned)(uintptr_t)screen_command_send);
    function_replace(memory, SCREEN_DATA_SEND, (unsigned)(uintptr_t)screen_data_send);
}

/* Waits until these bits are 0. 0: not in time, now or before, so the unit is left alone */
static unsigned bits_wait(unsigned address, unsigned bits)
{
    struct screen_memory *memory = MEMORY;

    for (unsigned n = 0u; !memory->stuck && n < LOOKS; n++)
        if (!(UNIT(address) & bits))
            return 1u;
    /* Remembered: the display steps make many waits, and each would take the whole time again. */
    memory->stuck = 1u;
    return 0u;
}

/* In place of Canon's function: sends words to the panel over the serial line. */
void screen_serial_send(unsigned unit, const unsigned *words, unsigned count)
{
    (void)unit; /* the display steps use one unit only */
    /* The unit has room for one word. Data first, then BUSY, as Canon does it; the unit clears BUSY when the word is
     * sent. Writing the next word before that would destroy the one that is on its way. */
    for (unsigned i = 0u; i < count && bits_wait(SCREEN_UNIT_STATE, SCREEN_UNIT_BUSY); i++) {
        UNIT(SCREEN_UNIT_DATA) = words[i];
        UNIT(SCREEN_UNIT_STATE) |= SCREEN_UNIT_BUSY;
    }
    /* The caller goes on as if everything has arrived, so wait for the last word too. */
    (void)bits_wait(SCREEN_UNIT_STATE, SCREEN_UNIT_BUSY);
}

/* In place of Canon's function: a command to the display controller, and the wait until it was sent. */
unsigned screen_command_send(unsigned command) /* 0 is what Canon's function answers */
{
    struct screen_memory *memory = MEMORY;

    /* A command that is written while there is no room would be lost. */
    if (!bits_wait(SCREEN_CONTROLLER_STATE, SCREEN_COMMAND_FULL))
        return 0u;
    UNIT(SCREEN_CONTROLLER_COMMAND) = command;
    /* A command can take some milliseconds. Return as soon as it was sent, and give up after 200 looks with a wait of a
     * millisecond behind each. */
    for (unsigned n = 0u; n < COMMAND_TRIES; n++) {
        if ((UNIT(SCREEN_CONTROLLER_STATE) & SCREEN_ALL_SENT) == SCREEN_ALL_SENT)
            return 0u;
        memory->wait(COMMAND_TRY_US);
    }
    memory->stuck = 1u;
    return 0u;
}

/* In place of Canon's function: one piece of data for the command before. */
void screen_data_send(unsigned data)
{
    if (bits_wait(SCREEN_CONTROLLER_STATE, SCREEN_DATA_FULL))
        UNIT(SCREEN_CONTROLLER_DATA) = data;
}

/* A to Z, 0 to 9, point, space: 5 x 7 points, a column in each byte, the top in bit 0 */
#define LETTER_COLUMNS 5u
#define LETTER_ROWS 7u
static const unsigned char letters[][LETTER_COLUMNS] = {
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
    {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06},
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E},
    {0x00, 0x60, 0x60, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00}};
#define DIGITS 26u /* where the digits begin in letters, and the places of two more signs */
#define POINT 36u
#define SPACE 37u
#define BLACK 0x0080u /* brightness in the high byte; 0x80 in the low one: no colour */
#define WHITE 0xFF80u
/* The layout. A size is the width of a letter's point in points of the screen; the steps to the next letter and line count in it. */
#define LETTER_STEP 6u
#define LINE_STEP 10u
#define SIZE_TITLE 6u
#define SIZE_TEXT 5u
#define SIZE_DETAILS 4u
#define LEFT 36u
#define TOP 50u
#define GAP 40u /* between the parts of the text */

/* The points of a sign; one that is not in the list gives a space */
static const unsigned char *letter_find(char c)
{
    if (c >= 'A' && c <= 'Z')
        return letters[c - 'A'];
    if (c >= '0' && c <= '9')
        return letters[DIGITS + (unsigned)(c - '0')];
    return letters[c == '.' ? POINT : SPACE];
}

/* A letter, a white square for each of its points; what would lie outside the picture is left out */
static void letter_draw(volatile unsigned short *picture, unsigned left, unsigned top, unsigned size, const unsigned char *letter)
{
    for (unsigned row = 0u; row < LETTER_ROWS; row++)
        for (unsigned column = 0u; column < LETTER_COLUMNS; column++)
            for (unsigned y = top + row * size; (letter[column] >> row & 1u) && y < top + (row + 1u) * size; y++)
                for (unsigned x = left + column * size; x < left + (column + 1u) * size; x++)
                    if (x < SCREEN_WIDTH && y < SCREEN_HEIGHT)
                        picture[y * SCREEN_WIDTH + x] = WHITE;
}

/* Lines of text; returns where the next one begins */
static unsigned text_draw(volatile unsigned short *picture, unsigned y, unsigned size, const char *text)
{
    unsigned x = LEFT;

    for (; *text; text++) {
        if (*text == '\n') {
            x = LEFT;
            y += LINE_STEP * size;
            continue;
        }
        letter_draw(picture, x, y, size, letter_find(*text));
        x += LETTER_STEP * size;
    }
    return y + LINE_STEP * size;
}

/* These three put something at the end of a line and return its new end; the caller sets the 0 behind it. */
static char *text_add(char *to, const char *text)
{
    while (*text)
        *to++ = *text++;
    return to;
}

static char *checksum_add(char *to, unsigned sum)
{
    for (unsigned shift = 32u; shift; shift -= 4u)
        *to++ = "0123456789ABCDEF"[sum >> (shift - 4u) & 15u];
    return to;
}

/* 0x00020201 as 2.2.1, 0x00000020 as 0.32. Each part is below 100 */
static char *version_add(char *to, unsigned version)
{
    unsigned shift = version >> 16 ? 24u : 16u;

    if (!version)
        return text_add(to, "UNKNOWN");
    while (shift) {
        unsigned part = version >> (shift -= 8u) & 0xFFu, tens = 0u;

        for (; part >= 10u; part -= 10u) /* no division: that would be a function of the compiler's library */
            tens++;
        if (tens)
            *to++ = (char)('0' + tens);
        *to++ = (char)('0' + part);
        if (shift)
            *to++ = '.';
    }
    return to;
}

/* What is wrong, with its code, and what the user can do. A line has room for 33 signs. */
static const char *cause_text(enum firmware_start_cause cause)
{
    switch (cause) {
    case FIRMWARE_FILE_DAMAGED:
        return "S1  PROGRAM FILE IS DAMAGED.\nCOPY AUTOEXEC.BIN AGAIN.";
    case FIRMWARE_UNKNOWN:
        return "S2  FIRMWARE NOT SUPPORTED.\nUSE A FILE THAT SUPPORTS IT.";
    case FIRMWARE_LOADER_UNKNOWN:
        return "S3  BOOT LOADER NOT SUPPORTED.\nUSE A FILE THAT SUPPORTS IT.";
    case FIRMWARE_TABLE_DAMAGED:
        return "S6  FIRMWARE IS SUPPORTED.\nITS ADDRESS TABLE IS DAMAGED.\nCOPY AUTOEXEC.BIN AGAIN.";
    case FIRMWARE_TABLES_MISSING:
        return "S7  ADDRESS TABLES ARE MISSING.\nCOPY OR BUILD THE FILE AGAIN.";
    case FIRMWARE_TABLES_OF_ANOTHER_IMAGE:
        return "S9  TABLE DOES NOT MATCH.\nBUILD THE FILE AGAIN.";
    case FIRMWARE_OTHER_CAMERA:
        return "S10 CAMERA NOT SUPPORTED.\nUSE A FILE FOR THIS CAMERA.";
    default:
        return "S5  SYSTEM CHECK FAILED.\nSEE USAGE.MD IN R MOD DOCS.";
    }
}

/* What the camera does next */
static const char *ending_text(enum start_message_ending ending)
{
    switch (ending) {
    case START_ENDS_AS_USUAL:
        return "CAMERA STARTS NOW AS USUAL.";
    case START_ENDS_LATE:
        return "IF THE SCREEN STAYS DARK\nTAKE OUT BATTERY AND CARD.";
    default:
        return "THE CAMERA CANNOT START.\nTAKE OUT BATTERY AND CARD.";
    }
}

/* The whole picture: title, reason, what happens next, and in small letters the numbers for somebody who helps. The longest of
 * these lines needs 41 of the 48 bytes. */
void start_message_draw(volatile unsigned short *picture, const struct start_message *message)
{
    char line[48], *end;
    unsigned y;

    for (unsigned i = 0u; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
        picture[i] = BLACK;
    y = text_draw(picture, TOP, SIZE_TITLE, "R MOD NOT STARTED");
    y = text_draw(picture, y + GAP, SIZE_TEXT, cause_text(message->cause));
    y = text_draw(picture, y + GAP, SIZE_TEXT, ending_text(message->ending)) + GAP;
    if (message->cause == FIRMWARE_TABLE_DAMAGED) {
        end = checksum_add(text_add(line, "TABLE CRC WANTED "), message->wanted);
        *checksum_add(text_add(end, " FOUND "), message->found) = 0;
        y = text_draw(picture, y, SIZE_DETAILS, line);
    }
    end = text_add(version_add(text_add(line, "FIRMWARE "), message->firmware), " ");
    *checksum_add(end, message->camera.sum) = 0;
    y = text_draw(picture, y, SIZE_DETAILS, line);
    end = text_add(version_add(text_add(line, "BOOT LOADER "), message->loader), " ");
    *checksum_add(end, message->camera.loader_crc32) = 0;
    y = text_draw(picture, y, SIZE_DETAILS, line);
    /* The model helps only where the camera itself is in question. */
    if (message->cause != FIRMWARE_UNKNOWN && message->cause != FIRMWARE_OTHER_CAMERA)
        return;
    end = text_add(line, "CAMERA MODEL ");
    *(message->model ? checksum_add(end, message->model) : text_add(end, "UNKNOWN")) = 0;
    (void)text_draw(picture, y, SIZE_DETAILS, line);
}

/* Collects what the text says. It works also with a damaged file: what cannot be found out stays 0 and is shown as UNKNOWN. */
void start_message_read(struct start_message *message, const unsigned *image, const struct firmware_image *facts,
                        const volatile unsigned *rom)
{
    const struct firmware_table *table = (const struct firmware_table *)(image + facts->bytes / 4u);
    const struct firmware_row *row = (const struct firmware_row *)(table + 1);

    message->part = screen_part_find((const volatile unsigned char *)rom, facts->loader_bytes);
    if (!message->part)
        return;
    /* Behind a boot loader that is not known, this place could be anything. */
    message->model = rom[facts->model_place / 4u];
    if (message->model == 0xFFFFFFFFu) /* never written */
        message->model = 0u;
    if (message->cause == FIRMWARE_UNKNOWN && message->model && message->model != facts->model)
        message->cause = FIRMWARE_OTHER_CAMERA;
    firmware_camera_read(&message->camera, rom, facts->loader_bytes);
    message->firmware = message->camera.sum == facts->sum ? facts->firmware : 0u;
    message->loader = message->wanted = message->found = 0u;
    /* The rows give the version numbers, and for a damaged table the checksum it should have; the one it has is calculated. They
     * are read only when the list is whole: a damaged one can have any length. */
    if (firmware_list_check(table, facts) != FIRMWARE_STARTS)
        return;
    for (unsigned i = 0u; i < table->rows; i++, row++) {
        if (row->loader_crc32 == message->camera.loader_crc32)
            message->loader = row->loader;
        if (row->sum != message->camera.sum || row->crc32 != message->camera.crc32)
            continue;
        message->firmware = row->firmware;
        if (row->loader_crc32 == message->camera.loader_crc32) {
            message->wanted = row->table_crc32;
            message->found = firmware_crc32(0u, firmware_row_table(table, row), table->names);
        }
    }
}

/* The addresses of Canon's steps in the copy, with the Thumb bit; without it the core would read them as ARM code. */
void screen_steps_bind(struct screen_steps *steps, struct screen_memory *memory)
{
    const unsigned part = (unsigned)(uintptr_t)memory->part + THUMB;

    memory->wait = (void (*)(unsigned))(uintptr_t)(part + SCREEN_WAIT);
    steps->picture_set = (void (*)(unsigned, unsigned))(uintptr_t)(part + SCREEN_PICTURE_SET);
    steps->side_read = (unsigned (*)(void))(uintptr_t)(part + SCREEN_SIDE_READ);
    steps->side_set = (void (*)(unsigned))(uintptr_t)(part + SCREEN_SIDE_SET);
    steps->on = (void (*)(void))(uintptr_t)(part + SCREEN_ON);
    steps->off = (void (*)(void))(uintptr_t)(part + SCREEN_OFF);
}

/* The order counts: first the picture, then the code, then the display. Nothing is written before the part is known. */
void start_message_show(const struct start_message *message, const struct screen_machine *machine,
                        const volatile unsigned *loader)
{
    struct screen_memory *memory = machine->memory;
    struct screen_steps steps;

    if (!message->part)
        return;
    /* The picture is complete before the display goes on. It has to leave the data cache, because the display reads the memory
     * itself; without this the screen shows parts of what was there before. */
    start_message_draw(machine->picture, message);
    machine->clean(machine->picture, SCREEN_WIDTH * SCREEN_HEIGHT * 2u);
    /* The same for the copied code: the core fetches instructions from the memory behind the data cache. clean brings the copy
     * there, renew makes the core forget what it had read from this place earlier. Without both it could run old bytes. stuck is set
     * here too, so that it does not matter what was in this memory. */
    screen_part_copy(memory, loader + message->part / 4u);
    memory->stuck = 0u;
    machine->bind(&steps, memory);
    machine->clean(memory, sizeof *memory);
    machine->renew();

    /* Which picture, which way round, then on. When a unit does not answer, the steps run through without sending anything. */
    steps.picture_set(SCREEN_PICTURE, 1u);
    steps.side_set(steps.side_read());
    steps.on();
    if (message->ending == START_ENDS_HERE && !memory->stuck)
        return; /* a dark screen would say nothing */
    for (unsigned n = 0u; n < SHOW_CALLS && !memory->stuck; n++)
        memory->wait(SHOW_US);
    steps.off(); /* Canon's firmware starts the display only from here */
}

#ifdef OBSERVER_FIRMWARE
#define CACHE_SYNC 0xC1100730u /* the second cache passes everything on; the boot loader does it behind each cleaning */
#define ROM ((const volatile unsigned *)0xE0000000u)

/* For what the display or the instruction cache will read: writes the lines of the data cache with these bytes back to memory and
 * gives them up (DCCIMVAC) */
static void cache_clean(const volatile void *from, unsigned bytes)
{
    const unsigned first = (unsigned)from;

    for (unsigned at = first & ~(CACHE_LINE - 1u); at < first + bytes; at += CACHE_LINE)
        __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" ::"r"(at) : "memory");
    /* The barrier waits until the first cache is done, then the second one is told to pass everything on. Without them the bytes
     * could still be on their way when the display or the core reads them. */
    __asm__ volatile("dsb sy" ::: "memory");
    UNIT(CACHE_SYNC) = 0u;
}

/* Before copied code runs: gives up the whole instruction cache (ICIALLU) and the branch predictor (BPIALL) */
static void code_renew(void)
{
    /* dsb: wait until both are really empty. isb: also drop the instructions that the core has already fetched. */
    __asm__ volatile("mcr p15, 0, %0, c7, c5, 0\n mcr p15, 0, %0, c7, c5, 6\n dsb sy\n isb sy" ::"r"(0u) : "memory");
}

/* Called by handoff.S: puts the pieces together for this camera. */
void start_message(enum firmware_start_cause cause, unsigned way, const unsigned *image, const struct firmware_image *facts)
{
    static const struct screen_machine camera = {
        (volatile unsigned short *)SCREEN_PICTURE, MEMORY, cache_clean, code_renew, screen_steps_bind};
    struct start_message message;

    message.cause = cause;
    message.ending = !way ? START_ENDS_HERE : way & CANON_START_LATE ? START_ENDS_LATE : START_ENDS_AS_USUAL;
    start_message_read(&message, image, facts, ROM);
    start_message_show(&message, &camera, ROM);
}
#endif
