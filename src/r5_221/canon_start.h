#ifndef R5_CANON_START_H
#define R5_CANON_START_H

/* Where Canon's boot loader keeps the start address for the second core, or 0 when the loader does not show it.
 * It is the word that the loader's hand-over writes to; the instructions are decoded, so other registers are fine.
 * loader, bytes: the ROM below Canon's main firmware; main_start: its first byte; known_slot: the slot on 2.2.1.
 * Only reads the loader and calls nothing. */
unsigned canon_start_slot(const volatile unsigned short *loader, unsigned bytes, unsigned main_start,
                          unsigned known_slot);

/* A function of the boot loader that is known by its check sums, wherever it stands: sum = the 16-bit units of the first
 * piece added up (quick, tells almost every other place apart), crc = CRC-32 over the pieces from[i] to to[i] (bytes from
 * its start, even, in rising order, to[i] not included; from[0] is 0). rest = its place modulo 4: Thumb code loads words at
 * a distance from the next multiple of 4, so the same bytes at another rest read other words. */
struct canon_start_part {
    unsigned sum, crc;
    unsigned char from[3], to[3], rest;
};

/* CamIF_Prepare copies the programs of the CamIF processors to RAM; its one call stands between its first two pieces.
 * The function it calls is measured from the empty function 4 bytes before it, whose address it holds in a word of its own
 * (own_word: bytes from the start of the part). status tells whether the copy is done. */
#define CANON_START_CALLED 2u /* the EOS R5 and the EOS R6 have the same function there, but its calls go to other distances */
struct canon_start_known {
    struct canon_start_part prepare, called[CANON_START_CALLED], status;
    unsigned own_word;
};

/* loader: the bytes to search; base: the address they run at (the same on the camera); file: where autoexec.bin stands */
struct canon_start_camera {
    const volatile unsigned short *loader;
    unsigned bytes, base, main_start, known_slot, file;
};

/* Offset of that function from the start of the loader, or 0 when it is missing or there more than once. */
unsigned canon_start_find(const volatile unsigned short *loader, unsigned bytes, const struct canon_start_part *part);

/* The same for CamIF_Prepare; also 0 when it does not call the function that is known. */
unsigned canon_start_find_prepare(const volatile unsigned short *loader, unsigned bytes, unsigned base,
                                  const struct canon_start_known *known);

/* Has the loader copy the programs of the CamIF processors to RAM again. 1: they are there, 0: not within polls. */
unsigned canon_start_load_camif(void (*prepare)(void), unsigned (*status)(void), unsigned polls);

/* The decision: the slot for Canon's start address, or 0 when Canon must not be started. Everything has to be found
 * before load is called with the addresses of the two functions; word reads RAM. In an image for several firmwares the slot
 * has CANON_START_LATE in it when the programs were not there in time: start_message.c tells the user. */
#define CANON_START_LATE 1u
unsigned canon_start_decide(const struct canon_start_camera *camera, const struct canon_start_known *known,
                            unsigned (*word)(unsigned address), unsigned (*load)(unsigned prepare, unsigned status));

extern const struct canon_start_known canon_start_known;

/* For handoff.S: canon_start_decide on this camera. base: the ROM's first byte; file: where autoexec.bin stands. */
unsigned canon_start_prepare(unsigned base, unsigned main_start, unsigned known_slot, unsigned file);

#endif
