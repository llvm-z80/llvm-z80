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
    ldhl    sp, #2
    ld      a, (hl)         ; A = low byte of b
    call    ___reg_lshrsi3
    pop     hl              ; HL = return address
    pop     af              ; drop b
    jp      (hl)
