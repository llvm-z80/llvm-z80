; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixsfdi
;===------------------------------------------------------------------------===;
;@ int64_t __fixsfdi(float a)
;@     ensures
;@         a != a ? result == 0
;@         : a >= 0x1p63f ? result == INT64_MAX
;@         : a < -0x1p63f ? result == INT64_MIN
;@         : result == (int64_t)a;
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___fixsfdi:
    ld      hl, #0x9E04
#include "fp_fix_impl.inc"
