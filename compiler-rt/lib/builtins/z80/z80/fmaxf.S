; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _fmaxf
    .globl  _fmaximum_numf
;===------------------------------------------------------------------------===;
;@ float fmaximum_numf(float a, float b)
;@     ensures
;@         a != a ? same(result, b)
;@         : b != b ? same(result, a)
;@         : same(result, a > b ? a : b > a ? b : signbit(a) ? b : a);
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
_fmaximum_numf:
_fmaxf:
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
    jr      nc, __fmaxf_sign
    ld      a, d
    cpl
__fmaxf_sign:
    add     a, a
    jr      nc, __fmaxf_take_a
    ; Return b unless b is NaN.
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a
    inc     a
    jr      nz, __fmaxf_b
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      z, __fmaxf_b        ; infinity
__fmaxf_a:
    pop     de
    jp      (iy)
__fmaxf_take_a:
    ; Return a unless a is NaN.
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a
    inc     a
    jr      nz, __fmaxf_a
    ld      a, l
    add     a, a
    ex      (sp), hl
    or      h
    or      l
    ex      (sp), hl
    jr      z, __fmaxf_a        ; infinity
__fmaxf_b:
    pop     af
    ex      de, hl
    ld      d, b
    ld      e, c
    jp      (iy)
