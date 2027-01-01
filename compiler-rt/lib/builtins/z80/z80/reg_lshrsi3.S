; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_lshrsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __reg_lshrsi3(uint32_t a __reg(HLDE), uint8_t b __reg(A)) __reg(HLDE)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a >> b;
;@         IX == old(IX);
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_lshrsi3:
    sub     #8
    jr      c, ___reg_lshrsi3_bits
___reg_lshrsi3_bytes:
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
    sub     #8
    jr      nc, ___reg_lshrsi3_bytes
___reg_lshrsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_lshrsi3_left
#endif
    add     a, #8
    ret     z
    ld      b, a
    ld      a, e
___reg_lshrsi3_loop:
    srl     h
    rr      l
    rr      d
    rra
    djnz    ___reg_lshrsi3_loop
    ld      e, a
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_lshrsi3_left:
    ld      b, a
    ld      a, e
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
___reg_lshrsi3_left_loop:
    add     a, a
    rl      e
    rl      d
    adc     hl, hl
    inc     b
    jr      nz, ___reg_lshrsi3_left_loop
    ret
#endif
