; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
; B = size, C = mode: bit 0 = remainder, bit 1 = signed
; stack = result pointer, dividend, divisor
__divmodxi:
    ld      a, c
    bit     1, c
    jr      z, __divmodxi_unsigned
    ldhl    sp, #6
    call    __divmodxi_abs
    push    af
    call    __divmodxi_abs
    pop     de
    bit     0, c
    jr      z, __divmodxi_sign
    xor     a
__divmodxi_sign:
    xor     d
    and     #0x80
    or      c
__divmodxi_unsigned:
    ld      c, a
    ldhl    sp, #4
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    inc     hl
    push    bc              ; size, mode
    push    de              ; result
    ld      d, h
    ld      e, l
    dec     de
    dec     de
    ld      c, b
__divmodxi_move:
    ld      a, (hl+)
    ld      (de), a
    inc     de
    dec     c
    jr      nz, __divmodxi_move
    xor     a
    ld      (de), a
    inc     de
    ld      (de), a
    push    hl              ; divisor
    ld      e, b
    ld      d, a
    add     hl, de
    dec     b
__divmodxi_scan:
    dec     hl
    or      (hl)
    jr      nz, __divmodxi_found
    dec     b
    jr      nz, __divmodxi_scan
__divmodxi_found:
    ld      a, (hl-)
    ld      l, (hl)
    ld      h, a
    push    hl              ; top of the divisor
    ld      a, e
    sub     b
    ld      c, a
    push    bc              ; divisor size - 1, count
    ldhl    sp, #6
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
    add     hl, de          ; HL = result + size
    ld      a, b
    cp      #1
    push    af              ; carry if the divisor is one byte
    inc     b
    jr      __divmodxi_filled
__divmodxi_fill:
    dec     hl
    ld      (hl), d
__divmodxi_filled:
    dec     b
    jr      nz, __divmodxi_fill
    push    hl
    ldhl    sp, #8
    ld      c, (hl)
    inc     hl
    ld      b, (hl)         ; BC = divisor
    pop     hl
    pop     af
    dec     bc
    jr      c, __divmodxi_digit
    dec     bc
__divmodxi_digit:
    push    hl
    ld      a, (bc)
    ld      d, a
    dec     bc
    ld      a, (bc)
    ld      e, a
    push    bc
    ldhl    sp, #7
    or      d
    jr      nz, __divmodxi_go
    or      (hl)
    ld      a, d
    jp      nz, __divmodxi_store
__divmodxi_go:
    ld      a, (hl-)
    ld      l, (hl)
    ld      h, a
    dec     bc
    ld      a, (bc)
    ld      b, h
    ld      c, l
    ld      l, a
    ld      h, e
    ld      a, d
    or      a
    jr      nz, __divmodxi_est
    ld      a, l
    sub     c
    ld      a, h
    sbc     a, b
    ld      a, d
    jp      c, __divmodxi_store
__divmodxi_est:
    ld      a, h
    sub     c
    ld      a, d
    sbc     a, b
    ld      a, #255
    jr      nc, __divmodxi_have
    ld      e, #8
__divmodxi_step:
    add     hl, hl
    rl      d
    jr      c, __divmodxi_over
    ld      a, h
    sub     c
    ld      a, d
    sbc     a, b
    jr      c, __divmodxi_next
__divmodxi_over:
    ld      a, h
    sub     c
    ld      h, a
    ld      a, d
    sbc     a, b
    ld      d, a
    inc     l
__divmodxi_next:
    dec     e
    jr      nz, __divmodxi_step
    ld      a, l
__divmodxi_have:
    ld      c, a
    ld      b, h
    ldhl    sp, #5
    ld      a, (hl)
    cp      #2
    pop     hl
    push    hl
    jr      nc, __divmodxi_mulsub
    inc     hl
    xor     a
    ld      (hl-), a
    ld      a, d
    ld      (hl-), a
    ld      (hl), b
    jr      __divmodxi_corrected
__divmodxi_mulsub:
    ld      b, a
    ld      a, l
    sub     b
    ld      e, a
    ld      a, h
    sbc     a, #0
    ld      d, a
    push    de
    ld      a, b
    add     a, #2
    rra
    ld      b, a
    push    bc
    ldhl    sp, #12
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
    xor     a
    push    af              ; carry
    push    hl
__divmodxi_word:
    pop     hl
    ld      a, (hl+)
    ld      c, a
    ld      a, (hl+)
    ld      b, a
    push    hl
    ldhl    sp, #4
    ld      a, (hl)
    call    __divmodxi_mul
    ld      b, a
    ld      c, h
    ld      a, l
    ldhl    sp, #3
    add     a, (hl)
    ld      l, a
    ld      a, c
    adc     a, #0
    ld      h, a
    jr      nc, __divmodxi_nc
    inc     b
__divmodxi_nc:
    ld      a, (de)
    sub     l
    ld      (de), a
    inc     de
    ld      a, (de)
    sbc     a, h
    ld      (de), a
    inc     de
    jr      nc, __divmodxi_nb
    inc     b
__divmodxi_nb:
    ldhl    sp, #3
    ld      (hl), b
    ldhl    sp, #5
    dec     (hl)
    jr      nz, __divmodxi_word
    ld      a, (de)
    sub     b
    ld      a, #0
    ld      (de), a
    pop     de
    pop     de
    pop     bc
    pop     hl
    jr      nc, __divmodxi_corrected
    ; The digit was one too large.
    dec     c
    push    hl
    ldhl    sp, #7
    ld      a, (hl)
    add     a, #2
    and     #0xFE
    ld      b, a
    ldhl    sp, #10
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    pop     hl
    or      a
__divmodxi_add:
    ld      a, (de)
    adc     a, (hl)
    ld      (hl+), a
    inc     de
    dec     b
    jr      nz, __divmodxi_add
__divmodxi_corrected:
    ld      a, c
__divmodxi_store:
    ldhl    sp, #4
    dec     (hl)
    pop     bc
    pop     hl
    dec     hl
    ld      (hl), a
    jp      nz, __divmodxi_digit
    add     sp, #6
    pop     de
    pop     bc
    push    bc
    push    de
    bit     0, c
    jr      z, __divmodxi_quotient
    ldhl    sp, #8
__divmodxi_copy:
    ld      a, (hl+)
    ld      (de), a
    inc     de
    dec     b
    jr      nz, __divmodxi_copy
__divmodxi_quotient:
    pop     hl
    pop     bc
    bit     7, c
    ret     z
; Negate the value of B bytes at HL.
__divmodxi_neg:
    or      a
__divmodxi_negate:
    ld      a, #0
    sbc     a, (hl)
    ld      (hl+), a
    dec     b
    jr      nz, __divmodxi_negate
    ret
; HL = address, B = size: make the value positive. A = its top byte before.
__divmodxi_abs:
    push    hl
    ld      e, b
    ld      d, #0
    add     hl, de
    dec     hl
    ld      a, (hl+)
    pop     de
    bit     7, a
    ret     z
    ld      h, d
    ld      l, e
    push    af
    push    bc
    call    __divmodxi_neg
    pop     bc
    pop     af
    ret
; A:HL = BC * A. BC and DE are kept.
__divmodxi_mul:
    push    de
    ld      hl, #0
    ld      e, #8
__divmodxi_mulbit:
    add     hl, hl
    rla
    jr      nc, __divmodxi_mulnext
    add     hl, bc
    adc     a, #0
__divmodxi_mulnext:
    dec     e
    jr      nz, __divmodxi_mulbit
    pop     de
    ret
