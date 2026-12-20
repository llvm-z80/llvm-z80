// RUN: rm -rf %t && split-file %s %t
// RUN: %{sdcc} --std-c23 -c %t/sdcc.c -o %t/sdcc.rel
// RUN: %cc -std=c23 %t/clang.c %t/sdcc.rel -o %t/prog
// RUN: %run --expect-result=0x003F %t/prog

//--- clang.c
/* SDCC main calls Clang functions with _BitInt arguments and results. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned _BitInt(11) u11;
typedef unsigned _BitInt(24) u24;
typedef unsigned _BitInt(40) u40;
typedef _BitInt(3) i3;

i3 clang_ret_i3(u8 a) {
    return a;
}

/* c on the stack, as a sign-extended byte */
u8 clang_stack_i3(u16 a, u16 b, i3 c) {
    return c & 7;
}

u16 clang_u8_u11(u8 a, u11 b) {
    return b + a;
}

u16 clang_u24_u16(u24 a, u16 b) {
    return (u16)a + b;
}

u24 clang_u40_u24(u40 a, u24 b) {
    return (u24)(a >> 16) + b;
}

u16 clang_sc_u8_u24(u8 a, u24 b) __attribute__((smallc));
u16 clang_sc_u8_u24(u8 a, u24 b) {
    return (u16)(b >> 8) + a;
}

//--- sdcc.c
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned _BitInt(11) u11;
typedef unsigned _BitInt(24) u24;
typedef unsigned _BitInt(40) u40;
typedef _BitInt(3) i3;

extern i3 clang_ret_i3(u8 a);
extern u8 clang_stack_i3(u16 a, u16 b, i3 c);
extern u16 clang_u8_u11(u8 a, u11 b);
extern u16 clang_u24_u16(u24 a, u16 b);
extern u24 clang_u40_u24(u40 a, u24 b);
extern u16 clang_sc_u8_u24(u8 a, u24 b) __smallc;

int main(void) {
    volatile u16 status = 0;
    volatile i3 minus = -1;

    /* Bit 0: a negative i3 result fills its byte with the sign. */
    if (clang_ret_i3(0x0F) == -1)
        status |= (1 << 0);

    /* Bit 1: the callee drops the sign bits above an i3 on the stack. */
    if (clang_stack_i3(1, 2, minus) == 7)
        status |= (1 << 1);

    /* Bit 2: a u11 next to an argument in A. */
    if (clang_u8_u11(5, 0x7FF) == 0x07FF + 5)
        status |= (1 << 2);

    /* Bit 3: a u24 takes 3 bytes on the stack, and so does what follows. */
    if (clang_u24_u16(0x123456, 0x0101) == 0x3557)
        status |= (1 << 3);

    /* Bit 4: a u40 takes 5 bytes, and a u24 comes back in registers. */
    if (clang_u40_u24(0x123456789AULL, 0x000001UL) == 0x123457UL)
        status |= (1 << 4);

    /* Bit 5: __smallc pads the u8 and not the u24. */
    if (clang_sc_u8_u24(9, 0x123456) == 0x1234 + 9)
        status |= (1 << 5);

    return status;
}
