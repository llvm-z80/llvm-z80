; RUN: llc -mtriple=z80 < %s | FileCheck %s
;
; Inline assembly takes af' the same way.

define void @swap() {
; CHECK-LABEL: _swap:
; CHECK:       ex af,af'
; CHECK-NEXT:  exx
; CHECK-NEXT:  ex af,af'
  call void asm sideeffect "ex af,af'\0A\09exx\0A\09EX AF, AF'", ""()
  ret void
}

define i8 @af_clobber(i8 %x) {
; CHECK-LABEL: _af_clobber:
; CHECK:       ld [[REG:[bcdehl]]],a
; CHECK:       xor a
; CHECK:       ld a,[[REG]]
; CHECK-NEXT:  ret
  call void asm sideeffect "xor a", "~{af}"()
  ret i8 %x
}
