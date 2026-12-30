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
    bit     7, d
    jr      z, ___floatunsisf
    xor     a
    sub     c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, #0
    sbc     a, e
    ld      e, a
    sbc     a, a
    sub     d
    ld      d, a
    call    ___floatunsisf
    set     7, d
    ret
;===------------------------------------------------------------------------===;
;@ float __floatunsisf(uint32_t a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___floatunsisf:
    ld      h, b
    ld      l, c
    ld      b, #32
    ld      a, d
    or      a
    jr      nz, ___floatunsisf_bit
___floatunsisf_byte:
    ; Shift E:H:L up into A.
    ld      a, b
    sub     #8
    ld      b, a
    ret     z               ; a = 0, and so is DEBC
    ld      a, e
    ld      e, h
    ld      h, l
    ld      l, #0
    or      a
    jr      z, ___floatunsisf_byte
___floatunsisf_bit:
    ; Shift A:E:H:L left until its leading 1 falls out.
    dec     b
    add     hl, hl
    rl      e
    rla
    jr      nc, ___floatunsisf_bit
    ; Shift the exponent back in from the top.
    ld      d, a
    ld      a, b
    add     a, #127
    rra
    rr      d
    rr      e
    rr      h
    rr      l
    ld      b, e
    ld      c, h
    ld      e, d
    ld      d, a
    ; Round up if L is above 0x80, or is 0x80 and C is odd.
    ld      a, c
    rra
    ld      a, l
    adc     a, #0x7F
    ret     nc
    inc     c
    ret     nz
    inc     b
    ret     nz
    inc     de
    ret
