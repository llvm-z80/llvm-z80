; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___reg_memset
;===------------------------------------------------------------------------===;
;@ void __reg_memset(uint8_t *dst __reg(DE), uint16_t c __reg(BC), uint16_t n __reg(HL))
;@     modifies
;@         dst[0 .. n];
;@     ensures
;@         forall(i, 0, n, dst[i] == (uint8_t)c);
;@     tests
;@         samples 1000000;
;@         n in 0 .. 1200;
;===------------------------------------------------------------------------===;
___reg_memset:
    ld      a, c
    ld      b, h
    ld      c, l            ; BC = n
    ld      h, d
    ld      l, e            ; HL = dst
    srl     b
    rr      c
    jr      nc, ___reg_memset_even1
    ld      (hl+), a
___reg_memset_even1:
    srl     b
    rr      c
    inc     b
    inc     c
    jr      c, ___reg_memset_half
    jr      ___reg_memset_next
___reg_memset_loop:
    ld      (hl+), a
    ld      (hl+), a
___reg_memset_half:
    ld      (hl+), a
    ld      (hl+), a
___reg_memset_next:
    dec     c
    jr      nz, ___reg_memset_loop
    dec     b
    jr      nz, ___reg_memset_loop
    ret
