//===-- Z80AccumulatorCopies.h - Isolate accumulator operands ---*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Z80 accumulator copy insertion pass.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80ACCUMULATORCOPIES_H
#define LLVM_LIB_TARGET_Z80_Z80ACCUMULATORCOPIES_H

#include "llvm/CodeGen/MachineFunctionAnalysisManager.h"
#include "llvm/IR/Analysis.h"
#include "llvm/IR/PassManager.h"

namespace llvm {

class Z80AccumulatorCopiesPass
    : public RequiredPassInfoMixin<Z80AccumulatorCopiesPass> {
public:
  PreservedAnalyses run(MachineFunction &MF,
                        MachineFunctionAnalysisManager &MFAM);
};

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80ACCUMULATORCOPIES_H
