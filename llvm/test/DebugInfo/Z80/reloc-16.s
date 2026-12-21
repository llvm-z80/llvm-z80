; RUN: llvm-mc -triple=z80 -filetype=obj %s -o %t.z80
; RUN: llvm-readelf -r %t.z80 | FileCheck %s --check-prefix=RELOC
; RUN: llvm-dwarfdump --debug-info %t.z80 2>&1 \
; RUN:   | FileCheck %s --implicit-check-not=warning
;
; RUN: llvm-mc -triple=sm83 -filetype=obj %s -o %t.sm83
; RUN: llvm-readelf -r %t.sm83 | FileCheck %s --check-prefix=RELOC
; RUN: llvm-dwarfdump --debug-info %t.sm83 2>&1 \
; RUN:   | FileCheck %s --implicit-check-not=warning
;
; The compiler uses a 4-byte DWARF address size, so its debug sections only
; carry R_Z80_32. A unit with a 2-byte address size gets an R_Z80_16 for
; DW_AT_low_pc, which the DWARF tools must apply too: without it they warn
; "failed to compute relocation: R_Z80_16" and print a low_pc of 0.

; RELOC:     .rela.debug_info
; RELOC:     R_Z80_16 {{.*}} .text + 2

; CHECK:     DW_TAG_compile_unit
; CHECK-NEXT:  DW_AT_low_pc (0x0002)

  .text
  nop
  nop
foo:
  ret

  .section .debug_abbrev,"",@progbits
  .byte 1, 0x11, 0          ; abbrev 1: DW_TAG_compile_unit, no children
  .byte 0x11, 0x01          ; DW_AT_low_pc, DW_FORM_addr
  .byte 0, 0
  .byte 0

  .section .debug_info,"",@progbits
  .4byte .Lend - .Lstart    ; unit_length
.Lstart:
  .2byte 4                  ; version
  .4byte 0                  ; debug_abbrev_offset
  .byte 2                   ; address_size
  .byte 1                   ; abbrev 1
  .2byte foo                ; DW_AT_low_pc
.Lend:
