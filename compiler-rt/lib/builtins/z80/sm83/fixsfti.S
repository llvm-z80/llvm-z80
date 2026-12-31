; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixsfti
;===------------------------------------------------------------------------===;
;@ __int128 __fixsfti(float a)
;@     ensures
;@         a != a ? result == 0
;@         : a >= 0x1p127f ? result == ~((__int128)1 << 127)
;@         : a < -0x1p127f ? result == ((__int128)1 << 127)
;@         : result == (__int128)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixsfti:
    ld      hl, #0x9E0C
#include "fp_fix_impl.inc"
