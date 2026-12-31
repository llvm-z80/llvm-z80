// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x07FF %t

/* i32 add, sub, multiply, a factorial loop, div/mod, and carry and borrow
   propagation. */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef long int32_t;

/* dividend, divisor, quotient, remainder */
static const uint32_t udiv_table[][4] = {
    {0xFFFFFFFFUL, 0x1UL, 0xFFFFFFFFUL, 0x0UL},
    {0xFFFFFFFFUL, 0xAUL, 0x19999999UL, 0x5UL},
    {0xFFFFFFFFUL, 0x80UL, 0x1FFFFFFUL, 0x7FUL},
    {0xFFFFFFFFUL, 0xFFUL, 0x1010101UL, 0x0UL},
    {0xFFFFFFFFUL, 0x80FFUL, 0x1FC0BUL, 0x710AUL},
    {0xFFFFFFFFUL, 0xFFFFUL, 0x10001UL, 0x0UL},
    {0xFFFFFFFFUL, 0x10000UL, 0xFFFFUL, 0xFFFFUL},
    {0xFFFE0001UL, 0xFFFFUL, 0xFFFFUL, 0x0UL},
    {0x12345678UL, 0x1234567UL, 0x10UL, 0x8UL},
    {0x12345678UL, 0x12345679UL, 0x0UL, 0x12345678UL},
    {0x80000000UL, 0x80000000UL, 0x1UL, 0x0UL},
    {0x0UL, 0x7UL, 0x0UL, 0x0UL},
};
static const uint32_t sdiv_table[][4] = {
    {0xFFFFFFF9UL, 0x2UL, 0xFFFFFFFDUL, 0xFFFFFFFFUL},
    {0x7UL, 0xFFFFFFFEUL, 0xFFFFFFFDUL, 0x1UL},
    {0xFFFFFFF9UL, 0xFFFFFFFEUL, 0x3UL, 0xFFFFFFFFUL},
    {0x80000000UL, 0x1UL, 0x80000000UL, 0x0UL},
    {0x80000000UL, 0xAUL, 0xF3333334UL, 0xFFFFFFF8UL},
    {0x80000000UL, 0x80000000UL, 0x1UL, 0x0UL},
    {0x7FFFFFFFUL, 0x80000000UL, 0x0UL, 0x7FFFFFFFUL},
    {0x7FFFFFFFUL, 0xFFFFFFFFUL, 0x80000001UL, 0x0UL},
};
/* operands, product */
static const uint32_t mul_table[][3] = {
    {0xFFFFFFFFUL, 0xFFFFFFFFUL, 0x1UL},
    {0xFFFFFFFFUL, 0x2UL, 0xFFFFFFFEUL},
    {0x0UL, 0xFFFFFFFFUL, 0x0UL},
    {0x10000UL, 0x10000UL, 0x0UL},
    {0x10000UL, 0xFFFFUL, 0xFFFF0000UL},
    {0x71234567UL, 0x89ABCDEFUL, 0x594E4629UL},
};

__attribute__((noinline)) static uint32_t udiv(uint32_t a, uint32_t b) { return a / b; }
__attribute__((noinline)) static uint32_t umod(uint32_t a, uint32_t b) { return a % b; }
__attribute__((noinline)) static int32_t sdiv(int32_t a, int32_t b) { return a / b; }
__attribute__((noinline)) static int32_t smod(int32_t a, int32_t b) { return a % b; }
__attribute__((noinline)) static uint32_t mul(uint32_t a, uint32_t b) { return a * b; }

int main() {
    uint16_t status = 0;

    /* Bit 0: i32 add: 100000+200000==300000; i32 sub: 500000-200001==299999 */
    {
        volatile uint32_t a = 100000UL, b = 200000UL;
        volatile uint32_t c = 500000UL, d = 200001UL;
        if (a + b == 300000UL && c - d == 299999UL)
            status |= (1 << 0);
    }

    /* Bit 1: i32 square: 12345*12345==152399025 */
    {
        volatile uint32_t a = 12345UL;
        uint32_t r = a * a;
        if (r == 152399025UL) status |= (1 << 1);
    }

    /* Bit 2: signed i32 multiply: (-10000)*300==-3000000 */
    {
        volatile int32_t a = -10000L;
        volatile int32_t b = 300L;
        int32_t r = a * b;
        if (r == -3000000L) status |= (1 << 2);
    }

    /* Bit 3: i32 factorial loop: 1*2*3*...*8 == 40320 */
    {
        uint32_t r = 1;
        volatile uint8_t n = 8;
        for (uint8_t i = 1; i <= n; i++)
            r *= (uint32_t)i;
        if (r == 40320UL) status |= (1 << 3);
    }

    /* Bit 4: i32 division/modulo: 1000000/7==142857, 1000000%7==1 */
    {
        volatile uint32_t a = 1000000UL, b = 7;
        if (a / b == 142857UL && a % b == 1) status |= (1 << 4);
    }

    /* Bit 5: i32 carry propagation: 0x0000FFFF + 0x0000FFFF == 0x0001FFFE */
    {
        volatile uint32_t a = 0x0000FFFFUL, b = 0x0000FFFFUL;
        if (a + b == 0x0001FFFEUL) status |= (1 << 5);
    }

    /* Bit 6: i32 borrow propagation: 0x00010000 - 1 == 0x0000FFFF */
    {
        volatile uint32_t a = 0x00010000UL;
        if (a - 1 == 0x0000FFFFUL) status |= (1 << 6);
    }

    /* Bit 7: signed i32 division: -1000000/300==-3333, -1000000%300==-100 */
    {
        volatile int32_t a = -1000000L, b = 300;
        if (a / b == -3333L && a % b == -100L) status |= (1 << 7);
    }

    /* Bit 8: unsigned quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(udiv_table) / sizeof(udiv_table[0]); i++) {
            const uint32_t *t = udiv_table[i];
            if (udiv(t[0], t[1]) != t[2] || umod(t[0], t[1]) != t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 8);
    }

    /* Bit 9: signed quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(sdiv_table) / sizeof(sdiv_table[0]); i++) {
            const uint32_t *t = sdiv_table[i];
            if (sdiv(t[0], t[1]) != (int32_t)t[2] || smod(t[0], t[1]) != (int32_t)t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 9);
    }

    /* Bit 10: products, also with zero halves */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(mul_table) / sizeof(mul_table[0]); i++) {
            const uint32_t *t = mul_table[i];
            if (mul(t[0], t[1]) != t[2])
                ok = 0;
        }
        if (ok) status |= (1 << 10);
    }

    return status;
}
