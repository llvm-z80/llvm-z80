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
    xor     a
    cp      c
    ld      a, d
    rl      b
    rl      e
    rla
    sub     #113
    cp      #30
    jr      nc, __f2h_special
    inc     a
__f2h_shift:
    ; A:H = result without the sign, L = the bits below it
    ld      h, e
    ld      l, b
    add     hl, hl
    rla
    add     hl, hl
    rla
__f2h_sign:
    ; copy the sign from D
    xor     d
    and     #0x7F
    xor     d
    ld      b, a
    ; round up if L is above 0x80, or is 0x80 and H is odd
    ld      a, h
    ld      c, a
    rra
    ld      a, l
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
    ld      hl, #0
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
    scf
__f2h_denorm:
    rr      e
    rr      b
    jr      nc, __f2h_next
    set     0, b
    or      a               ; clear the carry
__f2h_next:
    inc     a
    jr      nz, __f2h_denorm
    jr      __f2h_shift
