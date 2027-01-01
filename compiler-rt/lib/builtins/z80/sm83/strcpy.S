; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strcpy
;===------------------------------------------------------------------------===;
;@ uint8_t *strcpy(uint8_t *dst, const uint8_t *src)
;@     requires
;@         dst + strlen((const char *)src) < src || src + strlen((const char *)src) < dst;
;@     modifies
;@         dst[0 .. strlen((const char *)src) + 1];
;@     ensures
;@         result == dst;
;@         strcmp((const char *)dst, (const char *)src) == 0;
;@     tests
;@         samples 1000000;
;@         src in string(0 .. 300);
;===------------------------------------------------------------------------===;
_strcpy:
    ld      h, d
    ld      l, e            ; HL = dst
__strcpy_loop:
    ld      a, (bc)
    inc     bc
    ld      (hl+), a
    or      a
    jr      nz, __strcpy_loop
    ld      b, d
    ld      c, e            ; BC = dst
    ret
