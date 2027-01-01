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
    jr      nc, __fminf_sign
    ld      a, (hl)
    cpl
__fminf_sign:
    add     a, a
    jr      c, __fminf_take_a
    ; Return b unless b is NaN.
    ld      a, (hl-)
    or      #0x80
    inc     a
    jr      nz, __fminf_b
    ld      a, (hl-)
    add     a, a
    jr      nc, __fminf_b
    or      (hl)
    dec     hl
    or      (hl)
    jr      z, __fminf_b        ; infinity
__fminf_a:
    pop     hl                  ; HL = return address
    add     sp, #4
    jp      (hl)
__fminf_take_a:
    ; Return a unless a is NaN.
    ld      a, d
    or      #0x80
    inc     a
    jr      nz, __fminf_a
    ld      a, e
    add     a, a
    jr      nc, __fminf_a
    or      b
    or      c
    jr      z, __fminf_a        ; infinity
__fminf_b:
    pop     hl                  ; HL = return address
    pop     bc
    pop     de
    jp      (hl)
