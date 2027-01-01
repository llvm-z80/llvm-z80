; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strlen
;===------------------------------------------------------------------------===;
;@ uint16_t strlen(const uint8_t *s)
;@     ensures
;@         result == strlen((const char *)s);
;@     tests
;@         samples 1000000;
;@         s in string(0 .. 600);
;===------------------------------------------------------------------------===;
_strlen:
    ld      h, d
    ld      l, e
__strlen_loop:
    ld      a, (hl+)
    or      a
    jr      nz, __strlen_loop
    ; HL is past the terminator, so BC = HL - DE - 1.
    scf
    ld      a, l
    sbc     a, e
    ld      c, a
    ld      a, h
    sbc     a, d
    ld      b, a
    ret
