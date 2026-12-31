// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x07FF %t

/* i64 addition, subtraction, multiplication and division. */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef long int32_t;
typedef unsigned long long uint64_t;
typedef long long int64_t;

/* dividend, divisor, quotient, remainder */
static const uint64_t udiv_table[][4] = {
    {0xFFFFFFFFFFFFFFFFULL, 0x1ULL, 0xFFFFFFFFFFFFFFFFULL, 0x0ULL},
    {0xFFFFFFFFFFFFFFFFULL, 0xAULL, 0x1999999999999999ULL, 0x5ULL},
    {0xFFFFFFFFFFFFFFFFULL, 0xFFULL, 0x101010101010101ULL, 0x0ULL},
    {0xFFFFFFFFFFFFFFFFULL, 0x80FFULL, 0x1FC0BE0571289ULL, 0x988ULL},
    {0xFFFFFFFFFFFFFFFFULL, 0x10000ULL, 0xFFFFFFFFFFFFULL, 0xFFFFULL},
    {0xFFCF0187FF0000FFULL, 0x101FFULL, 0xFDD456AEF7BFULL, 0x7ABEULL},
    {0xFF7900F3000000FFULL, 0x1FEFEULL, 0x7FFCFEF5F9F2ULL, 0x1E6E3ULL},
    {0x100000000000000ULL, 0xFFFFFFFFFFFFFFULL, 0x1ULL, 0x1ULL},
    {0x123456789ABCDEFULL, 0x123456789ABCDF0ULL, 0x0ULL, 0x123456789ABCDEFULL},
    {0xFFFFFFFFFFFFFFFFULL,
     0x8000000000000000ULL,
     0x1ULL,
     0x7FFFFFFFFFFFFFFFULL},
    {0x0ULL, 0x7ULL, 0x0ULL, 0x0ULL},
};
static const uint64_t sdiv_table[][4] = {
    {0xFFFFFFFFFFFFFFF9ULL,
     0x2ULL,
     0xFFFFFFFFFFFFFFFDULL,
     0xFFFFFFFFFFFFFFFFULL},
    {0x7ULL, 0xFFFFFFFFFFFFFFFEULL, 0xFFFFFFFFFFFFFFFDULL, 0x1ULL},
    {0xFFFFFFFFFFFFFFF9ULL,
     0xFFFFFFFFFFFFFFFEULL,
     0x3ULL,
     0xFFFFFFFFFFFFFFFFULL},
    {0x8000000000000000ULL, 0x1ULL, 0x8000000000000000ULL, 0x0ULL},
    {0x8000000000000000ULL,
     0xAULL,
     0xF333333333333334ULL,
     0xFFFFFFFFFFFFFFF8ULL},
    {0x8000000000000000ULL, 0x8000000000000000ULL, 0x1ULL, 0x0ULL},
    {0x7FFFFFFFFFFFFFFFULL,
     0x8000000000000000ULL,
     0x0ULL,
     0x7FFFFFFFFFFFFFFFULL},
    {0x7FFFFFFFFFFFFFFFULL,
     0xFFFFFFFFFFFFFFFFULL,
     0x8000000000000001ULL,
     0x0ULL},
};
/* operands, product */
static const uint64_t mul_table[][3] = {
    {0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL, 0x1ULL},
    {0xFFFFFFFFFFFFFFFFULL, 0x2ULL, 0xFFFFFFFFFFFFFFFEULL},
    {0x0ULL, 0xFFFFFFFFFFFFFFFFULL, 0x0ULL},
    {0x100000000ULL, 0x100000000ULL, 0x0ULL},
    {0x100000000ULL, 0xFFFFFFFFULL, 0xFFFFFFFF00000000ULL},
    {0x6712345671234567ULL, 0x89ABCDEF89ABCDEFULL, 0x5F7FCE29594E4629ULL},
};

