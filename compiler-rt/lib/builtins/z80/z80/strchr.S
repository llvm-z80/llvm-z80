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
__strchr_loop:
    ld      a, (hl)
    cp      e
    jr      z, __strchr_done
    inc     hl
    or      a
    jp      nz, __strchr_loop
    ld      h, a
    ld      l, a            ; not found
__strchr_done:
    ex      de, hl
    ret
