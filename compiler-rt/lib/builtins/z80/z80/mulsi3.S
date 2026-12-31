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
    ; a = HL:DE, b = the two words above the return address
    pop     iy
    pop     bc                  ; BC = low half of b
    push    de
    push    bc
    ld      a, h
    or      l
    ex      de, hl
    ld      h, b
    ld      l, c
    call    nz, ___mulhi3       ; DE = high a * low b
    pop     bc
    pop     hl
    ex      de, hl              ; DE = low half of a
    ex      (sp), hl            ; HL = high half of b
    push    de
    push    bc
    ld      a, h
    or      l
    ex      de, hl
    call    nz, ___mulhi3       ; DE = low a * high b
    pop     bc
    pop     hl
    ex      (sp), hl
    add     hl, de              ; HL = sum of the two products
    pop     de
    push    hl
    ld      h, b
    ld      l, c
    call    ___umulhi3          ; DE:HL = low a * low b
    pop     bc
    ex      de, hl
    add     hl, bc
    push    bc                  ; the caller removes b
    push    bc
    jp      (iy)
