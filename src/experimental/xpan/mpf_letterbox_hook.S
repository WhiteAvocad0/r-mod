/* Issue #34 (mpf_letterbox.h): the tail of StlEncResizeMpf1's E0CD9392, complete at E0CD94B2 (12 bytes
 * 68462df05ef91eb0bde8f081). SP is the finished 120-byte engine request, and Canon's own frame lies above it.
 * Nothing after the tail is needed: r4-r8 are reloaded by its last instruction. */
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits
.balign 4
.thumb_func
.global xpan_mpf_resize_entry
.type xpan_mpf_resize_entry,%function
xpan_mpf_resize_entry:
 mov r0,sp
 bl xpan_mpf_letterbox
 /* Replay, in Canon's order. */
 mov r0,sp
 ldr r3,=0xe0d06775
 blx r3
 add sp,#120
 ldmia.w sp!,{r4-r8,pc}
.size xpan_mpf_resize_entry,.-xpan_mpf_resize_entry
.ltorg
.section .note.GNU-stack,"",%progbits
