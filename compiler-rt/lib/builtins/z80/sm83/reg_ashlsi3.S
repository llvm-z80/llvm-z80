; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_ashlsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __reg_ashlsi3(uint32_t a __reg(DEBC), uint8_t b __reg(A)) __reg(DEBC)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a << b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_ashlsi3:
    sub     #8
    jr      c, ___reg_ashlsi3_bits
___reg_ashlsi3_bytes:
    ld      d, e
    ld      e, b
    ld      b, c
    ld      c, #0
    sub     #8
    jr      nc, ___reg_ashlsi3_bytes
___reg_ashlsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_ashlsi3_right
#endif
    add     a, #8
    ret     z
    ld      h, b
    ld      l, c
___reg_ashlsi3_loop:
    add     hl, hl
    rl      e
    rl      d
    dec     a
    jr      nz, ___reg_ashlsi3_loop
    ld      b, h
    ld      c, l
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_ashlsi3_right:
    ld      l, a
    ld      a, d
    ld      d, e
    ld      e, b
    ld      b, c
    ld      c, #0
___reg_ashlsi3_right_loop:
    rra
    rr      d
    rr      e
    rr      b
    rr      c
    inc     l
    jr      nz, ___reg_ashlsi3_right_loop
    ret
#endif
