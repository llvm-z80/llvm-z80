// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x007F %t
// UNSUPPORTED: sm83, sdcc

/* f16 division, called directly until clang emits it. */
typedef unsigned short uint16_t;

uint16_t __divhf3(uint16_t a, uint16_t b);

int main() {
    uint16_t status = 0;

    /* Bit 0: exact results */
    if (__divhf3(0x4600, 0x4200) == 0x4000 && /* 6 / 3 */
        __divhf3(0xC380, 0x3E00) == 0xC100 && /* -3.75 / 1.5 */
        __divhf3(0xBC00, 0xC000) == 0x3800)   /* -1 / -2 */
        status |= (1 << 0);

    /* Bit 1: signed zeros and division by zero */
    if (__divhf3(0x0000, 0xBC00) == 0x8000 &&
        __divhf3(0x8000, 0xBC00) == 0x0000 &&
        __divhf3(0x3C00, 0x0000) == 0x7C00 &&
        __divhf3(0x3C00, 0x8000) == 0xFC00)
        status |= (1 << 1);

    /* Bit 2: rounds to nearest */
    if (__divhf3(0x3C00, 0x4200) == 0x3555 && /* 1 / 3, down */
        __divhf3(0x4000, 0x4200) == 0x3955 && /* 2 / 3, down */
        __divhf3(0x4500, 0x4200) == 0x3EAB && /* 5 / 3, up */
        __divhf3(0x3C00, 0x4700) == 0x3092)   /* 1 / 7, down */
        status |= (1 << 2);

    /* Bit 3: subnormal operands */
    if (__divhf3(0x0001, 0x0001) == 0x3C00 &&
        __divhf3(0x0400, 0x0001) == 0x6400 &&
        __divhf3(0x0001, 0x0400) == 0x1400 &&
        __divhf3(0x03FF, 0x3800) == 0x07FE)
        status |= (1 << 3);

    /* Bit 4: subnormal results and underflow */
    if (__divhf3(0x0400, 0x4000) == 0x0200 &&
        __divhf3(0x0001, 0x4000) == 0x0000 && /* tie, rounds to 0 */
        __divhf3(0x0003, 0x4000) == 0x0002 && /* tie, rounds up to even */
        __divhf3(0x07FF, 0x4000) == 0x0400 && /* rounds up to normal */
        __divhf3(0x8001, 0x7BFF) == 0x8000)
        status |= (1 << 4);

    /* Bit 5: overflow */
    if (__divhf3(0x7BFF, 0x3800) == 0x7C00 &&
        __divhf3(0x77FF, 0x3800) == 0x7BFF && /* the largest number */
        __divhf3(0xFBFF, 0x0001) == 0xFC00)
        status |= (1 << 5);

    /* Bit 6: infinities and NaN */
    if (__divhf3(0x7C00, 0xC000) == 0xFC00 &&
        __divhf3(0x3C00, 0xFC00) == 0x8000 &&
        (__divhf3(0x0000, 0x0000) & 0x7FFF) > 0x7C00 &&
        (__divhf3(0x7C00, 0x7C00) & 0x7FFF) > 0x7C00 &&
        (__divhf3(0x7E00, 0x3C00) & 0x7FFF) > 0x7C00 &&
        (__divhf3(0x3C00, 0x7E00) & 0x7FFF) > 0x7C00)
        status |= (1 << 6);

    return status;
}
