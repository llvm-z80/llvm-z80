; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_memmove
;===------------------------------------------------------------------------===;
;@ void __reg_memmove(uint8_t *dst __reg(DE), const uint8_t *src __reg(BC), uint16_t n __reg(HL))
;@     modifies
;@         dst[0 .. n];
;@     ensures
;@         forall(i, 0, n, dst[i] == old(src[i]));
;@     tests
;@         samples 1000000;
;@         n in 0 .. 600;
;===------------------------------------------------------------------------===;
___reg_memmove:
    ld      a, e
    sub     c
    ld      a, d
    sbc     a, b
    jp      c, ___reg_memcpy    ; dst < src copies upward
    ; Copy downward from the last byte of each region.
    push    hl
    ld      h, b
    ld      l, c            ; HL = src
    pop     bc              ; BC = n
    add     hl, bc
    dec     hl              ; HL = src + n - 1
    push    hl
    ld      h, d
    ld      l, e
    add     hl, bc
    dec     hl              ; HL = dst + n - 1
    pop     de              ; DE = src + n - 1
    srl     b
    rr      c
    inc     b
    inc     c
    jr      c, ___reg_memmove_half
    jr      ___reg_memmove_next
___reg_memmove_loop:
    ld      a, (de)
    dec     de
    ld      (hl-), a
___reg_memmove_half:
    ld      a, (de)
    dec     de
    ld      (hl-), a
___reg_memmove_next:
    dec     c
    jr      nz, ___reg_memmove_loop
    dec     b
    jr      nz, ___reg_memmove_loop
    ret
