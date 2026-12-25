//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Combines on generic MachineInstrs before legalization.
///
//===----------------------------------------------------------------------===//

#include "Z80.h"
#include "Z80Subtarget.h"
#include "llvm/ADT/bit.h"
#include "llvm/CodeGen/GlobalISel/CSEInfo.h"
#include "llvm/CodeGen/GlobalISel/Combiner.h"
#include "llvm/CodeGen/GlobalISel/CombinerHelper.h"
#include "llvm/CodeGen/GlobalISel/CombinerInfo.h"
#include "llvm/CodeGen/GlobalISel/GIMatchTableExecutorImpl.h"
#include "llvm/CodeGen/GlobalISel/GISelValueTracking.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineDominators.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachinePassManager.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGenTypes/LowLevelType.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"
#include <cstdint>

#define GET_GICOMBINER_DEPS
#include "Z80GenPreLegalizeGICombiner.inc"
#undef GET_GICOMBINER_DEPS

#define DEBUG_TYPE "z80-prelegalizer-combiner"

using namespace llvm;

// Whether the 16-bit G_SDIV or G_SREM \p MI should become a byte division.
static bool matchNarrowByteDivision(MachineInstr &MI,
                                    const CombinerHelper &Helper) {
  if (MI.getMF()->getFunction().hasMinSize())
    return false;
  // These are handled by generic combine rules.
  MachineInstr *Other;
  if (Helper.matchOperandIsKnownToBeAPowerOfTwo(MI.getOperand(2),
                                                /*OrNegative=*/true) ||
      Helper.matchCombineDivRem(MI, Other))
    return false;
  GISelValueTracking &VT = *Helper.getValueTracking();
  return VT.computeNumSignBits(MI.getOperand(1).getReg()) > 8 &&
         VT.computeNumSignBits(MI.getOperand(2).getReg()) > 8;
}

// Whether the G_MUL \p MI should become a 16-bit multiply.
static bool matchNarrowSmallMul(MachineInstr &MI,
                                const CombinerHelper &Helper) {
  const MachineRegisterInfo &MRI = MI.getMF()->getRegInfo();
  LLT Ty = MRI.getType(MI.getOperand(0).getReg());
  if (!Ty.isScalar() || Ty.getSizeInBits() <= 16)
    return false;
  GISelValueTracking &VT = *Helper.getValueTracking();
  return VT.getKnownBits(MI.getOperand(1).getReg()).countMaxActiveBits() +
             VT.getKnownBits(MI.getOperand(2).getReg()).countMaxActiveBits() <=
         16;
}

// Expand the 16-bit G_MUL \p MI by a constant into shifts and adds.
// Return false when the expansion is too long.
static bool matchMulByConstant(MachineInstr &MI, MachineRegisterInfo &MRI,
                               BuildFnTy &MatchInfo) {
  auto C = getIConstantVRegValWithLookThrough(MI.getOperand(2).getReg(), MRI);
  if (!C)
    return false;
  uint64_t K = C->Value.getZExtValue();
  // A shift per bit below the top set bit and an add per further set bit.
  if (K <= 1 || Log2_64(K) + llvm::popcount(K) - 1 > 12)
    return false;

  Register Dst = MI.getOperand(0).getReg();
  Register X = MI.getOperand(1).getReg();
  MatchInfo = [=](MachineIRBuilder &B) {
    LLT S8 = LLT::scalar(8);
    LLT S16 = LLT::scalar(16);
    // x * 10 -> ((x << 2) + x) << 1, from the top bit down
    Register Acc = X;
    unsigned Shift = 0;
    for (unsigned Bit = Log2_64(K); Bit-- > 0;) {
      ++Shift;
      if (!((K >> Bit) & 1))
        continue;
      auto Shl = B.buildShl(S16, Acc, B.buildConstant(S8, Shift));
      Acc = B.buildAdd(Bit ? DstOp(S16) : DstOp(Dst), Shl, X).getReg(0);
      Shift = 0;
    }
    if (Shift)
      B.buildShl(Dst, Acc, B.buildConstant(S8, Shift));
  };
  return true;
}

