; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___fixhfsi
    .globl  ___fixunshfsi

;===------------------------------------------------------------------------===;
;@ int32_t __fixhfsi(_Float16 a)
;@     ensures
;@         a != a ? result == 0
;@         : a > 65504 ? result == 2147483647
;@         : a < -65504 ? result == -2147483647 - 1
;@         : result == (int32_t)a;
;@
;@ uint32_t __fixunshfsi(_Float16 a)
;@     ensures
;@         a != a || a <= 0 ? result == 0
;@         : a > 65504 ? result == 4294967295u
;@         : result == (uint32_t)a;
;===------------------------------------------------------------------------===;

___fixunshfsi:
    bit     7, h
    jr      nz, __hfsi_zero     ; negative (or NaN with the sign bit): 0
    ld      a, h
    and     #0x7C
    cp      #0x7C
    jr      nz, __hfsi_fin
    ld      a, h
    and     #0x03
    or      l
    jr      nz, __hfsi_zero     ; NaN
    ld      hl, #0xFFFF         ; +inf
    ld      d, h
    ld      e, l
    ret

___fixhfsi:
    ld      a, h
    and     #0x7C
    cp      #0x7C
    jr      z, __hfsi_inf_nan
__hfsi_fin:
    rrca
    rrca                        ; A = exp
    sub     #15
    jr      c, __hfsi_zero      ; |x| < 1
    ld      b, a                ; B = exp - 15 (0..15)
    ld      a, h
    and     #0x03
    or      #0x04               ; implicit bit
    ld      d, a
    ld      e, l                ; DE = 1MM MMMMMMMM
    ld      a, b
    sub     #10
    jr      z, __hfsi_sign
    jr      c, __hfsi_rsh
    ld      b, a                ; shift left 1..5
__hfsi_lsh:
    sla     e
    rl      d
    djnz    __hfsi_lsh
    jr      __hfsi_sign
__hfsi_rsh:
    neg                         ; shift right 1..10
    cp      #8
    jr      c, __hfsi_rbits
    ld      e, d                ; a byte at once
    ld      d, #0
    sub     #8
    jr      z, __hfsi_sign
__hfsi_rbits:
    ld      b, a
__hfsi_rlp:
    srl     d
    rr      e
    djnz    __hfsi_rlp
__hfsi_sign:
    bit     7, h
    ld      hl, #0
    ret     z
    ; negate 0:DE (DE >= 1)
    xor     a
    sub     e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    dec     hl              ; HL = 0xFFFF
    ret

__hfsi_inf_nan:
    ld      a, h
    and     #0x03
    or      l
    jr      nz, __hfsi_zero     ; NaN
    bit     7, h
    jr      nz, __hfsi_ninf
    ld      hl, #0x7FFF
    ld      de, #0xFFFF
    ret
__hfsi_ninf:
    ld      hl, #0x8000
    ld      de, #0
    ret
__hfsi_zero:
    ld      hl, #0
    ld      d, h
    ld      e, l
    ret
