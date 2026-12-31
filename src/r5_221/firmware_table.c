/* SPDX-License-Identifier: GPL-2.0-or-later
 * An image for several R5 firmwares: is it whole, and which numbers of Canon belong to the firmware in this camera? Runs from
 * the loaded autoexec.bin on the boot loader's stack, before anything is copied: no variables, and nothing of Canon is called.
 *
 * An update may leave the old boot loader in the camera, and the image calls two functions of it. So a row is taken only
 * when Canon's program (sum and CRC-32) and the boot loader (CRC-32) are the two that it was made for. After that,
 * startup_copy.c compares Canon's code with the checksums of that firmware, before the first hook. */
#include "firmware_table.h"

_Static_assert(sizeof(unsigned) == 4, "ROM words are u32");
_Static_assert(sizeof(struct firmware_table) == 32 && sizeof(struct firmware_row) == 24 && sizeof(struct firmware_image) == 32,
               "sizes in tools/firmware_tables.py");
#ifdef OBSERVER_FIRMWARE
#define ENTRY_CODE __attribute__((section(".entry_text")))
#define ENTRY_CONST __attribute__((section(".entry_rodata")))
#else
#define ENTRY_CODE
#define ENTRY_CONST
#endif
#define HEAD_WORDS (sizeof(struct firmware_table) / 4u)
#define CRC32_WORD (__builtin_offsetof(struct firmware_table, crc32) / 4u)
#define ROW_WORDS (sizeof(struct firmware_row) / 4u)
#define NAMES (1u << FIRMWARE_TABLE_NAME_BITS)

/* The CRC-32 of zip files, four bits at a time: what each value of the low four bits adds. Entry 8 is its polynomial. */
ENTRY_CONST static const unsigned crc_step[16] = {
    0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};

ENTRY_CODE unsigned firmware_crc32(unsigned crc, const volatile unsigned *word, unsigned words)
{
    crc = ~crc;
    for (unsigned i = 0u; i < words; i++) {
        crc ^= word[i];
        for (unsigned n = 0u; n < 8u; n++) /* 8 times 4 bits */
            crc = crc >> 4 ^ crc_step[crc & 15u];
    }
    return ~crc;
}

/* The sum of the first 256 KiB of Canon's program, word by word: quick, and enough to know firmware 2.2.1 again, as the image for
 * one firmware does it. Other firmwares need the CRC-32 as well. */
ENTRY_CODE static unsigned program_sum(const volatile unsigned *program)
{
    unsigned sum = 0u;

    for (unsigned i = 0u; i < FIRMWARE_TABLE_SUMMED / 4u; i++)
        sum += program[i];
    return sum;
}

ENTRY_CODE void firmware_camera_read(struct firmware_camera *camera, const volatile unsigned *rom, unsigned loader_bytes)
{
    const volatile unsigned *program = rom + loader_bytes / 4u;

    camera->sum = program_sum(program);
    camera->crc32 = firmware_crc32(0u, program, FIRMWARE_TABLE_SUMMED / 4u);
    camera->loader_crc32 = firmware_crc32(0u, rom, loader_bytes / 4u);
}

ENTRY_CODE enum firmware_start_cause firmware_list_check(const struct firmware_table *table,
                                                         const struct firmware_image *facts)
{
    const unsigned *word = (const unsigned *)table, *place;
    const unsigned zero = 0u, words = facts->bytes / 4u;
    unsigned crc, list;

    /* The limits come first. The counts are multiplied below and used as lengths: a damaged header could otherwise overflow 32
     * bits, or lead the checksum far behind the list. */
    if (!table->magic) /* the boot loader clears the memory behind the file */
        return FIRMWARE_TABLES_MISSING;
    if (table->magic != FIRMWARE_TABLE_MAGIC || table->rows > FIRMWARE_TABLE_ROWS ||
        table->places > FIRMWARE_TABLE_BYTES / 4u)
        return FIRMWARE_FILE_DAMAGED;
    if (table->format != FIRMWARE_TABLE_FORMAT)
        return FIRMWARE_TABLES_OF_ANOTHER_IMAGE;
    list = HEAD_WORDS + table->rows * ROW_WORDS + table->places;
    if (list > FIRMWARE_TABLE_BYTES / 4u)
        return FIRMWARE_FILE_DAMAGED;
    /* Behind this check every field may be believed. The CRC-32 field itself counts as 0, as when it was made. */
    crc = firmware_crc32(0u, word, CRC32_WORD);
    crc = firmware_crc32(crc, &zero, 1u); /* in place of the checksum itself */
    if (firmware_crc32(crc, word + CRC32_WORD + 1u, list - CRC32_WORD - 1u) != table->crc32)
        return FIRMWARE_FILE_DAMAGED;
    /* The list is whole, but does it belong to this image? The places would point at other words of another one. The checksum
     * of the start part tells images apart, because it covers the checksum of the rest. */
    if (table->image_crc32 != facts->start_crc32 || !table->rows || table->names > NAMES ||
        table->bytes > FIRMWARE_TABLE_BYTES || table->bytes != (list + table->rows * table->names) * 4u)
        return FIRMWARE_TABLES_OF_ANOTHER_IMAGE;
    /* Each place is a word of the image, in rising order. The last two words are its mark and its check word, they stay. */
    place = word + HEAD_WORDS + table->rows * ROW_WORDS;
    for (unsigned i = 0u; i < table->places; i++)
        if (place[i] >> FIRMWARE_TABLE_NAME_BITS >= words - 2u || place[i] % NAMES >= table->names ||
            (i && place[i] >> FIRMWARE_TABLE_NAME_BITS <= place[i - 1u] >> FIRMWARE_TABLE_NAME_BITS))
            return FIRMWARE_TABLES_OF_ANOTHER_IMAGE;
    return FIRMWARE_STARTS;
}

