; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_ashrsi3
;===------------------------------------------------------------------------===;
;@ int32_t __reg_ashrsi3(int32_t a __reg(HLDE), uint8_t b __reg(A)) __reg(HLDE)
;@     requires
;@         b < 32;
;@     ensures
;@         result == a >> b;
;@         IX == old(IX);
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___reg_ashrsi3:
    sub     #8
    jr      c, ___reg_ashrsi3_bits
    ld      b, a
    ld      a, h
    rla
    sbc     a, a
    ld      c, a            ; C = sign byte
    ld      a, b
___reg_ashrsi3_bytes:
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, c
    sub     #8
    jr      nc, ___reg_ashrsi3_bytes
___reg_ashrsi3_bits:
#ifndef __OPTIMIZE_SIZE__
    cp      #0xfd
    jr      nc, ___reg_ashrsi3_left
#endif
    add     a, #8
    ret     z
    ld      b, a
    ld      a, e
___reg_ashrsi3_loop:
    sra     h
    rr      l
    rr      d
    rra
    djnz    ___reg_ashrsi3_loop
    ld      e, a
    ret
#ifndef __OPTIMIZE_SIZE__
; For 5 to 7 bits, move a whole byte and shift back by 3 to 1.
___reg_ashrsi3_left:
    ld      b, a
    ld      c, e
    ld      e, d
    ld      d, l
    ld      l, h
    ld      a, h
    rla
    sbc     a, a
    ld      h, a
    ld      a, c
___reg_ashrsi3_left_loop:
    add     a, a
    rl      e
    rl      d
    adc     hl, hl
    inc     b
    jr      nz, ___reg_ashrsi3_left_loop
    ret
#endif
