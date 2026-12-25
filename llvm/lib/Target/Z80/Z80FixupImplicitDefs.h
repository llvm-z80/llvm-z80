//===-- Z80FixupImplicitDefs.h - Fix super-reg implicit-defs ----*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Z80 fixup implicit defs pass.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80FIXUPIMPLICITDEFS_H
#define LLVM_LIB_TARGET_Z80_Z80FIXUPIMPLICITDEFS_H

#include "llvm/CodeGen/MachineFunctionAnalysisManager.h"
#include "llvm/CodeGen/MachineFunctionProperties.h"
#include "llvm/IR/Analysis.h"
#include "llvm/IR/PassManager.h"

namespace llvm {

class Z80FixupImplicitDefsPass
    : public RequiredPassInfoMixin<Z80FixupImplicitDefsPass> {
public:
  MachineFunctionProperties getRequiredProperties() const {
    return MachineFunctionProperties().setNoVRegs();
  }
  PreservedAnalyses run(MachineFunction &MF,
                        MachineFunctionAnalysisManager &MFAM);
};

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80FIXUPIMPLICITDEFS_H
