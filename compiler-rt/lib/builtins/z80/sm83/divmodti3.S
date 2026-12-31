; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivti3
    .globl  ___umodti3
    .globl  ___divti3
    .globl  ___modti3
;===------------------------------------------------------------------------===;
;@ unsigned __int128 __udivti3(unsigned __int128 a, unsigned __int128 b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 1000000;
;@         example a = ~(unsigned __int128)0, b = 1;
;@         example a = ~(unsigned __int128)0, b = 255;
;@         example a = ~(unsigned __int128)0, b = 0x80ff;
;@         example a = ~(unsigned __int128)0, b = ((unsigned __int128)1 << 64) + 1;
;===------------------------------------------------------------------------===;
___udivti3:
    ld      c, #0
    jr      ___divti_go
;===------------------------------------------------------------------------===;
;@ unsigned __int128 __umodti3(unsigned __int128 a, unsigned __int128 b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 1000000;
;@         example a = ~(unsigned __int128)0, b = 1;
;@         example a = ~(unsigned __int128)0, b = 255;
;@         example a = ~(unsigned __int128)0, b = 0x80ff;
;@         example a = ~(unsigned __int128)0, b = ((unsigned __int128)1 << 64) + 1;
;===------------------------------------------------------------------------===;
___umodti3:
    ld      c, #1
    jr      ___divti_go
;===------------------------------------------------------------------------===;
;@ __int128 __divti3(__int128 a, __int128 b)
;@     requires
;@         b != 0;
;@         !(a == ((__int128)1 << 127) && b == -1);
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 1000000;
;@         example a = ((__int128)1 << 127), b = 1;
;@         example a = ((__int128)1 << 127), b = 10;
;@         example a = 7, b = ((__int128)1 << 127);
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___divti3:
    ld      c, #2
    jr      ___divti_go
;===------------------------------------------------------------------------===;
;@ __int128 __modti3(__int128 a, __int128 b)
;@     requires
;@         b != 0;
;@         !(a == ((__int128)1 << 127) && b == -1);
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 1000000;
;@         example a = ((__int128)1 << 127), b = 1;
;@         example a = ((__int128)1 << 127), b = 10;
;@         example a = 7, b = ((__int128)1 << 127);
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___modti3:
    ld      c, #3
___divti_go:
    ld      b, #16
    call    __divmodxi
    pop     hl
    add     sp, #34
    jp      (hl)
#include "int_div_impl.inc"
