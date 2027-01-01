; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strcmp
;===------------------------------------------------------------------------===;
;@ int16_t strcmp(const uint8_t *a, const uint8_t *b)
;@     ensures
;@         (result < 0) == (strcmp((const char *)a, (const char *)b) < 0);
;@         (result > 0) == (strcmp((const char *)a, (const char *)b) > 0);
;@     tests
;@         samples 1000000;
;@         a, b in string(0 .. 300);
;@         example a = "\x80", b = "\x01";
;===------------------------------------------------------------------------===;
_strcmp:
    ld      h, b
    ld      l, c            ; HL = b
__strcmp_loop:
    ld      a, (de)
    cp      (hl)
    jr      nz, __strcmp_diff
    inc     de
    inc     hl
    or      a
    jr      nz, __strcmp_loop
    ld      b, a
    ld      c, a            ; equal
    ret
__strcmp_diff:
    sub     (hl)
    ld      c, a
    sbc     a, a
    ld      b, a
    ret
