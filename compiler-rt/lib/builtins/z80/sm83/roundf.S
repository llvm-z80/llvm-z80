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
    ld      a, e
    rlca
    ld      a, d
    rla                         ; A = exponent
    cp      #150
    ret     nc                  ; |x| >= 2^23, infinity or NaN
    sub     #126
    jr      c, __roundf_zero    ; |x| < 0.5
    jr      z, __roundf_one     ; 0.5 <= |x| < 1
    ; The 0.5 bit is bit 23 - A of the mantissa.
    ld      h, a
    cpl
    and     #7
    ld      l, a
    inc     l
    xor     a
    scf
__roundf_half:
    rla
    dec     l
    jr      nz, __roundf_half
    ld      l, a            ; L = the 0.5 bit within that byte
    add     a, a
    cpl
    inc     a               ; A = the integer bits of that byte
    bit     4, h
    jr      nz, __roundf_c
    bit     3, h
    ld      h, a            ; H = the integer bits of that byte
    jr      nz, __roundf_b
    ld      a, e
    add     a, l
    jr      nc, __roundf_clear_e
    inc     d
__roundf_clear_e:
    and     h
    ld      e, a
    ld      bc, #0
    ret
__roundf_b:
    ld      a, b
    add     a, l
    jr      nc, __roundf_clear_b
    inc     e
    jr      nz, __roundf_clear_b
    inc     d
__roundf_clear_b:
    and     h
    ld      b, a
    ld      c, #0
    ret
__roundf_c:
    ld      h, a
    ld      a, c
    add     a, l
    jr      nc, __roundf_clear_c
    inc     b
    jr      nz, __roundf_clear_c
    inc     e
    jr      nz, __roundf_clear_c
    inc     d
__roundf_clear_c:
    and     h
    ld      c, a
    ret
__roundf_one:
    ld      e, #0x80        ; D is already right for 1.0
    ld      bc, #0
    ret
__roundf_zero:
    ld      a, d
    and     #0x80
    ld      d, a
    xor     a
    ld      e, a
    ld      b, a
    ld      c, a
    ret
