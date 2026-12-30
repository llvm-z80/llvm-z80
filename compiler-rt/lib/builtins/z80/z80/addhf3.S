; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___subhf3
    .globl  ___addhf3

;===------------------------------------------------------------------------===;
;@ _Float16 __subhf3(_Float16 a, _Float16 b)
;@     ensures
;@         same(result, a - b);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;@
;@ _Float16 __addhf3(_Float16 a, _Float16 b)
;@     ensures
;@         same(result, a + b);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;

___subhf3:
    ld      a, d            ; a - b = a + (-b)
    xor     #0x80
    ld      d, a

___addhf3:
    ; swap so that |HL| >= |DE|; the result has the sign of HL
    ld      a, d
    and     #0x7F
    ld      b, a
    ld      a, h
    and     #0x7F
    cp      b
    jr      c, __ahf_swap
    jr      nz, __ahf_ordered
    ld      a, l
    cp      e
    jr      nc, __ahf_ordered
__ahf_swap:
    ex      de, hl
__ahf_ordered:
    ld      a, h
    and     #0x7C
    cp      #0x7C
    jr      z, __ahf_special

    ; B = sign of the result in bit 7, 1 in bit 0 to subtract
    ld      a, h
    xor     d
    rlca
    and     #0x01
    ld      b, a
    ld      a, h
    and     #0x80
    or      b
    ld      b, a

    ; HL, DE = significands << 3, C = exponent of HL << 2
    ex      de, hl
    call    __ahf_unpack
    push    af
    ex      de, hl
    call    __ahf_unpack
    ld      c, a
    pop     af
    sub     c
    neg                     ; A = exponent difference << 2
    jr      z, __ahf_aligned

    ; DE >>= A, keeping bit 0 set if any 1 bit is shifted out
    rrca
    rrca
    sub     #8
    jr      c, __ahf_bits
    inc     e
    dec     e
    ld      e, d
    ld      d, #0
    jr      z, __ahf_bytes
    set     0, e
__ahf_bytes:
    sub     #8
    jr      c, __ahf_bits
    ld      a, e            ; at least 16 places: only the sticky bit is left
    or      a
    jr      z, __ahf_aligned
    ld      e, #1
    jr      __ahf_aligned
__ahf_bits:
    add     a, #8
    jr      z, __ahf_aligned
__ahf_shift:
    srl     d
    rr      e
    jr      nc, __ahf_shifted
    set     0, e
__ahf_shifted:
    dec     a
    jr      nz, __ahf_shift

__ahf_aligned:
    bit     0, b
    jr      nz, __ahf_sub
    add     hl, de
    bit     6, h
    jr      z, __ahf_round
    ; carry out of the significand
    srl     h
    rr      l
    jr      nc, __ahf_carried
    set     0, l
__ahf_carried:
    ld      a, c
    add     a, #4
    ld      c, a
    cp      #0x7C
    jr      nz, __ahf_round
    ld      hl, #0x2000     ; overflow: packs to infinity
    jr      __ahf_round

__ahf_sub:
    or      a
    sbc     hl, de
    jr      z, __ahf_ret_hl     ; +0
__ahf_norm:
    bit     5, h
    jr      nz, __ahf_round
    ld      a, c
    sub     #4
    jr      z, __ahf_round      ; subnormal
    ld      c, a
    add     hl, hl
    jr      __ahf_norm

__ahf_round:
    ; round to nearest even: (HL + 3 + bit 3) >> 3
    ld      de, #3
    bit     3, l
    jr      z, __ahf_even
    inc     e
__ahf_even:
    add     hl, de
    ld      a, l
    srl     h
    rra
    srl     h
    rra
    srl     h
    rra
    ld      e, a
    ; the implicit bit in HL adds 1 to the exponent, and so does a carry
    ld      a, b
    and     #0x80
    add     a, c
    sub     #4
    add     a, h
    ld      d, a
    ret

__ahf_special:
    ; HL is a NaN or infinity. DE is a NaN only if HL is one.
    ld      a, h
    and     #0x03
    or      l
    jr      nz, __ahf_nan
    ld      a, h
    xor     d
    cp      #0x80
    jr      nz, __ahf_ret_hl
    ld      a, e
    or      a
    jr      nz, __ahf_ret_hl
__ahf_nan:
    ld      hl, #0x7E00     ; also inf - inf
__ahf_ret_hl:
    ex      de, hl
    ret

; __ahf_unpack: HL = significand of HL << 3, A = biased exponent << 2.
; The exponent of a subnormal is 1, as for the smallest normal numbers.
__ahf_unpack:
    ld      a, h
    and     #0x7C
    jr      nz, __ahf_normal
    res     7, h
    ld      a, #4
    jr      __ahf_scale
__ahf_normal:
    push    af
    ld      a, h
    and     #0x03
    or      #0x04
    ld      h, a
    pop     af
__ahf_scale:
    add     hl, hl
    add     hl, hl
    add     hl, hl
    ret
