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
    ldhl    sp, #5
    ld      a, d
    or      #0x80
    inc     a
    jr      z, ___unordsf2_special
    ld      a, (hl)
    or      #0x80
    inc     a
    jr      nz, ___cmpsf2_equal ; return 0
___unordsf2_special:
    call    ___cmpsf2_isnan
    ld      bc, #0
    rl      c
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
    ldhl    sp, #5
    ld      a, d
    or      #0x80
    inc     a
    jr      z, ___gtsf2_special
    ld      a, (hl)
    or      #0x80
    inc     a
    jr      nz, ___cmpsf2_ordered
___gtsf2_special:
    call    ___cmpsf2_isnan
    jr      nc, ___cmpsf2_ordered
    ld      bc, #-1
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
    ldhl    sp, #5
    ld      a, d
    or      #0x80
    inc     a
    jr      z, ___cmpsf2_special
    ld      a, (hl)
    or      #0x80
    inc     a
    jr      nz, ___cmpsf2_ordered
___cmpsf2_special:
    call    ___cmpsf2_isnan
    jr      nc, ___cmpsf2_ordered
    ld      bc, #1
    jr      ___cmpsf2_return
___cmpsf2_ordered:
    ; HL = the top byte of b
    ld      a, d
    xor     (hl)
    add     a, a
    jr      c, ___cmpsf2_signs_differ
    ld      a, d
    cp      (hl)
    jr      nz, ___cmpsf2_differ
    dec     hl
    ld      a, e
    cp      (hl)
    jr      nz, ___cmpsf2_differ
    dec     hl
    ld      a, b
    cp      (hl)
    jr      nz, ___cmpsf2_differ
    dec     hl
    ld      a, c
    cp      (hl)
    jr      z, ___cmpsf2_equal
___cmpsf2_differ:
    ; Carry means |a| < |b|, which a negative sign reverses.
    rra
    xor     d
___cmpsf2_sign:
    ; BC = -1 if bit 7 of A is set, 1 otherwise
    add     a, a
    sbc     a, a
    ld      b, a
    or      #1
    ld      c, a
___cmpsf2_return:
    pop     hl
    add     sp, #4
    jp      (hl)
___cmpsf2_signs_differ:
    ld      a, d
    add     a, a
    or      e
    or      b
    or      c
    ld      a, d
    jr      nz, ___cmpsf2_sign
    ld      a, (hl-)        ; a is zero, so test b
    add     a, a
    or      (hl)
    dec     hl
    or      (hl)
    dec     hl
    or      (hl)
    ld      a, d
    jr      nz, ___cmpsf2_sign
___cmpsf2_equal:
    ld      bc, #0
    jr      ___cmpsf2_return
; Set carry if DEBC or the float at SP+4 is NaN, and point HL at its top byte.
; Only A, HL and the flags change.
___cmpsf2_isnan:
    ld      a, d
    or      #0x80
    inc     a
    jr      nz, ___cmpsf2_isnan_b
    ; Carry if E:B:C > 0x80:00:00
    sub     c
    ld      a, #0
    sbc     a, b
    ld      a, #0x80
    sbc     a, e
    ret     c
___cmpsf2_isnan_b:
    ldhl    sp, #7
    ld      a, (hl)
    or      #0x80
    inc     a
    ret     nz
    ldhl    sp, #4
    sub     (hl)
    inc     hl
    ld      a, #0
    sbc     a, (hl)
    inc     hl
    ld      a, #0x80
    sbc     a, (hl)
    inc     hl
    ret
