; RUN: llc -mtriple=sm83-unknown-none-sdcc < %s 2>&1 \
; RUN:   | FileCheck %s --implicit-check-not=p2align

@counter = global i8 42, align 2

; CHECK:      warning: alignment of 'counter' is ignored in the sdasz80 format
; CHECK:      .area _INITIALIZED
; CHECK:      _counter:
; CHECK-NEXT: .ds 1
; CHECK:      .area _INITIALIZER
; CHECK-NEXT: .db 42
