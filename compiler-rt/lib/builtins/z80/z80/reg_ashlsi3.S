; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_ashlsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __reg_ashlsi3(uint32_t a __reg(HLDE), uint8_t b __reg(A)) __reg(HLDE)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a << b;
;@         IX == old(IX);
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_ashlsi3:
    sub     #8
    jr      c, ___reg_ashlsi3_bits
___reg_ashlsi3_bytes:
    ld      h, l
    ld      l, d
    ld      d, e
    ld      e, #0
    sub     #8
    jr      nc, ___reg_ashlsi3_bytes
___reg_ashlsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_ashlsi3_right
#endif
    add     a, #8
    ret     z
    ld      b, a
    ex      de, hl
___reg_ashlsi3_loop:
    add     hl, hl
    rl      e
    rl      d
    djnz    ___reg_ashlsi3_loop
    ex      de, hl
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_ashlsi3_right:
    ld      b, a
    ld      a, h
    ld      h, l
    ld      l, d
    ld      d, e
    ld      e, #0
___reg_ashlsi3_right_loop:
    rra
    rr      h
    rr      l
    rr      d
    rr      e
    inc     b
    jr      nz, ___reg_ashlsi3_right_loop
    ret
#endif
