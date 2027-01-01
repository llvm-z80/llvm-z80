; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_ashrsi3
;===------------------------------------------------------------------------===;
;@ int32_t __reg_ashrsi3(int32_t a __reg(DEBC), uint8_t b __reg(A)) __reg(DEBC)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a >> b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_ashrsi3:
    sub     #8
    jr      c, ___reg_ashrsi3_bits
    ld      l, a
    ld      a, d
    rla
    sbc     a, a
    ld      h, a            ; H = sign byte
    ld      a, l
___reg_ashrsi3_bytes:
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, h
    sub     #8
    jr      nc, ___reg_ashrsi3_bytes
___reg_ashrsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_ashrsi3_left
#endif
    add     a, #8
    ret     z
___reg_ashrsi3_loop:
    sra     d
    rr      e
    rr      b
    rr      c
    dec     a
    jr      nz, ___reg_ashrsi3_loop
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_ashrsi3_left:
    ld      l, a
    ld      h, c
    ld      c, b
    ld      b, e
    ld      e, d
    ld      a, d
    rla
    sbc     a, a
    ld      d, a
    ld      a, h
___reg_ashrsi3_left_loop:
    add     a, a
    rl      c
    rl      b
    rl      e
    rl      d
    inc     l
    jr      nz, ___reg_ashrsi3_left_loop
    ret
#endif
