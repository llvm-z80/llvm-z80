//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file implements the calling convention rules of Z80 targets.
///
//===----------------------------------------------------------------------===//

#include "Z80CallingConv.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80Subtarget.h"
#include "llvm/ADT/Sequence.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGen/TargetCallingConv.h"
#include "llvm/CodeGenTypes/MachineValueType.h"
#include "llvm/IR/CallingConv.h"
#include "llvm/MC/MCRegister.h"
#include "llvm/Support/Alignment.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"
#include <algorithm>

using namespace llvm;
using Z80::Z80CC;

static bool assignRegPair(MCPhysReg Hi, MCPhysReg Lo, unsigned ValNo, MVT ValVT,
                          CCValAssign::LocInfo LocInfo, CCState &State) {
  if (State.isAllocated(Hi) || State.isAllocated(Lo))
    return false;
  State.AllocateReg(Hi);
  State.AllocateReg(Lo);
  // Prevent a later i8 from being allocated to A.
  if (State.getCallingConv() != CallingConv::Z80_Builtin)
    State.AllocateReg(Z80::A);
  for (MCPhysReg Reg : {Lo, Hi})
    State.addLoc(
        CCValAssign::getCustomReg(ValNo, ValVT, Reg, MVT::i16, LocInfo));
  return true;
}

// NOLINTNEXTLINE(readability-identifier-naming)
static bool CC_Z80_Assign_HLDE(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                               CCValAssign::LocInfo &LocInfo,
                               ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  return assignRegPair(Z80::HL, Z80::DE, ValNo, ValVT, LocInfo, State);
}

// NOLINTNEXTLINE(readability-identifier-naming)
static bool CC_Z80_Assign_DEHL(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                               CCValAssign::LocInfo &LocInfo,
                               ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  return assignRegPair(Z80::DE, Z80::HL, ValNo, ValVT, LocInfo, State);
}

// NOLINTNEXTLINE(readability-identifier-naming)
static bool CC_Z80_Assign_DEBC(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                               CCValAssign::LocInfo &LocInfo,
                               ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  return assignRegPair(Z80::DE, Z80::BC, ValNo, ValVT, LocInfo, State);
}

// NOLINTNEXTLINE(readability-identifier-naming)
static bool CC_Z80_BlockRegs(unsigned &ValNo, MVT &ValVT, MVT &LocVT,
                             CCValAssign::LocInfo &LocInfo,
                             ISD::ArgFlagsTy &ArgFlags, CCState &State) {
  for (MCPhysReg Reg : {Z80::A, Z80::B, Z80::C, Z80::D, Z80::E, Z80::H, Z80::L})
    State.AllocateReg(Reg);
  return false;
}

#define GET_CALLING_CONV_IMPL
#include "Z80GenCallingConv.inc"

/// Select the CCAssignFn that places the arguments of \p CC.
static CCAssignFn *getArgAssignFn(Z80CC CC) {
  switch (CC.Kind) {
  case Z80CC::SDCCCall1:
    return CC_SDCCCall1;
  case Z80CC::SDCCCall0:
    return CC_Z80_Stack;
  case Z80CC::SmallC:
    return CC_Z80_SmallC;
  case Z80CC::Z88dkFastCall:
    return CC_Z80_Z88dkFastCall;
  case Z80CC::Builtin:
    return CC_Builtin;
  }
  llvm_unreachable("Unknown calling convention");
}

/// Select the CCAssignFn that places the return value of \p CC.
static CCAssignFn *getRetAssignFn(Z80CC CC) {
  switch (CC.Kind) {
  case Z80CC::SDCCCall1:
  case Z80CC::Builtin:
    return RetCC_SDCCCall1;
  case Z80CC::SDCCCall0:
  case Z80CC::SmallC:
  case Z80CC::Z88dkFastCall:
    return RetCC_SDCCCall0;
  }
  llvm_unreachable("Unknown calling convention");
}

