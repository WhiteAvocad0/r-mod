/* Issue #34 (preview_fix.h). Each entry calls one C function and then runs the Canon instructions it replaced. */
.syntax unified
.cpu cortex-a9
.thumb
.section .resident_text,"ax",%progbits

/* E0CD95EA, StlEncResizeMpf1's job entry (10 bytes 10b50446014618483022). r0 = job. */
.balign 4
.thumb_func
.global xpan_preview_resize_entry
.type xpan_preview_resize_entry,%function
xpan_preview_resize_entry:
 push {r4,lr}
 mov r4,r0
 bl xpan_preview_resize
 mov r1,r4
 ldr r0,=0x00183870
 movs r2,#48
 ldr pc,=0xe0cd95f5
.size xpan_preview_resize_entry,.-xpan_preview_resize_entry
.ltorg

/* E0CD87D6, the tail of the thumbnail resize E0CD870A (10 bytes 68462df0ccff1fb0f0bd). SP = the finished request. */
.balign 4
.thumb_func
.global xpan_preview_thumb_entry
.type xpan_preview_thumb_entry,%function
xpan_preview_thumb_entry:
 mov r0,sp
 bl xpan_preview_thumb
 mov r0,sp
 ldr r3,=0xe0d06775
 blx r3
 add sp,#124
 pop {r4,r5,r6,r7,pc}
.size xpan_preview_thumb_entry,.-xpan_preview_thumb_entry
.ltorg

/* E0CD8C7C, the preview encoder E0CD8C50 with its record chosen (8 bytes e068d4e90012401e). r4 = record, r5 = job. */
.balign 4
.thumb_func
.global xpan_preview_encode_entry
.type xpan_preview_encode_entry,%function
xpan_preview_encode_entry:
 mov r0,r4
 mov r1,r5
 bl xpan_preview_record
 mov r4,r0
 ldr r0,[r4,#12]
 ldrd r1,r2,[r4]
 subs r0,r0,#1
 ldr pc,=0xe0cd8c85
.size xpan_preview_encode_entry,.-xpan_preview_encode_entry
.ltorg
.section .note.GNU-stack,"",%progbits
