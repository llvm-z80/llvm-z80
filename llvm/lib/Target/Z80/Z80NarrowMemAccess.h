//===-- Z80NarrowMemAccess.h - Narrow wide memory access --------*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80NARROWMEMACCESS_H
#define LLVM_LIB_TARGET_Z80_Z80NARROWMEMACCESS_H

#include "llvm/IR/PassManager.h"

namespace llvm {

class Z80NarrowMemAccessPass
    : public OptionalPassInfoMixin<Z80NarrowMemAccessPass> {
public:
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM);
};

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80NARROWMEMACCESS_H
