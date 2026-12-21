; RUN: llc -mtriple=z80 -O1 -filetype=obj -o %t.z80 %s
; RUN: llvm-dwarfdump --debug-info %t.z80 2>&1 \
; RUN:   | FileCheck %s --check-prefixes=INFO,Z80 --implicit-check-not=warning
; RUN: llvm-dwarfdump --debug-line %t.z80 2>&1 \
; RUN:   | FileCheck %s --check-prefix=LINE --implicit-check-not=warning
; RUN: llvm-dwarfdump --verify %t.z80
; RUN: llvm-symbolizer --obj=%t.z80 0x0 2>&1 \
; RUN:   | FileCheck %s --check-prefix=SYM --implicit-check-not=warning
;
; RUN: llc -mtriple=sm83 -O1 -filetype=obj -o %t.sm83 %s
; RUN: llvm-dwarfdump --debug-info %t.sm83 2>&1 \
; RUN:   | FileCheck %s --check-prefixes=INFO,SM83 --implicit-check-not=warning
; RUN: llvm-dwarfdump --debug-line %t.sm83 2>&1 \
; RUN:   | FileCheck %s --check-prefix=LINE --implicit-check-not=warning
; RUN: llvm-dwarfdump --verify %t.sm83
; RUN: llvm-symbolizer --obj=%t.sm83 0x0 2>&1 \
; RUN:   | FileCheck %s --check-prefix=SYM --implicit-check-not=warning
;
; RUN: llc -mtriple=z80 -O1 -dwarf-version=4 -filetype=obj -o %t4 %s
; RUN: llvm-dwarfdump --debug-info %t4 2>&1 \
; RUN:   | FileCheck %s --check-prefixes=INFO,Z80 --implicit-check-not=warning
; RUN: llvm-dwarfdump --verify %t4
;
; Tools that read DWARF from an unlinked object (llvm-dwarfdump,
; llvm-symbolizer, llvm-objdump -l/-S) must apply the R_Z80_32 relocations
; in its debug sections. Without a Z80 entry in RelocationResolver.cpp the
; string offsets, line table string references and addresses all read as
; zero: names came out empty, the line table named the compilation
; directory instead of t.c, and llvm-symbolizer printed ??:0:0. On Z80 x has
; a location list, whose DW_AT_loclists_base is relocated too.
;
; Generated from the following source, then reduced by hand:
;
;   int g;
;   int f(int x) { return x + g; }

; INFO:      DW_TAG_compile_unit
; INFO:        DW_AT_name ("t.c")
; INFO:        DW_AT_comp_dir ("/work")
; INFO:      DW_TAG_subprogram
; INFO:        DW_AT_name ("f")
; INFO:      DW_TAG_formal_parameter
; Z80-NEXT:    DW_AT_location
; Z80-NEXT:      [0x00000000, 0x00000005): DW_OP_reg3 HL)
; SM83-NEXT:   DW_AT_location (DW_OP_reg2 DE)
; INFO-NEXT:   DW_AT_name ("x")
; INFO:      DW_TAG_variable
; INFO-NEXT:   DW_AT_name ("g")
; INFO:      DW_TAG_base_type
; INFO-NEXT:   DW_AT_name ("int")

; LINE:      include_directories[  0] = "/work"
; LINE:      file_names[  0]:
; LINE-NEXT:            name: "t.c"

; SYM:       _f
; SYM-NEXT:  /work{{[/\\]}}t.c:2:27

target datalayout = "e-m:o-p:16:8-i16:8-i32:8-i64:8-i128:8-f16:8-f32:8-f64:8-f128:8-ve-a:8-n8:16"

@g = dso_local global i16 0, align 1, !dbg !0

define dso_local i16 @f(i16 %x) !dbg !10 {
entry:
    #dbg_value(i16 %x, !14, !DIExpression(), !15)
  %0 = load i16, ptr @g, align 1, !dbg !16
  %add = add nsw i16 %0, %x, !dbg !17
  ret i16 %add, !dbg !18
}

!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!6, !7}

!0 = !DIGlobalVariableExpression(var: !1, expr: !DIExpression())
!1 = distinct !DIGlobalVariable(name: "g", scope: !2, file: !3, line: 1, type: !5, isLocal: false, isDefinition: true)
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, isOptimized: true, emissionKind: FullDebug, globals: !4)
!3 = !DIFile(filename: "t.c", directory: "/work")
!4 = !{!0}
!5 = !DIBasicType(name: "int", size: 16, encoding: DW_ATE_signed)
!6 = !{i32 7, !"Dwarf Version", i32 5}
!7 = !{i32 2, !"Debug Info Version", i32 3}
!10 = distinct !DISubprogram(name: "f", scope: !3, file: !3, line: 2, type: !11, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !2, retainedNodes: !13)
!11 = !DISubroutineType(types: !12)
!12 = !{!5, !5}
!13 = !{!14}
!14 = !DILocalVariable(name: "x", arg: 1, scope: !10, file: !3, line: 2, type: !5)
!15 = !DILocation(line: 0, scope: !10)
!16 = !DILocation(line: 2, column: 27, scope: !10)
!17 = !DILocation(line: 2, column: 25, scope: !10)
!18 = !DILocation(line: 2, column: 16, scope: !10)
