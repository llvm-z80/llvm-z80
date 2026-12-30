; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___unordhf2
    .globl  ___eqhf2
    .globl  ___nehf2
    .globl  ___lthf2
    .globl  ___lehf2
    .globl  ___gthf2
    .globl  ___gehf2

;===------------------------------------------------------------------------===;
;@ int16_t __unordhf2(_Float16 a, _Float16 b)
;@     ensures
;@         result == (a != a || b != b);
;@     tests
;@         prove;
;@
;@ int16_t __eqhf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;@
;@ int16_t __nehf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;@
;@ int16_t __lthf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;@
;@ int16_t __lehf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == 1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;@
;@ int16_t __gthf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == -1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;@
;@ int16_t __gehf2(_Float16 a, _Float16 b)
;@     ensures
;@         a != a || b != b ? result == -1
;@         : a < b ? result == -1
;@         : a == b ? result == 0
;@         : result == 1;
;@     tests
;@         prove;
;===------------------------------------------------------------------------===;

___unordhf2:
    call    __hf_nan
    jr      c, __hf_unord_yes
    ex      de, hl
    call    __hf_nan
    ld      de, #0
    ret     nc
__hf_unord_yes:
    ld      de, #1
    ret

___eqhf2:
___nehf2:
___lthf2:
___lehf2:
    ld      b, #1           ; result for a NaN operand
    jr      __hf_cmp
___gthf2:
___gehf2:
    ld      b, #0xFF
__hf_cmp:
    call    __hf_nan
    jr      c, __hf_ret_b
    ex      de, hl
    call    __hf_nan
    jr      c, __hf_ret_b
    ex      de, hl

    ; both zero (either sign) -> equal
    ld      a, h
    or      d
    and     #0x7F
    or      l
    or      e
    jr      z, __hf_ret_a

    ; signs differ: a < b when a is negative
    ld      a, h
    xor     d
    rla
    jr      nc, __hf_same
    ld      a, h
    rla
    sbc     a, a
    or      #1
    jr      __hf_ret_a
__hf_same:
    ; same sign: compare magnitudes, reversed when negative
    xor     a
    sbc     hl, de
    jr      z, __hf_ret_a
    sbc     a, a
    or      #1
    bit     7, d
    jr      z, __hf_ret_a
    neg
    jr      __hf_ret_a
__hf_ret_b:
    ld      a, b
__hf_ret_a:
    ld      e, a
    rla
    sbc     a, a
    ld      d, a
    ret

; CF = 1 if HL is a NaN. Uses A.
__hf_nan:
    ld      a, h
    and     #0x7F
    cp      #0x7C
    jr      z, __hf_nan_eq
    ccf                     ; above 0x7C: NaN
    ret
__hf_nan_eq:
    ld      a, l
    add     a, #0xFF        ; carry if L != 0
    ret
