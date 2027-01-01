; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_lshrsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __reg_lshrsi3(uint32_t a __reg(DEBC), uint8_t b __reg(A)) __reg(DEBC)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a >> b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_lshrsi3:
    sub     #8
    jr      c, ___reg_lshrsi3_bits
___reg_lshrsi3_bytes:
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, #0
    sub     #8
    jr      nc, ___reg_lshrsi3_bytes
___reg_lshrsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_lshrsi3_left
#endif
    add     a, #8
    ret     z
___reg_lshrsi3_loop:
    srl     d
    rr      e
    rr      b
    rr      c
    dec     a
    jr      nz, ___reg_lshrsi3_loop
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_lshrsi3_left:
    ld      l, a
    ld      a, c
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, #0
___reg_lshrsi3_left_loop:
    add     a, a
    rl      c
    rl      b
    rl      e
    rl      d
    inc     l
    jr      nz, ___reg_lshrsi3_left_loop
    ret
#endif
