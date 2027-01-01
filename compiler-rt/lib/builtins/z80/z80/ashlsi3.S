; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___ashlsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __ashlsi3(uint32_t a, int16_t b)
;@     requires
;@         0 <= b && b < 32;
;@     ensures
;@         result == a << b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___ashlsi3:
    pop     bc              ; BC = return address
    dec     sp
    pop     af              ; A = low byte of b
    dec     sp
    push    bc
    jp      ___reg_ashlsi3
