/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: a hook in Canon's code.
 * Opt-in --marker-lines and --marker-frame (markers.h): the loop of Canon's DrawFrame task that draws the AF frames, right
 * before it clears the layer. Canon's 10 bytes here: movs r2,#0; mov r1,r2; bl CANON_DRAW_FRAME_CLEAR; movs r4,#0.
 * r5 is the address of Canon's table of objects and r6 their number; both are used only behind this place. */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.global markers_draw_entry
.type markers_draw_entry,%function
.thumb_func
markers_draw_entry:
 /* All that a C function may change, and between them r5 and r6: at sp+16 they are the struct markers_table that
  * markers_draw may change, and the pop hands them back to Canon's loop. Eight words keep the stack at a multiple of 8. */
 push.w {r0-r3,r5,r6,r12,lr}
 add r0,sp,#16
 bl markers_draw
 pop.w {r0-r3,r5,r6,r12,lr}
 /* Canon's own instructions, with r0 as Canon left it */
 movs r2,#0
 mov r1,r2
 ldr.w r12,=CANON_DRAW_FRAME_CLEAR
 blx r12
 movs r4,#0
 ldr.w pc,=(CANON_HOOK_DRAW_FRAME + 11)
.size markers_draw_entry,.-markers_draw_entry
.ltorg
.section .note.GNU-stack,"",%progbits
