#ifndef R5_STARTUP_COPY_H
#define R5_STARTUP_COPY_H

/* Canon's startup block for images built without a ROM dump. The image has only an empty place for it, and the camera fills it
 * at each start, before anything of R Mod is copied or hooked.
 *
 * First compares Canon's code in this camera with the checksums in facts, then
 * writes Canon's 4 KiB startup block to to, with R Mod's branches in it. Returns 1, or 0 when anything differs.
 * facts (tools/no_dump.py): number of regions, number of branches, startup offset in the ROM; for each region: offset,
 * words, checksum; for each branch: offset in the block, Canon's instruction, ours. Offsets are in bytes. */
unsigned startup_from_camera(unsigned short *to, const volatile unsigned *rom, const unsigned *facts);

#endif
