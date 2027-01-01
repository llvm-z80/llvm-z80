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
    ldhl    sp, #2
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, c
    ld      c, a
    ld      a, b
    ld      b, h            ; BC = n
    ld      h, a            ; HL = b
    inc     c
    inc     b
    jr      __memcmp_next
__memcmp_loop:
    ld      a, (de)
    cp      (hl)
    jr      nz, __memcmp_diff
    inc     de
    inc     hl
__memcmp_next:
    dec     c
    jr      nz, __memcmp_loop
    dec     b
    jr      nz, __memcmp_loop
    ; BC = 0: equal
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
__memcmp_diff:
    sub     (hl)
    ld      c, a
    sbc     a, a
    ld      b, a
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
