// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t
// UNSUPPORTED: sm83, sdcc

/* f16 <-> int32 helpers, called directly until clang emits them. */
typedef unsigned short uint16_t;
typedef long int32_t;
typedef unsigned long uint32_t;

int32_t __fixhfsi(uint16_t a);
uint32_t __fixunshfsi(uint16_t a);
uint16_t __floatsihf(int32_t a);
uint16_t __floatunsihf(uint32_t a);

int main() {
    uint16_t status = 0;

    /* Bit 0: f16 -> int32 truncates toward zero */
    if (__fixhfsi(0x3E00) == 1 &&     /* 1.5 */
        __fixhfsi(0xBE00) == -1 &&    /* -1.5 */
        __fixhfsi(0x3BFF) == 0 &&     /* 0.99951 */
        __fixhfsi(0x4248) == 3 &&     /* 3.140625 */
        __fixhfsi(0x0001) == 0)       /* smallest subnormal */
        status |= (1 << 0);

    /* Bit 1: f16 -> int32 at the ends of the range */
    if (__fixhfsi(0x7BFF) == 65504 && __fixhfsi(0xFBFF) == -65504 &&
        __fixhfsi(0x6400) == 1024 && __fixhfsi(0x63FF) == 1023)
        status |= (1 << 1);

    /* Bit 2: f16 -> int32 with infinities and NaN */
    if (__fixhfsi(0x7C00) == 2147483647L &&
        __fixhfsi(0xFC00) == -2147483647L - 1 && __fixhfsi(0x7E00) == 0 &&
        __fixhfsi(0xFE00) == 0)
        status |= (1 << 2);

    /* Bit 3: f16 -> uint32 */
    if (__fixunshfsi(0x7BFF) == 65504UL && __fixunshfsi(0x3E00) == 1 &&
        __fixunshfsi(0xBC00) == 0 && __fixunshfsi(0xB800) == 0 &&
        __fixunshfsi(0x7C00) == 4294967295UL && __fixunshfsi(0x7E00) == 0)
        status |= (1 << 3);

    /* Bit 4: int32 -> f16, exact values */
    if (__floatsihf(0) == 0x0000 && __floatsihf(1) == 0x3C00 &&
        __floatsihf(-1) == 0xBC00 && __floatsihf(1024) == 0x6400 &&
        __floatsihf(2048) == 0x6800 && __floatsihf(-65504) == 0xFBFF)
        status |= (1 << 4);

    /* Bit 5: int32 -> f16 rounds to nearest even */
    if (__floatsihf(2049) == 0x6800 &&  /* tie, stays even */
        __floatsihf(2051) == 0x6802 &&  /* tie, rounds up to even */
        __floatsihf(2050) == 0x6801 &&  /* exact */
        __floatsihf(65519) == 0x7BFF)   /* just below the overflow tie */
        status |= (1 << 5);

    /* Bit 6: int32 -> f16 overflows to infinity */
    if (__floatsihf(65520) == 0x7C00 && __floatsihf(-65520) == 0xFC00 &&
        __floatsihf(2147483647L) == 0x7C00 &&
        __floatsihf(-2147483647L - 1) == 0xFC00)
        status |= (1 << 6);

    /* Bit 7: uint32 -> f16 */
    if (__floatunsihf(0) == 0x0000 && __floatunsihf(65504UL) == 0x7BFF &&
        __floatunsihf(65520UL) == 0x7C00 &&
        __floatunsihf(4294967295UL) == 0x7C00 && __floatunsihf(3) == 0x4200)
        status |= (1 << 7);

    return status;
}
