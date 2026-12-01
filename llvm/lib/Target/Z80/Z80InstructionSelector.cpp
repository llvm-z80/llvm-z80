//===-- Z80InstructionSelector.cpp - Z80 Instruction Selector -------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 instruction selector for GlobalISel.
//
//===----------------------------------------------------------------------===//

#include "Z80InstructionSelector.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/GlobalISel/GIMatchTableExecutorImpl.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelector.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGenTypes/LowLevelType.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/IntrinsicsZ80.h"
#include "llvm/Support/ErrorHandling.h"

#include <optional>

using namespace llvm;

#define DEBUG_TYPE "z80-isel"

namespace {

#define GET_GLOBALISEL_PREDICATE_BITSET
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATE_BITSET

class Z80InstructionSelector : public InstructionSelector {
public:
  Z80InstructionSelector(const Z80TargetMachine &TM, Z80Subtarget &STI,
                         Z80RegisterBankInfo &RBI);

  bool select(MachineInstr &MI) override;
  static const char *getName() { return DEBUG_TYPE; }

private:
  bool selectImpl(MachineInstr &I, CodeGenCoverage &CoverageInfo) const;
  bool selectInline16(MachineInstr &MI, unsigned PseudoOpc);
  bool selectMul8(MachineInstr &MI);
  bool selectUDivMod8(MachineInstr &MI, bool IsDiv);
  bool selectSDivMod8(MachineInstr &MI, bool IsDiv);
  bool emitFusedCompareAndBranch(MachineBasicBlock &MBB, MachineInstr &MI,
                                 MachineInstr &CmpMI, MachineRegisterInfo &MRI);
  std::optional<Register> emitEqualityTest(MachineBasicBlock &MBB,
                                           MachineBasicBlock::iterator I,
                                           const DebugLoc &DL, Register LHS,
                                           Register RHS, bool FlagsOnly,
                                           MachineRegisterInfo &MRI);
  std::optional<Register>
  emitWideEqualityTest(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                       const DebugLoc &DL, ArrayRef<Register> LHS,
                       ArrayRef<Register> RHS, MachineRegisterInfo &MRI);
  Register emitBoolFromZero(MachineBasicBlock &MBB,
                            MachineBasicBlock::iterator I, const DebugLoc &DL,
                            Register Diff, bool Equal,
                            MachineRegisterInfo &MRI);
  Register emitBoolFromCarry(MachineBasicBlock &MBB,
                             MachineBasicBlock::iterator I, const DebugLoc &DL,
                             bool CarrySet, MachineRegisterInfo &MRI);
  bool emitCarryOut(MachineBasicBlock &MBB, MachineInstr &MI, Register Out,
                    MachineRegisterInfo &MRI);
  Register emitAccUnary(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                        const DebugLoc &DL, unsigned Opc, Register Src,
                        MachineRegisterInfo &MRI);
  Register emitAccImm(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                      const DebugLoc &DL, unsigned Opc, Register Src,
                      uint8_t Imm, MachineRegisterInfo &MRI);
  Register emitZeroByte(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                        const DebugLoc &DL, MachineRegisterInfo &MRI);
  Register emitSignFill(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                        const DebugLoc &DL, Register Src,
                        MachineRegisterInfo &MRI);
  Register emitShlByte(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                       const DebugLoc &DL, Register Src, unsigned Amt,
                       MachineRegisterInfo &MRI);
  Register emitLshrByte(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                        const DebugLoc &DL, Register Src, unsigned Amt,
                        MachineRegisterInfo &MRI);
  Register emitAshrByte(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                        const DebugLoc &DL, Register Src, unsigned Amt,
                        MachineRegisterInfo &MRI);
  MachineInstrBuilder buildAccOp(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator I,
                                 const DebugLoc &DL, unsigned Opc, Register Dst,
                                 Register LHS, MachineRegisterInfo &MRI);
  bool emitOrderChain(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                      const DebugLoc &DL, ArrayRef<Register> LHS,
                      ArrayRef<Register> RHS, MachineRegisterInfo &MRI);
  bool emit32CompareFlags(MachineBasicBlock &MBB,
                          MachineBasicBlock::iterator InsertPt,
                          CmpInst::Predicate Pred, Register LhsLo,
                          Register LhsHi, Register RhsLo, Register RhsHi,
                          MachineRegisterInfo &MRI, const DebugLoc &DL,
                          CmpInst::Predicate &NormalizedPred,
                          Register *Bool = nullptr);
  bool emit64CompareFlags(
      MachineBasicBlock &MBB, MachineBasicBlock::iterator InsertPt,
      CmpInst::Predicate Pred, Register LhsW0, Register LhsW1, Register LhsW2,
      Register LhsW3, Register RhsW0, Register RhsW1, Register RhsW2,
      Register RhsW3, MachineRegisterInfo &MRI, const DebugLoc &DL,
      CmpInst::Predicate &NormalizedPred, Register *Bool = nullptr);

  ComplexRendererFns selectGlobalByte(MachineOperand &Root) const;

  void renderZExtImm(MachineInstrBuilder &MIB, const MachineInstr &MI,
                     int OpIdx) const;
  void renderTrailingZeros(MachineInstrBuilder &MIB, const MachineInstr &MI,
                           int OpIdx) const;
  void renderTrailingOnes(MachineInstrBuilder &MIB, const MachineInstr &MI,
                          int OpIdx) const;

  const Z80InstrInfo &TII;
  const Z80RegisterInfo &TRI;
  const Z80RegisterBankInfo &RBI;

#define GET_GLOBALISEL_PREDICATES_DECL
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATES_DECL

#define GET_GLOBALISEL_TEMPORARIES_DECL
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_TEMPORARIES_DECL
};

} // namespace

/// Whether selection builds \p Reg as exactly 0 or 1 in its byte. That holds
/// for what a comparison or the carry or overflow out of an arithmetic
/// operation selects to, even for a poison input, where the generic value
/// tracking has to assume a freeze may pick any byte; and it carries through
/// the operations that keep a byte a boolean.
static bool isSelectedBool(Register Reg, const MachineRegisterInfo &MRI,
                           unsigned Depth = 0) {
  if (Depth > 6)
    return false;
  const MachineInstr *Def = MRI.getVRegDef(Reg);
  if (!Def)
    return false;
  auto IsBool = [&](unsigned Idx) {
    return isSelectedBool(Def->getOperand(Idx).getReg(), MRI, Depth + 1);
  };
  switch (Def->getOpcode()) {
  case TargetOpcode::G_ICMP:
  case Z80::G_Z80_ICMP32:
  case Z80::G_Z80_ICMP64:
    return true;
  case TargetOpcode::G_UADDO:
  case TargetOpcode::G_USUBO:
  case TargetOpcode::G_UADDE:
  case TargetOpcode::G_USUBE:
  case TargetOpcode::G_SADDO:
  case TargetOpcode::G_SSUBO:
    return Def->getOperand(1).getReg() == Reg;
  case TargetOpcode::G_CONSTANT:
    return Def->getOperand(1).getCImm()->getZExtValue() <= 1;
  case TargetOpcode::G_FREEZE:
  case TargetOpcode::G_ANYEXT:
  case TargetOpcode::G_ZEXT:
  case TargetOpcode::G_TRUNC:
    return IsBool(1);
  case TargetOpcode::G_AND:
    return IsBool(1) || IsBool(2);
  case TargetOpcode::G_OR:
  case TargetOpcode::G_XOR:
    return IsBool(1) && IsBool(2);
  case TargetOpcode::G_PHI:
    for (unsigned I = 1, E = Def->getNumOperands(); I < E; I += 2)
      if (!IsBool(I))
        return false;
    return true;
  default:
    return false;
  }
}

/// The compile-time address behind \p AddrReg, or nullopt when the address is
/// not a constant. Looks through the pointer casts that select to a plain copy.
static std::optional<uint16_t> getConstantAddr(Register AddrReg,
                                               MachineRegisterInfo &MRI) {
  MachineInstr *Def = MRI.getVRegDef(AddrReg);
  while (Def &&
         (Def->getOpcode() == TargetOpcode::G_INTTOPTR ||
          Def->getOpcode() == TargetOpcode::G_PTRTOINT ||
          Def->getOpcode() == TargetOpcode::COPY) &&
         Def->getOperand(1).isReg() && Def->getOperand(1).getReg().isVirtual())
    Def = MRI.getVRegDef(Def->getOperand(1).getReg());
  if (!Def || Def->getOpcode() != TargetOpcode::G_CONSTANT)
    return std::nullopt;
  return static_cast<uint16_t>(Def->getOperand(1).getCImm()->getZExtValue() &
                               0xFFFF);
}

/// Recognize an address the linker settles: a global, or a global displaced by
/// a constant. The direct forms take such an address as an immediate, so
/// nothing has to reach a pointer register first.
static bool getGlobalAddr(Register AddrReg, MachineRegisterInfo &MRI,
                          const GlobalValue *&GV, int64_t &Offset) {
  Offset = 0;
  MachineInstr *Def = MRI.getVRegDef(AddrReg);
  while (Def) {
    switch (Def->getOpcode()) {
    case TargetOpcode::G_INTTOPTR:
    case TargetOpcode::G_PTRTOINT:
    case TargetOpcode::COPY:
      if (!Def->getOperand(1).isReg() ||
          !Def->getOperand(1).getReg().isVirtual())
        return false;
      Def = MRI.getVRegDef(Def->getOperand(1).getReg());
      continue;
    case TargetOpcode::G_PTR_ADD: {
      std::optional<int64_t> Disp =
          getIConstantVRegSExtVal(Def->getOperand(2).getReg(), MRI);
      if (!Disp)
        return false;
      Offset += *Disp;
      Def = MRI.getVRegDef(Def->getOperand(1).getReg());
      continue;
    }
    case TargetOpcode::G_GLOBAL_VALUE:
      GV = Def->getOperand(1).getGlobal();
      Offset += Def->getOperand(1).getOffset();
      // Pointer arithmetic wraps at the width of a pointer; a chain that sums
      // past it would leave an out-of-range addend in the relocation.
      Offset = static_cast<int16_t>(Offset);
      return true;
    default:
      return false;
    }
  }
  return false;
}

#define GET_GLOBALISEL_IMPL
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_IMPL

Z80InstructionSelector::Z80InstructionSelector(const Z80TargetMachine &TM,
                                               Z80Subtarget &STI,
                                               Z80RegisterBankInfo &RBI)
    : TII(*STI.getInstrInfo()), TRI(*STI.getRegisterInfo()), RBI(RBI),
#define GET_GLOBALISEL_PREDICATES_INIT
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATES_INIT
#define GET_GLOBALISEL_TEMPORARIES_INIT
#include "Z80GenGlobalISel.inc"
#undef GET_GLOBALISEL_TEMPORARIES_INIT
{
}

/// ptrtoint @sym -> (sym)&0xff, lshr(ptrtoint @sym, 8) -> (sym)>>8.
InstructionSelector::ComplexRendererFns
Z80InstructionSelector::selectGlobalByte(MachineOperand &Root) const {
  const MachineRegisterInfo &MRI = MF->getRegInfo();
  if (!Root.isReg() || !MRI.hasOneNonDBGUse(Root.getReg()))
    return std::nullopt;
  MachineInstr *AddrDef = MRI.getVRegDef(Root.getReg());
  unsigned Flag = Z80::MO_ADDR16_LO;
  if (AddrDef && AddrDef->getOpcode() == TargetOpcode::G_LSHR) {
    auto ShAmt = getIConstantVRegValWithLookThrough(
        AddrDef->getOperand(2).getReg(), MRI);
    Register ShSrc = AddrDef->getOperand(1).getReg();
    if (ShAmt && ShAmt->Value == 8 && MRI.hasOneNonDBGUse(ShSrc)) {
      AddrDef = MRI.getVRegDef(ShSrc);
      Flag = Z80::MO_ADDR16_HI;
    }
  }
  if (!AddrDef || AddrDef->getOpcode() != TargetOpcode::G_PTRTOINT)
    return std::nullopt;
  MachineInstr *GlobalDef = MRI.getVRegDef(AddrDef->getOperand(1).getReg());
  if (!GlobalDef || GlobalDef->getOpcode() != TargetOpcode::G_GLOBAL_VALUE)
    return std::nullopt;
  const GlobalValue *GV = GlobalDef->getOperand(1).getGlobal();
  int64_t Offset = GlobalDef->getOperand(1).getOffset();
  return {{[=](MachineInstrBuilder &MIB) {
    MIB.addGlobalAddress(GV, Offset, Flag);
  }}};
}

void Z80InstructionSelector::renderZExtImm(MachineInstrBuilder &MIB,
                                           const MachineInstr &MI,
                                           int OpIdx) const {
  assert(MI.getOpcode() == TargetOpcode::G_CONSTANT && OpIdx == -1 &&
         "Expected G_CONSTANT");
  MIB.addImm(MI.getOperand(1).getCImm()->getZExtValue());
}

