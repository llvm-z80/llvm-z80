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
    ld      b, a
    push    bc              ; sign, size
    jr      z, __floatxisf_scan
    push    hl
    ldhl    sp, #6
    ld      b, c
    xor     a
__floatxisf_negate:
    ld      a, #0
    sbc     a, (hl)
    ld      (hl+), a
    dec     b
    jr      nz, __floatxisf_negate
    pop     hl
__floatxisf_scan:
    ld      a, (hl-)
    or      a
    jr      nz, __floatxisf_found
    dec     c
    jr      nz, __floatxisf_scan
__floatxisf_found:
    ld      a, c
    ldhl    sp, #4
    ld      e, #0
    sub     #4
    jr      z, __floatxisf_load
    jr      c, __floatxisf_load
    ld      e, a
    ld      b, a
    xor     a
__floatxisf_sticky:
    or      (hl)
    inc     hl
    dec     b
    jr      nz, __floatxisf_sticky
    or      a
__floatxisf_load:
    push    de              ; E = bytes below the top 4 bytes
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    inc     hl
    ld      e, (hl)
    inc     hl
    ld      d, (hl)         ; DE:BC = top 4 bytes, A = the bits below
    jr      z, __floatxisf_exact
    jr      c, __floatxisf_exact
    ld      a, d
    dec     a
    jr      z, __floatxisf_guard
    set     0, c
    jr      __floatxisf_exact
__floatxisf_guard:
    ; Bit 0 is the guard bit. Round up if it is set.
    bit     0, c
    jr      z, __floatxisf_exact
    inc     c
    jr      nz, __floatxisf_exact
    inc     b
    jr      nz, __floatxisf_exact
    inc     de
__floatxisf_exact:
    call    ___floatunsisf
    pop     hl
    ld      a, l
    add     a, a
    add     a, a
    add     a, d
    pop     hl
    or      h
    ld      d, a
    ld      a, l
    pop     hl
    add     sp, #8
    cp      #8
    jr      z, __floatxisf_done
    add     sp, #8
__floatxisf_done:
    jp      (hl)
