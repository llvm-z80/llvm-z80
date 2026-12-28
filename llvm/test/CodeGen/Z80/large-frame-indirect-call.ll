; RUN: llc -verify-machineinstrs -mtriple=z80 -O0 < %s | FileCheck %s
; RUN: llc -verify-machineinstrs -mtriple=z80 -O2 < %s | FileCheck %s --check-prefixes=CHECK,O2

; An indirect call takes its target in IY. When the frame is too large for
; IX+d, a reload of the target goes through an address in HL and a temp pair,
; then into IY via PUSH/POP.

define i8 @f(ptr %t) "frame-pointer"="all" {
; CHECK-LABEL: f:
; O2:          ld bc,65406
; O2-NEXT:     add hl,bc
; O2-NEXT:     ld c,(hl)
; O2-NEXT:     inc hl
; O2-NEXT:     ld b,(hl)
; O2-NEXT:     push bc
; O2-NEXT:     pop iy
; O2-NEXT:     pop hl
; CHECK:       call __call_iy
entry:
  %a = alloca [16 x i64], align 1
  store i64 0, ptr %a, align 1
  %p = load ptr, ptr %t, align 1
  %v = load i32, ptr %p, align 1
  %c = icmp eq i32 %v, 0
  br i1 %c, label %call, label %ret

call:
  %x = load i64, ptr %a, align 1
  %y = trunc i64 %x to i16
  %r = call i8 %p(i16 %y, i32 0, i16 0, i32 0)
  br label %ret

ret:
  ret i8 0
}
