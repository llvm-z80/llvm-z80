; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___floatsisf
    .globl  ___floatunsisf
;===------------------------------------------------------------------------===;
;@ float __floatsisf(int32_t a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___floatsisf:
    bit     7, h
    jr      z, ___floatunsisf
    xor     a
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ld      a, #0
    sbc     a, l
    ld      l, a
    sbc     a, a
    sub     h
    ld      h, a
    call    ___floatunsisf
    set     7, h
    ret
;===------------------------------------------------------------------------===;
;@ float __floatunsisf(uint32_t a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___floatunsisf:
    ld      a, h
    ld      c, l
    ex      de, hl
    ld      b, #32
    or      a
    jr      nz, ___floatunsisf_bit
___floatunsisf_byte:
    ; Shift C:H:L up into A.
    ld      a, b
    sub     #8
    ld      b, a
    ret     z               ; a = 0, and so is HLDE
    ld      a, c
    ld      c, h
    ld      h, l
    ld      l, #0
    or      a
    jr      z, ___floatunsisf_byte
___floatunsisf_bit:
    ; Shift A:C:H:L left until its leading 1 falls out.
    dec     b
    add     hl, hl
    rl      c
    rla
    jp      nc, ___floatunsisf_bit
    ; Shift the exponent back in from the top.
    ld      e, a
    ld      a, b
    add     a, #127
    rra
    rr      e
    rr      c
    rr      h
    rr      l
    ld      b, l
    ld      d, c
    ld      l, e
    ld      e, h
    ld      h, a
    ; Round up if B is above 0x80, or is 0x80 and E is odd.
    ld      a, e
    rra
    ld      a, b
    adc     a, #0x7F
    ret     nc
    inc     e
    ret     nz
    inc     d
    ret     nz
    inc     hl
    ret
