; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _roundf
;===------------------------------------------------------------------------===;
;@ float roundf(float x)
;@     ensures
;@         same(result, roundf(x));
;@     tests
;@         prove unroll 9;
;===------------------------------------------------------------------------===;
_roundf:
    ld      a, l
    rlca
    ld      a, h
    rla                         ; A = exponent
    cp      #150
    ret     nc                  ; |x| >= 2^23, infinity or NaN
    sub     #126
    jr      c, __roundf_zero    ; |x| < 0.5
    jr      z, __roundf_one     ; 0.5 <= |x| < 1
    ; The 0.5 bit is bit 23 - A of the mantissa.
    ld      c, a
    cpl
    and     #7
    ld      b, a
    inc     b
    xor     a
    scf
__roundf_half:
    rla
    djnz    __roundf_half
    ld      b, a            ; B = the 0.5 bit within that byte
    add     a, a
    cpl
    inc     a               ; A = the integer bits of that byte
    bit     4, c
    jr      nz, __roundf_e
    bit     3, c
    ld      c, a            ; C = the integer bits of that byte
    jr      nz, __roundf_d
    ld      a, l
    add     a, b
    jr      nc, __roundf_clear_l
    inc     h
__roundf_clear_l:
    and     c
    ld      l, a
    ld      de, #0
    ret
__roundf_d:
    ld      a, d
    add     a, b
    jr      nc, __roundf_clear_d
    inc     l
    jr      nz, __roundf_clear_d
    inc     h
__roundf_clear_d:
    and     c
    ld      d, a
    ld      e, #0
    ret
__roundf_e:
    ld      c, a
    ld      a, e
    add     a, b
    jr      nc, __roundf_clear_e
    inc     d
    jr      nz, __roundf_clear_e
    inc     l
    jr      nz, __roundf_clear_e
    inc     h
__roundf_clear_e:
    and     c
    ld      e, a
    ret
__roundf_one:
    ld      l, #0x80        ; H is already right for 1.0
    ld      de, #0
    ret
__roundf_zero:
    ld      a, h
    and     #0x80
    ld      h, a
    xor     a
    ld      l, a
    ld      d, a
    ld      e, a
    ret
