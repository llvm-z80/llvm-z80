; UNSUPPORTED: sm83
; RUN: %llc -O2 -z80-static-frames=false %s -o %t.s
; RUN: %cc %t.s -o %t
; RUN: %run --expect-result=0x09B9 %t

; A value produced in IY is live across calls in a function whose frame is
; too large for IX+d, so it is spilled from IY to a far slot and reloaded.
; The llc flags keep that path in every configuration: at -O0 the value is
; copied from IY to a pair before the spill, and a static frame is not on
; the stack.

define void @fill(ptr %a) noinline {
entry:
  br label %loop
loop:
  %i = phi i16 [ 0, %entry ], [ %i.next, %loop ]
  %p = getelementptr i64, ptr %a, i16 %i
  %v = sext i16 %i to i64
  store volatile i64 %v, ptr %p
  %i.next = add i16 %i, 1
  %done = icmp eq i16 %i.next, 16
  br i1 %done, label %exit, label %loop
exit:
  ret void
}

define i16 @f(i16 %x, i16 %y, i16 %z) noinline "frame-pointer"="all" {
  %a = alloca [16 x i64], align 1
  %v = call i16 asm sideeffect "ld iy,1234", "={iy}"()
  call void @fill(ptr %a)
  %s1 = add i16 %v, %x
  call void @fill(ptr %a)
  %s2 = add i16 %s1, %y
  call void @fill(ptr %a)
  %s3 = add i16 %s2, %z
  %s4 = add i16 %s3, %v
  %p15 = getelementptr i64, ptr %a, i16 15
  %l15 = load volatile i64, ptr %p15
  %t15 = trunc i64 %l15 to i16
  %s5 = add i16 %s4, %t15
  ret i16 %s5
}

; 1234 + 1 + 2 + 3 + 1234 + 15 = 2489
define i16 @main() {
  %r = call i16 @f(i16 1, i16 2, i16 3)
  ret i16 %r
}
