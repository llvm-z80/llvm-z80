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
    ldhl    sp, #2
    ld      a, (hl+)
    ld      b, (hl)
    ld      h, d
    ld      l, e            ; HL = s
    ld      d, b
    ld      e, a            ; DE = n
    inc     e
    inc     d
    jr      __memchr_next
__memchr_loop:
    ld      a, (hl+)
    cp      c
    jr      z, __memchr_found
__memchr_next:
    dec     e
    jr      nz, __memchr_loop
    dec     d
    jr      nz, __memchr_loop
    ld      hl, #1          ; not found
__memchr_found:
    dec     hl
    ld      b, h
    ld      c, l
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
