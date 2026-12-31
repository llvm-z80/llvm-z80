; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivmodsi4
;===------------------------------------------------------------------------===;
;@ uint32_t __udivmodsi4(uint32_t a, uint32_t b, uint32_t *rem)
;@     requires
;@         b != 0;
;@     modifies
;@         *rem;
;@     ensures
;@         result == a / b;
;@         *rem == a % b;
;@     tests
;@         samples 10000000;
;@         example a = ~(uint32_t)0, b = 1;
;@         example a = ~(uint32_t)0, b = 255;
;@         example a = ~(uint32_t)0, b = 0x80ff;
;@         example a = ~(uint32_t)0, b = 0x01000000;
;===------------------------------------------------------------------------===;
___udivmodsi4:
    push    ix
    ld      ix, #0
    add     ix, sp
    call    __compiler_rt_udivmodsi
    push    hl
    ld      l, 8(ix)
    ld      h, 9(ix)
    ld      (hl), c
    inc     hl
    ld      (hl), b
    inc     hl
    push    iy
    pop     bc
    ld      (hl), c
    inc     hl
    ld      (hl), b
    pop     hl
    pop     ix
    ret
