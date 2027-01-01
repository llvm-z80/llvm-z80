; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strcat
;===------------------------------------------------------------------------===;
;@ uint8_t *strcat(uint8_t *dst, const uint8_t *src)
;@     requires
;@         dst + strlen((const char *)dst) + strlen((const char *)src) < src
;@         || src + strlen((const char *)src) < dst;
;@     modifies
;@         dst[strlen((const char *)dst) .. strlen((const char *)dst) + strlen((const char *)src) + 1];
;@     ensures
;@         result == dst;
;@         strcmp((const char *)dst + old(strlen((const char *)dst)), (const char *)src) == 0;
;@     tests
;@         samples 1000000;
;@         dst, src in string(0 .. 300);
;===------------------------------------------------------------------------===;
_strcat:
    ld      h, d
    ld      l, e
__strcat_end:
    ld      a, (hl+)
    or      a
    jr      nz, __strcat_end
    dec     hl              ; HL = the terminator of dst
__strcat_loop:
    ld      a, (bc)
    inc     bc
    ld      (hl+), a
    or      a
    jr      nz, __strcat_loop
    ld      b, d
    ld      c, e            ; BC = dst
    ret
