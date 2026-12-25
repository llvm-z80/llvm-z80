//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file contains the Z80 codegen pipeline builder.
///
//===----------------------------------------------------------------------===//

#include "Z80.h"
#include "Z80AccumulatorCopies.h"
#include "Z80AsmPrinter.h"
#include "Z80BranchCleanup.h"
#include "Z80CheckUnsupported.h"
#include "Z80ExpandPseudo.h"
#include "Z80FixupImplicitDefs.h"
#include "Z80IndexIV.h"
#include "Z80LowerThreadLocal.h"
#include "Z80NarrowMemAccess.h"
#include "Z80NonReentrant.h"
#include "Z80PreEmitPeephole.h"
#include "Z80PushPopSpills.h"
#include "Z80StaticFrameAlloc.h"
#include "Z80TargetMachine.h"

#include "llvm/CodeGen/AtomicExpand.h"
#include "llvm/CodeGen/BranchRelaxation.h"
#include "llvm/CodeGen/GlobalISel/IRTranslator.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelect.h"
#include "llvm/CodeGen/GlobalISel/Legalizer.h"
#include "llvm/CodeGen/GlobalISel/Localizer.h"
#include "llvm/CodeGen/GlobalISel/RegBankSelect.h"
#include "llvm/CodeGen/MachineCopyPropagation.h"
#include "llvm/Passes/CodeGenPassBuilder.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Transforms/InstCombine/InstCombine.h"

using namespace llvm;

namespace {

class Z80CodeGenPassBuilder : public CodeGenPassBuilder {
  using Base = CodeGenPassBuilder;

  Z80TargetMachine &getTM() const {
    return static_cast<Z80TargetMachine &>(TM);
  }

public:
  explicit Z80CodeGenPassBuilder(Z80TargetMachine &TM,
                                 const CGPassBuilderOption &Opts,
                                 PassInstrumentationCallbacks *PIC)
      : CodeGenPassBuilder(TM, Opts, PIC) {}

protected:
  void addIRPasses(PassManagerWrapper &PMW) override;
  Error addIRTranslator(PassManagerWrapper &PMW) override;
  void addPreLegalizeMachineIR(PassManagerWrapper &PMW) override;
  Error addLegalizeMachineIR(PassManagerWrapper &PMW) override;
  void addPreRegBankSelect(PassManagerWrapper &PMW) override;
  Error addRegBankSelect(PassManagerWrapper &PMW) override;
  void addPreGlobalInstructionSelect(PassManagerWrapper &PMW) override;
  Error addGlobalInstructionSelect(PassManagerWrapper &PMW) override;
  void addPreRegAlloc(PassManagerWrapper &PMW) override;
  Error addRegAssignAndRewriteOptimized(PassManagerWrapper &PMW) override;
  void addPreSched2(PassManagerWrapper &PMW) override;
  void addPreEmitPass(PassManagerWrapper &PMW) override;
  void addAsmPrinterBegin(PassManagerWrapper &PMW) override;
  void addAsmPrinter(PassManagerWrapper &PMW) override;
  void addAsmPrinterEnd(PassManagerWrapper &PMW) override;
};

} // namespace

void Z80CodeGenPassBuilder::addIRPasses(PassManagerWrapper &PMW) {
  flushFPMsToMPM(PMW);
  // Turn thread-local variables into ordinary globals.
  addModulePass(Z80LowerThreadLocalPass(TM), PMW);
  // Report IR the backend cannot lower and rewrite what it can.
  addFunctionPass(Z80CheckUnsupportedPass(), PMW);
  addFunctionPass(AtomicExpandPass(TM), PMW);

  // Whole-module analysis behind the static frame allocation.
  if (getTM().useStaticFrames()) {
    flushFPMsToMPM(PMW);
    addModulePass(Z80NonReentrantPass(getTM()), PMW);
  }

  Base::addIRPasses(PMW);
  if (getOptLevel() != CodeGenOptLevel::None) {
    // Clean up after LSR in particular.
    addFunctionPass(InstCombinePass(), PMW);
    // Narrow the wide integer accesses InstCombine made of small memcpys to
    // the bytes in use.
    addFunctionPass(Z80NarrowMemAccessPass(), PMW);
  }
}

Error Z80CodeGenPassBuilder::addIRTranslator(PassManagerWrapper &PMW) {
  addMachineFunctionPass(IRTranslatorPass(getOptLevel()), PMW);
  return Error::success();
}

void Z80CodeGenPassBuilder::addPreLegalizeMachineIR(PassManagerWrapper &PMW) {
  if (getOptLevel() != CodeGenOptLevel::None) {
    // Run the generic combines and narrow arithmetic to the bytes in use.
    addMachineFunctionPass(Z80PreLegalizerCombinerPass(), PMW);
    // Continue each constant shift of a value from the next smaller shift.
    addMachineFunctionPass(Z80ShiftRotateChainPass(), PMW);
  }
}

Error Z80CodeGenPassBuilder::addLegalizeMachineIR(PassManagerWrapper &PMW) {
  addMachineFunctionPass(LegalizerPass(), PMW);
  return Error::success();
}

void Z80CodeGenPassBuilder::addPreRegBankSelect(PassManagerWrapper &PMW) {
  // Clean up after the legalizer with combines that keep the code legal.
  if (getOptLevel() != CodeGenOptLevel::None)
    addMachineFunctionPass(Z80PostLegalizerCombinerPass(), PMW);
  // Lower each G_SELECT to a branch and a G_PHI.
  addMachineFunctionPass(Z80LowerSelectPass(), PMW);
}

