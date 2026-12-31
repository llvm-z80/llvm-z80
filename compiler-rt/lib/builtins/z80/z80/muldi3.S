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
    push    ix
    ld      ix, #20
    add     ix, sp          ; IX = top word of b
    ld      c, #1
___muldi3_row:
    ld      l, 0(ix)
    ld      h, 1(ix)
    ld      a, h
    or      l
    jr      z, ___muldi3_next
    push    ix
    push    bc
    ld      b, c
    xor     a
    ld      0(ix), a
    ld      1(ix), a
    ld      d, a
    ld      e, a
    ld      iy, #10
    add     iy, sp          ; IY = a
___muldi3_col:
    push    bc
    push    hl
    push    de
    ld      e, 0(iy)
    ld      d, 1(iy)
    ld      a, d
    or      e
    jr      nz, ___muldi3_mul
    ld      h, d
    ld      l, e
    jr      ___muldi3_add
___muldi3_mul:
    call    ___umulhi3
___muldi3_add:
    pop     bc
    add     hl, bc
    jr      nc, ___muldi3_1
    inc     de
___muldi3_1:
    ld      c, 0(ix)
    ld      b, 1(ix)
    add     hl, bc
    jr      nc, ___muldi3_2
    inc     de
___muldi3_2:
    ld      0(ix), l
    ld      1(ix), h
    inc     iy
    inc     iy
    inc     ix
    inc     ix
    pop     hl
    pop     bc
    djnz    ___muldi3_col
    pop     bc
    pop     ix
___muldi3_next:
    dec     ix
    dec     ix
    inc     c
    ld      a, c
    cp      #5
    jr      nz, ___muldi3_row
    ld      hl, #4
    add     hl, sp
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    ld      bc, #9
    add     hl, bc
    dec     c
    ldir
    pop     ix
    ret
