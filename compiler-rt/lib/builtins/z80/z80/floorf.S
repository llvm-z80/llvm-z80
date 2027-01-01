; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _floorf
;===------------------------------------------------------------------------===;
;@ float floorf(float x)
;@     ensures
;@         same(result, floorf(x));
;@     tests
;@         prove unroll 9;
;===------------------------------------------------------------------------===;
_floorf:
    ld      a, l
    rlca
    ld      a, h
    rla                         ; A = exponent
    cp      #150
    ret     nc                  ; |x| >= 2^23, infinity or NaN
    sub     #127
    jr      c, __floorf_small   ; |x| < 1
#ifdef __OPTIMIZE_SIZE__
    ld      c, h            ; C = sign
    cpl
    add     a, #23          ; A = number of fraction bits - 1
    ; Move whole fraction bytes out of E. Bit 0 of E records a nonzero byte.
__floorf_byte:
    cp      #8
    jr      c, __floorf_bit
    inc     e
    dec     e
    ld      e, d
    ld      d, l
    ld      l, h
    ld      h, #0
    jr      z, __floorf_next
    set     0, e
__floorf_next:
    sub     #8
    jr      __floorf_byte
__floorf_bit:
    ld      b, a
    inc     b
    ld      a, #0xFF
__floorf_mask:
    add     a, a
    djnz    __floorf_mask
    ld      b, a                ; B = the integer bits of E
    and     e
    cp      e
    ld      e, a
    jr      z, __floorf_back    ; no fraction
    bit     7, c
    jr      z, __floorf_back    ; x > 0
    ; Step to the next integer away from zero.
    sub     b
    ld      e, a
    jr      c, __floorf_back
    inc     d
    jr      nz, __floorf_back
    inc     l
    jr      nz, __floorf_back
    inc     h
__floorf_back:
    ; Move the bytes back, filling the fraction bytes with zero.
    ld      a, h
    or      a
    ret     nz
    ld      h, l
    ld      l, d
    ld      d, e
    ld      e, a
    jr      __floorf_back
#else
    ld      c, a            ; C = number of integer bits in the mantissa
    ; The boundary between integer and fraction bits falls in a single byte.
    cpl
    and     #7
    ld      b, a                ; B = number of fraction bits in that byte
    ld      a, #0xFF
    jr      z, __floorf_sign
__floorf_mask:
    add     a, a
    djnz    __floorf_mask
__floorf_sign:
    ld      b, a                ; B = the integer bits of that byte
    bit     7, h
    jr      z, __floorf_clear   ; x > 0
    ; Carry into the integer bits if any fraction bit is set.
    bit     4, c
    jr      nz, __floorf_up_e
    bit     3, c
    jr      nz, __floorf_up_d
    ld      a, d
    or      e
    add     a, #0xFF
    ld      a, b
    cpl
    adc     a, l
    ld      l, a
    jr      c, __floorf_carry_h
    jr      __floorf_clear
__floorf_up_d:
    ld      a, e
    add     a, #0xFF
    ld      a, b
    cpl
    adc     a, d
    ld      d, a
    jr      c, __floorf_carry_l
    jr      __floorf_clear
__floorf_up_e:
    ld      a, b
    cpl
    add     a, e
    ld      e, a
    jr      nc, __floorf_clear
    inc     d
    jr      nz, __floorf_clear
__floorf_carry_l:
    inc     l
    jr      nz, __floorf_clear
__floorf_carry_h:
    inc     h
__floorf_clear:
    ; Clear the fraction bits.
    bit     4, c
    jr      nz, __floorf_clear_e
    ld      e, #0
    bit     3, c
    jr      nz, __floorf_clear_d
    ld      d, #0
    ld      a, b
    and     l
    ld      l, a
    ret
__floorf_clear_d:
    ld      a, b
    and     d
    ld      d, a
    ret
__floorf_clear_e:
    ld      a, b
    and     e
    ld      e, a
    ret
#endif
__floorf_small:
    ld      a, h
    add     a, a
    or      l
    or      d
    or      e
    ret     z               ; +0 or -0
    ld      de, #0
    bit     7, h
    ld      hl, #0xBF80
    ret     nz              ; -1 < x < 0
    ld      hl, #0
    ret
