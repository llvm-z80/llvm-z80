// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x1FFF %t
// UNSUPPORTED: sdcc

/* f32 results at the limits of the exponent and of rounding, mostly division. */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;

typedef union { float f; uint32_t u; } f32u;

static float mk(uint32_t bits) { f32u x; x.u = bits; return x.f; }
static uint32_t f2u(float f) { f32u x; x.f = f; return x.u; }

static uint32_t fdiv(uint32_t a, uint32_t b) {
    volatile float x = mk(a), y = mk(b);
    return f2u(x / y);
}

static uint32_t fmul(uint32_t a, uint32_t b) {
    volatile float x = mk(a), y = mk(b);
    return f2u(x * y);
}

int main() {
    uint16_t status = 0;

    /* Bit 0: FLT_MAX / 0.5 overflows to +inf */
    if (fdiv(0x7F7FFFFFUL, 0x3F000000UL) == 0x7F800000UL)
        status |= (1 << 0);

    /* Bit 1: -FLT_MAX / 0.5 overflows to -inf */
    if (fdiv(0xFF7FFFFFUL, 0x3F000000UL) == 0xFF800000UL)
        status |= (1 << 1);

    /* Bit 2: 2^100 / 2^-100 overflows to +inf */
    if (fdiv(0x71800000UL, 0x0D800000UL) == 0x7F800000UL)
        status |= (1 << 2);

    /* Bit 3: 2^-100 / 2^100 underflows to +0 */
    if (fdiv(0x0D800000UL, 0x71800000UL) == 0x00000000UL)
        status |= (1 << 3);

    /* Bit 4: -2^-100 / 2^100 underflows to -0 */
    if (fdiv(0x8D800000UL, 0x71800000UL) == 0x80000000UL)
        status |= (1 << 4);

    /* Bit 5: FLT_MIN / 2^126 underflows to +0 */
    if (fdiv(0x00800000UL, 0x7E800000UL) == 0x00000000UL)
        status |= (1 << 5);

    /* Bit 6: FLT_MIN / 2 is the subnormal 2^-127 */
    if (fdiv(0x00800000UL, 0x40000000UL) == 0x00400000UL)
        status |= (1 << 6);

    /* Bit 7: results next to the limits stay finite: 2^127 / 1, 2^-126 * 1 */
    if (fdiv(0x7F000000UL, 0x3F800000UL) == 0x7F000000UL &&
        fdiv(0x7E800000UL, 0x3F000000UL) == 0x7F000000UL &&
        fdiv(0x01000000UL, 0x40000000UL) == 0x00800000UL)
        status |= (1 << 7);

    /* Bit 8: quotients just below 2^128 stay finite */
    if (fdiv(0x7CDA75DBUL, 0x3CDF9CD9UL) == 0x7F7A19F8UL &&
        fdiv(0x7F000000UL, 0x3F7FFFFFUL) == 0x7F000001UL)
        status |= (1 << 8);

    /* Bit 9: subnormal operands and a rounded subnormal quotient */
    if (fdiv(0x81670000UL, 0x00056600UL) == 0xC2AB291FUL &&
        fdiv(0x00000001UL, 0x00000003UL) == 0x3EAAAAABUL &&
        fdiv(0xB8F2AB01UL, 0x7EC925E0UL) == 0x8000026AUL)
        status |= (1 << 9);

    /* Bit 10: subnormal products round to nearest, ties to even */
    if (fmul(0x370BB687UL, 0x80820000UL) == 0x80000047UL &&
        fmul(0x40D376D2UL, 0x80000001UL) == 0x80000007UL &&
        fmul(0x00000003UL, 0x3F000000UL) == 0x00000002UL &&
        fmul(0x00000001UL, 0x3F000000UL) == 0x00000000UL)
        status |= (1 << 10);

    /* Bit 11: infinity * NaN is NaN */
    if ((fmul(0xFF800000UL, 0x7FC00000UL) & 0x7FFFFFFFUL) > 0x7F800000UL)
        status |= (1 << 11);

    /* Bit 12: sums that differ from an operand by one unit in the last place */
    {
        volatile float a = mk(0x3F800000UL), b = mk(0x3F7FFFFFUL);
        volatile float c = mk(0xCF000000UL), d = mk(0x4280E8EAUL);
        if (f2u(a - b) == 0x33800000UL && f2u(c + d) == 0xCEFFFFFFUL)
            status |= (1 << 12);
    }

    return status;
}
