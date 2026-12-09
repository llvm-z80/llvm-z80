; REQUIRES: z80
; RUN: opt %s -o %t.z80.o
; RUN: ld.lld -r --lto-emit-asm %t.z80.o -o %t.z80
; RUN: FileCheck %s < %t.z80.lto.s
; RUN: opt -mtriple=sm83 %s -o %t.sm83.o
; RUN: ld.lld -r --lto-emit-asm %t.sm83.o -o %t.sm83
; RUN: FileCheck %s < %t.sm83.lto.s

; CHECK:      .globl _g
; CHECK-NEXT: _g:
; CHECK-NEXT: ret
; CHECK:      _f:

target datalayout = "e-m:o-p:16:8-i16:8-i32:8-i64:8-i128:8-f16:8-f32:8-f64:8-f128:8-ve-a:8-n8:16"
target triple = "z80"

module asm ".globl _g"
module asm "_g:"
module asm "ret"

define i16 @f() {
  ret i16 1
}
