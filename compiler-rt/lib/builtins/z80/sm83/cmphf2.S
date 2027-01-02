; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___unordhf2
    .globl  ___eqhf2
    .globl  ___nehf2
    .globl  ___lthf2
    .globl  ___lehf2
    .globl  ___gthf2
    .globl  ___gehf2

;===------------------------------------------------------------------------===;
;@ int16_t __unordhf2(_Float16 a, _Float16 b)
;@     ensures
;@         result == (a != a || b != b);
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___unordhf2:
    call    __hf_isnan
    jr      c, __hf_sign        ; return 1
__hf_equal:
    ld      bc, #0
    ret

;===------------------------------------------------------------------------===;
;@ int16_t __gthf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == -1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___gthf2:
___gehf2:
    call    __hf_isnan
    jr      c, __hf_return      ; return -1
    jr      __hf_ordered

;===------------------------------------------------------------------------===;
;@ int16_t __lthf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___eqhf2:
___nehf2:
___lthf2:
___lehf2:
    call    __hf_isnan
    jr      c, __hf_sign        ; return 1
__hf_ordered:
    ld      a, d
    or      b
    ld      h, a
    add     a, a
    or      e
    or      c
    jr      z, __hf_equal       ; both are zero
    ld      a, d
    cp      b
    jr      nz, __hf_differ
    ld      a, e
    cp      c
    jr      z, __hf_equal
__hf_differ:
    ; Carry means a < b as unsigned numbers, which is reversed if a or b is
    ; negative.
    rra
    xor     h
__hf_sign:
    ; BC = -1 if bit 7 of A is set, 1 otherwise
    add     a, a
__hf_return:
    sbc     a, a
    ld      b, a
    or      #1
    ld      c, a
    ret

; Set carry and clear bit 7 of A if DE or BC is NaN. Only A and the flags
; change.
__hf_isnan:
    ; Twice the high byte, plus 1 if the low byte is not 0, is above 0xF8
    xor     a
    cp      e
    ld      a, d
    rla
    add     a, #7
    ret     c
    xor     a
    cp      c
    ld      a, b
    rla
    add     a, #7
    ret
