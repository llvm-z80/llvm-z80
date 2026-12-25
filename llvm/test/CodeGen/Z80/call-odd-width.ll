; RUN: llc -mtriple=sm83 -O1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=SM83
; RUN: llc -mtriple=z80 -O1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=Z80
; RUN: llc -mtriple=sm83 -O0 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=z80 -O0 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=sm83 -O2 -verify-machineinstrs < %s -o /dev/null
; RUN: llc -mtriple=z80 -O2 -verify-machineinstrs < %s -o /dev/null

; An argument or a result whose width is not 8, 16 or 32 bits crosses a call the
; way SDCC passes a _BitInt. It takes whole bytes on the stack, and only 1, 2 or
; 4 bytes fit an argument register. A result of 3 bytes still uses registers.

declare void @take_i11(i11)
declare void @take_second_i11(i16, i11)
declare void @take_third_i11(i16, i16, i11)
declare void @take_signext_i11(i11 signext)
declare void @take_i8_zeroext_i11(i8, i11 zeroext)
declare void @take_third_signext_i11(i16, i16, i11 signext)
declare void @take_signext_i3(i3 signext)
declare void @take_third_signext_i3(i16, i16, i3 signext)
declare void @take_i24(i24)
declare void @take_i40(i40)
declare i11 @give_i11()
declare i24 @give_i24()

; In a register the bits above the value are undefined, so the caller leaves
; them as they are.

define void @pass_i11(ptr %p) {
; SM83-LABEL: pass_i11:
; SM83:       ld e,a
; SM83-NEXT:  ld d,(hl)
; SM83-NEXT:  call _take_i11
;
; Z80-LABEL: pass_i11:
; Z80:       ld h,(hl)
; Z80-NEXT:  ld l,a
; Z80-NEXT:  call _take_i11
  %v = load volatile i16, ptr %p
  %n = trunc i16 %v to i11
  call void @take_i11(i11 %n)
  ret void
}

define void @pass_second_i11(ptr %p) {
; SM83-LABEL: pass_second_i11:
; SM83:       ld c,a
; SM83-NEXT:  ld b,(hl)
; SM83-NEXT:  ld de,1
; SM83-NEXT:  call _take_second_i11
;
; Z80-LABEL: pass_second_i11:
; Z80:       ld d,(hl)
; Z80-NEXT:  ld hl,1
; Z80-NEXT:  call _take_second_i11
  %v = load volatile i16, ptr %p
  %n = trunc i16 %v to i11
  call void @take_second_i11(i16 1, i11 %n)
  ret void
}

; The receiver clears them.

define i16 @receive_i11(i11 %n) {
; SM83-LABEL: receive_i11:
; SM83:       ld a,d
; SM83-NEXT:  and 7
; SM83-NEXT:  ld b,a
; SM83-NEXT:  ret
;
; Z80-LABEL: receive_i11:
; Z80:       and 7
; Z80-NEXT:  ld d,a
; Z80-NEXT:  ret
  %w = zext i11 %n to i16
  ret i16 %w
}

; signext is a promise of the caller, so the caller extends.

define void @pass_signext_i11(ptr %p) {
; SM83-LABEL: pass_signext_i11:
; SM83-COUNT-5: sra d
; SM83:       call _take_signext_i11
;
; Z80-LABEL: pass_signext_i11:
; Z80-COUNT-5: sra h
; Z80:       call _take_signext_i11
  %v = load volatile i16, ptr %p
  %n = trunc i16 %v to i11
  call void @take_signext_i11(i11 signext %n)
  ret void
}

; Clearing the upper bits needs A, so the i8 goes into A after that.

define void @extend_beside_i8(i8 %c, i16 %v) {
; SM83-LABEL: extend_beside_i8:
; SM83:       ld b,a
; SM83-NEXT:  ld a,d
; SM83-NEXT:  and 7
; SM83-NEXT:  ld d,a
; SM83-NEXT:  ld a,b
; SM83-NEXT:  call _take_i8_zeroext_i11
;
; Z80-LABEL: extend_beside_i8:
; Z80:       ld b,a
; Z80-NEXT:  ld a,d
; Z80-NEXT:  and 7
; Z80-NEXT:  ld d,a
; Z80-NEXT:  ld a,b
; Z80-NEXT:  call _take_i8_zeroext_i11
  %n = trunc i16 %v to i11
  call void @take_i8_zeroext_i11(i8 %c, i11 zeroext %n)
  ret void
}

; The same holds on the stack.

define void @pass_stack_i11(ptr %p) {
; SM83-LABEL: pass_stack_i11:
; SM83-NOT:   and
; SM83:       push hl
; SM83:       call _take_third_i11
;
; Z80-LABEL: pass_stack_i11:
; Z80-NOT:   and
; Z80:       push hl
; Z80:       call _take_third_i11
  %v = load volatile i16, ptr %p
  %n = trunc i16 %v to i11
  call void @take_third_i11(i16 1, i16 2, i11 %n)
  ret void
}

; An i24 has no argument register. It takes 3 bytes on the stack, and the last
; byte is pushed alone.

