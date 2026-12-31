/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A hook in Canon's code; the driver behind it is memory_right_driver.c.
 * Opt-in --scopes (scopes.h): Canon loads its lists of memory users, which it does when its memory configuration becomes another one, as between the
 * movie live view and the menu. When it stays the same Canon does not come here. Its 8 bytes here come after it has chosen the set and before it
 * gives the five lists to the hardware: mov r10,r1; movs r1,#5; movs r0,#0x86; and the address of a text for its log into r2. r4 is the number of the configuration, r5 to r9 are the addresses of the five lists. Only r6, the list
 * of window 2, can become another one. Canon reads the list after this, once, so it is a whole one always. r3 stays, Canon's next call takes it. */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.global scopes_lists_load_entry
.type scopes_lists_load_entry,%function
.thumb_func
scopes_lists_load_entry:
 push {r3,lr}
 mov r10,r1
 mov r0,r4
 mov r1,r6
 bl scopes_list_of_window_2
 mov r6,r0
 pop.w {r3,lr}
 movs r1,#5
 movs r0,#0x86
 ldr.w r2,=(CANON_HOOK_LISTS_LOAD + 0x16c)
 ldr.w pc,=(CANON_HOOK_LISTS_LOAD + 9)
.size scopes_lists_load_entry,.-scopes_lists_load_entry
.ltorg
