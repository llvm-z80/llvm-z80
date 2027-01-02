// RUN: %cc %s -o %t
// RUN: %run %t

// A split sibling that holds only one byte of a 16-bit value must not
// overwrite the other byte in the shared spill slot (#183).

static __attribute__((noinline)) unsigned long f(unsigned long x) {
  unsigned n = 150 - (x >> 23 & 0xff);
  unsigned long m = x | 1;
  unsigned long q = m >> n;
  unsigned rem = m & 1UL << (n - 1);
  if (rem > 1 || x)
    q++;
  unsigned lz = __builtin_clzl(q);
  return lz | q << lz;
}

int main(void) {
  volatile unsigned long x = 0x490143c0;
  return f(x) != 0x920287a5;
}
