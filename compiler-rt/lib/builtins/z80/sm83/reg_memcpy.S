; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_memcpy
;===------------------------------------------------------------------------===;
;@ void __reg_memcpy(uint8_t *dst __reg(DE), const uint8_t *src __reg(BC), uint16_t n __reg(HL))
;@     requires
;@         dst + n <= src || src + n <= dst;
;@     modifies
;@         dst[0 .. n];
;@     ensures
;@         forall(i, 0, n, dst[i] == old(src[i]));
;@     tests
;@         samples 1000000;
;@         n in 0 .. 600;
;===------------------------------------------------------------------------===;
___reg_memcpy:
    push    bc
    ld      b, h
    ld      c, l            ; BC = n
    pop     hl              ; HL = src
    srl     b
    rr      c
    inc     b
    inc     c
    jr      c, ___reg_memcpy_half
    jr      ___reg_memcpy_next
___reg_memcpy_loop:
    ld      a, (hl+)
    ld      (de), a
    inc     de
___reg_memcpy_half:
    ld      a, (hl+)
    ld      (de), a
    inc     de
___reg_memcpy_next:
    dec     c
    jr      nz, ___reg_memcpy_loop
    dec     b
    jr      nz, ___reg_memcpy_loop
    ret
