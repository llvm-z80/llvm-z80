; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  _strncpy
;===------------------------------------------------------------------------===;
;@ uint8_t *strncpy(uint8_t *dst, const uint8_t *src, uint16_t n)
;@     requires
;@         dst + n <= src || src + n <= dst
;@         || src + strlen((const char *)src) < dst;
;@     modifies
;@         dst[0 .. n];
;@     ensures
;@         result == dst;
;@         forall(i, 0, n, dst[i] == old(i < strlen((const char *)src) ? src[i] : 0));
;@     tests
;@         samples 1000000;
;@         src in string(0 .. 300);
;@         n in 0 .. 600;
;===------------------------------------------------------------------------===;
_strncpy:
    push    de
    ldhl    sp, #4
    ld      a, (hl+)
    ld      h, (hl)
    ld      l, a            ; HL = n
    inc     l
    inc     h
    jr      __strncpy_next
__strncpy_loop:
    ld      a, (bc)
    ld      (de), a
    inc     de
    or      a
    jr      z, __strncpy_pad_next
    inc     bc
__strncpy_next:
    dec     l
    jr      nz, __strncpy_loop
    dec     h
    jr      nz, __strncpy_loop
    jr      __strncpy_done
__strncpy_pad:
    ld      (de), a
    inc     de
__strncpy_pad_next:
    dec     l
    jr      nz, __strncpy_pad
    dec     h
    jr      nz, __strncpy_pad
__strncpy_done:
    pop     bc              ; BC = dst
    pop     hl              ; HL = return address
    pop     af              ; n
    jp      (hl)
