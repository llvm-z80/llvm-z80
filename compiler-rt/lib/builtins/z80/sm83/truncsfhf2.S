; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___truncsfhf2

;===------------------------------------------------------------------------===;
;@ _Float16 __truncsfhf2(float a)
;@     ensures
;@         same(result, (_Float16)a);
;@         !__builtin_issignaling(result);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;

___truncsfhf2:
    ; A = biased exponent, E:B = mantissa from the top bit down, with bit 0 set
    ; if C is not 0
    ld      a, c
    add     a, #0xFF
    ld      a, d
    rl      b
    rl      e
    rla
    sub     #113
    cp      #30
    jr      nc, __f2h_special
    inc     a
__f2h_shift:
    ; A:E = result without the sign, B = the bits below it
    sla     b
    rl      e
    rla
    sla     b
    rl      e
    rla
__f2h_sign:
    ; copy the sign from D
    xor     d
    and     #0x7F
    xor     d
    ld      d, a
    ; round up if B is above 0x80, or is 0x80 and E is odd
    ld      a, e
    rra
    ld      a, b
    ld      b, d
    ld      c, e
    adc     a, #0x7F
    ret     nc
    inc     bc              ; a carry goes into the exponent
    ret

__f2h_special:
    cp      #-11
    jr      nc, __f2h_subnormal
    cp      #255 - 113
    jr      z, __f2h_inf_nan
__f2h_inf_zero:
    sbc     a, a            ; infinity if carry, 0 otherwise
    and     #0x7C
    ld      e, #0
    ld      b, e
    jr      __f2h_sign
__f2h_inf_nan:
    ld      a, e
    or      b
    scf
    jr      z, __f2h_inf_zero
    ld      bc, #0x7E00
    ret

__f2h_subnormal:
    ; shift 1.mantissa right by -A, keeping bit 0 set if a 1 bit falls off
    ld      h, a
    ld      a, #1
__f2h_denorm:
    srl     a
    rr      e
    rr      b
    jr      nc, __f2h_next
    set     0, b
__f2h_next:
    inc     h
    jr      nz, __f2h_denorm
    jr      __f2h_shift
