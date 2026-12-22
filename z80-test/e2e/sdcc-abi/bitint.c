// RUN: rm -rf %t && split-file %s %t
// RUN: %{sdcc} --std-c23 -c %t/sdcc.c -o %t/sdcc.rel
// RUN: %cc -std=c23 %t/clang.c %t/sdcc.rel -o %t/prog
// RUN: %run --expect-result=0x003F %t/prog

//--- clang.c
/* Clang main calls SDCC functions with _BitInt arguments and results. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned _BitInt(11) u11;
typedef unsigned _BitInt(24) u24;
typedef unsigned _BitInt(40) u40;
typedef _BitInt(3) i3;

extern int sdcc_i3(i3 a);
extern u16 sdcc_u8_u11(u8 a, u11 b);
extern u16 sdcc_u24_u16(u24 a, u16 b);
extern u16 sdcc_u40_u8(u40 a, u8 b);
extern u24 sdcc_ret_u24(u8 a, u24 b);
extern u16 sdcc_sc_u8_u24(u8 a, u24 b) __attribute__((smallc));

int main(void) {
    volatile u16 status = 0;
    volatile u16 wide = 0xFFFF;

    /* Bit 0: a negative i3 fills its byte with the sign. */
    if (sdcc_i3((i3)wide) == -1)
        status |= (1 << 0);

    /* Bit 1: the bits above a u11 are zero, next to an argument in A. */
    if (sdcc_u8_u11(5, (u11)wide) == 0x07FF + 5)
        status |= (1 << 1);

    /* Bit 2: a u24 takes 3 bytes on the stack, and so does what follows. */
    if (sdcc_u24_u16(0x123456, 0x0101) == 0x3557)
        status |= (1 << 2);

    /* Bit 3: a u40 takes 5 bytes. */
    if (sdcc_u40_u8(0x123456789A, 7) == 0x1234 + 7)
        status |= (1 << 3);

    /* Bit 4: a u24 comes back in registers. */
    if (sdcc_ret_u24(1, 0x00FFFF) == 0x010000)
        status |= (1 << 4);

    /* Bit 5: __smallc pads the u8 and not the u24. */
    if (sdcc_sc_u8_u24(9, 0x123456) == 0x1234 + 9)
        status |= (1 << 5);

    return status;
}

//--- sdcc.c
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned _BitInt(11) u11;
typedef unsigned _BitInt(24) u24;
typedef unsigned _BitInt(40) u40;
typedef _BitInt(3) i3;

int sdcc_i3(i3 a) {
    return a;
}

u16 sdcc_u8_u11(u8 a, u11 b) {
    return b + a;
}

/* a on the stack, and b behind it although DE or HL is free */
u16 sdcc_u24_u16(u24 a, u16 b) {
    return (u16)a + b;
}

u16 sdcc_u40_u8(u40 a, u8 b) {
    return (u16)(a >> 24) + b;
}

u24 sdcc_ret_u24(u8 a, u24 b) {
    return b + a;
}

u16 sdcc_sc_u8_u24(u8 a, u24 b) __smallc {
    return (u16)(b >> 8) + a;
}
