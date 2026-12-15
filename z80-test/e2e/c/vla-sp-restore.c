// RUN: %cc %s -o %t
// RUN: %run --expect-result=0x0000 %t
// UNSUPPORTED: sm83

/* Restoring SP after a VLA must not clobber a live HL (issue #111).
   Returns 0 when every case is right, otherwise a bit per failure. */

volatile unsigned g;

/* The maintainer's reproducer: s lives in HL across the restore at -Oz. */
__attribute__((noinline, sdcccall(0))) void f(unsigned n, unsigned k) {
  unsigned s = 0;
  while (n--) {
    { volatile unsigned char a[n + 1]; a[0] = 1; s += a[0]; }
    g = s ^ k;
  }
}

/* The original #111 case: an i16 returned in HL after the restore. */
__attribute__((noinline, sdcccall(0))) unsigned ret0(unsigned n) {
  volatile unsigned char a[n];
  a[0] = 7;
  return a[0];
}

__attribute__((noinline, sdcccall(1))) unsigned ret1(unsigned n) {
  volatile unsigned char a[n];
  a[0] = 9;
  return a[0];
}

/* The loop from stackrestore-vla-loop.ll. */
__attribute__((noinline, sdcccall(0))) unsigned loop0(unsigned n) {
  unsigned s = 0;
  for (unsigned i = 1; i <= n; i++) {
    volatile unsigned char a[i];
    a[0] = i;
    s += a[0];
  }
  return s;
}

__attribute__((noinline, sdcccall(1))) unsigned loop1(unsigned n) {
  unsigned s = 0;
  for (unsigned i = 1; i <= n; i++) {
    volatile unsigned char a[i];
    a[0] = i;
    s += a[0];
  }
  return s;
}

int main(void) {
  int r = 0;
  f(5, 0x1230);
  if (g != (5 ^ 0x1230)) r |= 1;
  f(40, 0xA5A5);
  if (g != (40 ^ 0xA5A5)) r |= 2;
  if (ret0(10) != 7) r |= 4;
  if (ret1(10) != 9) r |= 8;
  if (loop0(20) != 210) r |= 16;
  if (loop1(20) != 210) r |= 32;
  return r;
}
