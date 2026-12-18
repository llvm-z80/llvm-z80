// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t
// UNSUPPORTED: sdcc

/* f32 division whose exponent leaves the 8-bit range before it is clamped. */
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

    return status;
}
