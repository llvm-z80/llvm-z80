; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___divmodsi4
;===------------------------------------------------------------------------===;
;@ int32_t __divmodsi4(int32_t a, int32_t b, int32_t *rem)
;@     requires
;@         b != 0;
;@         !(a == INT32_MIN && b == -1);
;@     modifies
;@         *rem;
;@     ensures
;@         result == a / b;
;@         *rem == a % b;
;@     tests
;@         samples 10000000;
;@         example a = INT32_MIN, b = 1;
;@         example a = INT32_MIN, b = 10;
;@         example a = 7, b = INT32_MIN;
;@         example a = -7, b = 2;
;===------------------------------------------------------------------------===;
___divmodsi4:
    push    ix
    ld      ix, #0
    add     ix, sp
    ld      a, h
    push    af                          ; -1(ix): remainder sign
    xor     7(ix)
    push    af                          ; -3(ix): quotient sign
    call    __compiler_rt_divmodsi_abs
    call    __compiler_rt_udivmodsi     ; HLDE = |quotient|, IY:BC = |remainder|
    push    hl
    push    de
    push    iy
    pop     hl
    ld      d, b
    ld      e, c
    bit     7, -1(ix)
    call    nz, __compiler_rt_divmodsi_neg
    ld      b, h
    ld      c, l
    ld      l, 8(ix)
    ld      h, 9(ix)
    ld      (hl), e
    inc     hl
    ld      (hl), d
    inc     hl
    ld      (hl), c
    inc     hl
    ld      (hl), b
    pop     de
    pop     hl
    bit     7, -3(ix)
    call    nz, __compiler_rt_divmodsi_neg
    ld      sp, ix
    pop     ix
    ret