__attribute__((noinline)) static uint64_t udiv(uint64_t a, uint64_t b) { return a / b; }
__attribute__((noinline)) static uint64_t umod(uint64_t a, uint64_t b) { return a % b; }
__attribute__((noinline)) static int64_t sdiv(int64_t a, int64_t b) { return a / b; }
__attribute__((noinline)) static int64_t smod(int64_t a, int64_t b) { return a % b; }
__attribute__((noinline)) static uint64_t mul(uint64_t a, uint64_t b) { return a * b; }

int main() {
    uint16_t status = 0;

    /* Bit 0: i64 add with carry propagation:
       0x00000000FFFFFFFF + 1 == 0x0000000100000000 */
    {
        volatile uint64_t a = 0x00000000FFFFFFFFULL;
        volatile uint64_t b = 1;
        uint64_t r = a + b;
        if (r == 0x0000000100000000ULL) status |= (1 << 0);
    }

    /* Bit 1: i64 subtract across 32-bit boundary:
       0x0000000100000000 - 1 == 0x00000000FFFFFFFF */
    {
        volatile uint64_t a = 0x0000000100000000ULL;
        volatile uint64_t b = 1;
        uint64_t r = a - b;
        if (r == 0x00000000FFFFFFFFULL) status |= (1 << 1);
    }

    /* Bit 2: i64 multiply: 100000LL * 100000LL == 10000000000LL */
    {
        volatile uint64_t a = 100000ULL;
        volatile uint64_t b = 100000ULL;
        uint64_t r = a * b;
        if (r == 10000000000ULL) status |= (1 << 2);
    }

    /* Bit 3: i64 division: 10000000000 / 100000 == 100000; mod == 0 */
    {
        volatile uint64_t a = 10000000000ULL;
        volatile uint64_t b = 100000ULL;
        uint64_t q = a / b;
        uint64_t m = a % b;
        if (q == 100000ULL && m == 0) status |= (1 << 3);
    }

    /* Bit 4: signed i64: (-1LL) + (-1LL) == -2LL */
    {
        volatile int64_t a = -1LL, b = -1LL;
        if (a + b == -2LL) status |= (1 << 4);
    }

    /* Bit 5: i64 overflow wrap: 0xFFFFFFFFFFFFFFFF + 1 == 0 */
    {
        volatile uint64_t a = 0xFFFFFFFFFFFFFFFFULL;
        uint64_t r = a + 1;
        if (r == 0) status |= (1 << 5);
    }

    /* Bit 6: i64 multiply small values: 12345LL * 67890LL == 838102050LL */
    {
        volatile uint64_t a = 12345ULL, b = 67890ULL;
        if (a * b == 838102050ULL) status |= (1 << 6);
    }

    /* Bit 7: i64 chained sub: 0x100000000 - 0x80000000 - 0x80000000 == 0 */
    {
        volatile uint64_t a = 0x100000000ULL;
        volatile uint64_t b = 0x80000000ULL;
        uint64_t r = a - b - b;
        if (r == 0) status |= (1 << 7);
    }

    /* Bit 8: unsigned quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(udiv_table) / sizeof(udiv_table[0]); i++) {
            const uint64_t *t = udiv_table[i];
            if (udiv(t[0], t[1]) != t[2] || umod(t[0], t[1]) != t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 8);
    }

    /* Bit 9: signed quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(sdiv_table) / sizeof(sdiv_table[0]); i++) {
            const uint64_t *t = sdiv_table[i];
            if (sdiv(t[0], t[1]) != (int64_t)t[2] || smod(t[0], t[1]) != (int64_t)t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 9);
    }

    /* Bit 10: products, also with zero halves */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(mul_table) / sizeof(mul_table[0]); i++) {
            const uint64_t *t = mul_table[i];
            if (mul(t[0], t[1]) != t[2])
                ok = 0;
        }
        if (ok) status |= (1 << 10);
    }

    return status;
}
