; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___mulhi3
;===------------------------------------------------------------------------===;
;@ uint16_t __mulhi3(uint16_t a, uint16_t b)
;@     ensures
;@         result == (uint16_t)(a * b);
;@     tests
;@         exhaustive;
;===------------------------------------------------------------------------===;
___mulhi3:
#ifdef __OPTIMIZE_SIZE__
    call    ___umulhi3      ; HL = low half of the product
    ex      de, hl
    ret
#else
    ld      a, h
    or      a
    ld      a, l
    jr      z, ___mulhi3_small  ; a < 256
    ex      de, hl
    ld      a, h
    or      a
    ld      a, l
    jr      z, ___mulhi3_small  ; b < 256
    ld      c, l
    ld      a, h
    ld      hl, #0
    call    ___mulhi3_byte
    ex      de, hl              ; undo the exchange at the end of the call
    ld      a, c
    jr      ___mulhi3_byte
___mulhi3_small:
    ld      hl, #0
    ; Below 16, four steps are enough.
    cp      #16
    jr      nc, ___mulhi3_byte
    add     a, a
    add     a, a
    add     a, a
    add     a, a
    jr      ___mulhi3_low4
___mulhi3_byte:
    ; DE = HL * 256 + DE * A, one bit of A at a time from the top
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_0
    add     hl, de
___mulhi3_0:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_1
    add     hl, de
___mulhi3_1:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_2
    add     hl, de
___mulhi3_2:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_3
    add     hl, de
___mulhi3_3:
___mulhi3_low4:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_4
    add     hl, de
___mulhi3_4:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_5
    add     hl, de
___mulhi3_5:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_6
    add     hl, de
___mulhi3_6:
    add     hl, hl
    add     a, a
    jr      nc, ___mulhi3_7
    add     hl, de
___mulhi3_7:
    ex      de, hl
    ret
#endif
