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
    xor     a
    ld      b, a
    ld      c, a
    cpir                    ; BC = -(length + 1)
    ld      a, b
    cpl
    ld      d, a
    ld      a, c
    cpl
    ld      e, a            ; DE = length
    ret
