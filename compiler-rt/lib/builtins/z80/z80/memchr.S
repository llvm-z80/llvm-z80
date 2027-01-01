; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _memchr
;===------------------------------------------------------------------------===;
;@ uint8_t *memchr(const uint8_t *s, int16_t c, uint16_t n)
;@     ensures
;@         result == (uint8_t *)memchr(s, (uint8_t)c, n);
;@     tests
;@         samples 1000000;
;@         s in string(0 .. 600);
;@         n in 0 .. 600;
;@         example s = "abc", c = 'c', n = 0xFFFF;
;===------------------------------------------------------------------------===;
_memchr:
    pop     iy                  ; IY = return address
    pop     bc                  ; BC = n
    ld      a, b
    or      c
    jr      z, __memchr_none    ; CPIR would take n = 0 as 65536
    ld      a, e
    cpir
    ex      de, hl
    dec     de                  ; DE = the last byte read
    jr      z, __memchr_done
__memchr_none:
    ld      de, #0
__memchr_done:
    jp      (iy)
