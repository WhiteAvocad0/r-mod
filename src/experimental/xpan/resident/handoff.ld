ENTRY(_start)
SECTIONS {
 . = @AUTOEXEC_BASE@;
 /* The start part runs where the boot loader has put autoexec.bin, before the resident part is copied to its place. C code that
  * runs that early has to lie here with its constants (.entry_text, .entry_rodata), or it would be called where nothing is yet.
  * The ASSERT below makes sure of it for canon_start.c.
  * start_message.o has no section names of its own, so it is named here.
  * .start_part_end comes last: its last word is the checksum of all in front of it. */
 .entry : { KEEP(*(.entry)) *(.entry_text) *(.entry_rodata) *start_message.o(.text .text.* .rodata .rodata.*) KEEP(*(.start_part_end)) }
 _resident_load = ALIGN(LOADADDR(.entry)+SIZEOF(.entry),16);
 ASSERT(canon_start_prepare >= ADDR(.entry) && canon_start_prepare < _resident_load && canon_start_known >= ADDR(.entry) && canon_start_known < _resident_load, "canon_start.c has to run before anything is copied")
 .resident @RESIDENT_BASE@ : AT(_resident_load) { _resident_start = .; *(.resident) *(.resident_text) *(.text .text.*) *(.resident_rodata) *(.rodata .rodata.*) *(.resident_data) *(.data .data.*) . = ALIGN(16384); KEEP(*(.resident_root)) . = ALIGN(4096); KEEP(*(.resident_page)) . = ALIGN(16); _resident_data_end = .; }
 .bss (NOLOAD) : { _bss_start = .; *(.bss .bss.*) . = ALIGN(32); _bss_objects_end = .; . += 1024; _secondary_stack_top = .; . += @STACK_BYTES@; _private_stack_top = .; _reserved_end = .; }
 .footer (_resident_load+SIZEOF(.resident)) : AT(_resident_load+SIZEOF(.resident)) { KEEP(*(.footer)) }
 _resident_load_offset = _resident_load - @AUTOEXEC_BASE@;
 _image_bytes = LOADADDR(.footer)+SIZEOF(.footer)-@AUTOEXEC_BASE@;
 /DISCARD/ : { *(.comment) *(.note*) }
 ASSERT((_reserved_end & 15)==0, "reservation alignment")
 ASSERT(_reserved_end < @OBJECTS_START@, "object pool overlap")
}
