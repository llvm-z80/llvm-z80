; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___extendhfsf2

;===------------------------------------------------------------------------===;
;@ float __extendhfsf2(_Float16 a)
;@     ensures
;@         same(result, (float)a);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;

___extendhfsf2:
    ld      bc, #0
    ld      a, d
    and     #0x7F
    ; A = biased exponent, E:B = mantissa from the top bit down
    rra
    rr      e
    rr      b
    rra
    rr      e
    rr      b
    dec     a
    cp      #30
    jr      nc, __h2f_special
    add     a, #113         ; bias difference + 1
__h2f_pack:
    ; put sign, exponent and mantissa together
    sla     d
    rra
    rr      e
    rr      b
    ld      d, a
    ret

__h2f_special:
    inc     a
    ld      a, e
    jr      z, __h2f_subnormal
    or      b
    ld      a, #0xFF
    jr      z, __h2f_pack       ; infinity
    ld      e, a                ; quiet NaN
    jr      __h2f_pack
__h2f_subnormal:
    or      b
    ret     z                   ; DE is already the high half of +-0
    ld      a, #113
__h2f_norm:
    dec     a
    sla     b
    rl      e
    jr      nc, __h2f_norm
    jr      __h2f_pack
