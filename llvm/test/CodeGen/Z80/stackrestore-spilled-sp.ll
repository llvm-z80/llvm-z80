; RUN: llc -mtriple=z80 -z80-asm-format=sdasz80 -verify-machineinstrs < %s | FileCheck %s

; https://github.com/llvm-z80/llvm-z80/issues/111
;
; At -Oz the saved SP is spilled across the loop body. The register class on
; the COPY into SP used to be widened back to Any16 for the reload, which put
; the saved SP in BC. Loading SP from BC goes through HL, which here holds the
; new sum, so the sum was overwritten with the saved SP. The selector now
; copies into HL before the write of SP, so the sum is moved out of HL first.
;
;   volatile unsigned g;
;   __attribute__((sdcccall(0))) void f(unsigned n, unsigned k) {
;     unsigned s = 0;
;     while (n--) {
;       { volatile unsigned char a[n + 1]; a[0] = 1; s += a[0]; }
;       g = s ^ k;
;     }
;   }

@g = global i16 0, align 1

define cc241 void @f(i16 %n, i16 %k) minsize optsize {
; CHECK-LABEL: _f:
; CHECK:       add hl,bc
; CHECK-NEXT:  ld c,l
; CHECK-NEXT:  ld b,h
; CHECK-NEXT:  ld l,-4(ix)
; CHECK-NEXT:  ld h,-3(ix)
; CHECK-NEXT:  ld sp,hl
; CHECK:       ld -2(ix),c
; CHECK-NEXT:  ld -1(ix),b
entry:
  br label %while.cond

while.cond:
  %s = phi i16 [ 0, %entry ], [ %add, %while.body ]
  %n.addr = phi i16 [ %n, %entry ], [ %dec, %while.body ]
  %done = icmp eq i16 %n.addr, 0
  br i1 %done, label %while.end, label %while.body

while.body:
  %dec = add i16 %n.addr, -1
  %save = tail call ptr @llvm.stacksave.p0()
  %vla = alloca i8, i16 %n.addr, align 1
  store volatile i8 1, ptr %vla, align 1
  %v = load volatile i8, ptr %vla, align 1
  %conv = zext i8 %v to i16
  %add = add i16 %s, %conv
  call void @llvm.stackrestore.p0(ptr %save)
  %xor = xor i16 %add, %k
  store volatile i16 %xor, ptr @g, align 1
  br label %while.cond

while.end:
  ret void
}

declare ptr @llvm.stacksave.p0()
declare void @llvm.stackrestore.p0(ptr)
