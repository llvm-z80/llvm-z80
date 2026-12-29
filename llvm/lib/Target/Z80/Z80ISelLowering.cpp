//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file implements the Z80 specific subclass of TargetLowering.
///
//===----------------------------------------------------------------------===//

#include "Z80ISelLowering.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"
#include "Z80TargetMachine.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/Support/KnownBits.h"

using namespace llvm;

Z80TargetLowering::Z80TargetLowering(const Z80TargetMachine &TM,
                                     const Z80Subtarget &STI)
    : TargetLowering(TM, STI) {
  addRegisterClass(MVT::i8, &Z80::GR8RegClass);
  addRegisterClass(MVT::i16, &Z80::GR16RegClass);
  computeRegisterProperties(STI.getRegisterInfo());

  setBooleanContents(ZeroOrOneBooleanContent);
  setStackPointerRegisterToSaveRestore(Z80::SP);
  setMaxAtomicSizeInBitsSupported(8);

  // Below seven cases, compares are usually faster than a jump table.
  setMinimumJumpTableEntries(7);
}

void Z80TargetLowering::computeKnownBitsForTargetInstr(
    GISelValueTracking &Analysis, Register R, KnownBits &Known,
    const APInt &DemandedElts, const MachineRegisterInfo &MRI,
    unsigned Depth) const {
  switch (MRI.getVRegDef(R)->getOpcode()) {
  case Z80::G_Z80_ICMP32:
  case Z80::G_Z80_ICMP64:
    Known.Zero.setBitsFrom(1);
    return;
  default:
    return;
  }
}

TargetLowering::ConstraintType
Z80TargetLowering::getConstraintType(StringRef Constraint) const {
  return StringSwitch<ConstraintType>(Constraint)
      .Cases({"a", "b", "c", "d", "e", "h", "l"}, C_Register)
      .Default(TargetLowering::getConstraintType(Constraint));
}

std::pair<unsigned, const TargetRegisterClass *>
Z80TargetLowering::getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                                                StringRef Constraint,
                                                MVT VT) const {
  std::pair<unsigned, const TargetRegisterClass *> R =
      TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    default:
      break;
    case 'r':
      R = {0U, VT == MVT::i16 ? &Z80::GR16RegClass : &Z80::GR8RegClass};
      break;
    case 'a':
      R = {Z80::A, &Z80::GR8RegClass};
      break;
    case 'b':
      R = {Z80::B, &Z80::GR8RegClass};
      break;
    case 'c':
      R = {Z80::C, &Z80::GR8RegClass};
      break;
    case 'd':
      R = {Z80::D, &Z80::GR8RegClass};
      break;
    case 'e':
      R = {Z80::E, &Z80::GR8RegClass};
      break;
    case 'h':
      R = {Z80::H, &Z80::GR8RegClass};
      break;
    case 'l':
      R = {Z80::L, &Z80::GR8RegClass};
      break;
    }
  }

  // Reject a register too small for the value.
  if (R.second && VT != MVT::Other &&
      TRI->getRegSizeInBits(*R.second) < VT.getSizeInBits())
    return {0U, nullptr};
  return R;
}

bool Z80TargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                              const AddrMode &AM, Type *Ty,
                                              unsigned AS,
                                              Instruction *I) const {
  // Allow any offset for a base register or a global.
  // This is a heuristic based on the generated code.
  return AM.Scale == 0 && AM.HasBaseReg == !AM.BaseGV;
}

bool Z80TargetLowering::isTruncateFree(Type *FromTy, Type *ToTy) const {
  return FromTy->isIntegerTy() && ToTy->isIntegerTy() &&
         FromTy->getIntegerBitWidth() > ToTy->getIntegerBitWidth();
}
