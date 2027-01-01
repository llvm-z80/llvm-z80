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
    ex      de, hl          ; HL = src, DE = dst
    push    de
    xor     a
__strcpy_loop:
    cp      (hl)
    ldi                     ; LDI keeps Z
    jp      nz, __strcpy_loop
    pop     de              ; DE = dst
    ret
