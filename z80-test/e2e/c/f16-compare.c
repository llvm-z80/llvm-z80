// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t
// UNSUPPORTED: sm83, sdcc

/* f16 comparison helpers, called directly until clang emits them. */
typedef unsigned short uint16_t;

int __unordhf2(uint16_t a, uint16_t b);
int __eqhf2(uint16_t a, uint16_t b);
int __nehf2(uint16_t a, uint16_t b);
int __lthf2(uint16_t a, uint16_t b);
int __lehf2(uint16_t a, uint16_t b);
int __gthf2(uint16_t a, uint16_t b);
int __gehf2(uint16_t a, uint16_t b);

#define ONE 0x3C00
#define TWO 0x4000
#define MTWO 0xC000
#define MONE 0xBC00
#define PZERO 0x0000
#define NZERO 0x8000
#define MIN_SUB 0x0001
#define NMIN_SUB 0x8001
#define MAX 0x7BFF
#define NMAX 0xFBFF
#define PINF 0x7C00
#define NINF 0xFC00
#define QNAN 0x7E00
#define SNAN 0x7C01

int main() {
    uint16_t status = 0;

    /* Bit 0: unordered only with a NaN */
    if (__unordhf2(ONE, TWO) == 0 && __unordhf2(QNAN, ONE) != 0 &&
        __unordhf2(ONE, SNAN) != 0 && __unordhf2(QNAN, QNAN) != 0 &&
        __unordhf2(PINF, NINF) == 0)
        status |= (1 << 0);

    /* Bit 1: equality, +0 == -0 */
    if (__eqhf2(ONE, ONE) == 0 && __eqhf2(PZERO, NZERO) == 0 &&
        __eqhf2(ONE, TWO) != 0 && __nehf2(ONE, TWO) != 0 &&
        __nehf2(NZERO, PZERO) == 0)
        status |= (1 << 1);

    /* Bit 2: order of positive and negative values */
    if (__lthf2(ONE, TWO) < 0 && __lthf2(TWO, ONE) > 0 &&
        __lthf2(MTWO, MONE) < 0 && __lthf2(MONE, ONE) < 0 &&
        __lehf2(ONE, ONE) <= 0 && __lehf2(TWO, ONE) > 0)
        status |= (1 << 2);

    /* Bit 3: a NaN makes <, <=, == and != report 1 */
    if (__lthf2(QNAN, ONE) == 1 && __lehf2(ONE, QNAN) == 1 &&
        __eqhf2(QNAN, QNAN) == 1 && __nehf2(SNAN, ONE) == 1)
        status |= (1 << 3);

    /* Bit 4: a NaN makes > and >= report -1 */
    if (__gthf2(QNAN, ONE) == -1 && __gehf2(ONE, QNAN) == -1 &&
        __gthf2(TWO, ONE) > 0 && __gehf2(ONE, ONE) >= 0 &&
        __gthf2(ONE, TWO) <= 0)
        status |= (1 << 4);

    /* Bit 5: subnormals against zero and each other */
    if (__gthf2(MIN_SUB, PZERO) > 0 && __lthf2(NMIN_SUB, NZERO) < 0 &&
        __lthf2(NMIN_SUB, MIN_SUB) < 0 && __gthf2(0x03FF, MIN_SUB) > 0)
        status |= (1 << 5);

    /* Bit 6: infinities against the largest finite values */
    if (__gthf2(PINF, MAX) > 0 && __lthf2(NINF, NMAX) < 0 &&
        __eqhf2(PINF, PINF) == 0 && __lthf2(NINF, PINF) < 0)
        status |= (1 << 6);

    /* Bit 7: signed zeros in the order helpers */
    if (__gehf2(PZERO, NZERO) == 0 && __lehf2(NZERO, PZERO) == 0 &&
        __lthf2(NZERO, PZERO) == 0 && __gthf2(PZERO, NZERO) == 0)
        status |= (1 << 7);

    return status;
}
