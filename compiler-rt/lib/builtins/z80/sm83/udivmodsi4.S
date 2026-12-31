; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  ___udivmodsi4
    .globl  __compiler_rt_udivmodsi_store
;===------------------------------------------------------------------------===;
;@ uint32_t __udivmodsi4(uint32_t a, uint32_t b, uint32_t *rem)
;@     requires
;@         b != 0;
;@     modifies
;@         *rem;
;@     ensures
;@         result == a / b;
;@         *rem == a % b;
;@     tests
;@         samples 10000000;
;@         example a = ~(uint32_t)0, b = 1;
;@         example a = ~(uint32_t)0, b = 255;
;@         example a = ~(uint32_t)0, b = 0x80ff;
;@         example a = ~(uint32_t)0, b = 0x01000000;
;===------------------------------------------------------------------------===;
___udivmodsi4:
    push    af
    call    __compiler_rt_udivmodsi
; Store the remainder and return DE:BC.
__compiler_rt_udivmodsi_store:
    push    de
    push    bc
    ldhl    sp, #12
    ld      e, (hl)
    inc     hl
    ld      d, (hl)
    ldhl    sp, #8
    ld      a, (hl+)
    ld      (de), a
    inc     de
    ld      a, (hl+)
    ld      (de), a
    inc     de
    ld      a, (hl+)
    ld      (de), a
    inc     de
    ld      a, (hl)
    ld      (de), a
    pop     bc
    pop     de
    pop     af
    pop     hl
    add     sp, #6          ; drop b and the pointer
    jp      (hl)
