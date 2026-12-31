; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixunssfdi
;===------------------------------------------------------------------------===;
;@ uint64_t __fixunssfdi(float a)
;@     ensures
;@         a != a || a <= 0 ? result == 0
;@         : a >= 0x1p64f ? result == UINT64_MAX
;@         : result == (uint64_t)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixunssfdi:
    ld      bc, #0x9F04
#include "fp_fix_impl.inc"
