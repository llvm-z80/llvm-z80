; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strchr
;===------------------------------------------------------------------------===;
;@ uint8_t *strchr(const uint8_t *s, int16_t c)
;@     ensures
;@         result == (uint8_t *)strchr((const char *)s, (uint8_t)c);
;@     tests
;@         samples 1000000;
;@         s in string(0 .. 300);
;@         example s = "abc", c = 0;
;===------------------------------------------------------------------------===;
_strchr:
    ld      h, d
    ld      l, e
__strchr_loop:
    ld      a, (hl+)
    cp      c
    jr      z, __strchr_found
    or      a
    jr      nz, __strchr_loop
    ld      b, a
    ld      c, a            ; not found
    ret
__strchr_found:
    dec     hl
    ld      b, h
    ld      c, l
    ret
