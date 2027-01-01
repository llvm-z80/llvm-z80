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
    ldhl    sp, #2
    ld      a, c
    sub     (hl)
    inc     hl
    ld      a, b
    sbc     a, (hl)
    inc     hl
    ld      a, e
    sbc     a, (hl)
    inc     hl              ; HL = top byte of b
    ld      a, d
    sbc     a, (hl)
    ; Carry means a < b, which a negative sign reverses.
    ld      a, d
    jr      nc, __fmaxf_sign
    ld      a, (hl)
    cpl
__fmaxf_sign:
    add     a, a
    jr      nc, __fmaxf_take_a
    ; Return b unless b is NaN.
    ld      a, (hl-)
    or      #0x80
    inc     a
    jr      nz, __fmaxf_b
    ld      a, (hl-)
    add     a, a
    jr      nc, __fmaxf_b
    or      (hl)
    dec     hl
    or      (hl)
    jr      z, __fmaxf_b        ; infinity
__fmaxf_a:
    pop     hl                  ; HL = return address
    add     sp, #4
    jp      (hl)
__fmaxf_take_a:
    ; Return a unless a is NaN.
    ld      a, d
    or      #0x80
    inc     a
    jr      nz, __fmaxf_a
    ld      a, e
    add     a, a
    jr      nc, __fmaxf_a
    or      b
    or      c
    jr      z, __fmaxf_a        ; infinity
__fmaxf_b:
    pop     hl                  ; HL = return address
    pop     bc
    pop     de
    jp      (hl)
