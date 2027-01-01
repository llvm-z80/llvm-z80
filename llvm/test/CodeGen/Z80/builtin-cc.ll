; RUN: llc -mtriple=z80 -O1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=Z80
; RUN: llc -mtriple=sm83 -O1 -verify-machineinstrs < %s | FileCheck %s --check-prefix=SM83

; CallingConv::Z80_Builtin (cc247) is what the block-move and block-fill
; libcalls are called with: every argument in a register, none on the stack.
; The register order follows __sdcccall(1)'s for the subtarget and then
; continues into the pair that convention does not reach, so it differs
; between the two targets and has to match the runtime assembly in
; compiler-rt/lib/builtins/z80.  Globals are used for the pointers so
; that the register each one lands in is written out rather than inherited
; from the argument registers.

target datalayout = "e-p:16:8-i16:8-i32:8-i64:8-a:8-n8:16"

@dst = global [64 x i8] zeroinitializer
@src = global [64 x i8] zeroinitializer

declare void @llvm.memcpy.p0.p0.i16(ptr, ptr, i16, i1)
declare void @llvm.memmove.p0.p0.i16(ptr, ptr, i16, i1)
declare void @llvm.memset.p0.i16(ptr, i8, i16, i1)

; Z80 has LDIR, so a copy of unknown length is inlined rather than called.
; LDIR reads through HL and writes through DE, and it decrements BC before
; testing it, so a runtime length has to be guarded against zero.
define void @g_memcpy(i16 %n) {
; Z80-LABEL: g_memcpy:
; Z80:         ld c,l
; Z80-NEXT:    ld b,h
; Z80-NEXT:    ld hl,_src
; Z80-NEXT:    ld de,_dst
; Z80-NEXT:    ld a,b
; Z80-NEXT:    or c
; Z80-NEXT:    ret z
; Z80:         ldir
; Z80-NOT:     call
;
; SM83 has no block move, so the same copy becomes a builtin-convention call
; with dst in DE, src in BC and the length in HL.
; SM83-LABEL: g_memcpy:
; SM83:        ld l,e
; SM83-NEXT:   ld h,d
; SM83-NEXT:   ld de,_dst
; SM83-NEXT:   ld bc,_src
; SM83-NEXT:   call ___reg_memcpy
  call void @llvm.memcpy.p0.p0.i16(ptr @dst, ptr @src, i16 %n, i1 false)
  ret void
}

; A memmove whose direction is not known statically stays a call on both
; targets.  On Z80 the arguments are HL, DE, BC; on SM83 they are DE, BC, HL.
define void @g_memmove(i16 %n) {
; Z80-LABEL: g_memmove:
; Z80:         ld c,l
; Z80-NEXT:    ld b,h
; Z80-NEXT:    ld hl,_dst
; Z80-NEXT:    ld de,_src
; Z80-NEXT:    call ___reg_memmove
;
; SM83-LABEL: g_memmove:
; SM83:        ld l,e
; SM83-NEXT:   ld h,d
; SM83-NEXT:   ld de,_dst
; SM83-NEXT:   ld bc,_src
; SM83-NEXT:   call ___reg_memmove
  call void @llvm.memmove.p0.p0.i16(ptr @dst, ptr @src, i16 %n, i1 false)
  ret void
}

; memset's byte is widened to 16 bits so that it takes a whole pair rather
; than the accumulator, which is where the runtime expects to find it.
define void @g_memset(i16 %n) {
; Z80-LABEL: g_memset:
; Z80:         ld c,l
; Z80-NEXT:    ld b,h
; Z80-NEXT:    ld hl,_dst
; Z80-NEXT:    ld de,7
; Z80-NEXT:    call ___reg_memset
;
; SM83-LABEL: g_memset:
; SM83:        ld l,e
; SM83-NEXT:   ld h,d
; SM83-NEXT:   ld de,_dst
; SM83-NEXT:   ld bc,7
; SM83-NEXT:   call ___reg_memset
  call void @llvm.memset.p0.i16(ptr @dst, i8 7, i16 %n, i1 false)
  ret void
}

; A copy of statically known zero length performs no accesses, so nothing at
; all should be emitted for it.
define void @g_memcpy_zero() {
; Z80-LABEL: g_memcpy_zero:
; Z80-NOT:     ldir
; Z80-NOT:     call
; Z80:         ret
;
; SM83-LABEL: g_memcpy_zero:
; SM83-NOT:    call
; SM83:        ret
  call void @llvm.memcpy.p0.p0.i16(ptr @dst, ptr @src, i16 0, i1 false)
  ret void
}

define i32 @g_shl32(i32 %val, i8 %amt) {
; Z80-LABEL: g_shl32:
; Z80:         push hl
; Z80-NEXT:    ld hl,4
; Z80-NEXT:    add hl,sp
; Z80-NEXT:    ld a,(hl)
; Z80-NEXT:    pop hl
; Z80-NEXT:    call ___reg_ashlsi3
;
; SM83-LABEL: g_shl32:
; SM83:        ldhl sp,2
; SM83-NEXT:   ld a,(hl)
; SM83-NEXT:   call ___reg_ashlsi3
  %ext = zext i8 %amt to i32
  %r = shl i32 %val, %ext
  ret i32 %r
}

define i32 @g_lshr32(i32 %val, i8 %amt) {
; Z80-LABEL: g_lshr32:
; Z80:         push hl
; Z80-NEXT:    ld hl,4
; Z80-NEXT:    add hl,sp
; Z80-NEXT:    ld a,(hl)
; Z80-NEXT:    pop hl
; Z80-NEXT:    call ___reg_lshrsi3
;
; SM83-LABEL: g_lshr32:
; SM83:        ldhl sp,2
; SM83-NEXT:   ld a,(hl)
; SM83-NEXT:   call ___reg_lshrsi3
  %ext = zext i8 %amt to i32
  %r = lshr i32 %val, %ext
  ret i32 %r
}

define i32 @g_ashr32(i32 %val, i8 %amt) {
; Z80-LABEL: g_ashr32:
; Z80:         push hl
; Z80-NEXT:    ld hl,4
; Z80-NEXT:    add hl,sp
; Z80-NEXT:    ld a,(hl)
; Z80-NEXT:    pop hl
; Z80-NEXT:    call ___reg_ashrsi3
;
; SM83-LABEL: g_ashr32:
; SM83:        ldhl sp,2
; SM83-NEXT:   ld a,(hl)
; SM83-NEXT:   call ___reg_ashrsi3
  %ext = zext i8 %amt to i32
  %r = ashr i32 %val, %ext
  ret i32 %r
}

define i32 @g_shl32_const(i32 %val) {
; Z80-LABEL: g_shl32_const:
; Z80-NOT:     call
; Z80:         ret
;
; SM83-LABEL: g_shl32_const:
; SM83-NOT:    call
; SM83:        ret
  %r = shl i32 %val, 9
  ret i32 %r
}