Z80CC Z80::getZ80CC(CallingConv::ID CC, const Triple &TT) {
  switch (CC) {
  case CallingConv::C:
    if (TT.getEnvironment() == Triple::Z88DK)
      return {CC, Z80CC::SDCCCall0};
    return {CC, Z80CC::SDCCCall1};
  case CallingConv::Z80_SDCCCall0:
    return {CC, Z80CC::SDCCCall0};
  case CallingConv::Z80_SmallC:
    return {CC, Z80CC::SmallC};
  case CallingConv::Z80_Z88dkFastCall:
    return {CC, Z80CC::Z88dkFastCall};
  case CallingConv::Z80_Builtin:
    return {CC, Z80CC::Builtin};
  case CallingConv::Z80_SDCCCall1Callee:
    return {CC, Z80CC::SDCCCall1, /*IsZ88dkCallee=*/true};
  case CallingConv::Z80_SDCCCall0Callee:
    return {CC, Z80CC::SDCCCall0, /*IsZ88dkCallee=*/true};
  case CallingConv::Z80_SmallCCallee:
    return {CC, Z80CC::SmallC, /*IsZ88dkCallee=*/true};
  // Generic conventions such as fastcc use __sdcccall(1).
  case CallingConv::Z80_SDCCCall1:
  default:
    return {CC, Z80CC::SDCCCall1};
  }
}

bool Z80::isUnsupportedCCForSubtarget(const MachineFunction &MF, Z80CC CC) {
  // SM83 has no __z88dk_fastcall ABI.
  return MF.getSubtarget<Z80Subtarget>().isSM83() &&
         CC.Kind == Z80CC::Z88dkFastCall;
}

bool Z80::assignArgs(CCState &State, Z80CC CC,
                     ArrayRef<CallLowering::ArgInfo> Args) {
  const DataLayout &DL = State.getMachineFunction().getDataLayout();
  CCAssignFn *AssignFn = getArgAssignFn(CC);

  auto Order = to_vector(seq<unsigned>(0, Args.size()));
  // __smallc pushes the first argument first.
  if (CC.Kind == Z80CC::SmallC)
    std::reverse(Order.begin(), Order.end());

  for (unsigned ValNo : Order) {
    const CallLowering::ArgInfo &Arg = Args[ValNo];
    unsigned Bytes = DL.getTypeStoreSize(Arg.Ty).getFixedValue();
    MVT VT = MVT::getIntegerVT(8 * PowerOf2Ceil(Bytes));

    ISD::ArgFlagsTy Flags = Arg.Flags[0];
    // Values of 3 bytes or over 4 bytes go on the stack as a whole.
    if (!Flags.isByVal() && (Bytes == 3 || Bytes > 4)) {
      Flags.setByVal();
      Flags.setByValSize(Bytes);
    }
    Flags.setMemAlign(Align(1));

    if (AssignFn(ValNo, VT, VT, CCValAssign::Full, Flags, Arg.Ty, State))
      return false;
  }
  return true;
}

unsigned Z80::getSlotBytes(const DataLayout &DL, Type *Ty,
                           const CCValAssign &VA) {
  unsigned Bytes = DL.getTypeStoreSize(Ty).getFixedValue();
  // assignArgs rounds the type of a 3-byte value up to i32.
  return Bytes > 2 ? Bytes : VA.getLocVT().getStoreSize().getFixedValue();
}

SmallVector<Register, 2> Z80::getResultRegs(MachineFunction &MF, Z80CC CC,
                                            Type *RetTy) {
  if (RetTy->isVoidTy())
    return {};
  unsigned Bytes = MF.getDataLayout().getTypeAllocSize(RetTy).getFixedValue();
  if (Bytes == 0 || Bytes > 4)
    return {};

  SmallVector<CCValAssign, 2> Locs;
  CCState State(CC.ID, /*IsVarArg=*/false, MF, Locs, RetTy->getContext());
  // A 3-byte value returns in the same registers as a 4-byte value.
  MVT VT = MVT::getIntegerVT(8 * PowerOf2Ceil(Bytes));
  State.AnalyzeCallResult(VT, RetTy, getRetAssignFn(CC));

  SmallVector<Register, 2> Regs;
  for (const CCValAssign &VA : Locs)
    Regs.push_back(VA.getLocReg());
  return Regs;
}
