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
    ld      a, e
    rlca
    ld      a, d
    rla                         ; A = exponent
    cp      #150
    ret     nc                  ; |x| >= 2^23, infinity or NaN
    sub     #127
    jr      c, __floorf_small   ; |x| < 1
#ifdef __OPTIMIZE_SIZE__
    ld      h, d            ; H = sign
    cpl
    add     a, #23          ; A = number of fraction bits - 1
    ; Move whole fraction bytes out of C. Bit 0 of C records a nonzero byte.
__floorf_byte:
    cp      #8
    jr      c, __floorf_bit
    inc     c
    dec     c
    ld      c, b
    ld      b, e
    ld      e, d
    ld      d, #0
    jr      z, __floorf_next
    set     0, c
__floorf_next:
    sub     #8
    jr      __floorf_byte
__floorf_bit:
    ld      l, a
    inc     l
    ld      a, #0xFF
__floorf_mask:
    add     a, a
    dec     l
    jr      nz, __floorf_mask
    ld      l, a                ; L = the integer bits of C
    and     c
    cp      c
    ld      c, a
    jr      z, __floorf_back    ; no fraction
    bit     7, h
    jr      z, __floorf_back    ; x > 0
    ; Step to the next integer away from zero.
    sub     l
    ld      c, a
    jr      c, __floorf_back
    inc     b
    jr      nz, __floorf_back
    inc     e
    jr      nz, __floorf_back
    inc     d
__floorf_back:
    ; Move the bytes back, filling the fraction bytes with zero.
    ld      a, d
    or      a
    ret     nz
    ld      d, e
    ld      e, b
    ld      b, c
    ld      c, a
    jr      __floorf_back
#else
    ld      h, a            ; H = number of integer bits in the mantissa
    ; The boundary between integer and fraction bits falls in a single byte.
    cpl
    and     #7
    ld      l, a                ; L = number of fraction bits in that byte
    ld      a, #0xFF
    jr      z, __floorf_sign
__floorf_mask:
    add     a, a
    dec     l
    jr      nz, __floorf_mask
__floorf_sign:
    ld      l, a                ; L = the integer bits of that byte
    bit     7, d
    jr      z, __floorf_clear   ; x > 0
    ; Carry into the integer bits if any fraction bit is set.
    bit     4, h
    jr      nz, __floorf_up_c
    bit     3, h
    jr      nz, __floorf_up_b
    ld      a, b
    or      c
    add     a, #0xFF
    ld      a, l
    cpl
    adc     a, e
    ld      e, a
    jr      c, __floorf_carry_d
    jr      __floorf_clear
__floorf_up_b:
    ld      a, c
    add     a, #0xFF
    ld      a, l
    cpl
    adc     a, b
    ld      b, a
    jr      c, __floorf_carry_e
    jr      __floorf_clear
__floorf_up_c:
    ld      a, l
    cpl
    add     a, c
    ld      c, a
    jr      nc, __floorf_clear
    inc     b
    jr      nz, __floorf_clear
__floorf_carry_e:
    inc     e
    jr      nz, __floorf_clear
__floorf_carry_d:
    inc     d
__floorf_clear:
    ; Clear the fraction bits.
    bit     4, h
    jr      nz, __floorf_clear_c
    ld      c, #0
    bit     3, h
    jr      nz, __floorf_clear_b
    ld      b, #0
    ld      a, l
    and     e
    ld      e, a
    ret
__floorf_clear_b:
    ld      a, l
    and     b
    ld      b, a
    ret
__floorf_clear_c:
    ld      a, l
    and     c
    ld      c, a
    ret
#endif
__floorf_small:
    ld      a, d
    add     a, a
    or      e
    or      b
    or      c
    ret     z               ; +0 or -0
    ld      bc, #0
    bit     7, d
    ld      de, #0xBF80
    ret     nz              ; -1 < x < 0
    ld      de, #0
    ret
