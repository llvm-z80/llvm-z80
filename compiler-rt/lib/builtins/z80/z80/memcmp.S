; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _memcmp
;===------------------------------------------------------------------------===;
;@ int16_t memcmp(const uint8_t *a, const uint8_t *b, uint16_t n)
;@     ensures
;@         (result < 0) == (memcmp(a, b, n) < 0);
;@         (result > 0) == (memcmp(a, b, n) > 0);
;@     tests
;@         samples 1000000;
;@         a, b in string(0 .. 600);
;@         n in 0 .. 600;
;===------------------------------------------------------------------------===;
_memcmp:
    pop     iy                  ; IY = return address
    pop     bc                  ; BC = n
    ex      de, hl              ; DE = a, HL = b
    ld      a, b
    or      c
    jr      z, __memcmp_equal   ; n = 0
__memcmp_loop:
    ld      a, (de)
    inc     de
    cpi
    jr      nz, __memcmp_diff
    jp      pe, __memcmp_loop
__memcmp_equal:
    ld      de, #0
    jp      (iy)
__memcmp_diff:
    dec     hl
    sub     (hl)
    ld      e, a
    sbc     a, a
    ld      d, a
    jp      (iy)
