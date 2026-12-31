; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivdi3
    .globl  ___umoddi3
    .globl  ___divdi3
    .globl  ___moddi3
;===------------------------------------------------------------------------===;
;@ uint64_t __udivdi3(uint64_t a, uint64_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 3000000;
;@         example a = ~(uint64_t)0, b = 1;
;@         example a = ~(uint64_t)0, b = 255;
;@         example a = ~(uint64_t)0, b = 0x80ff;
;@         example a = ~(uint64_t)0, b = 0x0100000000000001;
;===------------------------------------------------------------------------===;
___udivdi3:
    ld      c, #0
    jr      ___divdi_go
;===------------------------------------------------------------------------===;
;@ uint64_t __umoddi3(uint64_t a, uint64_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 3000000;
;@         example a = ~(uint64_t)0, b = 1;
;@         example a = ~(uint64_t)0, b = 255;
;@         example a = ~(uint64_t)0, b = 0x80ff;
;@         example a = ~(uint64_t)0, b = 0x0100000000000001;
;===------------------------------------------------------------------------===;
___umoddi3:
    ld      c, #1
    jr      ___divdi_go
;===------------------------------------------------------------------------===;
;@ int64_t __divdi3(int64_t a, int64_t b)
;@     requires
;@         b != 0;
;@         !(a == INT64_MIN && b == -1);
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 3000000;
;@         example a = INT64_MIN, b = 1;
;@         example a = INT64_MIN, b = 10;
;@         example a = 7, b = INT64_MIN;
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___divdi3:
    ld      c, #2
    jr      ___divdi_go
;===------------------------------------------------------------------------===;
;@ int64_t __moddi3(int64_t a, int64_t b)
;@     requires
;@         b != 0;
;@         !(a == INT64_MIN && b == -1);
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 3000000;
;@         example a = INT64_MIN, b = 1;
;@         example a = INT64_MIN, b = 10;
;@         example a = 7, b = INT64_MIN;
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___moddi3:
    ld      c, #3
___divdi_go:
    ld      b, #8
    call    __divmodxi
    pop     hl
    add     sp, #18
    jp      (hl)
#include "int_div_impl.inc"
