; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___floatsihf
    .globl  ___floatunsihf

;===------------------------------------------------------------------------===;
;@ _Float16 __floatsihf(int32_t a)
;@     ensures
;@         same(result, (_Float16)a);
;@     tests
;@         prove unroll 7;
;@
;@ _Float16 __floatunsihf(uint32_t a)
;@     ensures
;@         same(result, (_Float16)a);
;@     tests
;@         prove unroll 7;
;===------------------------------------------------------------------------===;

___floatunsihf:
    ld      c, #0           ; C = sign
    jr      __ihf_mag

___floatsihf:
    ld      c, #0
    bit     7, h
    jr      z, __ihf_mag
    xor     a                   ; HLDE = -HLDE
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ld      a, #0
    sbc     a, l
    ld      l, a
    ld      a, #0
    sbc     a, h
    ld      h, a
    ld      c, #0x80
__ihf_mag:
    ld      a, h
    or      l
    jr      nz, __ihf_inf
    ld      a, d
    or      e
    ret     z                   ; 0 -> +0.0 (DE = 0)
    ld      b, #29              ; exponent field - 1 for bit 15
    ld      a, d
    or      a
    jr      nz, __ihf_norm
    ld      d, e                ; below 256: shift a byte at once
    ld      e, a
    ld      b, #21
__ihf_norm:
    bit     7, d
    jr      nz, __ihf_pack
    dec     b
    sla     e
    rl      d
    jr      __ihf_norm
__ihf_pack:
    xor     a                   ; A:D = DE >> 5, top 5 bits of E = rounding
    sla     e
    rl      d
    rla
    sla     e
    rl      d
    rla
    sla     e
    rl      d
    rla
    ld      l, d
    ld      h, a                ; HL = 1MM MMMMMMMM (bit 10 adds 1 to the exponent)
    ld      a, b
    add     a, a
    add     a, a
    add     a, h
    ld      h, a                ; HL += exponent << 10
    bit     7, e
    jr      z, __ihf_sign       ; below half: truncate
    ld      a, e
    and     #0x78
    jr      nz, __ihf_up        ; above half
    bit     0, l
    jr      z, __ihf_sign       ; tie, already even
__ihf_up:
    inc     hl
__ihf_sign:
    ld      a, h
    or      c
    ld      d, a
    ld      e, l
    ret

__ihf_inf:
    ld      a, #0x7C
    or      c
    ld      d, a
    ld      e, #0
    ret
