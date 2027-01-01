; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _fminf
    .globl  _fminimum_numf
;===------------------------------------------------------------------------===;
;@ float fminimum_numf(float a, float b)
;@     ensures
;@         a != a ? same(result, b)
;@         : b != b ? same(result, a)
;@         : same(result, a < b ? a : b < a ? b : signbit(a) ? a : b);
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
_fminimum_numf:
_fminf:
    pop     iy              ; IY = return address
    pop     bc              ; BC = low half of b
    ex      (sp), hl
    ex      de, hl          ; DE = high half of b, HL = low half of a
    ld      a, l
    sub     c
    ld      a, h
    sbc     a, b
    ex      (sp), hl        ; HL = high half of a
    ld      a, l
    sbc     a, e
    ld      a, h
    sbc     a, d
    ; Carry means a < b, which a negative sign reverses.
    ld      a, h
    jr      nc, __fminf_sign
    ld      a, d
    cpl
__fminf_sign:
    add     a, a
    jr      c, __fminf_take_a
    ; Return b unless b is NaN.
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a
    inc     a
    jr      nz, __fminf_b
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      z, __fminf_b        ; infinity
__fminf_a:
    pop     de
    jp      (iy)
__fminf_take_a:
    ; Return a unless a is NaN.
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, __fminf_a
    ld      a, l
    add     a, a
    ex      (sp), hl
    or      h
    or      l
    ex      (sp), hl
    jr      z, __fminf_a        ; infinity
__fminf_b:
    pop     af
    ex      de, hl
    ld      d, b
    ld      e, c
    jp      (iy)
