; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___umodhi3
;===------------------------------------------------------------------------===;
;@ uint16_t __umodhi3(uint16_t a, uint16_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a % b;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___umodhi3:
    call    ___udivmodhi4       ; DE = quotient, HL = remainder
    ex      de, hl              ; DE = remainder
    ret
