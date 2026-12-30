add_llvm_component_group(Z80)

set(LLVM_TARGET_DEFINITIONS Z80.td)

llvm_tablegen(Z80GenAsmMatcher.inc -gen-asm-matcher)
llvm_tablegen(Z80GenAsmWriter.inc -gen-asm-writer)
llvm_tablegen(Z80GenCallingConv.inc -gen-callingconv)
llvm_tablegen(Z80GenDisassemblerTables.inc -gen-disassembler)
llvm_tablegen(Z80GenGlobalISel.inc -gen-global-isel)
llvm_tablegen(Z80GenPreLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="Z80PreLegalizerCombiner")
llvm_tablegen(Z80GenPostLegalizeGICombiner.inc -gen-global-isel-combiner
              -combiners="Z80PostLegalizerCombiner")
llvm_tablegen(Z80GenInstrInfo.inc -gen-instr-info)
llvm_tablegen(Z80GenMCCodeEmitter.inc -gen-emitter)
llvm_tablegen(Z80GenMCPseudoLowering.inc -gen-pseudo-lowering)
llvm_tablegen(Z80GenRegisterBank.inc -gen-register-bank)
llvm_tablegen(Z80GenRegisterInfo.inc -gen-register-info)
llvm_tablegen(Z80GenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(Z80CommonTableGen)

add_llvm_target(Z80CodeGen
  Z80AccumulatorCopies.cpp
  Z80AsmPrinter.cpp
  Z80BranchCleanup.cpp
  Z80CallingConv.cpp
  Z80CallLowering.cpp
  Z80CheckUnsupported.cpp
  Z80CodeGenPassBuilder.cpp
  Z80PreLegalizerCombiner.cpp
  Z80PostLegalizerCombiner.cpp
  Z80ExpandPseudo.cpp
  Z80FixupImplicitDefs.cpp
  Z80FrameLowering.cpp
  Z80ISelLowering.cpp
  Z80IndexIV.cpp
  Z80InlineAsmLowering.cpp
  Z80InstrInfo.cpp
  Z80InstructionSelector.cpp
  Z80LegalizerInfo.cpp
  Z80LowerSelect.cpp
  Z80LowerThreadLocal.cpp
  Z80MCInstLower.cpp
  Z80NarrowMemAccess.cpp
  Z80NonReentrant.cpp
  Z80PreEmitPeephole.cpp
  Z80PushPopSpills.cpp
  Z80RegisterBankInfo.cpp
  Z80RegisterInfo.cpp
  Z80SDCCDebug.cpp
  Z80ShiftRotateChain.cpp
  Z80StaticFrameAlloc.cpp
  Z80Subtarget.cpp
  Z80TargetMachine.cpp
  Z80TargetObjectFile.cpp
  Z80TargetTransformInfo.cpp

  DEPENDS
  intrinsics_gen

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  BinaryFormat
  CodeGen
  CodeGenTypes
  Core
  GlobalISel
  IPO
  InstCombine
  LTO
  MC
  Z80Desc
  Z80Info
  Passes
  Scalar
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils

  ADD_TO_COMPONENT
  Z80
)

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
