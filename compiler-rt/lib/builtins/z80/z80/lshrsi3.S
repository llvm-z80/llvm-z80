; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___lshrsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __lshrsi3(uint32_t a, int16_t b)
;@     requires
;@         0 <= b && b < 32;
;@     ensures
;@         result == a >> b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___lshrsi3:
    push    hl
    ld      hl, #4
    add     hl, sp
    ld      a, (hl)         ; A = low byte of b
    pop     hl
    jp      ___reg_lshrsi3
