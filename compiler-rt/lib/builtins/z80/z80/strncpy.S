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
    pop     iy                  ; IY = return address
    pop     bc                  ; BC = n
    push    hl
    ex      de, hl              ; HL = src, DE = dst
    ld      a, b
    or      c
    jr      z, __strncpy_done   ; n = 0
    xor     a
__strncpy_loop:
    cp      (hl)
    ldi                         ; LDI keeps Z and clears P/V at the end
    jr      z, __strncpy_pad
    jp      pe, __strncpy_loop
__strncpy_done:
    pop     de                  ; DE = dst
    jp      (iy)
__strncpy_pad:
    jp      po, __strncpy_done
    ; Copy the terminator over the rest of dst.
    ld      h, d
    ld      l, e
    dec     hl
    ldir
    pop     de              ; DE = dst
    jp      (iy)
