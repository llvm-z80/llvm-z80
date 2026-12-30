// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x007F %t
// UNSUPPORTED: sm83, sdcc

/* f16 addition and subtraction, called directly until clang emits them. */
typedef unsigned short uint16_t;

uint16_t __addhf3(uint16_t a, uint16_t b);
uint16_t __subhf3(uint16_t a, uint16_t b);

int main() {
    uint16_t status = 0;

    /* Bit 0: exact results */
    if (__addhf3(0x3C00, 0x4000) == 0x4200 && /* 1 + 2 */
        __addhf3(0x3E00, 0xC100) == 0xBC00 && /* 1.5 + -2.5 */
        __subhf3(0x4200, 0x3C00) == 0x4000 && /* 3 - 1 */
        __subhf3(0x3C00, 0x4200) == 0xC000)   /* 1 - 3 */
        status |= (1 << 0);

    /* Bit 1: signed zeros */
    if (__addhf3(0x0000, 0x8000) == 0x0000 &&
        __addhf3(0x8000, 0x8000) == 0x8000 &&
        __subhf3(0x3C00, 0x3C00) == 0x0000 &&
        __subhf3(0x8000, 0x0000) == 0x8000)
        status |= (1 << 1);

    /* Bit 2: rounds to nearest even */
    if (__addhf3(0x3C00, 0x1000) == 0x3C00 && /* tie, stays even */
        __addhf3(0x3C01, 0x1000) == 0x3C02 && /* tie, rounds up to even */
        __addhf3(0x3C00, 0x1001) == 0x3C01 && /* just above the tie */
        __addhf3(0x7BFF, 0x0001) == 0x7BFF)   /* far below the last place */
        status |= (1 << 2);

    /* Bit 3: cancellation */
    if (__subhf3(0x3C00, 0x3BFF) == 0x1000 &&
        __subhf3(0x3C01, 0x3C00) == 0x1400 &&
        __subhf3(0x0400, 0x03FF) == 0x0001)
        status |= (1 << 3);

    /* Bit 4: subnormals */
    if (__addhf3(0x0001, 0x0001) == 0x0002 &&
        __addhf3(0x03FF, 0x0001) == 0x0400 &&
        __subhf3(0x0401, 0x0400) == 0x0001)
        status |= (1 << 4);

    /* Bit 5: overflow */
    if (__addhf3(0x7BFF, 0x7BFF) == 0x7C00 &&
        __addhf3(0x7BFF, 0x4C00) == 0x7C00 && /* tie, rounds to infinity */
        __addhf3(0x7BFF, 0x4BFF) == 0x7BFF && /* just below it */
        __subhf3(0xFBFF, 0x7BFF) == 0xFC00)
        status |= (1 << 5);

    /* Bit 6: infinities and NaN */
    if (__addhf3(0x7C00, 0xFBFF) == 0x7C00 &&
        __subhf3(0x3C00, 0x7C00) == 0xFC00 &&
        (__addhf3(0x7C00, 0xFC00) & 0x7FFF) > 0x7C00 &&
        (__subhf3(0x7C00, 0x7C00) & 0x7FFF) > 0x7C00 &&
        (__addhf3(0x7E00, 0x3C00) & 0x7FFF) > 0x7C00 &&
        (__subhf3(0x3C00, 0x7E00) & 0x7FFF) > 0x7C00)
        status |= (1 << 6);

    return status;
}