void Z80InstructionSelector::renderTrailingZeros(MachineInstrBuilder &MIB,
                                                 const MachineInstr &MI,
                                                 int OpIdx) const {
  assert(MI.getOpcode() == TargetOpcode::G_CONSTANT && OpIdx == -1 &&
         "Expected G_CONSTANT");
  MIB.addImm(llvm::countr_zero(MI.getOperand(1).getCImm()->getZExtValue()));
}

void Z80InstructionSelector::renderTrailingOnes(MachineInstrBuilder &MIB,
                                                const MachineInstr &MI,
                                                int OpIdx) const {
  assert(MI.getOpcode() == TargetOpcode::G_CONSTANT && OpIdx == -1 &&
         "Expected G_CONSTANT");
  MIB.addImm(llvm::countr_one(MI.getOperand(1).getCImm()->getZExtValue()));
}

// Select 16-bit ops via inline pseudo (for +inline-i16-runtime mode).
// Input: HL = src1, DE = src2. Output: DE = result.
// The pseudo is expanded in Z80ExpandPseudo.
bool Z80InstructionSelector::selectInline16(MachineInstr &MI,
                                            unsigned PseudoOpc) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  Register DstReg = MI.getOperand(0).getReg();
  Register Src1Reg = MI.getOperand(1).getReg();
  Register Src2Reg = MI.getOperand(2).getReg();

  if (MRI.getType(DstReg).getSizeInBits() != 16)
    return false;

  if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
    return false;

  const DebugLoc &DL = MI.getDebugLoc();

  // All inline 16-bit pseudos use HL=src1, DE=src2, result in DE.
  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL).addReg(Src1Reg);
  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::DE).addReg(Src2Reg);
  BuildMI(MBB, MI, DL, TII.get(PseudoOpc));
  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Z80::DE);

  MI.eraseFromParent();
  return true;
}

// Select G_MUL i8: inline 8-bit shift-add multiply via MUL8 pseudo.
// Input: A = multiplier, E = multiplicand. Output: A = result.
// The MUL8 pseudo is expanded to a DJNZ loop in Z80ExpandPseudo.
bool Z80InstructionSelector::selectMul8(MachineInstr &MI) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  Register DstReg = MI.getOperand(0).getReg();
  Register Src1Reg = MI.getOperand(1).getReg();
  Register Src2Reg = MI.getOperand(2).getReg();

  if (MRI.getType(DstReg).getSizeInBits() != 8)
    return false;

  if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
    return false;

  const DebugLoc &DL = MI.getDebugLoc();

  // A = multiplier (shifted left to check MSB), E = multiplicand (added)
  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::E).addReg(Src2Reg);
  buildAccOp(MBB, MI, DL, Z80::MUL8, DstReg, Src1Reg, MRI);

  MI.eraseFromParent();
  return true;
}

// Select G_UDIV/G_UREM i8: inline 8-bit restoring division via pseudo.
// Input: A = dividend, E = divisor. Output: A = quotient (UDIV8) or remainder
// (UMOD8).
bool Z80InstructionSelector::selectUDivMod8(MachineInstr &MI, bool IsDiv) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  Register DstReg = MI.getOperand(0).getReg();
  Register Src1Reg = MI.getOperand(1).getReg();
  Register Src2Reg = MI.getOperand(2).getReg();

  if (MRI.getType(DstReg).getSizeInBits() != 8)
    return false;

  const DebugLoc &DL = MI.getDebugLoc();

  if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
    return false;

  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::E).addReg(Src2Reg);
  buildAccOp(MBB, MI, DL, IsDiv ? Z80::UDIV8 : Z80::UMOD8, DstReg, Src1Reg,
             MRI);

  MI.eraseFromParent();
  return true;
}

// Select G_SDIV/G_SREM i8: inline 8-bit signed division via pseudo.
// Input: A = dividend, E = divisor. Output: A = quotient (SDIV8) or remainder
// (SMOD8).
bool Z80InstructionSelector::selectSDivMod8(MachineInstr &MI, bool IsDiv) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  Register DstReg = MI.getOperand(0).getReg();
  Register Src1Reg = MI.getOperand(1).getReg();
  Register Src2Reg = MI.getOperand(2).getReg();

  if (MRI.getType(DstReg).getSizeInBits() != 8)
    return false;

  const DebugLoc &DL = MI.getDebugLoc();

  if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src1Reg, Z80::GR8RegClass, MRI) ||
      !RBI.constrainGenericRegister(Src2Reg, Z80::GR8RegClass, MRI))
    return false;

  BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::E).addReg(Src2Reg);
  buildAccOp(MBB, MI, DL, IsDiv ? Z80::SDIV8 : Z80::SMOD8, DstReg, Src1Reg,
             MRI);

  MI.eraseFromParent();
  return true;
}

/// Sets the Z flag exactly when the byte or pair \p LHS equals \p RHS, for
/// a branch and a 0/1 value alike, and returns the register holding their
/// difference, zero exactly on equality. A byte compared for a branch
/// alone is compared with CP, or OR A against zero, which leave nothing to
/// return.
///
/// A pair is equal when the differences of its two bytes OR to zero. A byte
/// compared with zero is its own difference and goes into the OR as it is,
/// so a constant with a zero byte needs no register for the other.
std::optional<Register> Z80InstructionSelector::emitEqualityTest(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, const DebugLoc &DL,
    Register LHS, Register RHS, bool FlagsOnly, MachineRegisterInfo &MRI) {
  std::optional<int64_t> C = getIConstantVRegSExtVal(RHS, MRI);
  auto newByte = [&] { return MRI.createVirtualRegister(&Z80::GR8RegClass); };

  if (MRI.getType(LHS).getSizeInBits() <= 8) {
    if (!RBI.constrainGenericRegister(LHS, Z80::GR8RegClass, MRI) ||
        (!C && !RBI.constrainGenericRegister(RHS, Z80::GR8RegClass, MRI)))
      return std::nullopt;
    if (C && (*C & 0xFF) == 0) {
      // The byte is its own difference from zero; only a branch needs the
      // flag.
      if (!FlagsOnly)
        return LHS;
      buildAccOp(MBB, I, DL, Z80::TST_Ac, Register(), LHS, MRI);
      return Register();
    }
    Register Diff = FlagsOnly ? Register() : newByte();
    if (C)
      buildAccOp(MBB, I, DL, FlagsOnly ? Z80::CP_Ac_n : Z80::SUB_Ac_n, Diff,
                 LHS, MRI)
          .addImm(*C & 0xFF);
    else
      buildAccOp(MBB, I, DL, FlagsOnly ? Z80::CP_Ac_r : Z80::SUB_Ac_r, Diff,
                 LHS, MRI)
          .addReg(RHS);
    return Diff;
  }

  if (!RBI.constrainGenericRegister(LHS, Z80::GR16RegClass, MRI) ||
      (!C && !RBI.constrainGenericRegister(RHS, Z80::GR16RegClass, MRI)))
    return std::nullopt;
  auto byteOf = [&](Register Pair, unsigned Sub) {
    Register Byte = newByte();
    BuildMI(MBB, I, DL, TII.get(TargetOpcode::COPY), Byte)
        .addReg(Pair, RegState{}, Sub);
    return Byte;
  };
  // The difference of one byte of the pair. Only the OR it goes into sets
  // the flags that are read, so a byte of all ones is flipped with CPL.
  auto difference = [&](unsigned Sub) {
    Register Other = C ? Register() : byteOf(RHS, Sub);
    Register Byte = byteOf(LHS, Sub);
    uint8_t V = C ? (*C >> (Sub == Z80::sub_hi ? 8 : 0)) & 0xFF : 0;
    if (!Other && !V)
      return Byte;
    Register Diff = newByte();
    if (Other)
      buildAccOp(MBB, I, DL, Z80::XOR_Ac_r, Diff, Byte, MRI).addReg(Other);
    else if (V == 0xFF)
      buildAccOp(MBB, I, DL, Z80::CPL_Ac, Diff, Byte, MRI);
    else
      buildAccOp(MBB, I, DL, Z80::XOR_Ac_n, Diff, Byte, MRI).addImm(V);
    return Diff;
  };
  auto either = [&](Register L, Register R) {
    Register Or = newByte();
    buildAccOp(MBB, I, DL, Z80::OR_Ac_r, Or, L, MRI).addReg(R);
    return Or;
  };
  uint8_t Lo = C ? *C & 0xFF : 1;
  uint8_t Hi = C ? (*C >> 8) & 0xFF : 1;
  if (!Hi || !Lo) {
    Register Zero = byteOf(LHS, !Hi ? Z80::sub_hi : Z80::sub_lo);
    return either(difference(!Hi ? Z80::sub_lo : Z80::sub_hi), Zero);
  }
  Register HiDiff = difference(Z80::sub_hi);
  return either(difference(Z80::sub_lo), HiDiff);
}

/// The same for a value split into pairs: the differences of all of them,
/// ORed together, are zero and set the Z flag exactly on equality.
std::optional<Register> Z80InstructionSelector::emitWideEqualityTest(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, const DebugLoc &DL,
    ArrayRef<Register> LHS, ArrayRef<Register> RHS, MachineRegisterInfo &MRI) {
  Register Acc;
  for (unsigned K = 0; K != LHS.size(); ++K) {
    std::optional<Register> Diff =
        emitEqualityTest(MBB, I, DL, LHS[K], RHS[K], /*FlagsOnly=*/false, MRI);
    if (!Diff)
      return std::nullopt;
    if (!Acc) {
      Acc = *Diff;
      continue;
    }
    Register Or = MRI.createVirtualRegister(&Z80::GR8RegClass);
    buildAccOp(MBB, I, DL, Z80::OR_Ac_r, Or, *Diff, MRI).addReg(Acc);
    Acc = Or;
  }
  return Acc;
}

/// Builds \p Opc on the accumulator and returns it for any other operand to
/// be added. \p LHS goes in and the result comes out to \p Dst through
/// copies of registers in Ac: the coalescer folds them away along a chain of
/// accumulator operations, and the allocator wherever else A is free. An
/// operation that reads no accumulator takes no \p LHS, and one whose result
/// is wanted only for its flags no \p Dst.
MachineInstrBuilder Z80InstructionSelector::buildAccOp(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, const DebugLoc &DL,
    unsigned Opc, Register Dst, Register LHS, MachineRegisterInfo &MRI) {
  const MCInstrDesc &Desc = TII.get(Opc);
  Register In;
  if (LHS) {
    In = MRI.createVirtualRegister(&Z80::AcRegClass);
    BuildMI(MBB, I, DL, TII.get(TargetOpcode::COPY), In).addReg(LHS);
  }
  auto MIB = BuildMI(MBB, I, DL, Desc);
  Register Out;
  if (Desc.getNumDefs()) {
    Out = MRI.createVirtualRegister(&Z80::AcRegClass);
    MIB.addDef(Out);
  }
  if (In)
    MIB.addReg(In);
  if (Dst)
    BuildMI(MBB, I, DL, TII.get(TargetOpcode::COPY), Dst).addReg(Out);
  return MIB;
}

/// The 0/1 value of EQ or NE from \p Diff, zero exactly on equality: SUB 1
/// borrows only from zero and ADD 0xFF carries from anything else.
Register Z80InstructionSelector::emitBoolFromZero(MachineBasicBlock &MBB,
                                                  MachineBasicBlock::iterator I,
                                                  const DebugLoc &DL,
                                                  Register Diff, bool Equal,
                                                  MachineRegisterInfo &MRI) {
  buildAccOp(MBB, I, DL, Equal ? Z80::SUB_Ac_n : Z80::ADD_Ac_n, Register(),
             Diff, MRI)
      .addImm(Equal ? 1 : 0xFF);
  return emitBoolFromCarry(MBB, I, DL, /*CarrySet=*/true, MRI);
}

/// The 0/1 value of whether the carry is set, or clear: SBC A,A spreads the
/// carry to 0 or 0xFF, and AND 1 or INC turns that into the answer.
Register Z80InstructionSelector::emitBoolFromCarry(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, const DebugLoc &DL,
    bool CarrySet, MachineRegisterInfo &MRI) {
  Register Mask = MRI.createVirtualRegister(&Z80::GR8RegClass);
  Register Bool = MRI.createVirtualRegister(&Z80::GR8RegClass);
  buildAccOp(MBB, I, DL, Z80::SBC_Ac_Ac, Mask, Register(), MRI);
  if (CarrySet)
    buildAccOp(MBB, I, DL, Z80::AND_Ac_n, Bool, Mask, MRI).addImm(1);
  else
    BuildMI(MBB, I, DL, TII.get(Z80::INC_r), Bool).addReg(Mask);
  return Bool;
}

