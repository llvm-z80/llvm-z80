//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Post-legalization combines on generic MachineInstrs.
///
//===----------------------------------------------------------------------===//

#include "Z80.h"
#include "Z80Subtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/CodeGen/GlobalISel/CSEInfo.h"
#include "llvm/CodeGen/GlobalISel/Combiner.h"
#include "llvm/CodeGen/GlobalISel/CombinerHelper.h"
#include "llvm/CodeGen/GlobalISel/CombinerInfo.h"
#include "llvm/CodeGen/GlobalISel/GIMatchTableExecutorImpl.h"
#include "llvm/CodeGen/GlobalISel/GISelValueTracking.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineDominators.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/CodeGenTypes/LowLevelType.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Pass.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/ErrorHandling.h"
#include <cassert>
#include <cstdint>
#include <optional>

#define GET_GICOMBINER_DEPS
#include "Z80GenPostLegalizeGICombiner.inc"
#undef GET_GICOMBINER_DEPS

#define DEBUG_TYPE "z80-postlegalizer-combiner"

using namespace llvm;

// ptr_add (global_value @g + o), c -> global_value @g + (o + c)
// Applied from the fold_global_offset pattern in Z80Combine.td.
// The localizer then rematerializes the address next to each use.
static void applyFoldGlobalOffset(MachineInstr &MI, const MachineOperand &GVOp,
                                  const MachineOperand &Imm,
                                  MachineIRBuilder &B) {
  // Pointer arithmetic wraps at 16 bits. Keep the addend in that range.
  int16_t Offset =
      static_cast<int16_t>(GVOp.getOffset() + Imm.getCImm()->getSExtValue());
  auto GV = B.buildGlobalValue(MI.getOperand(0), GVOp.getGlobal());
  GV->getOperand(1).setOffset(Offset);
  MI.eraseFromParent();
}

// icmp ugt, x, c -> icmp uge, x, c + 1
// icmp ule, x, c -> icmp ult, x, c + 1
static bool matchAdjustICmpImm(MachineInstr &MI, MachineRegisterInfo &MRI,
                               BuildFnTy &MatchInfo) {
  bool IsICmp = MI.getOpcode() == TargetOpcode::G_ICMP;
  auto Pred = static_cast<CmpInst::Predicate>(
      IsICmp ? MI.getOperand(1).getPredicate() : MI.getOperand(1).getImm());
  if (Pred != CmpInst::ICMP_UGT && Pred != CmpInst::ICMP_ULE)
    return false;

  // G_Z80_ICMP32/64 take the parts of both sides, low part first.
  unsigned NumParts = (MI.getNumOperands() - 2) / 2;
  unsigned RHSIdx = 2 + NumParts;
  LLT PartTy = MRI.getType(MI.getOperand(RHSIdx).getReg());
  if (!PartTy.isScalar())
    return false;
  APInt C;
  for (unsigned I = 0; I != NumParts; ++I) {
    std::optional<APInt> Part =
        getIConstantVRegVal(MI.getOperand(RHSIdx + I).getReg(), MRI);
    if (!Part)
      return false;
    C = I ? Part->concat(C) : *Part;
  }
  if (C.isMaxValue())
    return false;

  MatchInfo = [=, &MI](MachineIRBuilder &B) {
    APInt NewC = C + 1;
    unsigned PartBits = PartTy.getSizeInBits();
    SmallVector<Register, 4> RHS;
    for (unsigned I = 0; I != NumParts; ++I)
      RHS.push_back(
          B.buildConstant(PartTy, NewC.extractBits(PartBits, I * PartBits))
              .getReg(0));
    CmpInst::Predicate NewPred = ICmpInst::getFlippedStrictnessPredicate(Pred);
    auto NewMI = B.buildInstr(MI.getOpcode()).addDef(MI.getOperand(0).getReg());
    if (IsICmp)
      NewMI.addPredicate(NewPred);
    else
      NewMI.addImm(NewPred);
    for (unsigned I = 0; I != NumParts; ++I)
      NewMI.addUse(MI.getOperand(2 + I).getReg());
    for (Register R : RHS)
      NewMI.addUse(R);
  };
  return true;
}

namespace {

#define GET_GICOMBINER_TYPES
#include "Z80GenPostLegalizeGICombiner.inc"
#undef GET_GICOMBINER_TYPES

class Z80PostLegalizerCombinerImpl : public Combiner {
protected:
  const CombinerHelper Helper;
  const Z80PostLegalizerCombinerImplRuleConfig &RuleConfig;
  const Z80Subtarget &STI;

public:
  Z80PostLegalizerCombinerImpl(
      MachineFunction &MF, CombinerInfo &CInfo, GISelValueTracking &VT,
      GISelCSEInfo *CSEInfo,
      const Z80PostLegalizerCombinerImplRuleConfig &RuleConfig,
      const Z80Subtarget &STI, MachineDominatorTree *MDT,
      const LegalizerInfo *LI);

  static const char *getName() { return "Z80PostLegalizerCombiner"; }

