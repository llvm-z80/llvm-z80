; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivsi3
    .globl  ___umodsi3
    .globl  ___divsi3
    .globl  ___modsi3
    .globl  __compiler_rt_udivmodsi
    .globl  __compiler_rt_divmodsi_abs
    .globl  __compiler_rt_divmodsi_neg
;===------------------------------------------------------------------------===;
;@ uint32_t __udivsi3(uint32_t a, uint32_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 10000000;
;@         example a = ~(uint32_t)0, b = 1;
;@         example a = ~(uint32_t)0, b = 255;
;@         example a = ~(uint32_t)0, b = 0x80ff;
;@         example a = ~(uint32_t)0, b = 0x01000000;
;===------------------------------------------------------------------------===;
___udivsi3:
    ld      c, #0
    jr      __divmodsi
;===------------------------------------------------------------------------===;
;@ uint32_t __umodsi3(uint32_t a, uint32_t b)
;@     requires
;@         b != 0;
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 10000000;
;@         example a = ~(uint32_t)0, b = 1;
;@         example a = ~(uint32_t)0, b = 255;
;@         example a = ~(uint32_t)0, b = 0x80ff;
;@         example a = ~(uint32_t)0, b = 0x01000000;
;===------------------------------------------------------------------------===;
___umodsi3:
    ld      c, #1
    jr      __divmodsi
;===------------------------------------------------------------------------===;
;@ int32_t __divsi3(int32_t a, int32_t b)
;@     requires
;@         b != 0;
;@         !(a == INT32_MIN && b == -1);
;@     ensures
;@         result == a / b;
;@     tests
;@         samples 10000000;
;@         example a = INT32_MIN, b = 1;
;@         example a = INT32_MIN, b = 10;
;@         example a = 7, b = INT32_MIN;
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___divsi3:
    ld      c, #2
    jr      __divmodsi
;===------------------------------------------------------------------------===;
;@ int32_t __modsi3(int32_t a, int32_t b)
;@     requires
;@         b != 0;
;@         !(a == INT32_MIN && b == -1);
;@     ensures
;@         result == a % b;
;@     tests
;@         samples 10000000;
;@         example a = INT32_MIN, b = 1;
;@         example a = INT32_MIN, b = 10;
;@         example a = 7, b = INT32_MIN;
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___modsi3:
    ld      c, #3
; C = mode: bit 0 = return the remainder, bit 1 = signed.
__divmodsi:
    push    ix
    ld      ix, #0
    add     ix, sp
    bit     1, c
    jr      z, __divmodsi_go
    ld      a, h
    bit     0, c
    jr      nz, __divmodsi_sign
    xor     7(ix)
__divmodsi_sign:
    and     #0x80
    or      c
    ld      c, a            ; bit 7: negate the result
    call    __compiler_rt_divmodsi_abs
__divmodsi_go:
    push    bc
    call    __compiler_rt_udivmodsi
    pop     af              ; F = mode: carry = bit 0, S = bit 7
    jr      nc, __divmodsi_q
    push    iy
    pop     hl
    ld      d, b
    ld      e, c
__divmodsi_q:
    call    m, __compiler_rt_divmodsi_neg
    pop     ix
    ret

; Replace the dividend and the divisor with their magnitudes. Preserves C.
__compiler_rt_divmodsi_abs:
    bit     7, 7(ix)
    jr      z, __divmodsi_absn
#ifdef __OPTIMIZE_SIZE__
    push    hl
    push    ix
    pop     hl
    inc     hl
    inc     hl
    inc     hl
    inc     hl
    ld      b, #4
    xor     a
__divmodsi_absbyte:
    ld      a, #0
    sbc     a, (hl)
    ld      (hl), a
    inc     hl
    djnz    __divmodsi_absbyte
    pop     hl
#else
    xor     a
    ld      b, a
    sub     4(ix)
    ld      4(ix), a
    ld      a, b
    sbc     a, 5(ix)
    ld      5(ix), a
    ld      a, b
    sbc     a, 6(ix)
    ld      6(ix), a
    ld      a, b
    sbc     a, 7(ix)
    ld      7(ix), a
#endif
__divmodsi_absn:
    bit     7, h
    ret     z
    ; fall through

; Negate HLDE. Preserves C.
__compiler_rt_divmodsi_neg:
    xor     a
    ld      b, a
    sub     e
    ld      e, a
    ld      a, b
    sbc     a, d
    ld      d, a
    ld      a, b
    sbc     a, l
    ld      l, a
    ld      a, b
    sbc     a, h
    ld      h, a
    ret

; HL:DE = dividend, IX+4..IX+7 = divisor
; HL:DE = quotient, IY:BC = remainder
__compiler_rt_udivmodsi:
    ld      a, 6(ix)
    or      7(ix)
    jr      nz, __udivmodsi_big
    push    de
    ld      e, 4(ix)
    ld      d, 5(ix)
    call    ___udivmodhi4       ; DE = high half of the quotient, HL = remainder
    pop     bc
    push    de
    ld      e, 4(ix)
    ld      d, 5(ix)
    ld      a, h
    or      l
    jr      nz, __udivmodsi_long
    ld      h, b
    ld      l, c
    call    ___udivmodhi4
__udivmodsi_done:
    ld      b, h
    ld      c, l
    pop     hl
    ld      iy, #0
    ret
__udivmodsi_long:
    ld      a, b
    call    __udivmodsi_digit
    push    af
    ld      a, c
    call    __udivmodsi_digit
    ld      e, a
    pop     af
    ld      d, a
    jr      __udivmodsi_done
__udivmodsi_digit:
    ld      b, #8
__udivmodsi_step:
    rla
    adc     hl, hl
    jr      c, __udivmodsi_over
    sbc     hl, de
    jr      nc, __udivmodsi_next
    add     hl, de
__udivmodsi_next:
    djnz    __udivmodsi_step
    rla
    cpl
    ret
__udivmodsi_over:
    or      a
    sbc     hl, de
    or      a
    jr      __udivmodsi_next
__udivmodsi_big:
#ifdef __OPTIMIZE_SIZE__
    push    de
    pop     iy
    ld      de, #0
    ld      b, #16
#else
    ld      a, l
    sub     6(ix)
    ld      a, h
    sbc     a, 7(ix)
    jr      c, __udivmodsi_zero
    ld      b, #16
    ld      a, 7(ix)
    or      a
    jr      z, __udivmodsi_three
    ld      b, #8
    ld      a, h
    ld      h, l
    ld      l, d
    ld      d, e
    ld      e, #0
__udivmodsi_three:
    push    de
    pop     iy
    ld      d, #0
    ld      e, a
#endif
    ld      c, 4(ix)
__udivmodsi_bigstep:
    add     iy, iy
    adc     hl, hl
    rl      e
    rl      d
    ld      a, l
    sub     c
    ld      a, h
    sbc     a, 5(ix)
    ld      a, e
    sbc     a, 6(ix)
    ld      a, d
    sbc     a, 7(ix)
    jr      c, __udivmodsi_bignext
    ld      d, a
    ld      a, l
    sub     c
    ld      l, a
    ld      a, h
    sbc     a, 5(ix)
    ld      h, a
    ld      a, e
    sbc     a, 6(ix)
    ld      e, a
    inc     iy
__udivmodsi_bignext:
    djnz    __udivmodsi_bigstep
__udivmodsi_bigdone:
    ld      b, h
    ld      c, l
    push    iy
    push    de
    pop     iy
    pop     de
    ld      hl, #0
    ret
#ifndef __OPTIMIZE_SIZE__
__udivmodsi_zero:
    ex      de, hl
    ld      iy, #0
    jr      __udivmodsi_bigdone
#endif
