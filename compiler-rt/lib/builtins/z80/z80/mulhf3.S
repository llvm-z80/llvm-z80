; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___mulhf3

;===------------------------------------------------------------------------===;
;@ _Float16 __mulhf3(_Float16 a, _Float16 b)
;@     ensures
;@         same(result, a * b);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;

__mhf_special:
    ; HL is a NaN or infinity
    xor     h               ; A was 0x7C
    add     a, a
    or      l
    jr      nz, __mhf_nan
    ; the result is a NaN if DE is 0 or a NaN; 0 - 1 looks like a NaN too
    dec     de
    ld      a, d
    add     a, a
    cp      #0xF8
    jr      c, __mhf_inf
__mhf_nan:
    ld      de, #0x7E00
    ret
__mhf_inf:
    ld      a, b
    or      #0x7C
    ld      d, a
    ld      e, #0
    ret

__mhf_subnormal:
    ; normalize DE
    ld      a, d
    and     #0x03
    ld      d, a
    or      e
    jr      z, __mhf_zero
__mhf_norm:
    sla     e
    rl      d
    bit     2, d
    jr      nz, __mhf_multiply
    dec     c
    jr      nz, __mhf_norm      ; if 0, the product is too small
__mhf_zero:
    ld      d, b
    ld      e, #0
    ret

___mulhf3:
    ld      a, h
    xor     d
    and     #0x80
    ld      b, a            ; B = sign of the result
__mhf_order:
    ; swap so that HL has the larger exponent
    ld      a, d
    and     #0x7C
    ld      c, a
    ld      a, h
    and     #0x7C
    cp      c
    jr      nc, __mhf_ordered
    ex      de, hl
    jr      __mhf_order
__mhf_ordered:
    cp      #0x7C
    jr      z, __mhf_special
    or      a
    jr      z, __mhf_zero       ; both are subnormal or zero
    add     a, c
    rrca
    rrca
    inc     c
    dec     c
    ld      c, a                ; C = sum of the biased exponents
    jr      z, __mhf_subnormal
__mhf_multiply:
    push    bc
    ; DE = significand of HL << 4, C:A = significand of DE
    add     hl, hl
    add     hl, hl
    add     hl, hl
    add     hl, hl
    res     7, h
    set     6, h
    ld      a, d
    and     #0x03
    or      #0x04
    ld      c, a
    ld      a, e
    ex      de, hl
    ; HL = DE * C:A >> 11; the bits shifted out of HL go into A and C
    ld      hl, #0
    ld      b, #8
    rra
__mhf_low:
    jr      nc, __mhf_low_skip
    add     hl, de
__mhf_low_skip:
    srl     h
    rr      l
    rra
    djnz    __mhf_low
    ld      b, #3
    srl     c
__mhf_high:
    jr      nc, __mhf_high_skip
    add     hl, de
__mhf_high_skip:
    srl     h
    rr      l
    rr      c
    djnz    __mhf_high
    or      c
    jr      z, __mhf_exact
    set     0, l
__mhf_exact:
    pop     bc
    ; 0x2000 <= HL < 0x8000, with 3 extra low bits, the last one sticky
    ld      a, c
    sub     #16             ; A = biased exponent - 1
    bit     6, h
    jr      z, __mhf_scale
__mhf_shift:
    ; HL >>= 1, keeping bit 0 set if a 1 bit is shifted out
    srl     h
    rr      l
    jr      nc, __mhf_shifted
    set     0, l
__mhf_shifted:
    inc     a
__mhf_scale:
    or      a
    jp      m, __mhf_shift      ; subnormal
    cp      #30
    jp      nc, __mhf_inf
    ; round to nearest even: (HL + 3 + bit 3) >> 3
    ld      de, #3
    bit     3, l
    jr      z, __mhf_even
    inc     e
__mhf_even:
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
