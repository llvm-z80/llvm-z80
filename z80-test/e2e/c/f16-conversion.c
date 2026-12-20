// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t
// UNSUPPORTED: sm83, sdcc

/* __fp16 <-> float conversions (__extendhfsf2 and __truncsfhf2). */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;

typedef union { float f; uint32_t u; } f32u;
typedef union { __fp16 h; uint16_t u; } f16u;

static float h2f(uint16_t bits) {
    volatile f16u x;
    x.u = bits;
    return x.h;
}

static uint16_t f2h(uint32_t bits) {
    volatile f32u x;
    f16u r;
    x.u = bits;
    r.h = x.f;
    return r.u;
}

static uint32_t f2u(float f) { f32u x; x.f = f; return x.u; }

int main() {
    uint16_t status = 0;

    /* Bit 0: 1.0, 2.0 and 0.5 widen exactly */
    if (h2f(0x3C00) == 1.0f && h2f(0x4000) == 2.0f && h2f(0x3800) == 0.5f)
        status |= (1 << 0);

    /* Bit 1: odd and even exponents: 1.5, 3.0, 4.0, -6.0 */
    if (h2f(0x3E00) == 1.5f && h2f(0x4200) == 3.0f && h2f(0x4400) == 4.0f &&
        h2f(0xC600) == -6.0f)
        status |= (1 << 1);

    /* Bit 2: largest finite and subnormals widen exactly */
    if (f2u(h2f(0x7BFF)) == 0x477FE000UL && f2u(h2f(0x0001)) == 0x33800000UL &&
        f2u(h2f(0x83FF)) == 0xB87FC000UL && f2u(h2f(0x0400)) == 0x38800000UL)
        status |= (1 << 2);

    /* Bit 3: signed zero, infinities and NaN widen */
    {
        uint32_t nan = f2u(h2f(0x7E00));
        if (f2u(h2f(0x8000)) == 0x80000000UL && f2u(h2f(0x7C00)) == 0x7F800000UL &&
            f2u(h2f(0xFC00)) == 0xFF800000UL && (nan & 0x7F800000UL) == 0x7F800000UL &&
            (nan & 0x007FFFFFUL) != 0)
            status |= (1 << 3);
    }

    /* Bit 4: 1.0, 2.0, 0.5 and -3.0 narrow exactly */
    if (f2h(0x3F800000UL) == 0x3C00 && f2h(0x40000000UL) == 0x4000 &&
        f2h(0x3F000000UL) == 0x3800 && f2h(0xC0400000UL) == 0xC200)
        status |= (1 << 4);

    /* Bit 5: round to nearest even; 65520 overflows, 65519 does not */
    if (f2h(0x3F801000UL) == 0x3C00 &&  /* 1 + 2^-11: tie, stays even */
        f2h(0x3F803000UL) == 0x3C02 &&  /* 1 + 3*2^-11: tie, rounds up */
        f2h(0x3F801001UL) == 0x3C01 &&  /* just above the tie */
        f2h(0x477FF000UL) == 0x7C00 &&  /* 65520 -> +inf */
        f2h(0x477FEFFFUL) == 0x7BFF)    /* just below 65520 -> 65504 */
        status |= (1 << 5);

    /* Bit 6: results in the subnormal range */
    if (f2h(0x38800000UL) == 0x0400 &&  /* 2^-14, smallest normal */
        f2h(0x33800000UL) == 0x0001 &&  /* 2^-24, smallest subnormal */
        f2h(0x33000000UL) == 0x0000 &&  /* 2^-25: tie, rounds to 0 */
        f2h(0x33400000UL) == 0x0001 &&  /* 1.5 * 2^-25 rounds up */
        f2h(0xB87FC000UL) == 0x83FF)    /* largest subnormal, negative */
        status |= (1 << 6);

    /* Bit 7: signed zero, infinities and NaN narrow */
    {
        uint16_t nan = f2h(0x7FC00000UL);
        if (f2h(0x80000000UL) == 0x8000 && f2h(0x7F800000UL) == 0x7C00 &&
            f2h(0xFF800000UL) == 0xFC00 && (nan & 0x7C00) == 0x7C00 &&
            (nan & 0x03FF) != 0)
            status |= (1 << 7);
    }

    return status;
}
