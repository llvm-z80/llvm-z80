; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixunssfti
;===------------------------------------------------------------------------===;
;@ unsigned __int128 __fixunssfti(float a)
;@     ensures
;@         a != a || a <= 0 ? result == 0
;@         : a > 0x1.fffffep127f ? result == ~(unsigned __int128)0
;@         : result == (unsigned __int128)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixunssfti:
    ld      bc, #0x9F0C
#include "fp_fix_impl.inc"