define void @pass_i24(ptr %p) {
; SM83-LABEL: pass_i24:
; SM83:       ld a,(hl)
; SM83-NEXT:  push af
; SM83-NEXT:  inc sp
; SM83-NEXT:  ld l,c
; SM83-NEXT:  ld h,b
; SM83-NEXT:  push hl
; SM83-NEXT:  call _take_i24
;
; Z80-LABEL: pass_i24:
; Z80:       ld a,(hl)
; Z80-NEXT:  push af
; Z80-NEXT:  inc sp
; Z80-NEXT:  ld l,c
; Z80-NEXT:  ld h,b
; Z80-NEXT:  push hl
; Z80-NEXT:  call _take_i24
  %v = load volatile i24, ptr %p
  call void @take_i24(i24 %v)
  ret void
}

define i32 @receive_i24(i24 %n) {
; SM83-LABEL: receive_i24:
; SM83:       ldhl sp,2
; SM83:       ld e,(hl)
; SM83-NEXT:  ld d,0
;
; Z80-LABEL: receive_i24:
; Z80:       ld hl,2
; Z80-NEXT:  add hl,sp
; Z80:       ld h,0
; Z80-NEXT:  ret
  %w = zext i24 %n to i32
  ret i32 %w
}

; The next argument lies right above the 3 bytes, and it doesn't get a register.

define i16 @receive_after_i24(i24 %n, i16 %x) {
; SM83-LABEL: receive_after_i24:
; SM83:       ldhl sp,5
; SM83:       add sp,5
;
; Z80-LABEL: receive_after_i24:
; Z80:       ld hl,5
; Z80-NEXT:  add hl,sp
  ret i16 %x
}

; __smallc pads a single byte to a word, and nothing else.

define cc242 i16 @receive_smallc_before_i24(i16 %x, i24 %n) {
; SM83-LABEL: receive_smallc_before_i24:
; SM83:       ldhl sp,5
;
; Z80-LABEL: receive_smallc_before_i24:
; Z80:       ld hl,5
; Z80-NEXT:  add hl,sp
  ret i16 %x
}

define void @pass_i40(ptr %p) {
; SM83-LABEL: pass_i40:
; SM83:       ld a,(hl)
; SM83-NEXT:  push af
; SM83-NEXT:  inc sp
; SM83:       push hl
; SM83:       push hl
; SM83-NEXT:  call _take_i40
;
; Z80-LABEL: pass_i40:
; Z80:       ld a,(hl)
; Z80-NEXT:  push af
; Z80-NEXT:  inc sp
; Z80:       push hl
; Z80:       push hl
; Z80-NEXT:  call _take_i40
  %v = load volatile i40, ptr %p
  call void @take_i40(i40 %v)
  ret void
}

define i16 @receive_stack_i11(i16 %a, i16 %b, i11 %n) {
; SM83-LABEL: receive_stack_i11:
; SM83:       ldhl sp,2
; SM83:       and 7
; SM83-NEXT:  ld b,a
;
; Z80-LABEL: receive_stack_i11:
; Z80:       ld hl,2
; Z80-NEXT:  add hl,sp
; Z80:       and 7
; Z80-NEXT:  ld d,a
  %w = zext i11 %n to i16
  ret i16 %w
}

; The i40 takes 5 bytes, so its last byte lies at SP + 6 and the pointer at
; SP + 7.

define void @receive_i40(i40 %n, ptr %q) {
; SM83-LABEL: receive_i40:
; SM83:       ldhl sp,6
; SM83-NEXT:  ld a,(hl+)
; SM83-NEXT:  ld c,(hl)
;
; Z80-LABEL: receive_i40:
; Z80:       ld hl,6
; Z80-NEXT:  add hl,sp
; Z80-NEXT:  ld a,(hl)
; Z80-NEXT:  ld hl,7
; Z80-NEXT:  add hl,sp
  store volatile i40 %n, ptr %q
  ret void
}

define i11 @return_i11(ptr %p) {
; SM83-LABEL: return_i11:
; SM83:       ld c,a
; SM83-NEXT:  ld b,(hl)
; SM83-NEXT:  ret
;
; Z80-LABEL: return_i11:
; Z80:       ld d,(hl)
; Z80-NEXT:  ret
  %v = load volatile i16, ptr %p
  %n = trunc i16 %v to i11
  ret i11 %n
}

define i16 @use_i11_result() {
; SM83-LABEL: use_i11_result:
; SM83:       call _give_i11
; SM83-NEXT:  ld a,b
; SM83-NEXT:  and 7
; SM83-NEXT:  ld b,a
; SM83-NEXT:  ret
;
; Z80-LABEL: use_i11_result:
; Z80:       call _give_i11
; Z80-NEXT:  ld a,d
; Z80-NEXT:  and 7
; Z80-NEXT:  ld d,a
; Z80-NEXT:  ret
  %n = call i11 @give_i11()
  %w = zext i11 %n to i16
  ret i16 %w
}

