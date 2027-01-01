; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___ashrsi3
;===------------------------------------------------------------------------===;
;@ int32_t __ashrsi3(int32_t a, int16_t b)
;@     requires
;@         0 <= b && b < 32;
;@     ensures
;@         result == a >> b;
;@     tests
;@         samples 10000000;
;===------------------------------------------------------------------------===;
___ashrsi3:
    pop     hl              ; HL = return address
    dec     sp
    pop     af              ; A = low byte of b
    inc     sp              ; drop b
    push    hl
    jp      ___reg_ashrsi3
