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
    ldhl    sp, #2
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, c
    ld      c, a
    ld      a, b
    ld      b, h                ; BC = n
    ld      h, a                ; HL = b
    inc     c
    inc     b
    jr      __strncmp_next
__strncmp_loop:
    ld      a, (de)
    cp      (hl)
    jr      nz, __strncmp_diff
    or      a
    jr      z, __strncmp_diff   ; both strings end
    inc     de
    inc     hl
__strncmp_next:
    dec     c
    jr      nz, __strncmp_loop
    dec     b
    jr      nz, __strncmp_loop
    ; BC = 0: equal
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
__strncmp_diff:
    sub     (hl)
    ld      c, a
    sbc     a, a
    ld      b, a
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
