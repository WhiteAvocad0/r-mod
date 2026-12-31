#ifndef R5_START_MESSAGE_H
#define R5_START_MESSAGE_H
/* What the camera's screen says when R Mod does not start: what is wrong, what to do, and which firmware and boot loader the
 * camera has. It stands there for 8 to 14 seconds, then Canon's firmware starts as always. Codes: docs/usage.md.
 *
 * The display is off at that moment. Canon's boot loader has steps that switch it on and off for its update pictures. They are
 * looked up in the camera by their checksum, copied to free memory and used there; no code of Canon is in this repository. When
 * they are not there exactly as known, nothing is shown and nothing is written, and Canon starts all the same.
 * Four of Canon's functions in that part wait for a unit without a limit. Ours, with a limit, stand in their place. */
#include "firmware_table.h"

/* The part of the boot loader with these steps, 0xE0007A94 to 0xE000CF74 in boot loader 0.32, four bytes lower in 0.31.
 * Distances count from its start. */
#define SCREEN_PART_BYTES 0x54E0u
#define SCREEN_PART_CRC32 0xC22E555Du /* over the pieces that are used, see screen_pieces */
#define SCREEN_ENTRY 0x47FFE92Du /* the first two words of the function that switches the display on */
#define SCREEN_ENTRY_NEXT 0x4C892701u
#define SCREEN_WAIT 0x0000u /* wait(microseconds), takes up to 1.75 times as long */
#define SCREEN_SIDE_READ 0x284Eu /* which way round the picture has to be */
#define SCREEN_PICTURE_SET 0x3BAAu /* (picture, 1) */
#define SCREEN_SIDE_SET 0x3BBEu /* (what SCREEN_SIDE_READ gave) */
#define SCREEN_ON 0x3BF6u
#define SCREEN_OFF 0x3DA0u
#define SCREEN_SERIAL_SEND 0x0BD2u /* (unit, words, count): waits without a limit, as the next three */
#define SCREEN_COMMAND_SEND 0x2914u /* (command) */
#define SCREEN_DATA_SEND 0x39A6u /* (data) */
#define SCREEN_COMMAND_SEND_2 0x3A0Cu /* (command), used on the way off */
#define SCREEN_UNIT_ENTRY 0x6B2D8u /* where the boot loader keeps the address of the serial unit */
#define SCREEN_UNIT 0xC0820700u /* the serial unit that the display steps use */
#define SCREEN_UNIT_STATE (SCREEN_UNIT + 0x04u)
#define SCREEN_UNIT_BUSY 0x1u /* set behind each word, 0 again when the word is sent */
#define SCREEN_UNIT_DATA (SCREEN_UNIT + 0x18u)
#define SCREEN_CONTROLLER 0xD2900000u /* the display controller */
#define SCREEN_CONTROLLER_COMMAND (SCREEN_CONTROLLER + 0x6Cu)
#define SCREEN_CONTROLLER_DATA (SCREEN_CONTROLLER + 0x70u)
#define SCREEN_CONTROLLER_STATE (SCREEN_CONTROLLER + 0x74u)
#define SCREEN_ALL_SENT 0x5u /* bits 0 and 2 */
#define SCREEN_COMMAND_FULL 0x2u /* no room for a command */
#define SCREEN_DATA_FULL 0x8u /* no room for data */
#define SCREEN_PICTURE 0x00300000u /* where the boot loader draws its own pictures: 16 bits a point, brightness in the high byte */
#define SCREEN_WIDTH 1024u
#define SCREEN_HEIGHT 682u
#define START_MESSAGE_MEMORY 0x00A00000u /* free: 2 MiB behind the start of autoexec.bin; the builder keeps the file shorter */

/* What comes after the message */
enum start_message_ending {
    START_ENDS_AS_USUAL,
    START_ENDS_LATE, /* Canon starts, but its programs were not back in memory in time (canon_start.c) */
    START_ENDS_HERE /* the way to Canon is not known on this boot loader: the camera stops, and the text stays */
};

/* In free memory: the copy of Canon's steps, and what our four functions need, which Canon's code calls without telling them */
struct screen_memory {
    volatile unsigned stuck; /* 1: a unit did not answer in time, from then on nothing is sent any more */
    void (*volatile wait)(unsigned microseconds); /* Canon's */
    volatile unsigned part[SCREEN_PART_BYTES / 4u];
};

/* Canon's steps in the copy, as functions */
struct screen_steps {
    void (*picture_set)(unsigned picture, unsigned one);
    unsigned (*side_read)(void);
    void (*side_set)(unsigned side);
    void (*on)(void);
    void (*off)(void);
};

/* Why, and what the text says about this camera */
struct start_message {
    enum firmware_start_cause cause;
    enum start_message_ending ending;
    struct firmware_camera camera;
    unsigned part; /* screen_part_find; 0: this boot loader is not known, so nothing else is read and nothing is shown */
    unsigned model; /* Canon's number of the camera model, only for the words: the checksums have decided before */
    unsigned firmware, loader; /* as in struct firmware_row, 0: unknown */
    unsigned wanted, found; /* CRC-32 of the table, only for FIRMWARE_TABLE_DAMAGED */
};

/* What only the camera has; the tests have their own */
struct screen_machine {
    volatile unsigned short *picture;
    struct screen_memory *memory;
    void (*clean)(const volatile void *from, unsigned bytes); /* what was written reaches the memory that the display reads */
    void (*renew)(void); /* the core forgets instructions that it has read before */
    void (*bind)(struct screen_steps *steps, struct screen_memory *memory); /* screen_steps_bind */
};

/* Distance of the part from the start of the boot loader, or 0: not there with exactly the known bytes, or twice */
unsigned screen_part_find(const volatile unsigned char *loader, unsigned bytes);

/* The copy, with our functions over the four of Canon's */
void screen_part_copy(struct screen_memory *memory, const volatile unsigned *part);
/* Where the steps are in the copy */
void screen_steps_bind(struct screen_steps *steps, struct screen_memory *memory);
/* Ours in place of Canon's: words over the serial line, a command, and data for it. After one wait that was too long they send
 * nothing any more. */
void screen_serial_send(unsigned unit, const unsigned *words, unsigned count);
unsigned screen_command_send(unsigned command);
void screen_data_send(unsigned data);

/* What is known about this camera; message->cause is set before. The versions come from the rows behind the image, when these
 * are whole */
void start_message_read(struct start_message *message, const unsigned *image, const struct firmware_image *facts,
                        const volatile unsigned *rom);
/* The text as a picture */
void start_message_draw(volatile unsigned short *picture, const struct start_message *message);
/* Draws it, switches the display on, waits, and switches it off. When the camera cannot start, the display stays on, if it has
 * answered so far. loader: Canon's boot loader, for the display steps */
void start_message_show(const struct start_message *message, const struct screen_machine *machine,
                        const volatile unsigned *loader);

/* For handoff.S. way: what canon_start_prepare gave. Always returns, also when nothing could be shown. */
void start_message(enum firmware_start_cause cause, unsigned way, const unsigned *image, const struct firmware_image *facts);

#endif
