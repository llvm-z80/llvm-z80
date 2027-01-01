; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strncmp
;===------------------------------------------------------------------------===;
;@ int16_t strncmp(const uint8_t *a, const uint8_t *b, uint16_t n)
;@     ensures
;@         (result < 0) == (strncmp((const char *)a, (const char *)b, n) < 0);
;@         (result > 0) == (strncmp((const char *)a, (const char *)b, n) > 0);
;@     tests
;@         samples 1000000;
;@         a, b in string(0 .. 300);
;@         n in 0 .. 600;
;@         example a = "abc", b = "abc", n = 0xFFFF;
;===------------------------------------------------------------------------===;
_strncmp:
    pop     iy                  ; IY = return address
    pop     bc                  ; BC = n
    ex      de, hl              ; DE = a, HL = b
    ld      a, b
    or      c
    jr      z, __strncmp_equal  ; n = 0
__strncmp_loop:
    ld      a, (de)
    inc     de
    cpi
    jr      nz, __strncmp_diff
    jp      po, __strncmp_equal
    or      a
    jp      nz, __strncmp_loop
__strncmp_equal:
    ld      de, #0
    jp      (iy)
__strncmp_diff:
    dec     hl
    sub     (hl)
    ld      e, a
    sbc     a, a
    ld      d, a
    jp      (iy)
