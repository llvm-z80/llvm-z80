; RUN: llc -verify-machineinstrs -mtriple=z80 -O1 < %s | FileCheck %s
; RUN: llc -verify-machineinstrs -mtriple=sm83 -O1 < %s | FileCheck %s

; Below seven cases, compares are usually faster than a jump table.

@g = external global i8

; CHECK-LABEL: six_way:
; CHECK-NOT: LJTI
define void @six_way(i8 %x) {
entry:
  switch i8 %x, label %done [
    i8 0, label %c0
    i8 1, label %c1
    i8 2, label %c2
    i8 3, label %c3
    i8 4, label %c4
    i8 5, label %c5
  ]
c0:
  store volatile i8 10, ptr @g
  br label %done
c1:
  store volatile i8 21, ptr @g
  br label %done
c2:
  store volatile i8 32, ptr @g
  br label %done
c3:
  store volatile i8 43, ptr @g
  br label %done
c4:
  store volatile i8 54, ptr @g
  br label %done
c5:
  store volatile i8 65, ptr @g
  br label %done
done:
  ret void
}

; CHECK-LABEL: seven_way:
; CHECK: LJTI
define void @seven_way(i8 %x) {
entry:
  switch i8 %x, label %done [
    i8 0, label %c0
    i8 1, label %c1
    i8 2, label %c2
    i8 3, label %c3
    i8 4, label %c4
    i8 5, label %c5
    i8 6, label %c6
  ]
c0:
  store volatile i8 10, ptr @g
  br label %done
c1:
  store volatile i8 21, ptr @g
  br label %done
c2:
  store volatile i8 32, ptr @g
  br label %done
c3:
  store volatile i8 43, ptr @g
  br label %done
c4:
  store volatile i8 54, ptr @g
  br label %done
c5:
  store volatile i8 65, ptr @g
  br label %done
c6:
  store volatile i8 76, ptr @g
  br label %done
done:
  ret void
}
