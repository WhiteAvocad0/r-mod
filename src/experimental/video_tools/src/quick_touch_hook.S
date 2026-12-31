/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: a hook in Canon's code.
 * Opt-in --quick-row without --screenshot (quick_row.h). With it this window belongs to combo_observe_hook.S, which begins with the same question.
 *
 * Canon's function for GUI events of class 0, window E04A8028, 8 bytes 0146784808b58368:
 *   mov r1, r0;  ldr r0, [pc, #480] (the word 0x00005474);  push {r3, lr};  ldr r3, [r0, #8]
 * r0: the event {class, code, two arguments}. quick_touch_take() says whether it is a finger of ours. Then Canon's function is left out and its
 * caller goes on, as after every event; it does not look at an answer. Else all registers are as before, Canon's four instructions follow, and its
 * function goes on behind them. */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.global quick_touch_entry
.type quick_touch_entry,%function
.thumb_func
quick_touch_entry:
 push {r0, r1, r2, r3, r12, lr}
 bl quick_touch_take
 cmp r0, #0
 pop {r0, r1, r2, r3, r12, lr}
 it ne
 bxne lr
 mov r1, r0
 ldr r0, .Lqueue
 push {r3, lr}
 ldr r3, [r0, #8]
 ldr pc, .Lresume
.balign 4
.Lqueue: .word CANON_GUI_QUEUE
.Lresume: .word CANON_HOOK_GUI_EVENT + 9
.size quick_touch_entry,.-quick_touch_entry
.section .note.GNU-stack,"",%progbits
