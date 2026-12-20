//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file defines the TargetTransformInfo implementation for Z80 targets.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80TARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_Z80_Z80TARGETTRANSFORMINFO_H

#include "Z80Subtarget.h"
#include "Z80TargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/BranchProbability.h"

namespace llvm {

class Z80TTIImpl final : public BasicTTIImplBase<Z80TTIImpl> {
  using BaseT = BasicTTIImplBase<Z80TTIImpl>;
  using TTI = TargetTransformInfo;

  friend BaseT;

  const Z80Subtarget *ST;
  const Z80TargetLowering *TLI;
  CodeGenOptLevel OptLevel;

  const Z80Subtarget *getST() const { return ST; }
  const Z80TargetLowering *getTLI() const { return TLI; }

public:
  explicit Z80TTIImpl(const Z80TargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()), OptLevel(TM->getOptLevel()) {}

  BranchProbability getPredictableBranchThreshold() const override {
    return BranchProbability(0, 1);
  }

  bool isValidAddrSpaceCast(unsigned FromAS, unsigned ToAS) const override {
    return true;
  }

  bool isLSRCostLess(const TTI::LSRCost &C1,
                     const TTI::LSRCost &C2) const override;

  bool hasDivRemOp(Type *DataType, bool IsSigned) const override {
    return true;
  }

  bool isExpensiveToSpeculativelyExecute(const Instruction *I) const override;

  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    bool Vector = ClassID == 1;
    return Vector ? 0 : BaseT::getNumberOfRegisters(ClassID);
  }

  bool areInlineCompatible(const Function *Caller,
                           const Function *Callee) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_Z80_Z80TARGETTRANSFORMINFO_H
