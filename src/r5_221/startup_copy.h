#ifndef R5_STARTUP_COPY_H
#define R5_STARTUP_COPY_H

/* Canon's startup block for images built without a ROM dump. The image has only an empty place for it, and the camera fills it
 * at each start, before anything of R Mod is copied or hooked.
 *
 * First compares Canon's code in this camera with the checksums in facts, then
 * writes Canon's 4 KiB startup block to to, with R Mod's branches in it, and then the other pieces of the ROM that the
 * image has empty places for (the XPan crop: rows of the framing table, the structure around the menu symbol).
 * Returns 1, or 0 when anything differs; the pieces are written only after everything was equal.
 * facts (tools/no_dump.py): number of regions, number of branches, startup offset in the ROM, number of pieces; for each
 * region: offset, words, checksum; for each branch: offset in the block, Canon's instruction, ours; for each piece: offset
 * in the ROM, its place counted from to (modulo 2^32, so it may lie before the block), words. Offsets are in bytes. */
unsigned startup_from_camera(unsigned short *to, const volatile unsigned *rom, const unsigned *facts);

#endif
