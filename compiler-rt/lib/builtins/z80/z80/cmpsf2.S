; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___unordsf2
    .globl  ___cmpsf2
    .globl  ___eqsf2
    .globl  ___nesf2
    .globl  ___ltsf2
    .globl  ___lesf2
    .globl  ___gtsf2
    .globl  ___gesf2
;===------------------------------------------------------------------------===;
;@ int16_t __unordsf2(float a, float b)
;@     ensures
;@         result == (a != a || b != b);
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___unordsf2:
    pop     iy                  ; return address
    pop     bc
    ld      a, h
    inc     a
    and     #0x7E
    jr      z, ___unordsf2_special
    ex      (sp), hl
    ld      a, h
    inc     a
    and     #0x7E
    jr      nz, ___cmpsf2_equal ; return 0
    ex      (sp), hl
___unordsf2_special:
    call    ___cmpsf2_isnan
    ld      de, #0
    rl      e
    jr      ___cmpsf2_return
;===------------------------------------------------------------------------===;
;@ int16_t __gtsf2(float a, float b)
;@     ensures
;@         a != a || b != b ? result == -1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___gtsf2:
___gesf2:
    pop     iy              ; return address
    pop     bc
    ld      a, h
    inc     a
    and     #0x7E
    jr      z, ___gtsf2_special
    ex      (sp), hl
    ld      a, h
    inc     a
    and     #0x7E
    jr      nz, ___cmpsf2_ordered
    ex      (sp), hl
___gtsf2_special:
    call    ___cmpsf2_isnan
    jr      nc, ___cmpsf2_not_nan
    ld      de, #-1
    jr      ___cmpsf2_return
;===------------------------------------------------------------------------===;
;@ int16_t __cmpsf2(float a, float b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;
___cmpsf2:
___eqsf2:
___nesf2:
___ltsf2:
___lesf2:
    ; Zeros, infinities and NaNs have a top byte of 0 or 0x7F plus the sign.
    pop     iy              ; return address
    pop     bc
    ld      a, h
    inc     a
    and     #0x7E
    jr      z, ___cmpsf2_special
    ex      (sp), hl
    ld      a, h
    inc     a
    and     #0x7E
    jr      nz, ___cmpsf2_ordered
    ex      (sp), hl
___cmpsf2_special:
    call    ___cmpsf2_isnan
    jr      nc, ___cmpsf2_not_nan
    ld      de, #1
    jr      ___cmpsf2_return
___cmpsf2_not_nan:
    ; Two zeros are equal whatever their signs.
    ld      a, h
    add     a, a
    or      l
    or      d
    or      e
    or      b
    or      c
    ex      (sp), hl
    jr      nz, ___cmpsf2_ordered
    ld      a, h
    add     a, a
    or      l
    jr      z, ___cmpsf2_equal
___cmpsf2_ordered:
    ; HL:BC = b, (sp):DE = a. Subtract a from b as unsigned integers.
    ld      a, c
    sub     e
    ld      c, a
    ld      a, b
    sbc     a, d
    ld      b, a
    pop     de
    ld      a, h
    sbc     hl, de
    jr      z, ___cmpsf2_high_equal
___cmpsf2_differ:
    ; Carry means a > b, which a negative sign reverses.
    rr      h
    or      d
    xor     h
    cpl
    ; DE = -1 if bit 7 of A is set, 1 otherwise
    add     a, a
    sbc     a, a
    ld      d, a
    or      #1
    ld      e, a
    jp      (iy)
___cmpsf2_high_equal:
    ld      a, b
    or      c
    ld      a, d
    jr      nz, ___cmpsf2_differ
    ld      d, b
    ld      e, c
    jp      (iy)
___cmpsf2_equal:
    ld      de, #0
___cmpsf2_return:
    pop     hl
    jp      (iy)
; Set carry if HL:DE or the float with BC and the word at SP+2 is NaN.
; Only A and the flags change.
___cmpsf2_isnan:
    ; Carry if L:D:E > 0x80:00:00 and the rest of the exponent is all ones
    xor     a
    sub     e
    ld      a, #0
    sbc     a, d
    ld      a, #0x80
    sbc     a, l
    ld      a, h
    set     7, a
    adc     a, #0
    ret     c
    push    hl
    ld      hl, #4
    add     hl, sp
    xor     a
    sub     c
    ld      a, #0
    sbc     a, b
    ld      a, #0x80
    sbc     a, (hl)
    inc     hl
    ld      a, (hl)
    set     7, a
    adc     a, #0
    pop     hl
    ret
