; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  __fixsfxi
; DE:BC = a, H = first exponent out of range of 4 bytes, L = size - 4
__fixsfxi:
    push    hl
    ld      a, e
    add     a, a
    ld      a, d
    adc     a, a                ; exponent
    push    af                  ; carry = sign
    jr      nc, __fixsfxi_positive
    bit     0, h
    jr      nz, __fixsfxi_zero
__fixsfxi_positive:
    cp      #127
    jr      c, __fixsfxi_zero
    inc     a
    jr      nz, __fixsfxi_finite
    ld      a, e
    add     a, a
    or      b
    or      c
    jr      nz, __fixsfxi_zero  ; NaN
__fixsfxi_finite:
    dec     a
    cp      h
    jr      c, __fixsfxi_fits
    push    bc
    ld      d, a
    ldhl    sp, #8
    ld      c, (hl)
    inc     hl
    ld      b, (hl)             ; BC = result
    ldhl    sp, #4
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
    ld      a, d
__fixsfxi_byte:
    ; Divide by 256 until the value fits in 4 bytes.
    sub     #8
    ld      d, a
    xor     a
    ld      (bc), a
    inc     bc
    ld      a, d
    dec     l
    bit     7, l
    jr      nz, __fixsfxi_over
    cp      h
    jr      nc, __fixsfxi_byte
    ld      d, l
    ldhl    sp, #4
    ld      (hl), d
    ldhl    sp, #8
    ld      (hl), c
    inc     hl
    ld      (hl), b
    pop     bc
    jr      __fixsfxi_fits
__fixsfxi_over:
    pop     bc
    pop     af
    pop     bc
    jr      __fixsfxi_constant
__fixsfxi_zero:
    pop     af
    pop     bc
    ld      b, #1
    scf
__fixsfxi_constant:
    pop     de
    pop     hl
    push    de
    ccf
    sbc     a, a
    inc     c
    inc     c
    inc     c
__fixsfxi_fill:
    ld      (hl+), a
    dec     c
    jr      nz, __fixsfxi_fill
    bit     0, b
    jr      nz, __fixsfxi_top
    xor     #0x80
__fixsfxi_top:
    ld      (hl), a
    ret
__fixsfxi_fits:
    ; Shift the significand, at the top of E:B:C:D, right.
    cpl
    add     a, #159         ; 158 - A
    set     7, e            ; implicit bit
    ld      d, #0
__fixsfxi_right8:
    sub     #8
    jr      c, __fixsfxi_bits
    ld      d, c
    ld      c, b
    ld      b, e
    ld      e, #0
    jr      __fixsfxi_right8
__fixsfxi_bits:
    add     a, #8
    jr      z, __fixsfxi_shifted
__fixsfxi_right1:
    srl     e
    rr      b
    rr      c
    rr      d
    dec     a
    jr      nz, __fixsfxi_right1
__fixsfxi_shifted:
    ldhl    sp, #6
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a            ; HL = result
    pop     af
    ld      a, #0
    jr      nc, __fixsfxi_store
    sub     d
    ld      d, a
    ld      a, #0
    sbc     a, c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, #0
    sbc     a, e
    ld      e, a
    sbc     a, a
__fixsfxi_store:
    ld      (hl), d
    inc     hl
    ld      (hl), c
    inc     hl
    ld      (hl), b
    inc     hl
    ld      (hl), e
    inc     hl
    pop     bc
    inc     c
    jr      __fixsfxi_extended
__fixsfxi_extend:
    ld      (hl+), a
__fixsfxi_extended:
    dec     c
    jr      nz, __fixsfxi_extend
    pop     hl
    pop     de
    jp      (hl)
