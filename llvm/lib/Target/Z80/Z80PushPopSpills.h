//===-- Z80PushPopSpills.h - Spill with PUSH and POP ------------*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Replaces 16-bit spill slots used in stack order with SPILL_PUSH and
// SPILL_POP.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80PUSHPOPSPILLS_H
#define LLVM_LIB_TARGET_Z80_Z80PUSHPOPSPILLS_H

#include "llvm/CodeGen/MachineFunctionAnalysisManager.h"
#include "llvm/IR/Analysis.h"
#include "llvm/IR/PassManager.h"

namespace llvm {

class Z80PushPopSpillsPass
    : public OptionalPassInfoMixin<Z80PushPopSpillsPass> {
public:
  PreservedAnalyses run(MachineFunction &MF,
                        MachineFunctionAnalysisManager &MFAM);
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_Z80_Z80PUSHPOPSPILLS_H
