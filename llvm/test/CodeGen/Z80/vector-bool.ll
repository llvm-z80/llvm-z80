; RUN: llc -mtriple=z80 -O0 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=sm83 -O0 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=sm83 -O1 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=z80 -O1 -verify-machineinstrs < %s | FileCheck %s

; Bool vector elements are packed bits: bit casts merge and unmerge s1 pieces
; with shifts, and loads and stores access the vector as one integer.

; Merging the elements into a byte shifts each one into place.
; CHECK-LABEL: pack:
; CHECK:       and 1
; CHECK:       rrca
; CHECK:       and 128
; CHECK:       or c
; CHECK-NEXT:  ret
define i8 @pack(i1 %a, i1 %b) {
  %v0 = insertelement <8 x i1> zeroinitializer, i1 %a, i16 0
  %v1 = insertelement <8 x i1> %v0, i1 %b, i16 7
  %r = bitcast <8 x i1> %v1 to i8
  ret i8 %r
}

; A constant index tests one bit of the byte.
; CHECK-LABEL: extract_const:
; CHECK:       and 4
; CHECK-NEXT:  add a,255
; CHECK-NEXT:  sbc a,a
; CHECK-NEXT:  and 1
; CHECK-NEXT:  ret
define i1 @extract_const(i8 %c) {
  %v = bitcast i8 %c to <8 x i1>
  %e = extractelement <8 x i1> %v, i16 2
  ret i1 %e
}

; Eight elements load and store as one byte.
; CHECK-LABEL: load_store:
; CHECK:       ld a,(hl)
; CHECK-NEXT:  ld (de),a
; CHECK-NEXT:  ret
define void @load_store(ptr %p, ptr %q) {
  %v = load <8 x i1>, ptr %p, align 1
  store <8 x i1> %v, ptr %q, align 1
  ret void
}

; Sixteen elements load as one word.
; CHECK-LABEL: load16:
; CHECK:       ld e,(hl)
; CHECK-NEXT:  inc hl
; CHECK-NEXT:  ld d,(hl)
; CHECK-NEXT:  ret
define i16 @load16(ptr %p) {
  %v = load <16 x i1>, ptr %p, align 1
  %r = bitcast <16 x i1> %v to i16
  ret i16 %r
}

; Four elements store as a byte with the upper bits clear.
; CHECK-LABEL: store4:
; CHECK:       and 15
; CHECK-NEXT:  ld (hl),a
define void @store4(ptr %p, i8 %c) {
  %t = trunc i8 %c to i4
  %v = bitcast i4 %t to <4 x i1>
  store <4 x i1> %v, ptr %p, align 1
  ret void
}

; An element stored by constant index ends in one byte store.
; CHECK-LABEL: insert_const:
; CHECK:       ld (bc),a
define void @insert_const(ptr %p, i1 %x) {
  %v = load <8 x i1>, ptr %p, align 1
  %w = insertelement <8 x i1> %v, i1 %x, i16 3
  store <8 x i1> %w, ptr %p, align 1
  ret void
}

; A dynamic index goes through a stack temporary of one byte per element.
; CHECK-LABEL: extract_dyn:
; CHECK:       ld (L_extract_dyn.frame+7),a
define i1 @extract_dyn(i8 %c, i16 %i) {
  %v = bitcast i8 %c to <8 x i1>
  %e = extractelement <8 x i1> %v, i16 %i
  ret i1 %e
}

; CHECK-LABEL: insert_dyn:
define void @insert_dyn(ptr %p, i16 %i, i1 %x) {
  %v = load <8 x i1>, ptr %p, align 1
  %w = insertelement <8 x i1> %v, i1 %x, i16 %i
  store <8 x i1> %w, ptr %p, align 1
  ret void
}

; An OR reduction tests the four bits together.
; CHECK-LABEL: reduce_or4:
; CHECK:       and 15
; CHECK-NEXT:  add a,255
; CHECK-NEXT:  sbc a,a
; CHECK-NEXT:  and 1
; CHECK-NEXT:  ret
define i1 @reduce_or4(<4 x i1> %v) {
  %r = call i1 @llvm.vector.reduce.or.v4i1(<4 x i1> %v)
  ret i1 %r
}
