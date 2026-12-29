; Test that C_LINE directives are emitted in z80asm format when debug info is present.
; RUN: llc -verify-machineinstrs -mtriple=z80 -z80-asm-format=z88dk -O1 < %s | FileCheck %s
; RUN: llc -verify-machineinstrs -mtriple=z80 -O1 < %s | FileCheck %s --check-prefix=ELF

; The add instruction is the first real instruction (line 3); dbg.value at
; line 2 produces no machine instruction so C_LINE 2 is never emitted.
; Scope info is appended: "file::func".
; CHECK:     C_LINE 3, "test.c::add"
; CHECK-NEXT: add hl,de
; CHECK-NEXT: ex de,hl
; CHECK-NEXT: C_LINE 4, "test.c::add"
; CHECK-NEXT: ret

; CHECK-LABEL: _blocks:
; CHECK:      C_LINE 11, "test.c::blocks"
; CHECK:      push hl
; CHECK:      C_LINE 12, "test.c::blocks"
; CHECK-NEXT: add hl,de
; CHECK-NEXT: add hl,bc
; CHECK-NEXT: ex de,hl
; CHECK-NEXT: C_LINE 13, "test.c::blocks"

; ELF format must NOT emit C_LINE directives.
; ELF-NOT: C_LINE

define i16 @add(i16 %a, i16 %b) !dbg !3 {
entry:
  call void @llvm.dbg.value(metadata i16 %a, metadata !7, metadata !DIExpression()), !dbg !9
  call void @llvm.dbg.value(metadata i16 %b, metadata !8, metadata !DIExpression()), !dbg !10
  %r = add i16 %a, %b, !dbg !11
  ret i16 %r, !dbg !12
}

define i16 @blocks(i16 %a, i16 %b, i16 %c) !dbg !15 {
  %r = add i16 %a, %b, !dbg !17
  %s = add i16 %r, %c, !dbg !18
  ret i16 %s, !dbg !19
}

declare void @llvm.dbg.value(metadata, metadata, metadata)

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!13}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "clang", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "test.c", directory: "/tmp")
!2 = !DISubroutineType(types: !{})
!3 = distinct !DISubprogram(name: "add", linkageName: "add", scope: !1, file: !1, line: 1, type: !2, unit: !0)
!4 = !DILocation(line: 2, column: 1, scope: !3)
!5 = !DILocation(line: 3, column: 1, scope: !3)
!6 = !DILocation(line: 4, column: 1, scope: !3)
!7 = !DILocalVariable(name: "a", scope: !3, file: !1, line: 1, type: !14)
!8 = !DILocalVariable(name: "b", scope: !3, file: !1, line: 1, type: !14)
!9 = !DILocation(line: 2, column: 1, scope: !3)
!10 = !DILocation(line: 2, column: 1, scope: !3)
!11 = !DILocation(line: 3, column: 1, scope: !3)
!12 = !DILocation(line: 4, column: 1, scope: !3)
!13 = !{i32 2, !"Debug Info Version", i32 3}
!14 = !DIBasicType(name: "int", size: 16, encoding: DW_ATE_signed)
!15 = distinct !DISubprogram(name: "blocks", scope: !1, file: !1, line: 10, scopeLine: 11, type: !2, unit: !0)
!16 = distinct !DILexicalBlock(scope: !15, file: !1, line: 12, column: 3)
!17 = !DILocation(line: 12, column: 1, scope: !15)
!18 = !DILocation(line: 12, column: 5, scope: !16)
!19 = !DILocation(line: 13, column: 1, scope: !15)
