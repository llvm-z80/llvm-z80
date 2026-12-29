//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file declares the Z80 specific subclass of TargetLowering.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80ISELLOWERING_H
#define LLVM_LIB_TARGET_Z80_Z80ISELLOWERING_H

#include "llvm/CodeGen/TargetLowering.h"

namespace llvm {

class Z80Subtarget;
class Z80TargetMachine;

class Z80TargetLowering : public TargetLowering {
public:
  Z80TargetLowering(const Z80TargetMachine &TM, const Z80Subtarget &STI);

  bool isSelectSupported(SelectSupportKind /*kind*/) const override {
    return false;
  }

  // Soft-float comparison libcalls return a C int, which is 16 bits here.
  IntegerType *getCmpLibcallReturnType(LLVMContext &Ctx) const override {
    return Type::getInt16Ty(Ctx);
  }

  FPImmAction getFPImmAction(const APFloat &Imm, LLT Ty,
                             bool ForCodeSize = false) const override {
    return FPImmAction::Bitcast;
  }

  // A division helper is smaller and usually faster than a double-width
  // multiply.
  bool isIntDivCheap(EVT VT, AttributeList Attr) const override { return true; }

  bool mayBeEmittedAsTailCall(const CallInst *CI) const override {
    return CI->isTailCall();
  }

  void computeKnownBitsForTargetInstr(GISelValueTracking &Analysis, Register R,
                                      KnownBits &Known,
                                      const APInt &DemandedElts,
                                      const MachineRegisterInfo &MRI,
                                      unsigned Depth = 0) const override;

  ConstraintType getConstraintType(StringRef Constraint) const override;

  std::pair<unsigned, const TargetRegisterClass *>
  getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                               StringRef Constraint, MVT VT) const override;

  bool isLegalAddressingMode(const DataLayout &DL, const AddrMode &AM, Type *Ty,
                             unsigned AddrSpace,
                             Instruction *I = nullptr) const override;

  bool isTruncateFree(Type *FromTy, Type *ToTy) const override;

  LLT getOptimalMemOpLLT(const MemOp &Op,
                         const AttributeList &FuncAttributes) const override {
    return LLT::scalar(8);
  }
};

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80ISELLOWERING_H