  bool tryCombineAll(MachineInstr &I) const override;

private:
#define GET_GICOMBINER_CLASS_MEMBERS
#include "Z80GenPostLegalizeGICombiner.inc"
#undef GET_GICOMBINER_CLASS_MEMBERS
};

#define GET_GICOMBINER_IMPL
#include "Z80GenPostLegalizeGICombiner.inc"
#undef GET_GICOMBINER_IMPL

class Z80PostLegalizerCombiner : public MachineFunctionPass {
public:
  static char ID;

  Z80PostLegalizerCombiner();

  StringRef getPassName() const override { return "Z80PostLegalizerCombiner"; }

protected:
  bool runOnMachineFunction(MachineFunction &MF) override;
  void getAnalysisUsage(AnalysisUsage &AU) const override;

private:
  Z80PostLegalizerCombinerImplRuleConfig RuleConfig;
};
} // end anonymous namespace

Z80PostLegalizerCombinerImpl::Z80PostLegalizerCombinerImpl(
    MachineFunction &MF, CombinerInfo &CInfo, GISelValueTracking &VT,
    GISelCSEInfo *CSEInfo,
    const Z80PostLegalizerCombinerImplRuleConfig &RuleConfig,
    const Z80Subtarget &STI, MachineDominatorTree *MDT, const LegalizerInfo *LI)
    : Combiner(MF, CInfo, &VT, CSEInfo),
      Helper(Observer, B, /*IsPreLegalize*/ false, &VT, MDT, LI),
      RuleConfig(RuleConfig), STI(STI),
#define GET_GICOMBINER_CONSTRUCTOR_INITS
#include "Z80GenPostLegalizeGICombiner.inc"
#undef GET_GICOMBINER_CONSTRUCTOR_INITS
{
}

void Z80PostLegalizerCombiner::getAnalysisUsage(AnalysisUsage &AU) const {
  AU.addRequired<TargetPassConfig>();
  AU.setPreservesCFG();
  getSelectionDAGFallbackAnalysisUsage(AU);
  AU.addRequired<GISelValueTrackingAnalysisLegacy>();
  AU.addPreserved<GISelValueTrackingAnalysisLegacy>();
  AU.addRequired<MachineDominatorTreeWrapperPass>();
  AU.addRequired<GISelCSEAnalysisWrapperPass>();
  AU.addPreserved<GISelCSEAnalysisWrapperPass>();
  MachineFunctionPass::getAnalysisUsage(AU);
}

Z80PostLegalizerCombiner::Z80PostLegalizerCombiner() : MachineFunctionPass(ID) {
  if (!RuleConfig.parseCommandLineOption())
    reportFatalUsageError("Invalid rule identifier");
}

bool Z80PostLegalizerCombiner::runOnMachineFunction(MachineFunction &MF) {
  if (MF.getProperties().hasFailedISel())
    return false;
  assert(MF.getProperties().hasLegalized() && "Expected a legalized function?");
  const Function &F = MF.getFunction();
  bool EnableOpt =
      MF.getTarget().getOptLevel() != CodeGenOptLevel::None && !skipFunction(F);

  const Z80Subtarget &ST = MF.getSubtarget<Z80Subtarget>();
  const auto *LI = ST.getLegalizerInfo();

  GISelValueTracking *VT =
      &getAnalysis<GISelValueTrackingAnalysisLegacy>().get(MF);
  MachineDominatorTree *MDT =
      &getAnalysis<MachineDominatorTreeWrapperPass>().getDomTree();
  TargetPassConfig *TPC = &getAnalysis<TargetPassConfig>();
  GISelCSEAnalysisWrapper &Wrapper =
      getAnalysis<GISelCSEAnalysisWrapperPass>().getCSEWrapper();
  auto *CSEInfo = &Wrapper.get(TPC->getCSEConfig());

  CombinerInfo CInfo(/*AllowIllegalOps*/ true, /*ShouldLegalizeIllegal*/ false,
                     /*LegalizerInfo*/ nullptr, EnableOpt, F.hasOptSize(),
                     F.hasMinSize());
  Z80PostLegalizerCombinerImpl Impl(MF, CInfo, *VT, CSEInfo, RuleConfig, ST,
                                    MDT, LI);
  return Impl.combineMachineInstrs();
}

char Z80PostLegalizerCombiner::ID = 0;
INITIALIZE_PASS_BEGIN(Z80PostLegalizerCombiner, DEBUG_TYPE,
                      "Combine Z80 MachineInstrs after legalization", false,
                      false)
INITIALIZE_PASS_DEPENDENCY(TargetPassConfig)
INITIALIZE_PASS_DEPENDENCY(GISelValueTrackingAnalysisLegacy)
INITIALIZE_PASS_DEPENDENCY(GISelCSEAnalysisWrapperPass)
INITIALIZE_PASS_END(Z80PostLegalizerCombiner, DEBUG_TYPE,
                    "Combine Z80 MachineInstrs after legalization", false,
                    false)

FunctionPass *llvm::createZ80PostLegalizerCombiner() {
  return new Z80PostLegalizerCombiner();
}
