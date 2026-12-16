; RUN: llc -mtriple=z80 -z80-asm-format=sdasz80 -O0 -verify-machineinstrs < %s | FileCheck %s

; https://github.com/llvm-z80/llvm-z80/issues/111
;
; SP can only be loaded from HL. Under __sdcccall(0) an i16 is returned in HL,
; so the restore must not leave the saved stack pointer there: the result is
; kept out of HL until after LD SP,HL.

define cc128 i16 @vla_return_hl(i16 %n) {
; CHECK-LABEL: _vla_return_hl:
; CHECK:       ld b,#0
; CHECK-NEXT:  ld l,-2(ix)
; CHECK-NEXT:  ld h,-1(ix)
; CHECK-NEXT:  ld sp,hl
; CHECK-NEXT:  ld l,c
; CHECK-NEXT:  ld h,b
; CHECK-NEXT:  ld sp,ix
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
