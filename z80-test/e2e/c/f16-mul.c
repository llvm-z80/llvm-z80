// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x007F %t
// UNSUPPORTED: sm83, sdcc

/* f16 multiplication, called directly until clang emits it. */
typedef unsigned short uint16_t;

uint16_t __mulhf3(uint16_t a, uint16_t b);

int main() {
    uint16_t status = 0;

    /* Bit 0: exact results */
    if (__mulhf3(0x4000, 0x4200) == 0x4600 && /* 2 * 3 */
        __mulhf3(0x3E00, 0xC100) == 0xC380 && /* 1.5 * -2.5 */
        __mulhf3(0xBC00, 0xBC00) == 0x3C00)   /* -1 * -1 */
        status |= (1 << 0);

    /* Bit 1: signed zeros */
    if (__mulhf3(0x0000, 0x3C00) == 0x0000 &&
        __mulhf3(0x8000, 0x3C00) == 0x8000 &&
        __mulhf3(0x8000, 0xBC00) == 0x0000)
        status |= (1 << 1);

    /* Bit 2: rounds to nearest even */
    if (__mulhf3(0x3C01, 0x3E00) == 0x3E02 && /* tie, rounds up to even */
        __mulhf3(0x3C03, 0x3E00) == 0x3E04 && /* tie, rounds down to even */
        __mulhf3(0x3C01, 0x3C01) == 0x3C02 && /* below the tie */
        __mulhf3(0x3FFF, 0x3FFF) == 0x43FE)
        status |= (1 << 2);

    /* Bit 3: subnormal operands */
    if (__mulhf3(0x0001, 0x7800) == 0x1800 && /* 2^-24 * 2^15 */
        __mulhf3(0x4000, 0x0200) == 0x0400 && /* becomes normal */
        __mulhf3(0x03FF, 0x3C00) == 0x03FF)
        status |= (1 << 3);

    /* Bit 4: subnormal results and underflow */
    if (__mulhf3(0x0400, 0x3800) == 0x0200 &&
        __mulhf3(0x0001, 0x3800) == 0x0000 && /* tie, rounds to 0 */
        __mulhf3(0x0003, 0x3800) == 0x0002 && /* tie, rounds up to even */
        __mulhf3(0x07FF, 0x3800) == 0x0400 && /* rounds up to normal */
        __mulhf3(0x8001, 0x0001) == 0x8000)
        status |= (1 << 4);

    /* Bit 5: overflow */
    if (__mulhf3(0x7BFF, 0x4000) == 0x7C00 &&
        __mulhf3(0x5BFF, 0x5C00) == 0x7BFF && /* the largest number */
        __mulhf3(0xF800, 0x4000) == 0xFC00)
        status |= (1 << 5);

    /* Bit 6: infinities and NaN */
    if (__mulhf3(0x7C00, 0xC000) == 0xFC00 &&
        __mulhf3(0x0001, 0x7C00) == 0x7C00 &&
        (__mulhf3(0x7C00, 0x0000) & 0x7FFF) > 0x7C00 &&
        (__mulhf3(0x7E00, 0x3C00) & 0x7FFF) > 0x7C00 &&
        (__mulhf3(0x7C00, 0x7E00) & 0x7FFF) > 0x7C00)
        status |= (1 << 6);

    return status;
}
