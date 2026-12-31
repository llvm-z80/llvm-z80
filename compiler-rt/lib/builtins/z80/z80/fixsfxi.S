; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  __fixsfxi
; HL:DE = a, B = first exponent out of range of 4 bytes, C = size - 4
__fixsfxi:
    ld      a, l
    add     a, a
    ld      a, h
    adc     a, a                ; exponent
    push    af                  ; carry = sign
    jr      nc, __fixsfxi_positive
    bit     0, b
    jr      nz, __fixsfxi_zero
__fixsfxi_positive:
    cp      #127
    jr      c, __fixsfxi_zero
    inc     a
    jr      nz, __fixsfxi_finite
    ld      a, l
    add     a, a
    or      d
    or      e
    jr      nz, __fixsfxi_zero  ; NaN
__fixsfxi_finite:
    dec     a
    cp      b
    jr      c, __fixsfxi_fits
    push    bc
    ld      iy, #6
    add     iy, sp
    push    hl
    ld      l, 0(iy)
    ld      h, 1(iy)            ; HL = result
__fixsfxi_byte:
    ; Divide by 256 until the value fits in 4 bytes.
    sub     #8
    ld      (hl), #0
    inc     hl
    dec     c
    jp      m, __fixsfxi_over
    cp      b
    jr      nc, __fixsfxi_byte
    ld      0(iy), l
    ld      1(iy), h
    pop     hl
    pop     iy
    jr      __fixsfxi_fits
__fixsfxi_over:
    pop     hl
    pop     bc
    pop     af
    jr      __fixsfxi_constant
__fixsfxi_zero:
    pop     af
    ld      b, #1
    scf
__fixsfxi_constant:
    pop     de
    pop     hl
    push    hl
    push    de
    ccf
    sbc     a, a
    ld      d, b
    ld      b, c
    inc     b
    inc     b
    inc     b
__fixsfxi_fill:
    ld      (hl), a
    inc     hl
    djnz    __fixsfxi_fill
    bit     0, d
    jr      nz, __fixsfxi_top
    xor     #0x80
__fixsfxi_top:
    ld      (hl), a
    ret
__fixsfxi_fits:
    ; Shift the significand, at the top of H:L:D:E, right.
    ld      b, a
    ld      a, #158
    sub     b
    ld      h, l
    set     7, h            ; implicit bit
    ld      l, d
    ld      d, e
    ld      e, #0
__fixsfxi_right8:
    sub     #8
    jr      c, __fixsfxi_bits
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
    jr      __fixsfxi_right8
__fixsfxi_bits:
    add     a, #8
    jr      z, __fixsfxi_shifted
    ld      b, a
__fixsfxi_right1:
    srl     h
    rr      l
    rr      d
    rr      e
    djnz    __fixsfxi_right1
__fixsfxi_shifted:
    pop     af
    ld      a, #0
    jr      nc, __fixsfxi_store
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ld      a, #0
    sbc     a, l
    ld      l, a
    ld      a, #0
    sbc     a, h
    ld      h, a
    sbc     a, a
__fixsfxi_store:
    pop     iy
    ex      (sp), hl        ; HL = result
    ld      (hl), e
    inc     hl
    ld      (hl), d
    inc     hl
    pop     de
    ld      (hl), e
    inc     hl
    ld      (hl), d
    ld      b, c
    inc     b
    jr      __fixsfxi_extended
__fixsfxi_extend:
    inc     hl
    ld      (hl), a
__fixsfxi_extended:
    djnz    __fixsfxi_extend
    push    de
    jp      (iy)
