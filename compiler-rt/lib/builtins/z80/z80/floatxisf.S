; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___floatdisf
    .globl  ___floattisf
    .globl  ___floatundisf
    .globl  ___floatuntisf
;===------------------------------------------------------------------------===;
;@ float __floatdisf(int64_t a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         samples 10000000;
;@         example a = 0;
;@         example a = (int64_t)0x1000001 << 32;
;@         example a = ((int64_t)0x1000001 << 32) + 1;
;@         example a = (int64_t)0x2000002 << 32;
;@         example a = ((int64_t)0x2000002 << 32) + 1;
;@         example a = INT64_MIN;
;===------------------------------------------------------------------------===;
___floatdisf:
    ld      bc, #0x8008
    jr      __floatxisf
;===------------------------------------------------------------------------===;
;@ float __floattisf(__int128 a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         samples 10000000;
;@         example a = 0;
;@         example a = (__int128)0x1000001 << 32;
;@         example a = ((__int128)0x1000001 << 32) + 1;
;@         example a = (__int128)0x2000002 << 32;
;@         example a = ((__int128)0x2000002 << 32) + 1;
;@         example a = ((__int128)1 << 127);
;===------------------------------------------------------------------------===;
___floattisf:
    ld      bc, #0x8010
    jr      __floatxisf
;===------------------------------------------------------------------------===;
;@ float __floatundisf(uint64_t a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         samples 10000000;
;@         example a = 0;
;@         example a = (uint64_t)0x1000001 << 32;
;@         example a = ((uint64_t)0x1000001 << 32) + 1;
;@         example a = (uint64_t)0x2000002 << 32;
;@         example a = ((uint64_t)0x2000002 << 32) + 1;
;@         example a = ~(uint64_t)0;
;===------------------------------------------------------------------------===;
___floatundisf:
    ld      bc, #0x0008
    jr      __floatxisf
;===------------------------------------------------------------------------===;
;@ float __floatuntisf(unsigned __int128 a)
;@     ensures
;@         same(result, (float)a);
;@     tests
;@         samples 10000000;
;@         example a = 0;
;@         example a = (unsigned __int128)0x1000001 << 32;
;@         example a = ((unsigned __int128)0x1000001 << 32) + 1;
;@         example a = (unsigned __int128)0x2000002 << 32;
;@         example a = ((unsigned __int128)0x2000002 << 32) + 1;
;@         example a = ~(unsigned __int128)0;
;===------------------------------------------------------------------------===;
___floatuntisf:
    ld      bc, #0x0010
; B = 0x80 if signed, C = size
__floatxisf:
    ld      h, #0
    ld      l, c
    inc     hl
    add     hl, sp          ; HL = top byte
    ld      a, (hl)
    and     b
    push    af
    jr      z, __floatxisf_scan
    push    hl
    ld      hl, #6
    add     hl, sp
    ld      b, c
__floatxisf_negate:
    ld      a, #0
    sbc     a, (hl)
    ld      (hl), a
    inc     hl
    djnz    __floatxisf_negate
    pop     hl
__floatxisf_scan:
    ld      a, (hl)
    or      a
    jr      nz, __floatxisf_found
    dec     hl
    dec     c
    jr      nz, __floatxisf_scan
__floatxisf_found:
    ld      a, c
    sub     #4
    jr      z, __floatxisf_small
    jr      nc, __floatxisf_large
__floatxisf_small:
    ld      hl, #4
    add     hl, sp
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    inc     hl
    ld      a, (hl)
    inc     hl
    ld      h, (hl)
    ld      l, a
    call    ___floatunsisf
    jr      __floatxisf_sign
__floatxisf_large:
    ld      c, a
    ld      b, a
    ld      d, (hl)
    dec     hl
    ld      e, (hl)
    dec     hl
    push    de
    ld      d, (hl)
    dec     hl
    ld      e, (hl)
    xor     a
__floatxisf_sticky:
    dec     hl
    or      (hl)
    djnz    __floatxisf_sticky
    pop     hl              ; HL:DE = top 4 bytes, A = the bits below
    jr      z, __floatxisf_exact
    ld      a, h
    dec     a
    jr      z, __floatxisf_guard
    set     0, e
    jr      __floatxisf_exact
__floatxisf_guard:
    ; Bit 0 is the guard bit. Round up if it is set.
    bit     0, e
    jr      z, __floatxisf_exact
    inc     e
    jr      nz, __floatxisf_exact
    inc     d
    jr      nz, __floatxisf_exact
    inc     hl
__floatxisf_exact:
    push    bc
    call    ___floatunsisf
    pop     bc
    ld      a, c
    add     a, a
    add     a, a
    add     a, h
    ld      h, a
__floatxisf_sign:
    pop     af
    or      h
    ld      h, a
    ret
