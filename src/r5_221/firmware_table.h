#ifndef R5_FIRMWARE_TABLE_H
#define R5_FIRMWARE_TABLE_H

/* An image for several firmwares. What stands behind it (tools/firmware_tables.py writes it), in 32-bit words:
 *   the list: the header below, a row for each firmware and boot loader, and the places in the image that hold an address or
 *     number of Canon, and which one: once for all firmwares
 *   for each row, in the same order, its table: what to add to each of these numbers, which are those of firmware 2.2.1 */
#define FIRMWARE_TABLE_MAGIC 0x58495343u /* the letters CSIX */
#define FIRMWARE_TABLE_FORMAT 6u /* number of this layout; tools/firmware_tables.py has the same */
#define FIRMWARE_TABLE_ROWS 32u /* at most */
#define FIRMWARE_TABLE_BYTES 0x40000u /* at most, all together */
#define FIRMWARE_TABLE_SUMMED 0x40000u /* bytes of Canon's program that are measured, as FW_SIGNATURE_WORDS */
#define FIRMWARE_TABLE_NAME_BITS 12u /* of a place: number of the name below, number of the word in the image above */

struct firmware_table {
    unsigned magic, format, rows, places, names, bytes; /* bytes: list and tables together */
    unsigned crc32; /* of the list, with 0 in this field */
    unsigned image_crc32; /* start_crc32 of the image that the places count in */
};

struct firmware_row {
    unsigned firmware, loader; /* 0x00020201 is 2.2.1, 0x00000020 is 0.32: for the reader only, the checksums decide */
    unsigned sum, crc32, loader_crc32; /* of Canon's program and of the boot loader */
    unsigned table_crc32;
};

/* The end of the start part of the image, which runs where it was loaded. The two checksums are written after linking. */
struct firmware_image {
    unsigned firmware, sum; /* the one that the numbers in the image belong to, 2.2.1 */
    unsigned model, model_place; /* Canon's number of this camera model, and where the camera holds its own in Canon's ROM */
    unsigned loader_bytes; /* length of the boot loader in Canon's ROM, behind which Canon's program starts */
    unsigned bytes; /* length of the image without the tables, which follow it */
    unsigned rest_crc32; /* of the image behind the start part, without its last word, the check word of image_format.py */
    unsigned start_crc32; /* of the start part up to here */
};

/* Why R Mod does not start. The numbers are the codes in docs/usage.md; 4 and 8 have no case here. The checksums alone decide.
 * FIRMWARE_OTHER_CAMERA is only a better word for FIRMWARE_UNKNOWN, which start_message.c finds. */
enum firmware_start_cause {
    FIRMWARE_STARTS = 0,
    FIRMWARE_FILE_DAMAGED = 1,
    FIRMWARE_UNKNOWN = 2,
    FIRMWARE_LOADER_UNKNOWN = 3,
    FIRMWARE_CHECK_FAILED = 5, /* FW_CHECK_FAILED in handoff.S */
    FIRMWARE_TABLE_DAMAGED = 6,
    FIRMWARE_TABLES_MISSING = 7,
    FIRMWARE_TABLES_OF_ANOTHER_IMAGE = 9,
    FIRMWARE_OTHER_CAMERA = 10,
    FIRMWARE_START_PART_DAMAGED = 15 /* FW_START_PART_DAMAGED there: the way back to Canon cannot be trusted, the camera stops */
};

/* What runs in this camera */
struct firmware_camera {
    unsigned sum, crc32, loader_crc32;
};

/* CRC-32 as in zip files, over whole words. */
unsigned firmware_crc32(unsigned crc, const volatile unsigned *word, unsigned words);

/* Measures what runs in this camera. rom: Canon's ROM, the boot loader at its start and the program behind it. */
void firmware_camera_read(struct firmware_camera *camera, const volatile unsigned *rom, unsigned loader_bytes);

/* Is the list behind the image whole, and was it made for this image? */
enum firmware_start_cause firmware_list_check(const struct firmware_table *table, const struct firmware_image *facts);

/* The one row for this camera, from a list that is whole */
enum firmware_start_cause firmware_row_find(const struct firmware_table *table, const struct firmware_camera *camera,
                                            const struct firmware_row **row);
/* The table of this row: one number for each name */
const unsigned *firmware_row_table(const struct firmware_table *table, const struct firmware_row *row);

/* For handoff.S, at every start, before anything else. Checks the loaded image with CRC-32 (against damage and mix-ups; it is
 * no signature against somebody who changes the file on purpose). Firmware 2.2.1 then starts: its numbers are in the image,
 * nothing behind the image is read. On another one the numbers of its row are put into the image.
 * Everything is checked before the first word is changed: either all numbers go in, or none.
 * facts: in the image; rom: Canon's ROM. */
enum firmware_start_cause firmware_start(unsigned *image, const struct firmware_image *facts, const volatile unsigned *rom);

#endif
