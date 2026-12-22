// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x000F %t

/* A ?: operand loaded before a store to the same memory must keep the value
   it had before the store (#179). */
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;

uint8_t g = 1, h = 2;
uint16_t w = 0x1234;
uint8_t buf[2] = {5, 6};

__attribute__((noinline)) uint8_t swap_global(uint8_t c, uint8_t v) {
    uint8_t old = g;
    g = v;
    return c ? h : old;
}

__attribute__((noinline)) uint16_t swap_word(uint8_t c, uint16_t v) {
    uint16_t old = w;
    w = v;
    return c ? 0x5555 : old;
}

__attribute__((noinline)) uint8_t swap_pointer(uint8_t *p, uint8_t c) {
    uint8_t old = *p;
    p[0] = 9;
    return c ? old : p[1];
}

__attribute__((noinline)) void clobber(void) { h = 0; }

__attribute__((noinline)) uint8_t keep_over_call(uint8_t c) {
    uint8_t old = h;
    clobber();
    return c ? 3 : old;
}

int main() {
    uint16_t status = 0;

    /* Bit 0: the old value of a global */
    if (swap_global(0, 7) == 1 && g == 7 && swap_global(1, 8) == 2)
        status |= (1 << 0);

    /* Bit 1: the old value of a 16-bit global */
    if (swap_word(0, 0xBEEF) == 0x1234 && w == 0xBEEF)
        status |= (1 << 1);

    /* Bit 2: the old value through a pointer */
    if (swap_pointer(buf, 1) == 5 && buf[0] == 9)
        status |= (1 << 2);

    /* Bit 3: the value before a call that changes it */
    h = 4;
    if (keep_over_call(0) == 4 && h == 0)
        status |= (1 << 3);

    return status;
}
