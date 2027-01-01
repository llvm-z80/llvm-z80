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
    ex      de, hl          ; DE = a, HL = b
__strcmp_loop:
    ld      a, (de)
    cp      (hl)
    jr      nz, __strcmp_diff
    inc     hl
    inc     de
    or      a
    jp      nz, __strcmp_loop
    ld      d, a
    ld      e, a            ; equal
    ret
__strcmp_diff:
    sub     (hl)
    ld      e, a
    sbc     a, a
    ld      d, a
    ret
