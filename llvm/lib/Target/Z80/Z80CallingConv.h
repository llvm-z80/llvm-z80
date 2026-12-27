//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file declares the calling convention rules of Z80 targets.
///
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H
#define LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/IR/CallingConv.h"

namespace llvm {

class DataLayout;
class MachineFunction;
class Triple;
class Type;

namespace Z80 {

/// A calling convention of Z80 targets.
struct Z80CC {
  enum KindTy { SDCCCall1, SDCCCall0, SmallC, Z88dkFastCall, Builtin };
  /// The original ID, for LLVM APIs.
  CallingConv::ID ID;
  KindTy Kind;
  /// Whether the function has __z88dk_callee.
  bool IsZ88dkCallee = false;
};

/// Resolve \p CC for the environment of \p TT.
Z80CC getZ80CC(CallingConv::ID CC, const Triple &TT);

/// Whether the subtarget of \p MF does not support the calling convention
/// \p CC.
bool isUnsupportedCCForSubtarget(const MachineFunction &MF, Z80CC CC);

/// Assign a location in \p State to each of \p Args by the convention \p CC.
/// Return false when an argument has no place.
bool assignArgs(CCState &State, Z80CC CC, ArrayRef<CallLowering::ArgInfo> Args);

/// Get the number of stack bytes that an argument of type \p Ty takes at
/// \p VA.
unsigned getSlotBytes(const DataLayout &DL, Type *Ty, const CCValAssign &VA);

/// Get the registers in which a function of convention \p CC returns
/// \p RetTy. The low register is first. The list is empty when \p RetTy does
/// not return in registers.
SmallVector<Register, 2> getResultRegs(MachineFunction &MF, Z80CC CC,
                                       Type *RetTy);

} // namespace Z80
} // namespace llvm

#endif // LLVM_LIB_TARGET_Z80_Z80CALLINGCONV_H