namespace {

#define GET_GICOMBINER_TYPES
#include "Z80GenPreLegalizeGICombiner.inc"
#undef GET_GICOMBINER_TYPES

class Z80PreLegalizerCombinerImpl : public Combiner {
protected:
  const CombinerHelper Helper;
  const Z80PreLegalizerCombinerImplRuleConfig &RuleConfig;
  const Z80Subtarget &STI;

public:
  Z80PreLegalizerCombinerImpl(
      MachineFunction &MF, CombinerInfo &CInfo, GISelValueTracking &VT,
      GISelCSEInfo *CSEInfo,
      const Z80PreLegalizerCombinerImplRuleConfig &RuleConfig,
      const Z80Subtarget &STI, MachineDominatorTree *MDT,
      const LegalizerInfo *LI);

  static const char *getName() { return "Z80PreLegalizerCombiner"; }

  bool tryCombineAll(MachineInstr &I) const override;

private:
#define GET_GICOMBINER_CLASS_MEMBERS
#include "Z80GenPreLegalizeGICombiner.inc"
#undef GET_GICOMBINER_CLASS_MEMBERS
};

#define GET_GICOMBINER_IMPL
#include "Z80GenPreLegalizeGICombiner.inc"
#undef GET_GICOMBINER_IMPL

} // end anonymous namespace

Z80PreLegalizerCombinerImpl::Z80PreLegalizerCombinerImpl(
    MachineFunction &MF, CombinerInfo &CInfo, GISelValueTracking &VT,
    GISelCSEInfo *CSEInfo,
    const Z80PreLegalizerCombinerImplRuleConfig &RuleConfig,
    const Z80Subtarget &STI, MachineDominatorTree *MDT, const LegalizerInfo *LI)
    : Combiner(MF, CInfo, &VT, CSEInfo),
      Helper(Observer, B, /*IsPreLegalize*/ true, &VT, MDT, LI),
      RuleConfig(RuleConfig), STI(STI),
#define GET_GICOMBINER_CONSTRUCTOR_INITS
#include "Z80GenPreLegalizeGICombiner.inc"
#undef GET_GICOMBINER_CONSTRUCTOR_INITS
{
}

PreservedAnalyses
Z80PreLegalizerCombinerPass::run(MachineFunction &MF,
                                 MachineFunctionAnalysisManager &MFAM) {
  if (MF.getProperties().hasFailedISel())
    return PreservedAnalyses::all();
  const Function &F = MF.getFunction();
  bool EnableOpt = MF.getTarget().getOptLevel() != CodeGenOptLevel::None &&
                   !F.hasOptNone() && !shouldSkipOptimizationForOptBisect(F);

  const Z80Subtarget &ST = MF.getSubtarget<Z80Subtarget>();
  const auto *LI = ST.getLegalizerInfo();

  Z80PreLegalizerCombinerImplRuleConfig RuleConfig;
  if (!RuleConfig.parseCommandLineOption())
    reportFatalUsageError("Invalid rule identifier");

  GISelValueTracking *VT = &MFAM.getResult<GISelValueTrackingAnalysis>(MF);
  MachineDominatorTree *MDT = &MFAM.getResult<MachineDominatorTreeAnalysis>(MF);
  GISelCSEInfo *CSEInfo = MFAM.getResult<GISelCSEAnalysis>(MF).get();

  CombinerInfo CInfo(/*AllowIllegalOps*/ true, /*ShouldLegalizeIllegal*/ false,
                     /*LegalizerInfo*/ nullptr, EnableOpt, F.hasOptSize(),
                     F.hasMinSize());
  CInfo.MaxIterations = 1;
  CInfo.ObserverLvl = CombinerInfo::ObserverLevel::SinglePass;
  CInfo.EnableFullDCE = true;
  Z80PreLegalizerCombinerImpl Impl(MF, CInfo, *VT, CSEInfo, RuleConfig, ST, MDT,
                                   LI);
  if (!Impl.combineMachineInstrs())
    return PreservedAnalyses::all();
  return getMachineFunctionPassPreservedAnalyses()
      .preserveSet<CFGAnalyses>()
      .preserve<GISelCSEAnalysis>()
      .preserve<GISelValueTrackingAnalysis>();
}
