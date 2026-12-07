; RUN: llc -verify-machineinstrs -mtriple=z80 -z80-asm-format=sdasz80 -O1 < %s | FileCheck %s

declare {i16, i1} @llvm.umul.with.overflow.i16(i16, i16)
declare {i16, i1} @llvm.smul.with.overflow.i16(i16, i16)

; Test: unsigned multiply with overflow detection
define i16 @test_umulo(i16 %a, i16 %b) {
; CHECK-LABEL: _test_umulo:
; CHECK:       call ___umulhisi3
; CHECK-NOT:   call
; CHECK:       ret
  %r = call {i16, i1} @llvm.umul.with.overflow.i16(i16 %a, i16 %b)
  %val = extractvalue {i16, i1} %r, 0
  %ovf = extractvalue {i16, i1} %r, 1
  %res = select i1 %ovf, i16 0, i16 %val
  ret i16 %res
}

; Test: signed multiply with overflow detection
define i16 @test_smulo(i16 %a, i16 %b) {
; CHECK-LABEL: _test_smulo:
; CHECK:       call ___mulhisi3
; CHECK-NOT:   call
; CHECK:       ret
  %r = call {i16, i1} @llvm.smul.with.overflow.i16(i16 %a, i16 %b)
  %val = extractvalue {i16, i1} %r, 0
  %ovf = extractvalue {i16, i1} %r, 1
  %res = select i1 %ovf, i16 0, i16 %val
  ret i16 %res
}
