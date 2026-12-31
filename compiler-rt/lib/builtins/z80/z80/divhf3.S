; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___divhf3

;===------------------------------------------------------------------------===;
;@ _Float16 __divhf3(_Float16 a, _Float16 b)
;@     ensures
;@         same(result, a / b);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;

__dhf_a_special:
    ; a is a NaN or infinity
    xor     #0x7C               ; A was H
    or      l
    jr      nz, __dhf_nan
    ld      a, d
    cp      #0x7C
    jr      c, __dhf_inf
__dhf_nan:
    ld      de, #0x7E00
    ret
__dhf_b_zero:
    ld      a, h
    or      l
    jr      z, __dhf_nan        ; 0 / 0
__dhf_inf:
    ld      a, b
    or      #0x7C
    ld      d, a
    ld      e, #0
    ret
__dhf_b_special:
    ; a is finite, b is a NaN or infinity
    xor     #0x7C           ; A was D
    or      e
    jr      nz, __dhf_nan
__dhf_zero:
    ld      d, b
    ld      e, #0
    ret

___divhf3:
    ld      a, h
    xor     d
    and     #0x80
    ld      b, a            ; B = sign of the result
    res     7, h
    res     7, d
    ld      a, h
    cp      #0x7C
    jr      nc, __dhf_a_special
    ld      a, d
    cp      #0x7C
    jr      nc, __dhf_b_special
    or      e
    jr      z, __dhf_b_zero
    ld      a, h
    or      l
    jr      z, __dhf_zero

    ; HL, DE = significands, B = biased exponent of the result - 1
    push    bc
    ex      de, hl
    call    __dhf_unpack
    ld      b, a
    ex      de, hl
    call    __dhf_unpack
    sub     b
    add     a, #14
    ld      b, a

    ; Divide. A:C gets 12 inverted quotient bits, the first one is always a 1.
    ; The 1 above the low bits of C ends the loop when it is shifted out.
    xor     a
    ld      c, #0x1F
    sbc     hl, de
    add     hl, de
    jr      nc, __dhf_subtract
    dec     b
__dhf_divide:
    add     hl, hl
__dhf_subtract:
    sbc     hl, de
    jr      nc, __dhf_fits
    add     hl, de
__dhf_fits:
    rl      c
    rla
    jr      nc, __dhf_divide

    ; HL = quotient << 2, bit 0 set if the remainder is not 0
    cpl
    ld      d, a
    ld      a, c
    cpl
    ld      e, a
    ld      a, h
    or      l
    ex      de, hl
    add     hl, hl
    add     hl, hl          ; keeps ZF
    jr      z, __dhf_exact
    inc     l
__dhf_exact:
    ld      a, b
    pop     bc
    jr      __dhf_scale
__dhf_shift:
    ; HL >>= 1, keeping bit 0 set if a 1 bit is shifted out
    srl     h
    rr      l
    jr      nc, __dhf_shifted
    set     0, l
__dhf_shifted:
    inc     a
__dhf_scale:
    or      a
    jp      m, __dhf_shift      ; subnormal
    cp      #30
    jr      nc, __dhf_inf
    ; round to nearest even: (HL + 3 + bit 3) >> 3
    ld      de, #3
    bit     3, l
    jr      z, __dhf_even
    inc     e
__dhf_even:
    add     hl, de
    add     a, a
    add     a, a
    ld      d, a
    ld      a, l
    srl     h
    rra
    srl     h
    rra
    srl     h
    rra
    ld      e, a
    ; the implicit bit in HL adds 1 to the exponent, and so does a carry
    ld      a, d
    add     a, h
    or      b
    ld      d, a
    ret

; __dhf_unpack: HL = significand of HL with bit 10 set, A = biased exponent.
; The exponent of a subnormal is 1 minus the shift count. Clobbers C.
__dhf_unpack:
    ld      a, h
    and     #0x7C
    jr      z, __dhf_subnormal
    rrca
    rrca
    ld      c, a
    ld      a, h
    and     #0x03
    or      #0x04
    ld      h, a
    ld      a, c
    ret
__dhf_subnormal:
    inc     a
__dhf_norm:
    dec     a
    add     hl, hl
    bit     2, h
    jr      z, __dhf_norm
    ret