/// Gives \p Out, the carry or borrow out of the 16-bit arithmetic just built
/// before \p MI, its 0/1 value, if anything reads it. It comes right after
/// the arithmetic, before the result leaves HL, so the allocator has nowhere
/// to put a spill while the carry waits in the flags.
bool Z80InstructionSelector::emitCarryOut(MachineBasicBlock &MBB,
                                          MachineInstr &MI, Register Out,
                                          MachineRegisterInfo &MRI) {
  if (MRI.use_nodbg_empty(Out))
    return true;
  if (!RBI.constrainGenericRegister(Out, Z80::GR8RegClass, MRI))
    return false;
  Register Carry = emitBoolFromCarry(MBB, MI, MI.getDebugLoc(),
                                     /*CarrySet=*/true, MRI);
  BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Out)
      .addReg(Carry);
  return true;
}

/// \p Opc on the accumulator applied to \p Src, into a new register.
Register Z80InstructionSelector::emitAccUnary(MachineBasicBlock &MBB,
                                              MachineBasicBlock::iterator I,
                                              const DebugLoc &DL, unsigned Opc,
                                              Register Src,
                                              MachineRegisterInfo &MRI) {
  Register Dst = MRI.createVirtualRegister(&Z80::GR8RegClass);
  buildAccOp(MBB, I, DL, Opc, Dst, Src, MRI);
  return Dst;
}

/// \p Opc on the accumulator applied to \p Src and \p Imm, into a new
/// register.
Register Z80InstructionSelector::emitAccImm(MachineBasicBlock &MBB,
                                            MachineBasicBlock::iterator I,
                                            const DebugLoc &DL, unsigned Opc,
                                            Register Src, uint8_t Imm,
                                            MachineRegisterInfo &MRI) {
  Register Dst = MRI.createVirtualRegister(&Z80::GR8RegClass);
  buildAccOp(MBB, I, DL, Opc, Dst, Src, MRI).addImm(Imm);
  return Dst;
}

/// A zero byte, in whichever register the allocator likes.
Register Z80InstructionSelector::emitZeroByte(MachineBasicBlock &MBB,
                                              MachineBasicBlock::iterator I,
                                              const DebugLoc &DL,
                                              MachineRegisterInfo &MRI) {
  Register Dst = MRI.createVirtualRegister(&Z80::GR8RegClass);
  BuildMI(MBB, I, DL, TII.get(Z80::LD_r_n), Dst).addImm(0);
  return Dst;
}

/// The sign of \p Src spread over a byte: ADD A,A moves it into the carry
/// and SBC A,A spreads the carry.
Register Z80InstructionSelector::emitSignFill(MachineBasicBlock &MBB,
                                              MachineBasicBlock::iterator I,
                                              const DebugLoc &DL, Register Src,
                                              MachineRegisterInfo &MRI) {
  buildAccOp(MBB, I, DL, Z80::ADD_Ac_Ac, Register(), Src, MRI);
  Register Dst = MRI.createVirtualRegister(&Z80::GR8RegClass);
  buildAccOp(MBB, I, DL, Z80::SBC_Ac_Ac, Dst, Register(), MRI);
  return Dst;
}

// The byte shifts below pick the shortest sequence. ADD A,A doubles in one
// byte; SRL and SRA take two but work in any register. Past the middle of the
// byte a rotate the other way and a mask is shorter still, and SM83's SWAP
// moves a nibble at once.

/// \p Src shifted left by \p Amt within a byte.
Register Z80InstructionSelector::emitShlByte(MachineBasicBlock &MBB,
                                             MachineBasicBlock::iterator I,
                                             const DebugLoc &DL, Register Src,
                                             unsigned Amt,
                                             MachineRegisterInfo &MRI) {
  if (Amt >= 8)
    return emitZeroByte(MBB, I, DL, MRI);
  Register V = Src;
  if (Amt >= 6) {
    for (unsigned K = Amt; K != 8; ++K)
      V = emitAccUnary(MBB, I, DL, Z80::RRCA_Ac, V, MRI);
    return emitAccImm(MBB, I, DL, Z80::AND_Ac_n, V, (0xFF << Amt) & 0xFF, MRI);
  }
  for (unsigned K = 0; K != Amt; ++K)
    V = emitAccUnary(MBB, I, DL, Z80::ADD_Ac_Ac, V, MRI);
  return V;
}

/// \p Src shifted right by \p Amt within a byte, filling with zeros.
Register Z80InstructionSelector::emitLshrByte(MachineBasicBlock &MBB,
                                              MachineBasicBlock::iterator I,
                                              const DebugLoc &DL, Register Src,
                                              unsigned Amt,
                                              MachineRegisterInfo &MRI) {
  if (Amt >= 8)
    return emitZeroByte(MBB, I, DL, MRI);
  bool IsSM83 = MBB.getParent()->getSubtarget<Z80Subtarget>().isSM83();
  if (Amt == 4 && IsSM83)
    return emitAccImm(MBB, I, DL, Z80::AND_Ac_n,
                      emitAccUnary(MBB, I, DL, Z80::SWAP_Ac, Src, MRI), 0x0F,
                      MRI);
  Register V = Src;
  if (Amt >= 4) {
    for (unsigned K = Amt; K != 8; ++K)
      V = emitAccUnary(MBB, I, DL, Z80::RLCA_Ac, V, MRI);
    return emitAccImm(MBB, I, DL, Z80::AND_Ac_n, V, 0xFF >> Amt, MRI);
  }
  for (unsigned K = 0; K != Amt; ++K) {
    Register Next = MRI.createVirtualRegister(&Z80::GR8RegClass);
    BuildMI(MBB, I, DL, TII.get(Z80::SRL_r), Next).addReg(V);
    V = Next;
  }
  return V;
}

/// \p Src shifted right by \p Amt within a byte, filling with its sign.
Register Z80InstructionSelector::emitAshrByte(MachineBasicBlock &MBB,
                                              MachineBasicBlock::iterator I,
                                              const DebugLoc &DL, Register Src,
                                              unsigned Amt,
                                              MachineRegisterInfo &MRI) {
  if (Amt >= 7)
    return emitSignFill(MBB, I, DL, Src, MRI);
  Register V = Src;
  for (unsigned K = 0; K != Amt; ++K) {
    Register Next = MRI.createVirtualRegister(&Z80::GR8RegClass);
    BuildMI(MBB, I, DL, TII.get(Z80::SRA_r), Next).addReg(V);
    V = Next;
  }
  return V;
}

/// Sets the carry exactly when \p LHS is below \p RHS, unsigned, for values
/// held as pairs from the low one up: the first pair is subtracted and each
/// one after with the borrow. A constant pair is taken as immediates, with no
/// pair of its own.
bool Z80InstructionSelector::emitOrderChain(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, const DebugLoc &DL,
    ArrayRef<Register> LHS, ArrayRef<Register> RHS, MachineRegisterInfo &MRI) {
  for (unsigned K = 0; K != LHS.size(); ++K) {
    if (!RBI.constrainGenericRegister(LHS[K], Z80::GR16RegClass, MRI))
      return false;
    if (std::optional<APInt> C = getIConstantVRegVal(RHS[K], MRI)) {
      BuildMI(MBB, I, DL,
              TII.get(K ? Z80::CMP16_SBC_FLAGS_IMM : Z80::CMP16_FLAGS_IMM))
          .addReg(LHS[K])
          .addImm(C->getZExtValue() & 0xFFFF);
      continue;
    }
    if (!RBI.constrainGenericRegister(RHS[K], Z80::GR16RegClass, MRI))
      return false;
    BuildMI(MBB, I, DL, TII.get(K ? Z80::CMP16_SBC_FLAGS : Z80::CMP16_FLAGS))
        .addReg(LHS[K])
        .addReg(RHS[K]);
  }
  return true;
}

bool Z80InstructionSelector::emitFusedCompareAndBranch(
    MachineBasicBlock &MBB, MachineInstr &MI, MachineInstr &CmpMI,
    MachineRegisterInfo &MRI) {
  CmpInst::Predicate Pred =
      static_cast<CmpInst::Predicate>(CmpMI.getOperand(1).getPredicate());
  Register LHS = CmpMI.getOperand(2).getReg();
  Register RHS = CmpMI.getOperand(3).getReg();
  MachineBasicBlock *TargetMBB = MI.getOperand(1).getMBB();
  const LLT LHSTy = MRI.getType(LHS);
  const DebugLoc &DL = MI.getDebugLoc();

  // Normalize: convert GT/LE to LT/GE by swapping operands.
  switch (Pred) {
  case CmpInst::ICMP_UGT:
    Pred = CmpInst::ICMP_ULT;
    std::swap(LHS, RHS);
    break;
  case CmpInst::ICMP_ULE:
    Pred = CmpInst::ICMP_UGE;
    std::swap(LHS, RHS);
    break;
  default:
    break;
  }

  // Select conditional jump opcode.
  unsigned JumpOpc;
  switch (Pred) {
  case CmpInst::ICMP_EQ:
    JumpOpc = Z80::JP_Z_nn;
    break;
  case CmpInst::ICMP_NE:
    JumpOpc = Z80::JP_NZ_nn;
    break;
  case CmpInst::ICMP_ULT:
  case CmpInst::ICMP_SLT:
    JumpOpc = Z80::JP_C_nn;
    break;
  case CmpInst::ICMP_UGE:
  case CmpInst::ICMP_SGE:
    JumpOpc = Z80::JP_NC_nn;
    break;
  default:
    return false;
  }

  bool IsSigned = ICmpInst::isSigned(Pred);

  if (LHSTy.getSizeInBits() <= 8) {
    if (Pred == CmpInst::ICMP_EQ || Pred == CmpInst::ICMP_NE) {
      if (!emitEqualityTest(MBB, MI, DL, LHS, RHS, /*FlagsOnly=*/true, MRI))
        return false;
    } else if (!IsSigned) {
      // CP sets the carry when A is below its operand.
      std::optional<int64_t> C = getIConstantVRegSExtVal(RHS, MRI);
      if (!RBI.constrainGenericRegister(LHS, Z80::GR8RegClass, MRI) ||
          (!C && !RBI.constrainGenericRegister(RHS, Z80::GR8RegClass, MRI)))
        return false;
      if (C)
        buildAccOp(MBB, MI, DL, Z80::CP_Ac_n, Register(), LHS, MRI)
            .addImm(*C & 0xFF);
      else
        buildAccOp(MBB, MI, DL, Z80::CP_Ac_r, Register(), LHS, MRI).addReg(RHS);
    } else {
      // The legalizer leaves a signed order only as x < 0 or x >= 0, which
      // asks for the sign bit alone. A value that dies here is shifted out of
      // A, a byte shorter when it is there already; one still needed is read
      // in place by BIT, which leaves A alone.
      std::optional<int64_t> RC = getIConstantVRegSExtVal(RHS, MRI);
      if (!RC || *RC != 0 ||
          !RBI.constrainGenericRegister(LHS, Z80::GR8RegClass, MRI))
        return false;
      bool Negative = Pred == CmpInst::ICMP_SLT;
      if (MRI.hasOneNonDBGUse(LHS)) {
        buildAccOp(MBB, MI, DL, Z80::ADD_Ac_Ac, Register(), LHS, MRI);
        JumpOpc = Negative ? Z80::JP_C_nn : Z80::JP_NC_nn;
      } else {
        BuildMI(MBB, MI, DL, TII.get(Z80::BIT_b_r)).addImm(7).addReg(LHS);
        JumpOpc = Negative ? Z80::JP_NZ_nn : Z80::JP_Z_nn;
      }
    }
  } else if (LHSTy.getSizeInBits() <= 16) {
    if (Pred == CmpInst::ICMP_EQ || Pred == CmpInst::ICMP_NE) {
      if (!emitEqualityTest(MBB, MI, DL, LHS, RHS, /*FlagsOnly=*/true, MRI))
        return false;
    } else if (IsSigned) {
      // The legalizer leaves no signed order on pairs.
      return false;
    } else {
      // Unsigned ULT/UGE: the carry decides.
      if (!emitOrderChain(MBB, MI, DL, LHS, RHS, MRI))
        return false;
    }
  } else {
    return false;
  }

  BuildMI(MBB, MI, DL, TII.get(JumpOpc)).addMBB(TargetMBB);
  MI.eraseFromParent();
  return true;
}

