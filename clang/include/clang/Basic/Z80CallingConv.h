//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file declares how Z80 calling convention attributes combine.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_BASIC_Z80CALLINGCONV_H
#define LLVM_CLANG_BASIC_Z80CALLINGCONV_H

#include "clang/Basic/Specifiers.h"
#include "llvm/TargetParser/Triple.h"
#include <optional>

namespace clang {

/// The argument-passing base of a Z80 calling convention.
enum class Z80CCBase { SDCCCall1, SDCCCall0, SmallC, Z88dkFastCall };

/// A Z80 calling convention split into a base and the __z88dk_callee modifier.
/// An empty base means only __z88dk_callee is written.
struct Z80CCParts {
  std::optional<Z80CCBase> Base;
  bool Callee = false;
};

/// Return the calling convention for \p P in the environment of \p TT.
/// An empty base becomes the base of CallingConv::C.
CallingConv joinZ80CC(Z80CCParts P, const llvm::Triple &TT);

/// Combine the conventions \p A and \p B written on the same function.
/// Return false when \p A and \p B conflict.
/// Attributes combine in pairs. So __sdcccall(0) __smallc __sdcccall(1) is
/// accepted as __smallc.
bool combineZ80CallingConvs(CallingConv A, CallingConv B,
                            const llvm::Triple &TT, CallingConv &Combined);

} // namespace clang

#endif // LLVM_CLANG_BASIC_Z80CALLINGCONV_H
