/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A hook in Canon's code; the driver behind it is waveform_open_driver.c.
 * Opt-in --scopes (scopes.h): Canon prepares the live view. Its 8 bytes here are four stores of r4, which is 0, into the
 * parameters that r0 points to: str r4,[r0,#0x44]; [r0,#0x4c]; [r0,#0x58]; [r0,#0x5c]. The last word opens the waveform unit
 * with the live view: with a yes from scopes_may_open() it becomes r5, which is 1, else Canon's 0. The other three stay as they
 * are. All registers and the flags are the same behind it. */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.global scopes_open_entry
.type scopes_open_entry,%function
.thumb_func
scopes_open_entry:
 /* All that a C function may change, and r4 and r5: eight words, so the stack stays at a multiple of 8 */
 push.w {r0-r5,r12,lr}
 mov r1,r4
 mov r2,r5
 /* The flags wait in r4, which a C function gives back unchanged */
 mrs r4,apsr
 bl scopes_may_open
 msr apsr_nzcvq,r4
 /* Canon's registers again, and the answer in lr, whose value is in the stack */
 mov lr,r0
 ldr r0,[sp]
 ldr r4,[sp,#16]
 str r4,[r0,#0x44]
 str r4,[r0,#0x4c]
 str r4,[r0,#0x58]
 str.w lr,[r0,#0x5c]
 pop.w {r0-r5,r12,lr}
 ldr.w pc,=(CANON_HOOK_WAVEFORM_OPEN + 9)
.size scopes_open_entry,.-scopes_open_entry
.ltorg
