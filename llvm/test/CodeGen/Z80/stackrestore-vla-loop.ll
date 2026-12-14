; RUN: llc -mtriple=z80 -z80-asm-format=sdasz80 -O1 -verify-machineinstrs < %s | FileCheck %s

; https://github.com/llvm-z80/llvm-z80/issues/111
;
; A VLA in a loop restores SP on every iteration. The saved SP is in DE, so it
; goes through HL, which still holds a value the loop needs: the running sum
; (under __sdcccall(0)) or n (under __sdcccall(1)). HL must be swapped back
; after LD SP,HL.
;
;   unsigned s = 0;
;   for (unsigned i = 1; i <= n; i++) {
;     volatile unsigned char a[i];
;     a[0] = i;
;     s += a[0];
;   }
;   return s;

define cc128 i16 @vla_loop_sdcccall0(i16 %n) {
; CHECK-LABEL: _vla_loop_sdcccall0:
; CHECK:       ex de,hl
; CHECK-NEXT:  ld sp,hl
; CHECK-NEXT:  ex de,hl
entry:
  %cmp.not7 = icmp eq i16 %n, 0
  br i1 %cmp.not7, label %exit, label %loop

exit:
  %s.0.lcssa = phi i16 [ 0, %entry ], [ %add, %loop ]
  ret i16 %s.0.lcssa

loop:
  %s = phi i16 [ %add, %loop ], [ 0, %entry ]
  %i = phi i16 [ %inc, %loop ], [ 1, %entry ]
  %save = tail call ptr @llvm.stacksave.p0()
  %vla = alloca i8, i16 %i, align 1
  %conv = trunc i16 %i to i8
  store volatile i8 %conv, ptr %vla, align 1
  %v = load volatile i8, ptr %vla, align 1
  %conv2 = zext i8 %v to i16
  %add = add i16 %s, %conv2
  call void @llvm.stackrestore.p0(ptr %save)
  %inc = add i16 %i, 1
  %cmp.not = icmp ugt i16 %inc, %n
  br i1 %cmp.not, label %exit, label %loop
}

define i16 @vla_loop_sdcccall1(i16 %n) {
; CHECK-LABEL: _vla_loop_sdcccall1:
; CHECK:       ex de,hl
; CHECK-NEXT:  ld sp,hl
; CHECK-NEXT:  ex de,hl
entry:
  %cmp.not7 = icmp eq i16 %n, 0
  br i1 %cmp.not7, label %exit, label %loop

exit:
  %s.0.lcssa = phi i16 [ 0, %entry ], [ %add, %loop ]
  ret i16 %s.0.lcssa

loop:
  %s = phi i16 [ %add, %loop ], [ 0, %entry ]
  %i = phi i16 [ %inc, %loop ], [ 1, %entry ]
  %save = tail call ptr @llvm.stacksave.p0()
  %vla = alloca i8, i16 %i, align 1
  %conv = trunc i16 %i to i8
  store volatile i8 %conv, ptr %vla, align 1
  %v = load volatile i8, ptr %vla, align 1
  %conv2 = zext i8 %v to i16
  %add = add i16 %s, %conv2
  call void @llvm.stackrestore.p0(ptr %save)
  %inc = add i16 %i, 1
  %cmp.not = icmp ugt i16 %inc, %n
  br i1 %cmp.not, label %exit, label %loop
}

declare ptr @llvm.stacksave.p0()
declare void @llvm.stackrestore.p0(ptr)