Error Z80CodeGenPassBuilder::addRegBankSelect(PassManagerWrapper &PMW) {
  addMachineFunctionPass(RegBankSelectPass(), PMW);
  return Error::success();
}

void Z80CodeGenPassBuilder::addPreGlobalInstructionSelect(
    PassManagerWrapper &PMW) {
  // Rematerialize constants in each block that uses them.
  addMachineFunctionPass(LocalizerPass(), PMW);
}

Error Z80CodeGenPassBuilder::addGlobalInstructionSelect(
    PassManagerWrapper &PMW) {
  addMachineFunctionPass(InstructionSelectPass(getOptLevel()), PMW);
  return Error::success();
}

void Z80CodeGenPassBuilder::addPreRegAlloc(PassManagerWrapper &PMW) {
  // The machine SSA passes fold away the copies that give accumulator
  // operands registers of their own; put them back before allocation.
  addMachineFunctionPass(Z80AccumulatorCopiesPass(), PMW);
}

Error Z80CodeGenPassBuilder::addRegAssignAndRewriteOptimized(
    PassManagerWrapper &PMW) {
  if (Error Err = Base::addRegAssignAndRewriteOptimized(PMW))
    return Err;

  // Work around https://github.com/llvm/llvm-project/issues/156428 and
  // https://github.com/llvm/llvm-project/issues/194889.
  // TODO: Remove this once both upstream bugs are fixed.
  addMachineFunctionPass(Z80FixupImplicitDefsPass(), PMW);

  // Replace spill slots with PUSH and POP before stack slot coloring.
  if (getOptLevel() != CodeGenOptLevel::None)
    addMachineFunctionPass(Z80PushPopSpillsPass(), PMW);
  return Error::success();
}

void Z80CodeGenPassBuilder::addPreSched2(PassManagerWrapper &PMW) {
  // Work around pass for
  // https://github.com/llvm/llvm-project/issues/156428 and
  // https://github.com/llvm/llvm-project/issues/194889.
  // TODO: Remove this once both upstream bugs are fixed.
  addMachineFunctionPass(Z80FixupImplicitDefsPass(), PMW);

  // Every function's frame is final past PEI, so the static frames can be
  // allocated module-wide and the placeholder operands resolved. We run this
  // before the late peepholes so they see the final operands.
  if (getTM().useStaticFrames()) {
    flushFPMsToMPM(PMW);
    addModulePass(Z80StaticFrameAllocPass(), PMW);
  }

  if (getOptLevel() != CodeGenOptLevel::None) {
    // Simplify the expanded instruction sequences.
    addMachineFunctionPass(Z80PreEmitPeepholePass(), PMW);
    // Run MachineCopyPropagation again with UseCopyInstr to remove the LD r,r'
    // copies left by Z80PreEmitPeephole.
    addMachineFunctionPass(MachineCopyPropagationPass(/*UseCopyInstr=*/true),
                           PMW);
  }
}

void Z80CodeGenPassBuilder::addPreEmitPass(PassManagerWrapper &PMW) {
  addMachineFunctionPass(BranchRelaxationPass(), PMW);
  // Expand pseudos that split MBBs after branch relaxation.
  addMachineFunctionPass(Z80ExpandPseudoPass(), PMW);
  // Fold branches into JP cc, RET cc and conditional tail calls.
  if (getOptLevel() != CodeGenOptLevel::None)
    addMachineFunctionPass(Z80BranchCleanupPass(), PMW);
}

void Z80CodeGenPassBuilder::addAsmPrinterBegin(PassManagerWrapper &PMW) {
  addModulePass(Z80AsmPrinterBeginPass(), PMW, /*Force=*/true);
}

void Z80CodeGenPassBuilder::addAsmPrinter(PassManagerWrapper &PMW) {
  addMachineFunctionPass(Z80AsmPrinterPass(), PMW);
}

void Z80CodeGenPassBuilder::addAsmPrinterEnd(PassManagerWrapper &PMW) {
  addModulePass(Z80AsmPrinterEndPass(), PMW, /*Force=*/true);
}

void Z80TargetMachine::registerPassBuilderCallbacks(PassBuilder &PB) {
#define GET_PASS_REGISTRY "Z80PassRegistry.def"
#include "llvm/Passes/TargetPassRegistry.inc"

  PB.registerLateLoopOptimizationsEPCallback(
      [](LoopPassManager &PM, OptimizationLevel Level) {
        if (Level != OptimizationLevel::O0) {
          // Rewrite loop GEP indices that fit in a byte to use 8-bit IVs.
          PM.addPass(Z80IndexIV());
        }
      });
}

Error Z80TargetMachine::buildCodeGenPipeline(
    ModulePassManager &MPM, ModuleAnalysisManager &MAM, raw_pwrite_stream &Out,
    raw_pwrite_stream *DwoOut, CodeGenFileType FileType,
    const CGPassBuilderOption &Opt, MCContext &Ctx,
    PassInstrumentationCallbacks *PIC) {
  auto CGPB = Z80CodeGenPassBuilder(*this, Opt, PIC);
  return CGPB.buildPipeline(MPM, MAM, Out, DwoOut, FileType, Ctx);
}
