//===-- Z80.h - Top-level interface for Z80 representation ------*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the entry points for global functions defined in the LLVM
// Z80 back-end.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80_H
#define LLVM_LIB_TARGET_Z80_Z80_H

#include "llvm/Pass.h"

namespace llvm {

FunctionPass *createZ80PreLegalizerCombiner();
FunctionPass *createZ80ShiftRotateChainPass();
FunctionPass *createZ80PostLegalizerCombiner();
FunctionPass *createZ80LowerSelectPass();

void initializeZ80AccumulatorCopiesPass(PassRegistry &);
void initializeZ80BranchCleanupPass(PassRegistry &);
void initializeZ80CheckUnsupportedPass(PassRegistry &);
void initializeZ80PreLegalizerCombinerPass(PassRegistry &);
void initializeZ80PostLegalizerCombinerPass(PassRegistry &);
void initializeZ80ExpandPseudoPass(PassRegistry &);
void initializeZ80FixupImplicitDefsPass(PassRegistry &);
void initializeZ80NarrowMemAccessPass(PassRegistry &);
void initializeZ80PreEmitPeepholePass(PassRegistry &);
void initializeZ80LowerSelectPass(PassRegistry &);
void initializeZ80ShiftRotateChainPass(PassRegistry &);

} // namespace llvm

#endif // not LLVM_LIB_TARGET_Z80_Z80_H
