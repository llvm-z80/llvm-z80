// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x03FF %t

/* i128 add, subtract, multiply, divide and modulo. */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef unsigned long long uint64_t;
typedef long long int64_t;
typedef __uint128_t uint128_t;
typedef __int128_t int128_t;

#define U128(hi, lo) ((uint128_t)(hi) << 64 | (lo))

/* dividend, divisor, quotient, remainder */
static const uint128_t udiv_table[][4] = {
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0x1ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0x0ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0xAULL),
     U128(0x1999999999999999ULL, 0x9999999999999999ULL),
     U128(0x0ULL, 0x5ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0xFFULL),
     U128(0x101010101010101ULL, 0x101010101010101ULL),
     U128(0x0ULL, 0x0ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0x80FFULL),
     U128(0x1FC0BE0571289ULL, 0x12EC4D3E1E3FBD05ULL),
     U128(0x0ULL, 0x3804ULL)},
    {U128(0x8E01FF0000EC0001ULL, 0xFF000000000000ULL),
     U128(0x0ULL, 0x101FFULL),
     U128(0x8CE8BA73D3B8ULL, 0x62F37CF88BE0CA4CULL),
     U128(0x0ULL, 0x324CULL)},
    {U128(0xD701FF72010172FFULL, 0xBA00FF0001009D01ULL),
     U128(0x0ULL, 0x101FF80FEULL),
     U128(0xD557B9D6ULL, 0x83DA9CDC7C8E7D88ULL),
     U128(0x0ULL, 0x9A641011ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x1ULL, 0x1ULL),
     U128(0x0ULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0x0ULL)},
    {U128(0x100000000000000ULL, 0x0ULL),
     U128(0xFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x0ULL, 0x1ULL),
     U128(0x0ULL, 0x1ULL)},
    {U128(0x0ULL, 0x5ULL),
     U128(0x1000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x0ULL),
     U128(0x0ULL, 0x5ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x1ULL),
     U128(0x7FFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL)},
    {U128(0x0ULL, 0x0ULL),
     U128(0x0ULL, 0x7ULL),
     U128(0x0ULL, 0x0ULL),
     U128(0x0ULL, 0x0ULL)},
};
static const uint128_t sdiv_table[][4] = {
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFF9ULL),
     U128(0x0ULL, 0x2ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFDULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL)},
    {U128(0x0ULL, 0x7ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFEULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFDULL),
     U128(0x0ULL, 0x1ULL)},
    {U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFF9ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFEULL),
     U128(0x0ULL, 0x3ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL)},
    {U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x1ULL),
     U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x0ULL)},
    {U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0xAULL),
     U128(0xF333333333333333ULL, 0x3333333333333334ULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFF8ULL)},
    {U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x1ULL),
     U128(0x0ULL, 0x0ULL)},
    {U128(0x7FFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x8000000000000000ULL, 0x0ULL),
     U128(0x0ULL, 0x0ULL),
     U128(0x7FFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL)},
    {U128(0x7FFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFFULL),
     U128(0x8000000000000000ULL, 0x1ULL),
     U128(0x0ULL, 0x0ULL)},
};

__attribute__((noinline)) static uint128_t udiv(uint128_t a, uint128_t b) { return a / b; }
__attribute__((noinline)) static uint128_t umod(uint128_t a, uint128_t b) { return a % b; }
__attribute__((noinline)) static int128_t sdiv(int128_t a, int128_t b) { return a / b; }
__attribute__((noinline)) static int128_t smod(int128_t a, int128_t b) { return a % b; }

int main() {
    uint16_t status = 0;

    /* Bit 0: i128 add with carry propagation across 64-bit boundary:
       0x0000...00FFFFFFFFFFFFFFFF + 1 == 0x0000...0100000000_00000000 */
    {
        volatile uint128_t a = (uint128_t)0xFFFFFFFFFFFFFFFFULL;
        volatile uint128_t b = 1;
        uint128_t r = a + b;
        if (r == ((uint128_t)1 << 64)) status |= (1 << 0);
    }

    /* Bit 1: i128 subtract across 64-bit boundary:
       0x0000...0100000000_00000000 - 1 == 0x0000...00FFFFFFFFFFFFFFFF */
    {
        volatile uint128_t a = (uint128_t)1 << 64;
        volatile uint128_t b = 1;
        uint128_t r = a - b;
        if (r == (uint128_t)0xFFFFFFFFFFFFFFFFULL) status |= (1 << 1);
    }

    /* Bit 2: i128 multiply: 0x100000000 * 0x100000000 == 1 << 64 */
    {
        volatile uint128_t a = 0x100000000ULL;
        volatile uint128_t b = 0x100000000ULL;
        uint128_t r = a * b;
        if (r == ((uint128_t)1 << 64)) status |= (1 << 2);
    }

    /* Bit 3: i128 unsigned division:
       (1 << 64) / 0x100000000 == 0x100000000 */
    {
        volatile uint128_t a = (uint128_t)1 << 64;
        volatile uint128_t b = 0x100000000ULL;
        uint128_t q = a / b;
        if (q == (uint128_t)0x100000000ULL) status |= (1 << 3);
    }

    /* Bit 4: i128 unsigned modulo:
       ((1 << 64) + 7) % 0x100000000 == 7 */
    {
        volatile uint128_t a = ((uint128_t)1 << 64) + 7;
        volatile uint128_t b = 0x100000000ULL;
        uint128_t m = a % b;
        if (m == 7) status |= (1 << 4);
    }

    /* Bit 5: i128 signed: (-1) + (-1) == -2 */
    {
        volatile int128_t a = -1, b = -1;
        int128_t r = a + b;
        if (r == -2) status |= (1 << 5);
    }

    /* Bit 6: i128 multiply small values: 12345 * 67890 == 838102050 */
    {
        volatile uint128_t a = 12345, b = 67890;
        uint128_t r = a * b;
        if (r == 838102050ULL) status |= (1 << 6);
    }

    /* Bit 7: i128 overflow wrap:
       0xFFFF...FFFF + 1 == 0 */
    {
        volatile uint128_t a = ~(uint128_t)0;
        uint128_t r = a + 1;
        if (r == 0) status |= (1 << 7);
    }

    /* Bit 8: unsigned quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(udiv_table) / sizeof(udiv_table[0]); i++) {
            const uint128_t *t = udiv_table[i];
            if (udiv(t[0], t[1]) != t[2] || umod(t[0], t[1]) != t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 8);
    }

    /* Bit 9: signed quotient and remainder edge cases */
    {
        uint8_t i, ok = 1;
        for (i = 0; i < sizeof(sdiv_table) / sizeof(sdiv_table[0]); i++) {
            const uint128_t *t = sdiv_table[i];
            if (sdiv(t[0], t[1]) != (int128_t)t[2] || smod(t[0], t[1]) != (int128_t)t[3])
                ok = 0;
        }
        if (ok) status |= (1 << 9);
    }

    return status;
}
