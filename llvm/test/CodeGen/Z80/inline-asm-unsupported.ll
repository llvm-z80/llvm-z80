; RUN: not llc -mtriple=z80 -O1 < %s 2>&1 | FileCheck %s

; A value wider than a 16-bit register pair has no register placement, and
; the lowering cannot split wide direct asm operands, so these must be
; rejected with a diagnostic instead of crashing.

; CHECK: error:
; CHECK-SAME: unsupported inline asm operand: value wider than 16 bits
define void @wide_input(i32 %v) {
  call void asm sideeffect "", "r"(i32 %v)
  ret void
}

; CHECK: error:
; CHECK-SAME: unsupported inline asm operand: value wider than 16 bits
define i32 @wide_output() {
  %r = call i32 asm "", "=r"()
  ret i32 %r
}

; CHECK: error:
; CHECK-SAME: unsupported inline asm operand: value wider than 16 bits
define void @aggregate_indirect(ptr %p) {
  call void asm "", "=*r"(ptr elementtype({ float, float }) %p)
  ret void
}

; A 16-bit value does not fit an 8-bit register constraint.

; CHECK: error: could not allocate input reg for constraint 'a'
define void @i16_input_in_a(i16 %v) {
  call void asm sideeffect "", "a"(i16 %v)
  ret void
}

; CHECK: error: could not allocate input reg for constraint '{a}'
define void @i16_input_in_named_reg(i16 %v) {
  call void asm sideeffect "", "{a}"(i16 %v)
  ret void
}

; CHECK: error: could not allocate output register for constraint 'a'
define i16 @i16_output_in_a() {
  %r = call i16 asm "", "=a"()
  ret i16 %r
}

; CHECK: error: could not allocate output register for constraint 'a'
define i16 @i16_tied_in_a(i16 %v) {
  %r = call i16 asm "", "=a,0"(i16 %v)
  ret i16 %r
}

; CHECK: error: invalid operand in inline asm: '; ${0:q}'
define void @unknown_modifier(i16 %v) {
  call void asm sideeffect "; ${0:q}", "r"(i16 %v)
  ret void
}

; CHECK: error: invalid operand in inline asm: '; ${0:c}'
define void @constant_modifier_on_register(i16 %v) {
  call void asm sideeffect "; ${0:c}", "r"(i16 %v)
  ret void
}