bool Z80InstructionSelector::emit32CompareFlags(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator InsertPt,
    CmpInst::Predicate Pred, Register LhsLo, Register LhsHi, Register RhsLo,
    Register RhsHi, MachineRegisterInfo &MRI, const DebugLoc &DL,
    CmpInst::Predicate &NormalizedPred, Register *Bool) {

  if (Pred == CmpInst::ICMP_EQ || Pred == CmpInst::ICMP_NE) {
    std::optional<Register> Diff = emitWideEqualityTest(
        MBB, InsertPt, DL, {LhsLo, LhsHi}, {RhsLo, RhsHi}, MRI);
    if (!Diff)
      return false;
    if (!Bool) {
      // Z is set on equality. Flip NormalizedPred so the caller's jump
      // mapping works correctly:
      //   EQ → NE (caller emits JP_Z → jumps when Z=1 → equal)
      //   NE → EQ (caller emits JP_NZ → jumps when Z=0 → not equal)
      NormalizedPred =
          (Pred == CmpInst::ICMP_EQ) ? CmpInst::ICMP_NE : CmpInst::ICMP_EQ;
    } else {
      *Bool = emitBoolFromZero(MBB, InsertPt, DL, *Diff,
                               Pred == CmpInst::ICMP_EQ, MRI);
      NormalizedPred = Pred;
    }
    return true;
  }

  // Ordering comparisons: normalize to ULT/UGE by swapping.
  bool Swap = false;
  switch (Pred) {
  case CmpInst::ICMP_UGT:
    Pred = CmpInst::ICMP_ULT;
    Swap = true;
    break;
  case CmpInst::ICMP_ULE:
    Pred = CmpInst::ICMP_UGE;
    Swap = true;
    break;
  default:
    // The legalizer leaves no signed order on wide values.
    if (ICmpInst::isSigned(Pred))
      return false;
    break;
  }
  if (Swap) {
    std::swap(LhsLo, RhsLo);
    std::swap(LhsHi, RhsHi);
  }

  if (!emitOrderChain(MBB, InsertPt, DL, {LhsLo, LhsHi}, {RhsLo, RhsHi}, MRI))
    return false;

  NormalizedPred = Pred;
  return true;
}

