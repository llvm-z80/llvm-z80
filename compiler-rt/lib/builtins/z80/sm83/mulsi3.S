; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___mulsi3
;===------------------------------------------------------------------------===;
;@ uint32_t __mulsi3(uint32_t a, uint32_t b)
;@     ensures
;@         result == a * b;
;@     tests
;@         samples 10000000;
;@         example a = ~(uint32_t)0, b = ~(uint32_t)0;
;===------------------------------------------------------------------------===;
___mulsi3:
    push    bc
    ld      b, d
    ld      c, e
    ldhl    sp, #4
    ld      e, (hl)
    inc     hl
    ld      d, (hl)             ; DE = low half of b
    ld      a, b
    or      c
    call    nz, ___mulhi3       ; BC = high a * low b
    pop     de
    push    de
    push    bc
    ldhl    sp, #8
    ld      c, (hl)
    inc     hl
    ld      b, (hl)             ; BC = high half of b
    ld      a, b
    or      c
    call    nz, ___mulhi3       ; BC = low a * high b
    pop     hl
    add     hl, bc              ; HL = sum of the two products
    pop     de
    push    hl
    ldhl    sp, #4
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    call    ___umulhisi3        ; DE:BC = low a * low b
    pop     hl
    add     hl, de
    ld      d, h
    ld      e, l
    pop     hl
    add     sp, #4              ; drop b
    jp      (hl)
