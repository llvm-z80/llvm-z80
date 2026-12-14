; RUN: llc -mtriple=z80 -z80-asm-format=sdasz80 -O0 -verify-machineinstrs < %s | FileCheck %s

; https://github.com/llvm-z80/llvm-z80/issues/111
;
; Restoring SP from BC or DE is routed through HL, but register allocation is
; not told that HL is written. Under __sdcccall(0) an i16 is returned in HL,
; so the restore overwrites the return value with the saved stack pointer.
;
; The result is already in HL once its high byte is zeroed. HL must be
; parked in DE while the saved SP is moved through it, then swapped back.

define cc128 i16 @vla_return_hl(i16 %n) {
; CHECK-LABEL: _vla_return_hl:
; CHECK:       ld h,#0
; CHECK-NEXT:  ld c,
; CHECK-NEXT:  ld b,
; CHECK-NEXT:  ex de,hl
; CHECK-NEXT:  ld l,c
; CHECK-NEXT:  ld h,b
; CHECK-NEXT:  ld sp,hl
; CHECK-NEXT:  ex de,hl
; CHECK:       ret
entry:
  %save = call ptr @llvm.stacksave.p0()
  %a = alloca i8, i16 %n, align 1
  store volatile i8 1, ptr %a
  %v = load volatile i8, ptr %a
  %r = zext i8 %v to i16
  call void @llvm.stackrestore.p0(ptr %save)
  ret i16 %r
}

declare ptr @llvm.stacksave.p0()
declare void @llvm.stackrestore.p0(ptr)
