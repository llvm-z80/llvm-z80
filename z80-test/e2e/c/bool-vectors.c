// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x00FF %t

/* Bool vectors, whose elements are packed bits: building a mask, bit casts
   in both directions, element access by constant and variable index, loads
   and stores, and 4- and 16-element vectors. */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef _Bool b4 __attribute__((ext_vector_type(4)));
typedef _Bool b8 __attribute__((ext_vector_type(8)));
typedef _Bool b16 __attribute__((ext_vector_type(16)));

__attribute__((noinline)) uint8_t to_mask(const uint8_t *p) {
    b8 m = {p[0] > 5, p[1] > 5, p[2] > 5, p[3] > 5,
            p[4] > 5, p[5] > 5, p[6] > 5, p[7] > 5};
    return __builtin_bit_cast(uint8_t, m);
}

__attribute__((noinline)) b8 from_byte(uint8_t c) {
    return __builtin_bit_cast(b8, c);
}

__attribute__((noinline)) _Bool get_lane(b8 m, uint8_t i) { return m[i]; }

__attribute__((noinline)) _Bool get_lane2(b8 m) { return m[2]; }

__attribute__((noinline)) void set_lane(b8 *m, uint8_t i, _Bool x) {
    (*m)[i] = x;
}

__attribute__((noinline)) void set_lane3(b8 *m, _Bool x) { (*m)[3] = x; }

__attribute__((noinline)) _Bool any4(b4 v) { return __builtin_reduce_or(v); }

__attribute__((noinline)) uint16_t to_mask16(b16 m) {
    return __builtin_bit_cast(uint16_t, m);
}

__attribute__((noinline)) _Bool get_lane16(b16 m, uint8_t i) { return m[i]; }

int main(void) {
    uint8_t status = 0;

    /* Bit 0: a mask from eight compares */
    {
        volatile uint8_t p[8] = {3, 9, 1, 7, 7, 0, 6, 2};
        uint8_t q[8];
        for (uint8_t i = 0; i < 8; i++)
            q[i] = p[i];
        if (to_mask(q) == 0x5A)
            status |= 1;
    }

    /* Bit 1: a byte and back through a vector */
    {
        volatile uint8_t c = 0xA5;
        if (__builtin_bit_cast(uint8_t, from_byte(c)) == 0xA5)
            status |= 2;
    }

    /* Bit 2: every element by variable index */
    {
        volatile uint8_t c = 0x5A;
        b8 m = from_byte(c);
        uint8_t ok = 1;
        for (uint8_t i = 0; i < 8; i++)
            if (get_lane(m, i) != ((0x5A >> i) & 1))
                ok = 0;
        if (ok)
            status |= 4;
    }

    /* Bit 3: an element by constant index */
    {
        volatile uint8_t on = 0x04, off = 0xFB;
        if (get_lane2(from_byte(on)) && !get_lane2(from_byte(off)))
            status |= 8;
    }

    /* Bit 4: set and clear every element by variable index in memory */
    {
        uint8_t ok = 1;
        for (uint8_t i = 0; i < 8; i++) {
            b8 m = from_byte(0x00);
            set_lane(&m, i, 1);
            if (__builtin_bit_cast(uint8_t, m) != (uint8_t)(1 << i))
                ok = 0;
            m = from_byte(0xFF);
            set_lane(&m, i, 0);
            if (__builtin_bit_cast(uint8_t, m) != (uint8_t)~(1 << i))
                ok = 0;
        }
        if (ok)
            status |= 16;
    }

    /* Bit 5: an element by constant index in memory */
    {
        b8 m = from_byte(0x00);
        set_lane3(&m, 1);
        uint8_t a = __builtin_bit_cast(uint8_t, m);
        set_lane3(&m, 0);
        uint8_t b = __builtin_bit_cast(uint8_t, m);
        if (a == 0x08 && b == 0x00)
            status |= 32;
    }

    /* Bit 6: OR reduction of a 4-element vector */
    {
        volatile _Bool t = 1, f = 0;
        b4 none = {f, f, f, f};
        b4 one = {f, f, t, f};
        if (!any4(none) && any4(one))
            status |= 64;
    }

    /* Bit 7: a 16-element vector */
    {
        volatile _Bool t = 1, f = 0;
        b16 m = {t, f, f, f, f, f, f, f, f, f, f, f, f, f, f, t};
        uint8_t ok = to_mask16(m) == 0x8001;
        for (uint8_t i = 0; i < 16; i++)
            if (get_lane16(m, i) != (i == 0 || i == 15))
                ok = 0;
        if (ok)
            status |= 128;
    }

    return status;
}