bool Z80InstructionSelector::emit64CompareFlags(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator InsertPt,
    CmpInst::Predicate Pred, Register LhsW0, Register LhsW1, Register LhsW2,
    Register LhsW3, Register RhsW0, Register RhsW1, Register RhsW2,
    Register RhsW3, MachineRegisterInfo &MRI, const DebugLoc &DL,
    CmpInst::Predicate &NormalizedPred, Register *Bool) {

  if (Pred == CmpInst::ICMP_EQ || Pred == CmpInst::ICMP_NE) {
    std::optional<Register> Diff =
        emitWideEqualityTest(MBB, InsertPt, DL, {LhsW0, LhsW1, LhsW2, LhsW3},
                             {RhsW0, RhsW1, RhsW2, RhsW3}, MRI);
    if (!Diff)
      return false;
    if (!Bool) {
      // Z is set on equality; flipped as for 32 bits.
      NormalizedPred =
          (Pred == CmpInst::ICMP_EQ) ? CmpInst::ICMP_NE : CmpInst::ICMP_EQ;
    } else {
      *Bool = emitBoolFromZero(MBB, InsertPt, DL, *Diff,
                               Pred == CmpInst::ICMP_EQ, MRI);
      NormalizedPred = Pred;
    }
    return true;
  }

  // Ordering comparisons: normalize to ULT/UGE by swapping.
  bool Swap = false;
  switch (Pred) {
  case CmpInst::ICMP_UGT:
    Pred = CmpInst::ICMP_ULT;
    Swap = true;
    break;
  case CmpInst::ICMP_ULE:
    Pred = CmpInst::ICMP_UGE;
    Swap = true;
    break;
  default:
    // The legalizer leaves no signed order on wide values.
    if (ICmpInst::isSigned(Pred))
      return false;
    break;
  }
  if (Swap) {
    std::swap(LhsW0, RhsW0);
    std::swap(LhsW1, RhsW1);
    std::swap(LhsW2, RhsW2);
    std::swap(LhsW3, RhsW3);
  }

  if (!emitOrderChain(MBB, InsertPt, DL, {LhsW0, LhsW1, LhsW2, LhsW3},
                      {RhsW0, RhsW1, RhsW2, RhsW3}, MRI))
    return false;

  NormalizedPred = Pred;
  return true;
}
bool Z80InstructionSelector::select(MachineInstr &MI) {
  MachineBasicBlock &MBB = *MI.getParent();
  MachineFunction &MF = *MBB.getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const auto &STI = MF.getSubtarget<Z80Subtarget>();

  unsigned Opcode = MI.getOpcode();

  // Return the value of a G_CONSTANT.
  auto getConst8 = [&](Register Reg) -> std::optional<int64_t> {
    MachineInstr *Def = MRI.getVRegDef(Reg);
    if (Def && Def->getOpcode() == TargetOpcode::G_CONSTANT)
      return Def->getOperand(1).getCImm()->getSExtValue();
    return std::nullopt;
  };

  // If the instruction is already selected (not a pre-isel generic), it's done.
  // Use MCInstrDesc::isPreISelOpcode() instead of isPreISelGenericOpcode() to
  // also cover target-specific generic instructions (Z80::G_Z80_ICMP32, etc.)
  // which have the PreISelOpcode flag but fall outside the TargetOpcode range.
  if (!MI.getDesc().isPreISelOpcode()) {
    // COPYs need special handling to constrain virtual register classes
    if (Opcode == TargetOpcode::COPY) {
      Register DstReg = MI.getOperand(0).getReg();
      Register SrcReg = MI.getOperand(1).getReg();

      // If destination is virtual and source is physical, constrain destination
      if (DstReg.isVirtual() && SrcReg.isPhysical()) {
        // Assign register classes explicitly for all Z80 physical registers.
        // Do NOT use getMinimalPhysRegClass — it returns synthesized
        // intersection classes (e.g., gr16_and_hli={HL}) that have too few
        // allocatable registers and cause register allocation failures.
        const TargetRegisterClass *RC;
        if (SrcReg == Z80::SP) {
          RC = &Z80::HLIRegClass;
        } else if (Z80::GR16RegClass.contains(SrcReg)) {
          RC = &Z80::GR16RegClass;
        } else if (Z80::GR8RegClass.contains(SrcReg)) {
          RC = &Z80::GR8RegClass;
        } else if (Z80::IR16RegClass.contains(SrcReg)) {
          // copyPhysReg handles IX/IY to BC/DE via PUSH/POP.
          RC = &Z80::GR16RegClass;
        } else {
          // F, shadow registers — use LLT type.
          LLT Ty = MRI.getType(DstReg);
          RC = (Ty.isValid() && Ty.getSizeInBits() <= 8) ? &Z80::GR8RegClass
                                                         : &Z80::GR16RegClass;
        }
        // Try to constrain; if it fails, the register may have incompatible
        // constraints from multiple uses. We'll handle this during register
        // allocation with copyPhysReg.
        RBI.constrainGenericRegister(DstReg, *RC, MRI);
        // Don't fail here - let register allocator handle it
      }
      // If source and destination are both virtual, each side without a class
      // takes the default class for its own type.
      else if (DstReg.isVirtual() && SrcReg.isVirtual()) {
        for (Register Reg : {DstReg, SrcReg}) {
          if (MRI.getRegClassOrNull(Reg))
            continue;
          const TargetRegisterClass *RC = MRI.getType(Reg).getSizeInBits() <= 8
                                              ? &Z80::GR8RegClass
                                              : &Z80::GR16RegClass;
          RBI.constrainGenericRegister(Reg, *RC, MRI);
        }
        return true;
      }
      // If source is virtual and destination is physical, check for conflicts
      else if (SrcReg.isVirtual() && DstReg.isPhysical()) {
        const TargetRegisterClass *DstRC;
        if (DstReg == Z80::SP) {
          DstRC = &Z80::HLIRegClass;
        } else if (Z80::GR16RegClass.contains(DstReg)) {
          DstRC = &Z80::GR16RegClass;
        } else if (Z80::GR8RegClass.contains(DstReg)) {
          DstRC = &Z80::GR8RegClass;
        } else if (Z80::IR16RegClass.contains(DstReg)) {
          // copyPhysReg handles BC/DE to IX/IY via PUSH/POP.
          DstRC = &Z80::GR16RegClass;
        } else {
          LLT Ty = MRI.getType(SrcReg);
          DstRC = (Ty.isValid() && Ty.getSizeInBits() <= 8)
                      ? &Z80::GR8RegClass
                      : &Z80::GR16RegClass;
        }
        const TargetRegisterClass *SrcRC = MRI.getRegClassOrNull(SrcReg);

        // If source already has a conflicting register class, we need to
        // emit explicit copy instructions via PUSH/POP
        if (SrcRC && DstRC) {
          // Check if the intersection is empty or problematic
          const TargetRegisterClass *Common =
              TRI.getCommonSubClass(SrcRC, DstRC);

          if (!Common || Common->getNumRegs() == 0) {
            // Incompatible classes - emit PUSH/POP sequence for 16-bit regs
            LLT Ty = MRI.getType(SrcReg);
            if (Ty.isValid() && Ty.getSizeInBits() == 16) {
              // Get push opcode for source's physical register
              // First, we need to get the actual physical reg that will be used
              // For now, emit a generic sequence using BC as intermediate
              // PUSH src_class; POP dst_class
              // But we don't know the physical source yet...

              // Alternative: Don't constrain here, let the register allocator
              // insert the copy via copyPhysReg which handles PUSH/POP
              // Just mark as needing special handling
              return true;
            }
          }
        }

        // Try to constrain
        if (!RBI.constrainGenericRegister(SrcReg, *DstRC, MRI)) {
          // If constraining fails, still return true and let register
          // allocator handle it via spill/reload or copyPhysReg
          return true;
        }
      }
      return true;
    }

    // For target instructions, just verify they're okay
    constrainSelectedInstRegOperands(MI, TII, TRI,
                                     *MF.getSubtarget().getRegBankInfo());
    return true;
  }

  if (selectImpl(MI, *CoverageInfo))
    return true;

  switch (Opcode) {
  default:
    return false;

  case TargetOpcode::G_FREEZE:
  case TargetOpcode::G_INTTOPTR:
  case TargetOpcode::G_PTRTOINT:
  case TargetOpcode::G_BITCAST: {
    // These are no-ops at the machine level. Lower to a COPY.
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const LLT SrcTy = MRI.getType(SrcReg);
    const TargetRegisterClass *DstRC =
        DstTy.getSizeInBits() <= 8 ? &Z80::GR8RegClass : &Z80::GR16RegClass;
    const TargetRegisterClass *SrcRC =
        SrcTy.getSizeInBits() <= 8 ? &Z80::GR8RegClass : &Z80::GR16RegClass;
    if (!RBI.constrainGenericRegister(DstReg, *DstRC, MRI) ||
        !RBI.constrainGenericRegister(SrcReg, *SrcRC, MRI))
      return false;
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(SrcReg);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_CONSTANT: {
    // A pointer constant: LD rr,nn.
    Register DstReg = MI.getOperand(0).getReg();
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_rr_nn), DstReg)
        .addImm(MI.getOperand(1).getCImm()->getZExtValue());
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_FRAME_INDEX: {
    // Materialize the address of a stack object into a register.
    // LEA_IX_FI carries the frame index and is resolved by
    // eliminateFrameIndex to compute IX + offset.
    Register DstReg = MI.getOperand(0).getReg();
    int FI = MI.getOperand(1).getIndex();

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LEA_IX_FI), DstReg)
        .addFrameIndex(FI);

    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_GLOBAL_VALUE: {
    // Load address of global variable, displaced by the constant the
    // combiner folded into it.
    Register DstReg = MI.getOperand(0).getReg();
    const MachineOperand &GVOp = MI.getOperand(1);

    // Constrain destination to 16-bit register class
    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    // Use LD_r16_nn pseudo with the global's address
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_rr_nn), DstReg)
        .addGlobalAddress(GVOp.getGlobal(), GVOp.getOffset());
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BLOCK_ADDR: {
    // Load address of a basic block (for computed goto)
    Register DstReg = MI.getOperand(0).getReg();
    const BlockAddress *BA = MI.getOperand(1).getBlockAddress();

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_rr_nn), DstReg)
        .addBlockAddress(BA);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_JUMP_TABLE: {
    // Materialize jump table base address into a register
    Register DstReg = MI.getOperand(0).getReg();
    unsigned JTI = MI.getOperand(1).getIndex();

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::LD_rr_nn), DstReg)
        .addJumpTableIndex(JTI);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_LOAD: {
    // Load from memory
    Register DstReg = MI.getOperand(0).getReg();
    Register AddrReg = MI.getOperand(1).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const DebugLoc &DL = MI.getDebugLoc();

    // A compile-time address needs no pointer in a register: SM83 reaches the
    // high page 0xFF00-0xFFFF in two bytes and anywhere else in three, against
    // four for loading a pair and going indirect.
    if (DstTy.getSizeInBits() == 8 && MI.hasOneMemOperand() &&
        MBB.getParent()->getSubtarget<Z80Subtarget>().isSM83()) {
      if (std::optional<uint16_t> Addr = getConstantAddr(AddrReg, MRI)) {
        if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
          return false;
        bool HighPage = *Addr >= 0xFF00;
        unsigned Opc = HighPage ? Z80::SM83_LDH_Ac_nind : Z80::SM83_LD_Ac_nnind;
        buildAccOp(MBB, MI, DL, Opc, DstReg, Register(), MRI)
            .addImm(HighPage ? (*Addr & 0xFF) : *Addr)
            .cloneMemRefs(MI);
        MI.eraseFromParent();
        return true;
      }
    }

    // A pair read from an address the linker settles takes one instruction,
    // against putting the address in a pointer register and reading the two
    // bytes through it. SM83 has no such instruction.
    if (DstTy.getSizeInBits() == 16 && MI.hasOneMemOperand() &&
        !MBB.getParent()->getSubtarget<Z80Subtarget>().isSM83()) {
      const GlobalValue *GV = nullptr;
      int64_t Offset = 0;
      if (getGlobalAddr(AddrReg, MRI, GV, Offset)) {
        if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
          return false;
        BuildMI(MBB, MI, DL, TII.get(Z80::LOAD16_ABS), DstReg)
            .addGlobalAddress(GV, Offset)
            .cloneMemRefs(MI);
        MI.eraseFromParent();
        return true;
      }
    }

    // The address as a base and a constant displacement from the base.
    MachineInstr *BaseDef = MRI.getVRegDef(AddrReg);
    std::optional<int64_t> Disp = 0;
    if (BaseDef && BaseDef->getOpcode() == TargetOpcode::G_PTR_ADD) {
      Disp = getIConstantVRegSExtVal(BaseDef->getOperand(2).getReg(), MRI);
      BaseDef = MRI.getVRegDef(BaseDef->getOperand(1).getReg());
    }
    unsigned Bits = DstTy.getSizeInBits();

    // A frame slot is read through RELOAD. RELOAD declares the HL and BC
    // clobbers that a large displacement needs.
    if (BaseDef && Disp && Bits <= 16 &&
        BaseDef->getOpcode() == TargetOpcode::G_FRAME_INDEX) {
      bool Byte = Bits <= 8;
      if (!RBI.constrainGenericRegister(
              DstReg, Byte ? Z80::GR8RegClass : Z80::GR16RegClass, MRI))
        return false;
      BuildMI(MBB, MI, DL, TII.get(Byte ? Z80::RELOAD_GR8 : Z80::RELOAD_GR16),
              DstReg)
          .addFrameIndex(BaseDef->getOperand(1).getIndex())
          .addImm(*Disp)
          .cloneMemRefs(MI);
      MI.eraseFromParent();
      return true;
    }

    // A pointer copied out of IX, such as an inline asm output pinned to IX,
    // is read with LD r,(IX+d) only when no instruction between the COPY from
    // IX and the load writes IX.
    bool IXBase = BaseDef && Disp && BaseDef->isCopy() &&
                  BaseDef->getOperand(1).getReg() == Z80::IX &&
                  BaseDef->getParent() == &MBB && MI.hasOneMemOperand();
    if (IXBase)
      IXBase = llvm::none_of(
          make_range(std::next(BaseDef->getIterator()), MI.getIterator()),
          [&](const MachineInstr &I) {
            return I.modifiesRegister(Z80::IX, &TRI);
          });
    if (IXBase) {
      MachineFunction &MF = *MBB.getParent();
      const MachineMemOperand *MMO = *MI.memoperands_begin();
      if (Bits <= 8 && isInt<8>(*Disp)) {
        if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
          return false;
        BuildMI(MBB, MI, DL, TII.get(Z80::LD_r_IXd), DstReg)
            .addImm(*Disp)
            .cloneMemRefs(MI);
        MI.eraseFromParent();
        return true;
      }
      if (Bits <= 16 && isInt<8>(*Disp) && isInt<8>(*Disp + 1)) {
        if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
          return false;
        Register Lo = MRI.createVirtualRegister(&Z80::GR8RegClass);
        Register Hi = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(Z80::LD_r_IXd), Lo)
            .addImm(*Disp)
            .addMemOperand(MF.getMachineMemOperand(MMO, 0, LLT::scalar(8)));
        BuildMI(MBB, MI, DL, TII.get(Z80::LD_r_IXd), Hi)
            .addImm(*Disp + 1)
            .addMemOperand(MF.getMachineMemOperand(MMO, 1, LLT::scalar(8)));
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::REG_SEQUENCE), DstReg)
            .addReg(Lo)
            .addImm(Z80::sub_lo)
            .addReg(Hi)
            .addImm(Z80::sub_hi);
        MI.eraseFromParent();
        return true;
      }
    }

    // Fallback: indirect addressing via BC, DE, or HL.
    // LOAD8_IND accepts any GR16 register, so regalloc can choose BC/DE/HL
    // freely. This avoids forcing the address into HL, reducing register
    // pressure (LD A,(BC) and LD A,(DE) are valid Z80/SM83 instructions).
    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(AddrReg, Z80::GR16RegClass, MRI))
        return false;

      buildAccOp(MBB, MI, DL, Z80::LOAD8_IND, DstReg, Register(), MRI)
          .addReg(AddrReg);
      MI.eraseFromParent();
      return true;
    }

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(AddrReg, Z80::GR16RegClass, MRI))
        return false;

      Register Ptr = MRI.createVirtualRegister(&Z80::HLcRegClass);
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Ptr).addReg(AddrReg);
      BuildMI(MBB, MI, DL, TII.get(Z80::LOAD16_IND), DstReg)
          .addReg(Ptr)
          .cloneMemRefs(MI);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_STORE: {
    // Store to memory
    Register SrcReg = MI.getOperand(0).getReg();
    Register AddrReg = MI.getOperand(1).getReg();
    const LLT SrcTy = MRI.getType(SrcReg);
    const DebugLoc &DL = MI.getDebugLoc();

    // See the matching fold in G_LOAD.
    if (SrcTy.getSizeInBits() == 8 && MI.hasOneMemOperand() &&
        MBB.getParent()->getSubtarget<Z80Subtarget>().isSM83()) {
      if (std::optional<uint16_t> Addr = getConstantAddr(AddrReg, MRI)) {
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
          return false;
        bool HighPage = *Addr >= 0xFF00;
        unsigned Opc = HighPage ? Z80::SM83_LDH_nind_Ac : Z80::SM83_LD_nnind_Ac;
        buildAccOp(MBB, MI, DL, Opc, Register(), SrcReg, MRI)
            .addImm(HighPage ? (*Addr & 0xFF) : *Addr)
            .cloneMemRefs(MI);
        MI.eraseFromParent();
        return true;
      }
    }

    // See the matching fold in G_LOAD.
    if (SrcTy.getSizeInBits() == 16 && MI.hasOneMemOperand() &&
        !MBB.getParent()->getSubtarget<Z80Subtarget>().isSM83()) {
      const GlobalValue *GV = nullptr;
      int64_t Offset = 0;
      if (getGlobalAddr(AddrReg, MRI, GV, Offset)) {
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
          return false;
        BuildMI(MBB, MI, DL, TII.get(Z80::STORE16_ABS))
            .addGlobalAddress(GV, Offset)
            .addReg(SrcReg)
            .cloneMemRefs(MI);
        MI.eraseFromParent();
        return true;
      }
    }

    // Try IX-indexed addressing from G_FRAME_INDEX or
    // G_PTR_ADD(G_FRAME_INDEX, G_CONSTANT)
    {
      MachineInstr *AddrDef = MRI.getVRegDef(AddrReg);
      int FI = -1;
      int64_t ExtraOffset = 0;
      bool IsFrameAddr = false;

      if (AddrDef && AddrDef->getOpcode() == TargetOpcode::G_FRAME_INDEX) {
        FI = AddrDef->getOperand(1).getIndex();
        IsFrameAddr = true;
      } else if (AddrDef && AddrDef->getOpcode() == TargetOpcode::G_PTR_ADD) {
        Register BaseReg = AddrDef->getOperand(1).getReg();
        Register OffReg = AddrDef->getOperand(2).getReg();
        MachineInstr *BaseDef = MRI.getVRegDef(BaseReg);
        MachineInstr *OffDef = MRI.getVRegDef(OffReg);
        if (BaseDef && BaseDef->getOpcode() == TargetOpcode::G_FRAME_INDEX &&
            OffDef && OffDef->getOpcode() == TargetOpcode::G_CONSTANT) {
          FI = BaseDef->getOperand(1).getIndex();
          ExtraOffset = OffDef->getOperand(1).getCImm()->getSExtValue();
          IsFrameAddr = true;
        }
      }

      // Use SPILL pseudos which properly declare HL/BC clobbers for large
      // offsets.
      if (IsFrameAddr) {
        if (SrcTy.getSizeInBits() <= 8) {
          // Check for constant store → use LD (IX+d),n via SPILL_IMM8
          MachineInstr *SrcDef = MRI.getVRegDef(SrcReg);
          if (SrcDef && SrcDef->getOpcode() == TargetOpcode::G_CONSTANT) {
            int64_t Val = SrcDef->getOperand(1).getCImm()->getSExtValue();
            BuildMI(MBB, MI, DL, TII.get(Z80::SPILL_IMM8))
                .addImm(Val & 0xFF)
                .addFrameIndex(FI)
                .addImm(ExtraOffset)
                .cloneMemRefs(MI);
            MI.eraseFromParent();
            return true;
          }
          if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
            return false;
          BuildMI(MBB, MI, DL, TII.get(Z80::SPILL_GR8))
              .addReg(SrcReg)
              .addFrameIndex(FI)
              .addImm(ExtraOffset)
              .cloneMemRefs(MI);
          MI.eraseFromParent();
          return true;
        }
        if (SrcTy.getSizeInBits() <= 16) {
          // As above for 8 bits: a constant goes straight to memory rather
          // than through a register pair, which also keeps the pair free.
          // A second use of the constant pays for the pair on Z80, which is
          // a byte saved for a few cycles spent and so the size levels'
          // trade. SM83 pays for its own address setup on every frame
          // access and gets nothing back from the pair.
          const MachineFunction &StoreMF = *MBB.getParent();
          bool KeepSharedPair =
              !StoreMF.getSubtarget<Z80Subtarget>().isSM83() &&
              StoreMF.getFunction().hasOptSize();
          MachineInstr *SrcDef = MRI.getVRegDef(SrcReg);
          if (SrcDef && SrcDef->getOpcode() == TargetOpcode::G_CONSTANT &&
              (!KeepSharedPair || MRI.hasOneNonDBGUse(SrcReg))) {
            int64_t Val =
                SrcDef->getOperand(1).getCImm()->getSExtValue() & 0xFFFF;
            BuildMI(MBB, MI, DL, TII.get(Z80::SPILL_IMM16))
                .addImm(Val)
                .addFrameIndex(FI)
                .addImm(ExtraOffset)
                .cloneMemRefs(MI);
            MI.eraseFromParent();
            return true;
          }
          if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
            return false;
          BuildMI(MBB, MI, DL, TII.get(Z80::SPILL_GR16))
              .addReg(SrcReg)
              .addFrameIndex(FI)
              .addImm(ExtraOffset)
              .cloneMemRefs(MI);
          MI.eraseFromParent();
          return true;
        }
      }
    }

    if (SrcTy.getSizeInBits() <= 8) {
      // 8-bit store via indirect addressing (BC, DE, or HL).
      if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(AddrReg, Z80::GR16RegClass, MRI))
        return false;

      buildAccOp(MBB, MI, DL, Z80::STORE8_IND, Register(), SrcReg, MRI)
          .addReg(AddrReg);
      MI.eraseFromParent();
      return true;
    }

    if (SrcTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(AddrReg, Z80::GR16RegClass, MRI))
        return false;

      Register Val = MRI.createVirtualRegister(&Z80::GR16_BCDERegClass);
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Val).addReg(SrcReg);
      Register Ptr = MRI.createVirtualRegister(&Z80::HLcRegClass);
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Ptr).addReg(AddrReg);
      BuildMI(MBB, MI, DL, TII.get(Z80::STORE16_IND))
          .addReg(Val)
          .addReg(Ptr)
          .cloneMemRefs(MI);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_PTR_ADD: {
    // Pointer addition: base pointer + offset → pointer
    // Same as 16-bit ADD since pointers are 16-bit on Z80
    Register DstReg = MI.getOperand(0).getReg();
    Register BaseReg = MI.getOperand(1).getReg();
    Register OffReg = MI.getOperand(2).getReg();

    // Check for small constant offset: repeated INC rr/DEC rr (1 byte each)
    // is smaller than LD rr,nn + ADD HL,rr (4 bytes) for |offset| <= 3.
    MachineInstr *OffDef = MRI.getVRegDef(OffReg);
    if (OffDef && OffDef->getOpcode() == TargetOpcode::G_CONSTANT) {
      int64_t OffVal = OffDef->getOperand(1).getCImm()->getSExtValue();
      if (OffVal != 0 && std::abs(OffVal) <= 3) {
        if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
            !RBI.constrainGenericRegister(BaseReg, Z80::GR16RegClass, MRI))
          return false;
        unsigned StepOpc = (OffVal > 0) ? Z80::INC_rr : Z80::DEC_rr;
        int64_t Count = std::abs(OffVal);
        Register PrevReg = BaseReg;
        for (int64_t i = 0; i < Count; i++) {
          Register OutReg = (i == Count - 1)
                                ? DstReg
                                : MRI.createVirtualRegister(&Z80::GR16RegClass);
          BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(StepOpc), OutReg)
              .addReg(PrevReg);
          PrevReg = OutReg;
        }
        MI.eraseFromParent();
        return true;
      }
    }

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(BaseReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(OffReg, Z80::GR16_BCDERegClass, MRI))
      return false;
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
        .addReg(BaseReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_rr)).addReg(OffReg);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Z80::HL);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_ADD: {
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();

    if (MRI.getType(DstReg).getSizeInBits() == 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      if (Src1Reg == Src2Reg) {
        // Self-add: use ADD HL,HL (doubles the value)
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(Src1Reg);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_HL));
      } else {
        // G_ADD is commutative. Prefer putting the operand that came from HL
        // as Src1 (→HL) to avoid unnecessary register swaps.
        MachineInstr *Def1 = MRI.getVRegDef(Src1Reg);
        MachineInstr *Def2 = MRI.getVRegDef(Src2Reg);
        bool Src1FromHL = Def1 && Def1->getOpcode() == TargetOpcode::COPY &&
                          Def1->getOperand(1).getReg() == Z80::HL;
        bool Src2FromHL = Def2 && Def2->getOpcode() == TargetOpcode::COPY &&
                          Def2->getOperand(1).getReg() == Z80::HL;
        if (Src2FromHL && !Src1FromHL)
          std::swap(Src1Reg, Src2Reg);

        // Src2 → GR16_BCDE (regalloc chooses BC or DE), Src1 → HL
        if (!RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
          return false;
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(Src1Reg);
        BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_rr))
            .addReg(Src2Reg);
      }
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SUB: {
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();
    Register Src2Reg = MI.getOperand(2).getReg();

    if (MRI.getType(DstReg).getSizeInBits() == 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      // 16-bit sub
      if (!RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
        return false;
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_HL_rr))
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SHL: {
    // Shift left - handles constant shift amounts by unrolling
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const DebugLoc &DL = MI.getDebugLoc();

    // Check for constant shift amount
    MachineInstr *ShiftAmtDef = MRI.getVRegDef(ShiftAmtReg);
    int64_t ShiftAmt = -1;
    if (ShiftAmtDef && ShiftAmtDef->getOpcode() == TargetOpcode::G_CONSTANT)
      ShiftAmt = ShiftAmtDef->getOperand(1).getCImm()->getZExtValue();

    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      Register Result;
      if (ShiftAmt >= 0) {
        Result = emitShlByte(MBB, MI, DL, SrcReg, ShiftAmt, MRI);
      } else {
        // Variable shift: a DJNZ loop, with the count in B.
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        Result = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(Z80::SHL8_VAR), Result).addReg(SrcReg);
      }
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Result);
      MI.eraseFromParent();
      return true;
    }

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      if (ShiftAmt >= 16) {
        BuildMI(MBB, MI, DL, TII.get(Z80::LD_rr_nn), DstReg).addImm(0);
      } else if (ShiftAmt >= 8) {
        // The low byte moves up and shifts on its own, into the high half of
        // a pair whose low half is zero. A zero-extended byte is taken as it
        // is.
        Register Byte;
        MachineInstr *SrcDef = MRI.getVRegDef(SrcReg);
        if (SrcDef && SrcDef->getOpcode() == TargetOpcode::G_ZEXT) {
          Byte = SrcDef->getOperand(1).getReg();
          if (!RBI.constrainGenericRegister(Byte, Z80::GR8RegClass, MRI))
            return false;
        } else {
          Byte = MRI.createVirtualRegister(&Z80::GR8RegClass);
          BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Byte)
              .addReg(SrcReg, RegState{}, Z80::sub_lo);
        }
        Register Hi = emitShlByte(MBB, MI, DL, Byte, ShiftAmt - 8, MRI);
        BuildMI(MBB, MI, DL, TII.get(Z80::SHL8_GR8_GR16), DstReg).addReg(Hi);
      } else if (ShiftAmt > 0) {
        // 16-bit: Use ADD HL,HL for each shift by 1
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(SrcReg);
        for (int64_t i = 0; i < ShiftAmt; i++)
          BuildMI(MBB, MI, DL, TII.get(Z80::ADD_HL_HL));
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg)
            .addReg(Z80::HL);
      } else {
        // Variable shift: use DJNZ loop pseudo
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(SrcReg);
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        BuildMI(MBB, MI, DL, TII.get(Z80::SHL16_VAR));
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg)
            .addReg(Z80::HL);
      }
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_LSHR: {
    // Logical shift right - handles constant shift amounts by unrolling
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const DebugLoc &DL = MI.getDebugLoc();

    MachineInstr *ShiftAmtDef = MRI.getVRegDef(ShiftAmtReg);
    int64_t ShiftAmt = -1;
    if (ShiftAmtDef && ShiftAmtDef->getOpcode() == TargetOpcode::G_CONSTANT)
      ShiftAmt = ShiftAmtDef->getOperand(1).getCImm()->getZExtValue();

    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      Register Result;
      if (ShiftAmt >= 0) {
        Result = emitLshrByte(MBB, MI, DL, SrcReg, ShiftAmt, MRI);
      } else {
        // Variable shift: a DJNZ loop, with the count in B.
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        Result = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(Z80::LSHR8_VAR), Result).addReg(SrcReg);
      }
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Result);
      MI.eraseFromParent();
      return true;
    }

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      if (ShiftAmt >= 16) {
        BuildMI(MBB, MI, DL, TII.get(Z80::LD_rr_nn), DstReg).addImm(0);
      } else if (ShiftAmt >= 8) {
        // The high byte moves down, shifts on its own and is zero-extended.
        Register Byte = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Byte)
            .addReg(SrcReg, RegState{}, Z80::sub_hi);
        Register Lo = emitLshrByte(MBB, MI, DL, Byte, ShiftAmt - 8, MRI);
        BuildMI(MBB, MI, DL, TII.get(Z80::ZEXT_GR8_GR16), DstReg).addReg(Lo);
      } else if (ShiftAmt > 0) {
        // 16-bit: chain LSHR16 pseudos (each shifts right by 1)
        Register Prev = SrcReg;
        for (int64_t i = 0; i < ShiftAmt; i++) {
          Register Next = (i == ShiftAmt - 1)
                              ? DstReg
                              : MRI.createVirtualRegister(&Z80::GR16RegClass);
          BuildMI(MBB, MI, DL, TII.get(Z80::LSHR16), Next).addReg(Prev);
          Prev = Next;
        }
      } else {
        // Variable shift: use DJNZ loop pseudo
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(SrcReg);
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        BuildMI(MBB, MI, DL, TII.get(Z80::LSHR16_VAR));
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg)
            .addReg(Z80::HL);
      }
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_ASHR: {
    // Arithmetic shift right - handles constant shift amounts
    // Special case: shift by type_size-1 is sign extension (all sign bits)
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register ShiftAmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const DebugLoc &DL = MI.getDebugLoc();

    MachineInstr *ShiftAmtDef = MRI.getVRegDef(ShiftAmtReg);
    int64_t ShiftAmt = -1;
    if (ShiftAmtDef && ShiftAmtDef->getOpcode() == TargetOpcode::G_CONSTANT)
      ShiftAmt = ShiftAmtDef->getOperand(1).getCImm()->getZExtValue();

    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      Register Result;
      if (ShiftAmt >= 0) {
        Result = emitAshrByte(MBB, MI, DL, SrcReg, ShiftAmt, MRI);
      } else {
        // Variable shift: a DJNZ loop, with the count in B.
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        Result = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(Z80::ASHR8_VAR), Result).addReg(SrcReg);
      }
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Result);
      MI.eraseFromParent();
      return true;
    }

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(ShiftAmtReg, Z80::GR8RegClass, MRI))
        return false;

      // Check for SHL+ASHR pattern: sext_inreg optimization
      // SHL 8 + ASHR 8 on i16 = sign extend low byte → SEXT_GR8_GR16
      if (ShiftAmt == 8) {
        MachineInstr *SrcDef = MRI.getVRegDef(SrcReg);
        if (SrcDef && SrcDef->getOpcode() == TargetOpcode::G_SHL) {
          Register ShlAmtReg = SrcDef->getOperand(2).getReg();
          MachineInstr *ShlAmtDef = MRI.getVRegDef(ShlAmtReg);
          if (ShlAmtDef && ShlAmtDef->getOpcode() == TargetOpcode::G_CONSTANT &&
              ShlAmtDef->getOperand(1).getCImm()->getZExtValue() == 8) {
            // Matched SHL 8 + ASHR 8: use SEXT_GR8_GR16
            Register OrigReg = SrcDef->getOperand(1).getReg();
            Register LowReg = MRI.createVirtualRegister(&Z80::GR8RegClass);
            if (!RBI.constrainGenericRegister(OrigReg, Z80::GR16RegClass, MRI))
              return false;
            BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), LowReg)
                .addReg(OrigReg, RegState{}, Z80::sub_lo);
            BuildMI(MBB, MI, DL, TII.get(Z80::SEXT_GR8_GR16), DstReg)
                .addReg(LowReg);
            MI.eraseFromParent();
            return true;
          }
        }
      }

      if (ShiftAmt >= 15) {
        // Sign extension: result = 0x0000 or 0xFFFF based on sign bit
        // Uses SEXT16 pseudo expanded post-RA to avoid clobbering src
        BuildMI(MBB, MI, DL, TII.get(Z80::SEXT16), DstReg).addReg(SrcReg);
      } else if (ShiftAmt >= 8) {
        // The high byte moves down, shifts on its own and is sign-extended.
        Register Byte = MRI.createVirtualRegister(&Z80::GR8RegClass);
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Byte)
            .addReg(SrcReg, RegState{}, Z80::sub_hi);
        Register Lo = emitAshrByte(MBB, MI, DL, Byte, ShiftAmt - 8, MRI);
        BuildMI(MBB, MI, DL, TII.get(Z80::SEXT_GR8_GR16), DstReg).addReg(Lo);
      } else if (ShiftAmt > 0) {
        // Chain ASHR16 pseudos (each shifts right by 1)
        Register Prev = SrcReg;
        for (int64_t i = 0; i < ShiftAmt; i++) {
          Register Next = (i == ShiftAmt - 1)
                              ? DstReg
                              : MRI.createVirtualRegister(&Z80::GR16RegClass);
          BuildMI(MBB, MI, DL, TII.get(Z80::ASHR16), Next).addReg(Prev);
          Prev = Next;
        }
      } else {
        // Variable shift: use DJNZ loop pseudo
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL)
            .addReg(SrcReg);
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B)
            .addReg(ShiftAmtReg);
        BuildMI(MBB, MI, DL, TII.get(Z80::ASHR16_VAR));
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg)
            .addReg(Z80::HL);
      }
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_ROTL:
  case TargetOpcode::G_ROTR: {
    // 8-bit rotation using native Z80 rotate instructions.
    // RLCA/RRCA are 1-byte instructions that rotate A by 1 bit.
    // For constant amounts, we unroll; for N>4 we rotate the other direction.
    // For variable amounts, we use a DJNZ loop pseudo.
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    Register AmtReg = MI.getOperand(2).getReg();
    const LLT DstTy = MRI.getType(DstReg);
    const DebugLoc &DL = MI.getDebugLoc();
    bool IsLeft = MI.getOpcode() == TargetOpcode::G_ROTL;

    if (DstTy.getSizeInBits() > 8)
      return false;

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(AmtReg, Z80::GR8RegClass, MRI))
      return false;

    MachineInstr *AmtDef = MRI.getVRegDef(AmtReg);
    int64_t Amt = -1;
    if (AmtDef && AmtDef->getOpcode() == TargetOpcode::G_CONSTANT)
      Amt = AmtDef->getOperand(1).getCImm()->getZExtValue() & 7;

    Register Result = SrcReg;
    if (Amt == 4 && STI.isSM83()) {
      // SM83: SWAP A is a single-instruction nibble swap (rotate by 4).
      Result = emitAccUnary(MBB, MI, DL, Z80::SWAP_Ac, SrcReg, MRI);
    } else if (Amt > 0) {
      // For amounts > 4, rotate the other direction (fewer instructions).
      // E.g. ROTL by 6 = ROTR by 2 (2 instructions instead of 6).
      unsigned Opc;
      int64_t Count;
      if (Amt <= 4) {
        Opc = IsLeft ? Z80::RLCA_Ac : Z80::RRCA_Ac;
        Count = Amt;
      } else {
        Opc = IsLeft ? Z80::RRCA_Ac : Z80::RLCA_Ac;
        Count = 8 - Amt;
      }
      for (int64_t i = 0; i < Count; i++)
        Result = emitAccUnary(MBB, MI, DL, Opc, Result, MRI);
    } else if (Amt < 0) {
      // Variable rotation: a DJNZ loop, with the count in B.
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::B).addReg(AmtReg);
      Result = emitAccUnary(
          MBB, MI, DL, IsLeft ? Z80::ROTL8_VAR : Z80::ROTR8_VAR, SrcReg, MRI);
    }
    BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Result);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_ICMP: {
    // Integer comparison - produces branchless 0/1 result in s8.
    // Core technique: SBC A,A = -C (0xFF if carry, 0 otherwise), AND 1.

    Register DstReg = MI.getOperand(0).getReg();

    CmpInst::Predicate Pred =
        static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());
    Register LHS = MI.getOperand(2).getReg();
    Register RHS = MI.getOperand(3).getReg();
    const LLT LHSTy = MRI.getType(LHS);

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
      return false;

    Register Bool;
    if (LHSTy.getSizeInBits() <= 8) {
      // 8-bit comparison using generalized ALU pseudos.
      // CP sets the carry when its left operand is below its right one.
      auto emitCP = [&](Register L, Register R) {
        if (auto C = getConst8(R))
          buildAccOp(MBB, MI, MI.getDebugLoc(), Z80::CP_Ac_n, Register(), L,
                     MRI)
              .addImm(*C & 0xFF);
        else
          buildAccOp(MBB, MI, MI.getDebugLoc(), Z80::CP_Ac_r, Register(), L,
                     MRI)
              .addReg(R);
      };

      if (!RBI.constrainGenericRegister(LHS, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(RHS, Z80::GR8RegClass, MRI))
        return false;

      switch (Pred) {
      case CmpInst::ICMP_EQ:
      case CmpInst::ICMP_NE: {
        std::optional<Register> Diff =
            emitEqualityTest(MBB, MI, MI.getDebugLoc(), LHS, RHS,
                             /*FlagsOnly=*/false, MRI);
        if (!Diff)
          return false;
        Bool = emitBoolFromZero(MBB, MI, MI.getDebugLoc(), *Diff,
                                Pred == CmpInst::ICMP_EQ, MRI);
        break;
      }

      // UGT and ULE are ULT and UGE with the operands swapped.
      case CmpInst::ICMP_ULT:
      case CmpInst::ICMP_UGE:
        emitCP(LHS, RHS);
        Bool = emitBoolFromCarry(MBB, MI, MI.getDebugLoc(),
                                 Pred == CmpInst::ICMP_ULT, MRI);
        break;
      case CmpInst::ICMP_UGT:
      case CmpInst::ICMP_ULE:
        emitCP(RHS, LHS);
        Bool = emitBoolFromCarry(MBB, MI, MI.getDebugLoc(),
                                 Pred == CmpInst::ICMP_UGT, MRI);
        break;

      case CmpInst::ICMP_SLT:
      case CmpInst::ICMP_SGE: {
        // The legalizer leaves a signed order only as x < 0 or x >= 0: the sign
        // bit, rotated down to bit 0.
        std::optional<int64_t> RC = getConst8(RHS);
        if (!RC || *RC != 0)
          return false;
        const DebugLoc &DL = MI.getDebugLoc();
        Register Sign = Pred == CmpInst::ICMP_SGE
                            ? emitAccUnary(MBB, MI, DL, Z80::CPL_Ac, LHS, MRI)
                            : LHS;
        Bool = emitLshrByte(MBB, MI, DL, Sign, 7, MRI);
        break;
      }

      default:
        return false;
      }
    } else if (LHSTy.getSizeInBits() <= 16) {
      DebugLoc DL = MI.getDebugLoc();

      if (Pred == CmpInst::ICMP_EQ || Pred == CmpInst::ICMP_NE) {
        std::optional<Register> Diff =
            emitEqualityTest(MBB, MI, DL, LHS, RHS, /*FlagsOnly=*/false, MRI);
        if (!Diff)
          return false;
        Bool =
            emitBoolFromZero(MBB, MI, DL, *Diff, Pred == CmpInst::ICMP_EQ, MRI);
      } else if (ICmpInst::isSigned(Pred)) {
        // The legalizer leaves no signed order on pairs.
        return false;
      } else {
        // Unsigned predicates (ULT, UGT, UGE, ULE): use CMP16_FLAGS.
        // CMP16_FLAGS uses 8-bit SUB/SBC chain and doesn't clobber HL,
        // avoiding register spills that SUB_HL_rr would cause.
        switch (Pred) {
        case CmpInst::ICMP_UGT:
          Pred = CmpInst::ICMP_ULT;
          std::swap(LHS, RHS);
          break;
        case CmpInst::ICMP_ULE:
          Pred = CmpInst::ICMP_UGE;
          std::swap(LHS, RHS);
          break;
        default:
          break;
        }

        if (Pred != CmpInst::ICMP_ULT && Pred != CmpInst::ICMP_UGE)
          return false;
        if (!emitOrderChain(MBB, MI, DL, LHS, RHS, MRI))
          return false;
        Bool = emitBoolFromCarry(MBB, MI, DL, Pred == CmpInst::ICMP_ULT, MRI);
      }
    } else {
      return false;
    }

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
        .addReg(Bool);

    MI.eraseFromParent();
    return true;
  }

  case Z80::G_Z80_ICMP32: {
    // 32-bit comparison via chained 8-bit SUB/SBC.
    // Operands: dst(i8), pred(imm), lhs_lo(i16), lhs_hi(i16),
    //           rhs_lo(i16), rhs_hi(i16)
    Register DstReg = MI.getOperand(0).getReg();
    auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getImm());
    Register LhsLo = MI.getOperand(2).getReg();
    Register LhsHi = MI.getOperand(3).getReg();
    Register RhsLo = MI.getOperand(4).getReg();
    Register RhsHi = MI.getOperand(5).getReg();
    const DebugLoc &DL = MI.getDebugLoc();

    CmpInst::Predicate NormPred;
    Register Bool;
    if (!emit32CompareFlags(MBB, MI, Pred, LhsLo, LhsHi, RhsLo, RhsHi, MRI, DL,
                            NormPred, &Bool))
      return false;

    // An order leaves its answer in the carry, set if LHS < RHS.
    if (NormPred != CmpInst::ICMP_EQ && NormPred != CmpInst::ICMP_NE)
      Bool = emitBoolFromCarry(MBB, MI, DL, NormPred == CmpInst::ICMP_ULT, MRI);

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
      return false;
    BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Bool);

    MI.eraseFromParent();
    return true;
  }

  case Z80::G_Z80_ICMP64: {
    // 64-bit comparison via chained SUB/SBC.
    Register DstReg = MI.getOperand(0).getReg();
    auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getImm());
    Register LhsW0 = MI.getOperand(2).getReg();
    Register LhsW1 = MI.getOperand(3).getReg();
    Register LhsW2 = MI.getOperand(4).getReg();
    Register LhsW3 = MI.getOperand(5).getReg();
    Register RhsW0 = MI.getOperand(6).getReg();
    Register RhsW1 = MI.getOperand(7).getReg();
    Register RhsW2 = MI.getOperand(8).getReg();
    Register RhsW3 = MI.getOperand(9).getReg();
    const DebugLoc &DL = MI.getDebugLoc();

    CmpInst::Predicate NormPred;
    Register Bool;
    if (!emit64CompareFlags(MBB, MI, Pred, LhsW0, LhsW1, LhsW2, LhsW3, RhsW0,
                            RhsW1, RhsW2, RhsW3, MRI, DL, NormPred, &Bool))
      return false;

    // An order leaves its answer in the carry, as for G_Z80_ICMP32.
    if (NormPred != CmpInst::ICMP_EQ && NormPred != CmpInst::ICMP_NE)
      Bool = emitBoolFromCarry(MBB, MI, DL, NormPred == CmpInst::ICMP_ULT, MRI);

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
      return false;
    BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), DstReg).addReg(Bool);

    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_TRAP: {
    // Lower trap to HALT instruction
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::HALT));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BRCOND: {
    // Conditional branch - branch if condition is non-zero
    Register CondReg = MI.getOperand(0).getReg();
    MachineBasicBlock *TargetMBB = MI.getOperand(1).getMBB();

    // Try to fuse with G_ICMP: emit compare + conditional jump directly,
    // avoiding boolean materialization (SBC A,A; AND 1) + re-test (OR A).
    MachineInstr *CondDef = MRI.getVRegDef(CondReg);

    // Look through G_FREEZE — it's semantically a no-op that prevents
    // poison propagation but doesn't affect code generation.
    MachineInstr *FreezeMI = nullptr;
    if (CondDef && CondDef->getOpcode() == TargetOpcode::G_FREEZE &&
        MRI.hasOneNonDBGUse(CondReg)) {
      FreezeMI = CondDef;
      CondReg = CondDef->getOperand(1).getReg();
      CondDef = MRI.getVRegDef(CondReg);
    }

    if (CondDef && CondDef->getParent() == &MBB &&
        MRI.hasOneNonDBGUse(CondReg)) {
      if (CondDef->getOpcode() == TargetOpcode::G_ICMP) {
        if (emitFusedCompareAndBranch(MBB, MI, *CondDef, MRI)) {
          if (FreezeMI)
            FreezeMI->eraseFromParent();
          return true;
        }
      } else if (CondDef->getOpcode() == Z80::G_Z80_ICMP32) {
        auto Pred =
            static_cast<CmpInst::Predicate>(CondDef->getOperand(1).getImm());
        Register LhsLo = CondDef->getOperand(2).getReg();
        Register LhsHi = CondDef->getOperand(3).getReg();
        Register RhsLo = CondDef->getOperand(4).getReg();
        Register RhsHi = CondDef->getOperand(5).getReg();
        CmpInst::Predicate NormPred;
        if (emit32CompareFlags(MBB, MI, Pred, LhsLo, LhsHi, RhsLo, RhsHi, MRI,
                               MI.getDebugLoc(), NormPred)) {
          unsigned JumpOpc;
          switch (NormPred) {
          case CmpInst::ICMP_EQ:
            JumpOpc = Z80::JP_NZ_nn;
            break;
          case CmpInst::ICMP_NE:
            JumpOpc = Z80::JP_Z_nn;
            break;
          case CmpInst::ICMP_ULT:
            JumpOpc = Z80::JP_C_nn;
            break;
          default:
            JumpOpc = Z80::JP_NC_nn;
            break;
          }
          BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(JumpOpc))
              .addMBB(TargetMBB);
          CondDef->eraseFromParent();
          if (FreezeMI)
            FreezeMI->eraseFromParent();
          MI.eraseFromParent();
          return true;
        }
      } else if (CondDef->getOpcode() == Z80::G_Z80_ICMP64) {
        auto Pred =
            static_cast<CmpInst::Predicate>(CondDef->getOperand(1).getImm());
        Register LhsW0 = CondDef->getOperand(2).getReg();
        Register LhsW1 = CondDef->getOperand(3).getReg();
        Register LhsW2 = CondDef->getOperand(4).getReg();
        Register LhsW3 = CondDef->getOperand(5).getReg();
        Register RhsW0 = CondDef->getOperand(6).getReg();
        Register RhsW1 = CondDef->getOperand(7).getReg();
        Register RhsW2 = CondDef->getOperand(8).getReg();
        Register RhsW3 = CondDef->getOperand(9).getReg();
        CmpInst::Predicate NormPred;
        if (emit64CompareFlags(MBB, MI, Pred, LhsW0, LhsW1, LhsW2, LhsW3, RhsW0,
                               RhsW1, RhsW2, RhsW3, MRI, MI.getDebugLoc(),
                               NormPred)) {
          unsigned JumpOpc;
          switch (NormPred) {
          case CmpInst::ICMP_EQ:
            JumpOpc = Z80::JP_NZ_nn;
            break;
          case CmpInst::ICMP_NE:
            JumpOpc = Z80::JP_Z_nn;
            break;
          case CmpInst::ICMP_ULT:
            JumpOpc = Z80::JP_C_nn;
            break;
          default:
            JumpOpc = Z80::JP_NC_nn;
            break;
          }
          BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(JumpOpc))
              .addMBB(TargetMBB);
          CondDef->eraseFromParent();
          if (FreezeMI)
            FreezeMI->eraseFromParent();
          MI.eraseFromParent();
          return true;
        }
      }
    }

    // Fallback: test the boolean value and branch.
    if (!RBI.constrainGenericRegister(CondReg, Z80::GR8RegClass, MRI))
      return false;

    buildAccOp(MBB, MI, MI.getDebugLoc(), Z80::TST_Ac, Register(), CondReg,
               MRI);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::JP_NZ_nn))
        .addMBB(TargetMBB);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_IMPLICIT_DEF: {
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    // Constrain the register based on size
    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;
    } else if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;
    }
    // Convert to target-independent IMPLICIT_DEF (keeps the vreg defined)
    MI.setDesc(TII.get(TargetOpcode::IMPLICIT_DEF));
    return true;
  }

  case TargetOpcode::G_PHI: {
    // PHI nodes become machine PHI nodes
    const DebugLoc &DL = MI.getDebugLoc();
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    // Constrain the destination and all incoming values
    if (DstTy.getSizeInBits() <= 8) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR8RegClass, MRI))
        return false;
      for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
        Register SrcReg = MI.getOperand(i).getReg();
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR8RegClass, MRI))
          return false;
      }
    } else if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI))
        return false;
      for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
        Register SrcReg = MI.getOperand(i).getReg();
        if (!RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
          return false;
      }
    }

    MachineInstrBuilder MIB =
        BuildMI(MBB, MI, DL, TII.get(TargetOpcode::PHI), DstReg);
    for (unsigned i = 1; i < MI.getNumOperands(); i += 2) {
      MIB.addReg(MI.getOperand(i).getReg());
      MIB.addMBB(MI.getOperand(i + 1).getMBB());
    }
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UNMERGE_VALUES: {
    Register LoReg = MI.getOperand(0).getReg();
    Register HiReg = MI.getOperand(1).getReg();
    Register SrcReg = MI.getOperand(2).getReg();
    const LLT LoTy = MRI.getType(LoReg);

    if (LoTy.getSizeInBits() > 8)
      llvm_unreachable("s32+ G_UNMERGE_VALUES must be folded by combiner "
                       "before instruction selection");

    // s8+s8 from s16: extract low and high bytes using sub-register COPYs
    if (!RBI.constrainGenericRegister(LoReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(HiReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(SrcReg, Z80::GR16RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), LoReg)
        .addReg(SrcReg, RegState{}, Z80::sub_lo);
    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), HiReg)
        .addReg(SrcReg, RegState{}, Z80::sub_hi);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_MERGE_VALUES:
  case TargetOpcode::G_BUILD_VECTOR: {
    Register DstReg = MI.getOperand(0).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() > 16)
      llvm_unreachable("s32+ G_MERGE_VALUES must be folded by combiner "
                       "before instruction selection");

    // s16 from s8+s8: combine using REG_SEQUENCE.
    Register LoReg = MI.getOperand(1).getReg();
    Register HiReg = MI.getOperand(2).getReg();

    if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(LoReg, Z80::GR8RegClass, MRI) ||
        !RBI.constrainGenericRegister(HiReg, Z80::GR8RegClass, MRI))
      return false;

    BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::REG_SEQUENCE),
            DstReg)
        .addReg(LoReg)
        .addImm(Z80::sub_lo)
        .addReg(HiReg)
        .addImm(Z80::sub_hi);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UADDO: {
    // Unsigned add with overflow detection
    // %result, %overflow = G_UADDO %a, %b
    Register DstReg = MI.getOperand(0).getReg();
    Register OverflowReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16_BCDERegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src2Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADD_HL_rr))
          .addReg(Src1Reg);
      if (!emitCarryOut(MBB, MI, OverflowReg, MRI))
        return false;
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_SADDO:
  case TargetOpcode::G_SSUBO: {
    // Signed add or subtract with overflow detection
    // %result, %overflow = G_SADDO/G_SSUBO %a, %b
    bool IsSub = Opcode == TargetOpcode::G_SSUBO;
    Register DstReg = MI.getOperand(0).getReg();
    Register OverflowReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
        return false;

      bool OverflowUsed = !MRI.use_nodbg_empty(OverflowReg);
      if (OverflowUsed &&
          !RBI.constrainGenericRegister(OverflowReg, Z80::GR8RegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      if (OverflowUsed) {
        Register Tmp = MRI.createVirtualRegister(&Z80::GR16_BCDERegClass);
        buildAccOp(MBB, MI, MI.getDebugLoc(),
                   IsSub ? Z80::SSUBO16 : Z80::SADDO16, OverflowReg, Register(),
                   MRI)
            .addDef(Tmp, RegState::Dead)
            .addReg(Src2Reg);
      } else {
        BuildMI(MBB, MI, MI.getDebugLoc(),
                TII.get(IsSub ? Z80::SUB_HL_rr : Z80::ADD_HL_rr))
            .addReg(Src2Reg);
      }
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_UADDE: {
    // Unsigned add with carry in/out (for chaining)
    // %result, %carry_out = G_UADDE %a, %b, %carry_in
    Register DstReg = MI.getOperand(0).getReg();
    Register CarryOutReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    Register CarryInReg = MI.getOperand(4).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(CarryInReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
        return false;

      // ADC_HL_rr_CI restores the carry from its register (LD A,carry;
      // RRCA) right before the ADC HL,rr that reads it.
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::ADC_HL_rr_CI))
          .addReg(Src2Reg)
          .addReg(CarryInReg);
      if (!emitCarryOut(MBB, MI, CarryOutReg, MRI))
        return false;
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_USUBO: {
    // Unsigned subtract with overflow (borrow) detection
    Register DstReg = MI.getOperand(0).getReg();
    Register OverflowReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
        return false;

      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SUB_HL_rr))
          .addReg(Src2Reg);
      if (!emitCarryOut(MBB, MI, OverflowReg, MRI))
        return false;
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_USUBE: {
    // Unsigned subtract with borrow in/out (for chaining)
    Register DstReg = MI.getOperand(0).getReg();
    Register BorrowOutReg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    Register BorrowInReg = MI.getOperand(4).getReg();
    const LLT DstTy = MRI.getType(DstReg);

    if (DstTy.getSizeInBits() <= 16) {
      if (!RBI.constrainGenericRegister(DstReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(BorrowInReg, Z80::GR8RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src1Reg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(Src2Reg, Z80::GR16_BCDERegClass, MRI))
        return false;

      // SBC_HL_rr_BI restores the borrow from its register (LD A,borrow;
      // RRCA) right before the SBC HL,rr that reads it.
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(Src1Reg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::SBC_HL_rr_BI))
          .addReg(Src2Reg)
          .addReg(BorrowInReg);
      if (!emitCarryOut(MBB, MI, BorrowOutReg, MRI))
        return false;
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), DstReg)
          .addReg(Z80::HL);
      MI.eraseFromParent();
      return true;
    }
    return false;
  }

  case TargetOpcode::G_MUL:
    if (selectMul8(MI))
      return true;
    if (STI.inlineI16Runtime())
      return selectInline16(MI, Z80::MUL16);
    return false;

  case TargetOpcode::G_SDIV:
    if (selectSDivMod8(MI, /*IsDiv=*/true))
      return true;
    if (STI.inlineI16Runtime())
      return selectInline16(MI, Z80::SDIV16);
    return false;

  case TargetOpcode::G_UDIV:
    if (selectUDivMod8(MI, /*IsDiv=*/true))
      return true;
    if (STI.inlineI16Runtime())
      return selectInline16(MI, Z80::UDIV16);
    return false;

  case Z80::G_Z80_SDIV8:
    return selectSDivMod8(MI, /*IsDiv=*/true);

  case Z80::G_Z80_SREM8:
    return selectSDivMod8(MI, /*IsDiv=*/false);

  case TargetOpcode::G_SREM:
    if (selectSDivMod8(MI, /*IsDiv=*/false))
      return true;
    if (STI.inlineI16Runtime())
      return selectInline16(MI, Z80::SMOD16);
    return false;

  case TargetOpcode::G_UREM:
    if (selectUDivMod8(MI, /*IsDiv=*/false))
      return true;
    if (STI.inlineI16Runtime())
      return selectInline16(MI, Z80::UMOD16);
    return false;

  case TargetOpcode::G_UDIVREM:
  case TargetOpcode::G_SDIVREM: {
    // Fused divrem: one runtime call returns both quotient and remainder.
    // The ...hi3 routines promise only the quotient, so this calls the
    // ...hi4 pair, which names the remainder as a result too.
    // Z80:  __(u)divmodhi4: HL=dividend, DE=divisor → DE=quot, HL=rem
    // SM83: __(u)divmodhi4: DE=dividend, BC=divisor → BC=quot, HL=rem
    Register QuotReg = MI.getOperand(0).getReg();
    Register RemReg = MI.getOperand(1).getReg();
    Register LHSReg = MI.getOperand(2).getReg();
    Register RHSReg = MI.getOperand(3).getReg();

    if (MRI.getType(QuotReg).getSizeInBits() > 16)
      return false;

    // Inline runtime has no fused divrem pseudo — expand to separate ops.
    if (STI.inlineI16Runtime()) {
      bool IsSigned = MI.getOpcode() == TargetOpcode::G_SDIVREM;
      unsigned DivOpc = IsSigned ? Z80::SDIV16 : Z80::UDIV16;
      unsigned ModOpc = IsSigned ? Z80::SMOD16 : Z80::UMOD16;

      if (!RBI.constrainGenericRegister(QuotReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(RemReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(LHSReg, Z80::GR16RegClass, MRI) ||
          !RBI.constrainGenericRegister(RHSReg, Z80::GR16RegClass, MRI))
        return false;

      const DebugLoc &DL = MI.getDebugLoc();

      // Quotient
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL).addReg(LHSReg);
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::DE).addReg(RHSReg);
      BuildMI(MBB, MI, DL, TII.get(DivOpc));
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), QuotReg)
          .addReg(Z80::DE);

      // Remainder
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::HL).addReg(LHSReg);
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), Z80::DE).addReg(RHSReg);
      BuildMI(MBB, MI, DL, TII.get(ModOpc));
      BuildMI(MBB, MI, DL, TII.get(TargetOpcode::COPY), RemReg).addReg(Z80::DE);

      MI.eraseFromParent();
      return true;
    }

    if (!RBI.constrainGenericRegister(QuotReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(RemReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(LHSReg, Z80::GR16RegClass, MRI) ||
        !RBI.constrainGenericRegister(RHSReg, Z80::GR16RegClass, MRI))
      return false;

    bool IsSigned = MI.getOpcode() == TargetOpcode::G_SDIVREM;
    const char *FuncName = STI.getTargetLowering()->getRequiredLibcallName(
        IsSigned ? RTLIB::SDIVREM_I16 : RTLIB::UDIVREM_I16,
        IsSigned ? "16-bit signed divmod" : "16-bit unsigned divmod");

    if (STI.isSM83()) {
      // SM83: DE=dividend, BC=divisor → BC=quot, HL=rem
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(LHSReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::BC)
          .addReg(RHSReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CALL_nn))
          .addExternalSymbol(FuncName)
          .addUse(Z80::DE, RegState::Implicit)
          .addUse(Z80::BC, RegState::Implicit)
          .addRegMask(
              TRI.getCallPreservedMask(*MBB.getParent(), CallingConv::C))
          .addDef(Z80::BC, RegState::Implicit)
          .addDef(Z80::HL, RegState::Implicit);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), QuotReg)
          .addReg(Z80::BC);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), RemReg)
          .addReg(Z80::HL);
    } else {
      // Z80: HL=dividend, DE=divisor → DE=quot, HL=rem
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::HL)
          .addReg(LHSReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), Z80::DE)
          .addReg(RHSReg);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(Z80::CALL_nn))
          .addExternalSymbol(FuncName)
          .addUse(Z80::HL, RegState::Implicit)
          .addUse(Z80::DE, RegState::Implicit)
          .addRegMask(
              TRI.getCallPreservedMask(*MBB.getParent(), CallingConv::C))
          .addDef(Z80::DE, RegState::Implicit)
          .addDef(Z80::HL, RegState::Implicit);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), QuotReg)
          .addReg(Z80::DE);
      BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(TargetOpcode::COPY), RemReg)
          .addReg(Z80::HL);
    }
    MI.eraseFromParent();
    return true;
  }

  }

  return false;
}

InstructionSelector *llvm::createZ80InstructionSelector(
    const Z80TargetMachine &TM, Z80Subtarget &STI, Z80RegisterBankInfo &RBI) {
  return new Z80InstructionSelector(TM, STI, RBI);
}
