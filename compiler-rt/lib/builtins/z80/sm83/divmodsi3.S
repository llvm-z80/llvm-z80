; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivsi3
    .globl  ___umodsi3
    .globl  ___divsi3
    .globl  ___modsi3
    .globl  __compiler_rt_udivmodsi
    .globl  __compiler_rt_divmodsi_abs
    .globl  __compiler_rt_divmodsi_neg
    .globl  __compiler_rt_divmodsi_neg_slot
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
    push    af
    call    __compiler_rt_udivmodsi
    pop     af
    pop     hl
    add     sp, #4          ; drop b
    jp      (hl)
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
    push    af
    call    __compiler_rt_udivmodsi
    pop     af
    pop     hl
    pop     bc
    pop     de
    jp      (hl)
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
    ldhl    sp, #5
    ld      a, (hl)
    xor     d
    push    af              ; bit 7 = sign of the quotient
    call    __compiler_rt_divmodsi_abs
    call    __compiler_rt_udivmodsi
    pop     af
    add     a, a
    call    c, __compiler_rt_divmodsi_neg
    pop     hl
    add     sp, #4          ; drop b
    jp      (hl)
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
    ld      a, d
    push    af              ; bit 7 = sign of the remainder
    call    __compiler_rt_divmodsi_abs
    call    __compiler_rt_udivmodsi
    pop     af
    pop     hl
    pop     bc
    pop     de
    push    hl
    add     a, a
    ret     nc
; DE:BC = -DE:BC
__compiler_rt_divmodsi_neg:
    xor     a
    sub     c
    ld      c, a
    ld      a, #0
    sbc     a, b
    ld      b, a
    ld      a, #0
    sbc     a, e
    ld      e, a
    ld      a, #0
    sbc     a, d
    ld      d, a
    ret
; Make a and b positive.
__compiler_rt_divmodsi_abs:
    bit     7, d
    call    nz, __compiler_rt_divmodsi_neg
    ldhl    sp, #9
    bit     7, (hl)
    ret     z
; Negate the stack slot of b.
__compiler_rt_divmodsi_neg_slot:
    ldhl    sp, #6
    xor     a
    sub     (hl)
    ld      (hl+), a
    ld      a, #0
    sbc     a, (hl)
    ld      (hl+), a
    ld      a, #0
    sbc     a, (hl)
    ld      (hl+), a
    ld      a, #0
    sbc     a, (hl)
    ld      (hl), a
    ret
; DE:BC = a, SP+6 = b
; DE:BC = quotient, SP+6 = remainder
__compiler_rt_udivmodsi:
    ldhl    sp, #8
    ld      a, (hl+)
    or      (hl)
    jr      nz, __udivmodsi_big
    push    bc
    ldhl    sp, #8
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    call    ___udivmodhi4       ; BC = high half of the quotient, DE = remainder
    push    bc
    ldhl    sp, #10
    ld      c, (hl)
    inc     hl
    ld      b, (hl)
    ld      a, d
    or      e
    jr      z, __udivmodsi_short
    ldhl    sp, #3
    ld      l, (hl)
    ld      h, e
    call    __udivmodsi_digit
    ld      e, h
    ld      a, l
    ldhl    sp, #3
    ld      (hl-), a
    ld      l, (hl)
    ld      h, e
    call    __udivmodsi_digit
    ld      e, h
    ld      c, l
    pop     hl
    pop     af
    ld      b, a
    push    hl
    jr      __udivmodsi_done
__udivmodsi_short:
    pop     hl
    pop     de
    push    hl
    call    ___udivmodhi4
__udivmodsi_done:
    ldhl    sp, #8
    ld      a, e
    ld      (hl+), a
    ld      (hl), d
    pop     de
    ret
; D:H = remainder, L = next byte of the dividend, then of the quotient
__udivmodsi_digit:
    ld      e, #8
__udivmodsi_step:
    add     hl, hl
    rl      d
    jr      c, __udivmodsi_over
    ld      a, h
    sub     c
    ld      a, d
    sbc     a, b
    jr      c, __udivmodsi_next
__udivmodsi_over:
    ld      a, h
    sub     c
    ld      h, a
    ld      a, d
    sbc     a, b
    ld      d, a
    inc     l
__udivmodsi_next:
    dec     e
    jr      nz, __udivmodsi_step
    ret
__udivmodsi_big:
#ifdef __OPTIMIZE_SIZE__
    push    bc
    ld      b, d
    ld      c, e
    ld      de, #0
    ld      a, #16
    push    af
#else
    ldhl    sp, #8
    ld      a, e
    sub     (hl)
    inc     hl
    ld      a, d
    sbc     a, (hl)
    ld      a, (hl)
    ld      hl, #0
    push    hl
    jr      c, __udivmodsi_bigdone
    pop     hl
    push    bc
    ld      b, d
    ld      c, e
    ld      d, h
    ld      e, h
    or      a
    ld      a, #16
    jr      z, __udivmodsi_three
    ; The quotient is below 256, so skip 8 steps.
    pop     hl
    ld      e, b
    ld      b, c
    ld      c, h
    ld      h, l
    ld      l, d
    push    hl
    ld      a, #8
__udivmodsi_three:
    push    af
#endif
__udivmodsi_bigstep:
    ldhl    sp, #2
    sla     (hl)
    inc     hl
    rl      (hl)
    rl      c
    rl      b
    rl      e
    rl      d
    ldhl    sp, #10
    ld      a, c
    sub     (hl)
    inc     hl
    ld      a, b
    sbc     a, (hl)
    inc     hl
    ld      a, e
    sbc     a, (hl)
    inc     hl
    ld      a, d
    sbc     a, (hl)
    jr      c, __udivmodsi_bignext
    ld      d, a
    ldhl    sp, #10
    ld      a, c
    sub     (hl)
    ld      c, a
    inc     hl
    ld      a, b
    sbc     a, (hl)
    ld      b, a
    inc     hl
    ld      a, e
    sbc     a, (hl)
    ld      e, a
    ldhl    sp, #2
    inc     (hl)
__udivmodsi_bignext:
    ldhl    sp, #1
    dec     (hl)
    jr      nz, __udivmodsi_bigstep
    pop     af
__udivmodsi_bigdone:
    ldhl    sp, #8
    ld      a, c
    ld      (hl+), a
    ld      a, b
    ld      (hl+), a
    ld      a, e
    ld      (hl+), a
    ld      (hl), d
    pop     bc
    ld      de, #0
    ret
