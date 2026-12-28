; UNSUPPORTED: sm83
; RUN: %llc -O2 -z80-static-frames=false %s -o %t.s
; RUN: %cc %t.s -o %t
; RUN: %run --expect-result=0x04D2 %t

; An indirect call takes its target in IY. The frame of @f is too large for
; IX+d, so the target is reloaded from a far slot through an address in HL
; and a temp pair, then into IY via PUSH/POP. @f is the one in
; llvm/test/CodeGen/Z80/large-frame-indirect-call.ll; the load of %v reads
; the first bytes of @target, and it is there so the target is reloaded into
; IY as in that test. The llc flags keep that path in every configuration:
; at -O0 the target is reloaded into a pair and copied, and a static frame
; is not on the stack.

@called = global i16 0

define i8 @target(i16 %a, i32 %b, i16 %c, i32 %d) noinline {
  store volatile i16 %a, ptr @called
  ret i8 0
}

define i8 @f(ptr %t) noinline "frame-pointer"="all" {
entry:
  %a = alloca [16 x i64], align 1
  store i64 1234, ptr %a, align 1
  %p = load ptr, ptr %t, align 1
  %v = load i32, ptr %p, align 1
  %c = icmp ne i32 %v, 0
  br i1 %c, label %call, label %ret

call:
  %x = load i64, ptr %a, align 1
  %y = trunc i64 %x to i16
  %r = call i8 %p(i16 %y, i32 0, i16 0, i32 0)
  br label %ret

ret:
  ret i8 0
}

; @f passes a[0] = 1234 to @target through the reloaded pointer.
define i16 @main() {
  %t = alloca ptr, align 1
  store ptr @target, ptr %t, align 1
  call i8 @f(ptr %t)
  %r = load volatile i16, ptr @called
  ret i16 %r
}
