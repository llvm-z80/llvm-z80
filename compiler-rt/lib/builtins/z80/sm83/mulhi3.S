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
    jp      ___umulhisi3        ; BC = low half of the product
#else
    ld      hl, #0          ; result
    ld      a, d
    or      a
    jr      nz, ___mulhi3_a_big
    ld      a, e            ; a < 256: multiply b by a instead
    ld      d, b
    ld      e, c
___mulhi3_small:
    cp      #16
    jr      nc, ___mulhi3_byte
    swap    a               ; below 16, so four steps are enough
    jr      ___mulhi3_low4
___mulhi3_a_big:
    ld      a, c
    inc     b
    dec     b
    jr      z, ___mulhi3_small
    push    af              ; low byte of b
    ld      a, b
    call    ___mulhi3_byte
    pop     af
___mulhi3_byte:
    ; HL = HL * 256 + DE * A, one bit of A at a time from the top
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
    ld      b, h
    ld      c, l
    ret
#endif
