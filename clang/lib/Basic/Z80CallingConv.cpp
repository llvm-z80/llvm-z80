//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file implements how Z80 calling convention attributes combine.
///
//===----------------------------------------------------------------------===//

#include "clang/Basic/Z80CallingConv.h"
#include "clang/Basic/Specifiers.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/TargetParser/Triple.h"
#include <optional>

using namespace clang;

/// Return the base of CallingConv::C in the environment of \p TT.
static Z80CCBase defaultZ80CCBase(const llvm::Triple &TT) {
  return TT.getEnvironment() == llvm::Triple::Z88DK ? Z80CCBase::SDCCCall0
                                                    : Z80CCBase::SDCCCall1;
}

/// Split \p CC into a base and the __z88dk_callee modifier.
/// Return nullopt when \p CC is not a Z80 calling convention.
static std::optional<Z80CCParts> splitZ80CC(CallingConv CC,
                                            const llvm::Triple &TT) {
  Z80CCBase Default = defaultZ80CCBase(TT);
  Z80CCParts P;
  switch (CC) {
  case CC_C:
    P.Base = Default;
    break;
  case CC_Z80SDCCCall1:
    P.Base = Z80CCBase::SDCCCall1;
    break;
  case CC_Z80SDCCCall0:
    P.Base = Z80CCBase::SDCCCall0;
    break;
  case CC_Z80SmallC:
    P.Base = Z80CCBase::SmallC;
    break;
  case CC_Z80Z88dkFastCall:
    P.Base = Z80CCBase::Z88dkFastCall;
    break;
  case CC_Z80SDCCCall1Callee:
    P = {Z80CCBase::SDCCCall1, true};
    break;
  case CC_Z80SDCCCall0Callee:
    P = {Z80CCBase::SDCCCall0, true};
    break;
  case CC_Z80SmallCCallee:
    P = {Z80CCBase::SmallC, true};
    break;
  default:
    return std::nullopt;
  }
  // __z88dk_callee alone takes the base of the other attribute.
  if (P.Callee && P.Base == Default)
    P.Base = std::nullopt;
  return P;
}

/// Merge two different bases. Return nullopt when \p A and \p B conflict.
/// __z88dk_fastcall overrides every other base. __smallc overrides
/// __sdcccall(0) and __sdcccall(1).
static std::optional<Z80CCBase> mergeZ80CCBases(Z80CCBase A, Z80CCBase B) {
  if (A == Z80CCBase::Z88dkFastCall || B == Z80CCBase::Z88dkFastCall)
    return Z80CCBase::Z88dkFastCall;
  if (A == Z80CCBase::SmallC || B == Z80CCBase::SmallC)
    return Z80CCBase::SmallC;
  return std::nullopt;
}

CallingConv clang::joinZ80CC(Z80CCParts P, const llvm::Triple &TT) {
  Z80CCBase Default = defaultZ80CCBase(TT);
  Z80CCBase Base = P.Base.value_or(Default);
  if (!P.Callee && Base == Default)
    return CC_C;
  switch (Base) {
  case Z80CCBase::SDCCCall1:
    return P.Callee ? CC_Z80SDCCCall1Callee : CC_Z80SDCCCall1;
  case Z80CCBase::SDCCCall0:
    return P.Callee ? CC_Z80SDCCCall0Callee : CC_Z80SDCCCall0;
  case Z80CCBase::SmallC:
    return P.Callee ? CC_Z80SmallCCallee : CC_Z80SmallC;
  case Z80CCBase::Z88dkFastCall:
    // __z88dk_fastcall passes no argument on the stack. So __z88dk_callee has
    // no effect.
    return CC_Z80Z88dkFastCall;
  }
  llvm_unreachable("bad Z80 calling-convention base");
}

bool clang::combineZ80CallingConvs(CallingConv A, CallingConv B,
                                   const llvm::Triple &TT,
                                   CallingConv &Combined) {
  std::optional<Z80CCParts> PA = splitZ80CC(A, TT);
  std::optional<Z80CCParts> PB = splitZ80CC(B, TT);
  if (!PA || !PB)
    return false;
  Z80CCParts P = {PA->Base ? PA->Base : PB->Base, PA->Callee || PB->Callee};
  if (PA->Base && PB->Base && *PA->Base != *PB->Base) {
    P.Base = mergeZ80CCBases(*PA->Base, *PB->Base);
    if (!P.Base)
      return false;
  }
  Combined = joinZ80CC(P, TT);
  return true;
}
