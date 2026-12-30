/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: the first instructions of Canon's functions at the hooks, which run here because a jump stands in their place.
 *
 * The two places on Canon's task EIS (calm_edges_hook.c). Our part runs first, then in every case Canon's own function, with every
 * register and the stack as at its entry.
 *   PreRead E0483130, 8 bytes: r0 number of the picture, r1 angle up/down, r2 left/right, r3 roll
 *   SetHom  E04809AE, 10 bytes: r0 number of the picture, r1 the 12 words on the stack of its caller */
#include "../../../r5_221/canon_names.h"
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.global calm_edges_angle_entry
.type calm_edges_angle_entry,%function
.thumb_func
calm_edges_angle_entry:
 push {r0-r5,ip,lr}
 bl calm_edges_angle_receive
 pop {r0-r5,ip,lr}                      @ and on into Canon's function
.size calm_edges_angle_entry,.-calm_edges_angle_entry
.balign 4
.global calm_edges_angle_original
.type calm_edges_angle_original,%function
.thumb_func
calm_edges_angle_original:
 push {r3-r7,lr}
 mov r5,r3
 ldr r4,=CANON_STABILIZER_ANGLES       @ as Canon's own literals at E04831D0 and E04833FC
 ldr r6,=CANON_STABILIZER_ANGLES_KEPT
 ldr pc,=(CANON_HOOK_STABILIZER_ANGLE + 9)
.size calm_edges_angle_original,.-calm_edges_angle_original
.ltorg
.balign 4
.global calm_edges_words_entry
.type calm_edges_words_entry,%function
.thumb_func
calm_edges_words_entry:
 push {r0-r5,ip,lr}
 bl calm_edges_words_receive
 pop {r0-r5,ip,lr}                      @ and on into Canon's function
.size calm_edges_words_entry,.-calm_edges_words_entry
.balign 4
.global calm_edges_words_original
.type calm_edges_words_original,%function
.thumb_func
calm_edges_words_original:
 push {r3-r7,lr}
 mov r6,r0
 ldr r0,=CANON_DIGITAL_IS_WORDS_STATE  @ E0480C68 and E0480C38
 mov r4,r1
 ldr r5,=CANON_DIGITAL_IS_WORDS_LOG
 ldr pc,=(CANON_HOOK_DIGITAL_IS_WORDS + 11)
.size calm_edges_words_original,.-calm_edges_words_original
.ltorg

/* The places of the choice, on Canon's task CtrlSrv. There Canon jumps right into a C function (calm_edges_list.c, _quick.c, _overview.c), which
 * calls Canon's own one here, as any function: the jump at the begin of Canon's function changes no register. */
.balign 4
.global ce_list_lines_original
.type ce_list_lines_original,%function
.thumb_func
ce_list_lines_original:
 push {r4-r6,lr}
 mov r5,r1
 ldr r1,=CANON_LIST_STATE              @ E0C67F3C
 mov r4,r0
 ldr pc,=(CANON_HOOK_LIST_LINES + 9)
.size ce_list_lines_original,.-ce_list_lines_original
.ltorg
.balign 4
.global ce_list_row_original
.type ce_list_row_original,%function
.thumb_func
ce_list_row_original:
 push {r4-r6,lr}
 movs r4,#0
 ldr r5,=CANON_IS_PAGE                 @ E0BD042C
 ldr r1,[r5,#4]
 ldr pc,=(CANON_HOOK_IS_ROW + 9)
.size ce_list_row_original,.-ce_list_row_original
.ltorg
.balign 4
.global ce_quick_buttons_original
.type ce_quick_buttons_original,%function
.thumb_func
ce_quick_buttons_original:
 push.w {r0,r4-r11,lr}
 movs r0,#24
 sub sp,#32
 ldr pc,=(CANON_HOOK_QUICK_BUTTONS + 9)
.size ce_quick_buttons_original,.-ce_quick_buttons_original
.ltorg
.balign 4
.global ce_quick_symbol_original
.type ce_quick_symbol_original,%function
.thumb_func
ce_quick_symbol_original:
 push {r4-r7,lr}
 mov r5,r1
 mov r4,r0
 movs r1,#28
 sub sp,#84
 ldr pc,=(CANON_HOOK_QUICK_SYMBOL + 11)
.size ce_quick_symbol_original,.-ce_quick_symbol_original
.ltorg
.balign 4
.global ce_quick_pick_original
.type ce_quick_pick_original,%function
.thumb_func
ce_quick_pick_original:
 push {r4-r6,lr}
 mov r4,r1
 sxth r1,r1
 movs r5,#0
 ldr pc,=(CANON_HOOK_QUICK_PICK + 9)
.size ce_quick_pick_original,.-ce_quick_pick_original
.ltorg
.balign 4
.global ce_choices_original
.type ce_choices_original,%function
.thumb_func
ce_choices_original:
 push {r4,lr}
 mov r4,r0
 ldr r3,=CANON_PHOTO_MODE
 blx r3
 ldr pc,=(CANON_HOOK_CHOICES + 9)
.size ce_choices_original,.-ce_choices_original
.ltorg
.balign 4
.global ce_submenu_mark_original
.type ce_submenu_mark_original,%function
.thumb_func
ce_submenu_mark_original:
 push.w {r4-r8,lr}
 mov r4,r0
 ldr r5,=CANON_SUBMENU
 ldr pc,=(CANON_HOOK_SUBMENU_MARK + 9)
.size ce_submenu_mark_original,.-ce_submenu_mark_original
.ltorg
.balign 4
.global ce_submenu_tap_original
.type ce_submenu_tap_original,%function
.thumb_func
ce_submenu_tap_original:
 push.w {r3-r9,lr}
 mov r9,r0
 ldr r4,=CANON_SUBMENU
 mov r8,r1
 ldr pc,=(CANON_HOOK_SUBMENU_TAP + 11)
.size ce_submenu_tap_original,.-ce_submenu_tap_original
.ltorg

/* In the middle of two functions of Canon, each a list of cases with one for each setting: here is the one of Digital IS. Canon has the value in the
 * lowest word of its own stack.
 *   value  E07A3514: reads it. The word at sp+20 is the return address of Canon's function, and says who asks
 *   set    E07A3A9A: r4 the value to set. Canon's own call that sets it comes right behind the hook */
.balign 4
.global ce_value_entry
.type ce_value_entry,%function
.thumb_func
ce_value_entry:
 mov r0,sp
 ldr r3,=CANON_DIGITAL_IS_READ
 blx r3
 ldr r0,[sp]
 ldr r1,[sp,#20]
 bl ce_value_show
 str r0,[sp]
 ldr pc,=CANON_VALUE_READ              @ gives the word
.size ce_value_entry,.-ce_value_entry
.ltorg
.balign 4
.global ce_value_set_entry
.type ce_value_set_entry,%function
.thumb_func
ce_value_set_entry:
 mov r0,sp
 ldr r3,=CANON_DIGITAL_IS_READ
 blx r3
 mov r0,r4
 ldr r1,[sp]
 bl ce_value_take
 str r0,[sp]
 mov r0,sp
 ldr pc,=(CANON_HOOK_VALUE_SET + 11)
.size ce_value_set_entry,.-ce_value_set_entry
.ltorg
.section .note.GNU-stack,"",%progbits
