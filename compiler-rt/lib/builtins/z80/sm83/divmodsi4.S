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
    ldhl    sp, #5
    ld      a, (hl)
    xor     d
    ld      l, a
    ld      a, d
    add     a, a
    ld      a, l
    push    af              ; bit 7 = sign of the quotient, carry = of the remainder
    call    __compiler_rt_divmodsi_abs
    call    __compiler_rt_udivmodsi
    pop     af
    push    af
    call    c, __compiler_rt_divmodsi_neg_slot
    pop     af
    push    af
    add     a, a
    call    c, __compiler_rt_divmodsi_neg
    jp      __compiler_rt_udivmodsi_store
