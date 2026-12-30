; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___umulhi3
;===------------------------------------------------------------------------===;
;@ uint16_t __umulhi3(uint16_t a, uint16_t b)
;@     ensures
;@         result == ((uint32_t)a * b) >> 16;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___umulhi3:
    call    ___umulhisi3        ; DE:BC = a * b
    ld      c, e
    ld      b, d
    ret