/* Exactly one row has to fit in all three checksums (both), or R Mod does not start. The two other counts only say in the message
 * which part is not known. */
ENTRY_CODE enum firmware_start_cause firmware_row_find(const struct firmware_table *table,
                                                       const struct firmware_camera *camera, const struct firmware_row **row)
{
    const struct firmware_row *rows = (const struct firmware_row *)(table + 1);
    unsigned sums = 0u, programs = 0u, both = 0u;

    for (unsigned i = 0u; i < table->rows; i++) {
        if (rows[i].sum != camera->sum)
            continue;
        sums++;
        if (rows[i].crc32 != camera->crc32)
            continue;
        programs++;
        if (rows[i].loader_crc32 != camera->loader_crc32)
            continue;
        both++;
        *row = &rows[i];
    }
    if (!sums)
        return FIRMWARE_UNKNOWN;
    if (!programs)
        return FIRMWARE_CHECK_FAILED;
    if (!both)
        return FIRMWARE_LOADER_UNKNOWN;
    return both == 1u ? FIRMWARE_STARTS : FIRMWARE_FILE_DAMAGED; /* two rows for one camera: nobody knows which is right */
}

ENTRY_CODE const unsigned *firmware_row_table(const struct firmware_table *table, const struct firmware_row *row)
{
    const struct firmware_row *rows = (const struct firmware_row *)(table + 1);

    return (const unsigned *)(rows + table->rows) + table->places + (unsigned)(row - rows) * table->names;
}

/* Checks this code, then the image, the list, the row and its table. Each step relies on the one before. */
ENTRY_CODE enum firmware_start_cause firmware_start(unsigned *image, const struct firmware_image *facts,
                                                    const volatile unsigned *rom)
{
    const unsigned start_words = (unsigned)((const unsigned *)(facts + 1) - image), words = facts->bytes / 4u;
    const struct firmware_table *table = (const struct firmware_table *)(image + words);
    const struct firmware_row *row = 0;
    const unsigned *place, *add;
    struct firmware_camera camera;
    enum firmware_start_cause cause;

    /* The start part, up to the word with its checksum. It comes first, because this code and the way back to Canon lie in it. */
    if (firmware_crc32(0u, image, start_words - 1u) != facts->start_crc32)
        return FIRMWARE_START_PART_DAMAGED;
    /* The rest, up to the check word of image_format.py, which was made after this checksum. */
    if (firmware_crc32(0u, image + start_words, words - start_words - 1u) != facts->rest_crc32)
        return FIRMWARE_FILE_DAMAGED;
    /* Firmware 2.2.1: the numbers in the image are right already. Damaged tables must not keep it from starting. */
    if (program_sum(rom + facts->loader_bytes / 4u) == facts->sum)
        return FIRMWARE_STARTS;

    cause = firmware_list_check(table, facts);
    if (cause != FIRMWARE_STARTS)
        return cause;
    firmware_camera_read(&camera, rom, facts->loader_bytes);
    cause = firmware_row_find(table, &camera, &row);
    if (cause != FIRMWARE_STARTS)
        return cause;
    /* The table of this row has a checksum of its own. So damage in the table of one firmware does not stop the others. */
    add = firmware_row_table(table, row);
    if (firmware_crc32(0u, add, table->names) != row->table_crc32)
        return FIRMWARE_TABLE_DAMAGED;
    /* Now nothing can fail any more: change the image. Each word gets the difference between this firmware and 2.2.1 added, not a
     * new number, because it can be an address plus a distance. A negative difference works too, 32 bits simply wrap around. */
    place = (const unsigned *)((const struct firmware_row *)(table + 1) + table->rows);
    for (unsigned i = 0u; i < table->places; i++)
        image[place[i] >> FIRMWARE_TABLE_NAME_BITS] += add[place[i] % NAMES];
    return FIRMWARE_STARTS;
}
