; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___muldi3
;===------------------------------------------------------------------------===;
;@ uint64_t __muldi3(uint64_t a, uint64_t b)
;@     ensures
;@         result == a * b;
;@     tests
;@         samples 3000000;
;@         example a = ~(uint64_t)0, b = ~(uint64_t)0;
;===------------------------------------------------------------------------===;
___muldi3:
    ldhl    sp, #18         ; top word of b
    ld      bc, #0x011C     ; words in the row, offset of the word to add to
___muldi3_row:
    ld      a, (hl+)
    ld      e, a
    ld      d, (hl)
    dec     hl
    or      d
    jr      z, ___muldi3_next
    push    hl
    xor     a
    ld      (hl+), a
    ld      (hl), a
    push    bc
    push    bc
    push    de
    ldhl    sp, #12
    push    hl              ; a
    ld      d, a
    ld      e, a
___muldi3_col:
    pop     hl
    ld      a, (hl+)
    ld      c, a
    ld      a, (hl+)
    ld      b, a
    push    hl
    push    de
    or      c
    jr      nz, ___muldi3_mul
    ld      d, b
    ld      e, b
    jr      ___muldi3_add
___muldi3_mul:
    ldhl    sp, #4
    ld      a, (hl+)
    ld      e, a
    ld      d, (hl)
    call    ___umulhisi3
___muldi3_add:
    pop     hl
    add     hl, bc
    ld      b, h
    ld      c, l
    jr      nc, ___muldi3_1
    inc     de
___muldi3_1:
    ldhl    sp, #4
    ld      a, (hl)
    inc     (hl)
    inc     (hl)
    ld      l, a
    ld      h, #0
    add     hl, sp
    ld      a, (hl)
    add     a, c
    ld      (hl+), a
    ld      a, (hl)
    adc     a, b
    ld      (hl), a
    jr      nc, ___muldi3_2
    inc     de
___muldi3_2:
    ldhl    sp, #5
    dec     (hl)
    jr      nz, ___muldi3_col
    add     sp, #6
    pop     bc
    pop     hl
___muldi3_next:
    dec     hl
    dec     hl
    dec     c
    dec     c
    inc     b
    ld      a, b
    cp      #5
    jr      nz, ___muldi3_row
    ldhl    sp, #12
    ld      d, h
    ld      e, l
    ldhl    sp, #2
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a
    ld      b, #8
___muldi3_copy:
    ld      a, (de)
    inc     de
    ld      (hl+), a
    dec     b
    jr      nz, ___muldi3_copy
    pop     hl
    add     sp, #18         ; drop the arguments
    jp      (hl)
