; RUN: llvm-mc -triple=z80 -filetype=obj %s -o %t.z80.o
; RUN: llvm-objdump --dwarf=frames %t.z80.o | FileCheck %s
; RUN: llvm-readelf -r %t.z80.o | FileCheck %s --check-prefix=RELOC
; RUN: llvm-mc -triple=sm83 -filetype=obj %s -o %t.sm83.o
; RUN: llvm-objdump --dwarf=frames %t.sm83.o | FileCheck %s
; RUN: llvm-readelf -r %t.sm83.o | FileCheck %s --check-prefix=RELOC

; CHECK:      CIE
; CHECK:      Data alignment factor: -2
; CHECK-NEXT: Return address column: 5
; CHECK:      DW_CFA_def_cfa: reg4 +2
; CHECK-NEXT: DW_CFA_offset: reg5 -2
; CHECK:      FDE cie=00000000 pc=00000000...00000003
; CHECK:      0x0: CFA=reg4+2: reg5=[CFA-2]
; CHECK-NEXT: 0x1: CFA=reg4+4: reg5=[CFA-2]
; CHECK-NEXT: 0x2: CFA=reg4+2: reg5=[CFA-2]

; RELOC:      Relocation section '.rela.eh_frame'
; RELOC:      R_Z80_32 {{.*}} .text + 0

f:
  .cfi_startproc
  push bc
  .cfi_adjust_cfa_offset 2
  pop bc
  .cfi_adjust_cfa_offset -2
  ret
  .cfi_endproc