define i32 @use_i24_result() {
; SM83-LABEL: use_i24_result:
; SM83:       call _give_i24
; SM83-NEXT:  ld d,0
; SM83-NEXT:  ret
;
; Z80-LABEL: use_i24_result:
; Z80:       call _give_i24
; Z80-NEXT:  ld h,0
; Z80-NEXT:  ret
  %n = call i24 @give_i24()
  %w = zext i24 %n to i32
  ret i32 %w
}

; The receiver doesn't rely on the bits above the value, so a tail call forwards
; its stack slot as it is.

define void @forward_i11(i16 %a, i16 %b, i11 %n) {
; SM83-LABEL: forward_i11:
; SM83-NOT:   push
; SM83:       jp _take_third_i11
;
; Z80-LABEL: forward_i11:
; Z80-NOT:    push
; Z80:        jp _take_third_i11
  musttail call void @take_third_i11(i16 %a, i16 %b, i11 %n)
  ret void
}

define void @forward_i24(i24 %n) {
; SM83-LABEL: forward_i24:
; SM83-NOT:   push
; SM83:       jp _take_i24
;
; Z80-LABEL: forward_i24:
; Z80-NOT:    push
; Z80:        jp _take_i24
  musttail call void @take_i24(i24 %n)
  ret void
}

define void @forward_i40(i40 %n) {
; SM83-LABEL: forward_i40:
; SM83-NOT:   push
; SM83:       jp _take_i40
;
; Z80-LABEL: forward_i40:
; Z80-NOT:    push
; Z80:        jp _take_i40
  musttail call void @take_i40(i40 %n)
  ret void
}

define void @forward_signext_i11(i16 %a, i16 %b, i11 signext %n) {
; SM83-LABEL: forward_signext_i11:
; SM83-NOT:   push
; SM83:       jp _take_third_signext_i11
;
; Z80-LABEL: forward_signext_i11:
; Z80-NOT:    push
; Z80:        jp _take_third_signext_i11
  musttail call void @take_third_signext_i11(i16 %a, i16 %b, i11 signext %n)
  ret void
}

; The callee wants signext and the incoming slot doesn't have it, so the slot
; can't be forwarded.

define void @extend_before_call(i16 %a, i16 %b, i11 %n) {
; SM83-LABEL: extend_before_call:
; SM83-COUNT-5: sra h
; SM83:       push hl
; SM83:       call _take_third_signext_i11
;
; Z80-LABEL: extend_before_call:
; Z80-COUNT-5: sra h
; Z80:       push hl
; Z80:       call _take_third_signext_i11
  tail call void @take_third_signext_i11(i16 %a, i16 %b, i11 signext %n)
  ret void
}

; A value below a byte is zero-extended, unless signext asks for the sign. In
; both cases SDCC relies on the whole byte.

define void @pass_signext_i3(ptr %p) {
; SM83-LABEL: pass_signext_i3:
; SM83-COUNT-5: sra a
; SM83:       call _take_signext_i3
;
; Z80-LABEL: pass_signext_i3:
; Z80-COUNT-5: sra a
; Z80:       call _take_signext_i3
  %v = load volatile i8, ptr %p
  %n = trunc i8 %v to i3
  call void @take_signext_i3(i3 signext %n)
  ret void
}

define signext i3 @return_signext_i3(ptr %p) {
; SM83-LABEL: return_signext_i3:
; SM83-COUNT-5: sra a
; SM83-NEXT:  ret
;
; Z80-LABEL: return_signext_i3:
; Z80-COUNT-5: sra a
; Z80-NEXT:  ret
  %v = load volatile i8, ptr %p
  %n = trunc i8 %v to i3
  ret i3 %n
}

; The slot holds a sign-extended byte, so the receiver has to clear the upper
; bits when it wants the plain number.

define i8 @receive_stack_signext_i3(i16 %a, i16 %b, i3 signext %n) {
; SM83-LABEL: receive_stack_signext_i3:
; SM83:       ld a,(hl)
; SM83-NEXT:  and 7
;
; Z80-LABEL: receive_stack_signext_i3:
; Z80:       ld a,(hl)
; Z80-NEXT:  and 7
  %w = zext i3 %n to i8
  ret i8 %w
}

define void @forward_signext_i3(i16 %a, i16 %b, i3 signext %n) {
; SM83-LABEL: forward_signext_i3:
; SM83-NOT:   push
; SM83:       jp _take_third_signext_i3
;
; Z80-LABEL: forward_signext_i3:
; Z80-NOT:    push
; Z80:        jp _take_third_signext_i3
  musttail call void @take_third_signext_i3(i16 %a, i16 %b, i3 signext %n)
  ret void
}

define void @extend_i3_before_call(i16 %a, i16 %b, i3 %n) {
; SM83-LABEL: extend_i3_before_call:
; SM83-COUNT-5: sra a
; SM83:       call _take_third_signext_i3
;
; Z80-LABEL: extend_i3_before_call:
; Z80-COUNT-5: sra a
; Z80:       call _take_third_signext_i3
  tail call void @take_third_signext_i3(i16 %a, i16 %b, i3 signext %n)
  ret void
}
