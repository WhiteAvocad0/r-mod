/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: two hooks in Canon's code.
 * Part of --scopes (video_menu.h, and with --video-menu video_page.h): two places where Canon's menu asks for something. Each hook asks R Mod
 * first, and goes on with Canon's own code when the text or the entry is not one of ours. */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits

/* Canon's function that gives a text of the menu: number in r0, address of the text back in r0. Its first 8 bytes stand below.
 * Many parts of Canon's program call it, so for each other text all registers are as they came. */
.balign 4
.global video_menu_text_entry
.type video_menu_text_entry,%function
.thumb_func
video_menu_text_entry:
 push.w {r0-r3,r12,lr}
 bl video_menu_text
 cbz r0,1f
 add sp,#20
 pop {pc}
1:
 pop.w {r0-r3,r12,lr}
#if defined(R5_SHUTTER_COUNT) && R5_SHUTTER_COUNT
 /* An image with --video-menu can have the shutter counts too. They need two other texts from the same function of Canon's, so their hook comes
  * next. It has Canon's instructions and the way back too. */
 b.w shutter_label_entry
#else
 push {r4-r6,lr}
 mov r4,r0
 movs r1,#1
 movs r0,#14
 ldr.w pc,=(CANON_HOOK_MENU_TEXT + 9)
#endif
.size video_menu_text_entry,.-video_menu_text_entry

/* Canon's function that looks up what an entry of the menu starts: number of the entry in r0, place for five words in r1, 1 back when
 * the entry is known. For an entry of Canon's all registers that a C function may change are as they came. The third of Canon's four
 * instructions loads the address of its table from a word near by. */
.balign 4
.global video_menu_start_entry
.type video_menu_start_entry,%function
.thumb_func
video_menu_start_entry:
 push.w {r0-r3,r12,lr}
 bl video_menu_record
 cbz r0,1f
 add sp,#20
 pop {pc}
1:
 pop.w {r0-r3,r12,lr}
 push {r4-r6,lr}
 mov r5,r1
 ldr r4,=CANON_MENU_STARTS
 mov r1,r0
 ldr.w pc,=(CANON_HOOK_MENU_START + 9)
.size video_menu_start_entry,.-video_menu_start_entry
.balign 4
.ltorg
.section .note.GNU-stack,"",%progbits
