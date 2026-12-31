; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
; B = size, C = mode: bit 0 = remainder, bit 1 = signed
; stack = result pointer, dividend, divisor
__divmodxi:
    push    ix
    ld      ix, #0
    add     ix, sp
    push    bc              ; -1(ix) = size, -2(ix) = mode
    ld      a, c
    bit     1, c
    jr      z, __divmodxi_unsigned
    ld      hl, #8
    add     hl, sp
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
    ld      -2(ix), a
    ld      l, 4(ix)
    ld      h, 5(ix)
    push    hl              ; -4(ix) = result
    ld      hl, #10
    add     hl, sp
    ld      d, h
    ld      e, l
    dec     de
    dec     de
    ld      c, b
    ld      b, #0
    ldir
    xor     a
    ld      (de), a
    inc     de
    ld      (de), a
    push    hl              ; -6(ix) = divisor
    ld      c, -1(ix)
    add     hl, bc
    ld      b, c
    dec     b
__divmodxi_scan:
    dec     hl
    or      (hl)
    jr      nz, __divmodxi_found
    djnz    __divmodxi_scan
__divmodxi_found:
    ld      d, (hl)
    dec     hl
    ld      e, (hl)
    push    de              ; -8(ix) = top of the divisor
    ld      l, -4(ix)
    ld      h, -3(ix)
    ld      e, c
    ld      d, #0
    add     hl, de
    ld      a, c
    sub     b
    ld      c, a
    push    bc              ; -9(ix) = divisor size - 1, -10(ix) = count
    ld      a, b
    cp      #1              ; carry if the divisor is one byte
    inc     b
    jr      __divmodxi_filled
__divmodxi_fill:
    dec     hl
    ld      (hl), d
__divmodxi_filled:
    djnz    __divmodxi_fill
    ld      c, -6(ix)
    ld      b, -5(ix)
    dec     bc
    jr      c, __divmodxi_digit
    dec     bc
__divmodxi_digit:
    ld      a, (bc)
    ld      d, a
    dec     bc
    ld      a, (bc)
    ld      e, a
    or      d
    jr      nz, __divmodxi_go
    or      -7(ix)
    ld      a, d
    jp      nz, __divmodxi_zero
__divmodxi_go:
    push    hl
    push    bc
    dec     bc
    ld      a, (bc)
    ld      c, a
    ex      de, hl
    ld      e, -8(ix)
    ld      d, -7(ix)
    ld      a, h
    or      a
    jr      nz, __divmodxi_est
    ld      a, c
    sub     e
    ld      a, l
    sbc     a, d
    jr      nc, __divmodxi_est
    ld      a, h
    jp      __divmodxi_store
__divmodxi_over:
    or      a
    sbc     hl, de
    or      a
    jr      __divmodxi_next
__divmodxi_est:
    sbc     hl, de
    ld      a, #255
    jr      nc, __divmodxi_have
    add     hl, de
    ld      a, c
    ld      b, #8
__divmodxi_step:
    rla
    adc     hl, hl
    jr      c, __divmodxi_over
    sbc     hl, de
    jr      nc, __divmodxi_next
    add     hl, de
__divmodxi_next:
    djnz    __divmodxi_step
    rla
    cpl
__divmodxi_have:
    ld      c, a
    ld      a, -9(ix)
    cp      #2
    jr      nc, __divmodxi_mulsub
    pop     de
    push    de
    ex      de, hl
    inc     hl
    ld      (hl), #0
    dec     hl
    ld      (hl), d
    dec     hl
    ld      (hl), e
    jr      __divmodxi_corrected
__divmodxi_mulsub:
    pop     hl
    push    hl
    ld      e, a
    ld      d, #0
    sbc     hl, de
    push    ix
    push    hl
    push    hl
    pop     iy
    add     a, #2
    rra
    ld      b, a
    push    bc
    ld      l, -6(ix)
    ld      h, -5(ix)
    push    hl
    pop     ix
    push    de
__divmodxi_word:
    ld      e, 0(ix)
    ld      d, 1(ix)
    ld      a, c
    call    __divmodxi_mul
    pop     de
    ld      e, d
    ld      d, #0
    add     hl, de
    adc     a, d
    ld      d, a
    ld      a, 0(iy)
    sub     l
    ld      0(iy), a
    ld      a, 1(iy)
    sbc     a, h
    ld      1(iy), a
    jr      nc, __divmodxi_nc
    inc     d
__divmodxi_nc:
    push    de
    inc     ix
    inc     ix
    inc     iy
    inc     iy
    djnz    __divmodxi_word
    pop     de
    ld      a, 0(iy)
    ld      0(iy), b
    sub     d
    pop     bc
    pop     hl
    pop     ix
    jr      nc, __divmodxi_corrected
    ; The digit was one too large.
    dec     c
    ld      e, -6(ix)
    ld      d, -5(ix)
    sla     b
__divmodxi_add:
    ld      a, (de)
    adc     a, (hl)
    ld      (hl), a
    inc     hl
    inc     de
    djnz    __divmodxi_add
__divmodxi_corrected:
    ld      a, c
__divmodxi_store:
    pop     bc
    pop     hl
__divmodxi_zero:
    dec     hl
    ld      (hl), a
    dec     -10(ix)
    jp      nz, __divmodxi_digit
    bit     0, -2(ix)
    jr      z, __divmodxi_quotient
    ex      de, hl
    ld      hl, #14
    add     hl, sp
    ld      c, -1(ix)
    ld      b, #0
    ldir
__divmodxi_quotient:
    bit     7, -2(ix)
    jr      z, __divmodxi_done
    ld      l, -4(ix)
    ld      h, -3(ix)
    ld      b, -1(ix)
    call    __divmodxi_neg
__divmodxi_done:
    ld      sp, ix
    pop     ix
    ret
; HL = address, B = size: make the value positive. A = its top byte before.
__divmodxi_abs:
    ld      e, b
    ld      d, #0
    add     hl, de
    dec     hl
    ld      a, (hl)
    inc     hl
    bit     7, a
    ret     z
    sbc     hl, de
    push    af
    call    __divmodxi_neg
    pop     af
    ld      b, e
    ret
__divmodxi_neg:
    or      a
__divmodxi_negate:
    ld      a, #0
    sbc     a, (hl)
    ld      (hl), a
    inc     hl
    djnz    __divmodxi_negate
    ret
; A:HL = DE * A. BC and DE are kept.
__divmodxi_mul:
    push    bc
    ld      hl, #0
    ld      b, #8
__divmodxi_mulbit:
    add     hl, hl
    rla
    jr      nc, __divmodxi_mulnext
    add     hl, de
    adc     a, #0
__divmodxi_mulnext:
    djnz    __divmodxi_mulbit
    pop     bc
    ret
