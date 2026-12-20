//===-- Z80CallLowering.cpp - Z80 Call lowering -----------------*- C++ -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the lowering of LLVM calls to machine code calls for
// GlobalISel. Z80CallLoweringCommon provides the shared implementation;
// Z80CallLowering supplies Z80-specific register mappings.
//
//===----------------------------------------------------------------------===//

#include "Z80CallLowering.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80FrameLowering.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"

#include "llvm/CodeGen/Analysis.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/FunctionLoweringInfo.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/TargetCallingConv.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/IR/CallingConv.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/Target/TargetMachine.h"
#include <memory>

using namespace llvm;

#define DEBUG_TYPE "z80-call-lowering"

// SDCC __sdcccall(1) argument classification.
// Determines whether an argument goes in a register or on the stack.
namespace {

/// The width of the registers that carry a \p BitWidth value into or out of its
/// location: one byte, or whole 16-bit words.
static unsigned getLocWidth(unsigned BitWidth) {
  return BitWidth <= 8 ? 8 : alignTo(BitWidth, 16);
}

/// A register holds whole bytes, so an i1 or an i11 cannot be copied into or
/// out of one directly. Widen on the way in, narrow on the way out.
///
/// \p ExtOpc says what the bits above the value hold.
static Register widenToLocWidth(MachineIRBuilder &MIRBuilder,
                                MachineRegisterInfo &MRI, Register VReg,
                                unsigned ExtOpc) {
  LLT Ty = MRI.getType(VReg);
  if (!Ty.isScalar())
    return VReg;
  unsigned BitWidth = Ty.getSizeInBits();
  unsigned LocWidth = getLocWidth(BitWidth);
  if (BitWidth == LocWidth)
    return VReg;
  return MIRBuilder.buildInstr(ExtOpc, {LLT::scalar(LocWidth)}, {VReg})
      .getReg(0);
}

/// How the sender fills the bits between a \p BitWidth value and the end of its
/// last byte. A value below a byte is zero-extended without an attribute, since
/// a bool in a register is 0 or 1.
static unsigned getExtOpcode(unsigned BitWidth, bool IsSExt, bool IsZExt) {
  if (BitWidth % 8 == 0)
    return TargetOpcode::G_ANYEXT;
  if (IsSExt)
    return TargetOpcode::G_SEXT;
  return IsZExt || BitWidth < 8 ? TargetOpcode::G_ZEXT : TargetOpcode::G_ANYEXT;
}

/// Return the register to fill from the location of \p VReg. It is \p VReg, or
/// a wider register that still has to be truncated into \p VReg.
/// copyFromPhysReg narrows a value below a byte itself.
static Register getLocReg(MachineRegisterInfo &MRI, Register VReg) {
  LLT Ty = MRI.getType(VReg);
  if (!Ty.isScalar() || Ty.getSizeInBits() <= 8 ||
      Ty.getSizeInBits() == getLocWidth(Ty.getSizeInBits()))
    return VReg;
  return MRI.createGenericVirtualRegister(
      LLT::scalar(getLocWidth(Ty.getSizeInBits())));
}

/// Return the location that \p Reg was truncated from, if \p Reg has the form
/// of an argument that arrived in a wider location.
static Register getTruncatedLoc(const MachineRegisterInfo &MRI, Register Reg) {
  const MachineInstr *Def = MRI.getVRegDef(Reg);
  LLT Ty = MRI.getType(Reg);
  if (!Def || Def->getOpcode() != TargetOpcode::G_TRUNC || !Ty.isScalar())
    return Register();
  Register LocReg = Def->getOperand(1).getReg();
  if (MRI.getType(LocReg) != LLT::scalar(getLocWidth(Ty.getSizeInBits())))
    return Register();
  return LocReg;
}

/// INC SP leaves the F byte below the stack.
static void pushByteInA(MachineIRBuilder &MIRBuilder) {
  Z80::markUndefUse(MIRBuilder.buildInstr(Z80::PUSH_AF), Z80::F);
  MIRBuilder.buildInstr(Z80::INC_SP);
}

/// \p ArrivesZeroExtended records a caller's zeroext promise, which lets the
/// combiner drop the mask the narrowing G_TRUNC would otherwise leave.
static void copyFromPhysReg(MachineIRBuilder &MIRBuilder,
                            MachineRegisterInfo &MRI, Register VReg,
                            Register PhysReg, bool ArrivesZeroExtended) {
  LLT Ty = MRI.getType(VReg);
  if (!Ty.isScalar() || Ty.getSizeInBits() >= 8) {
    MIRBuilder.buildCopy(VReg, PhysReg);
    return;
  }
  Register Wide = MRI.createGenericVirtualRegister(LLT::scalar(8));
  MIRBuilder.buildCopy(Wide, PhysReg);
  if (ArrivesZeroExtended)
    Wide = MIRBuilder
               .buildAssertZExt(MRI.cloneVirtualRegister(Wide), Wide,
                                Ty.getSizeInBits())
               .getReg(0);
  MIRBuilder.buildTrunc(VReg, Wide);
}

/// Declare the scratch register ADJCALLSTACKUP's expansion will clobber.
/// The pseudo's static defs cover only SP: which register the SP adjustment
/// burns depends on how much the caller itself must pop, which is known
/// here and nowhere later that liveness would still care.
static void addCallFrameDestroyClobbers(MachineInstrBuilder MIB,
                                        int64_t CallerPopBytes,
                                        const Z80Subtarget &STI) {
  if (Register Scratch =
          Z80FrameLowering::callFrameDestroyScratch(STI, CallerPopBytes))
    MIB.addDef(Scratch, RegState::Implicit);
}

/// Get the return type size in bits, handling struct types correctly.
/// getPrimitiveSizeInBits() returns 0 for structs; we need the actual size
/// to match SDCC's cleanup decision which uses the declared return type size.
static unsigned getReturnTypeSizeInBits(Type *RetTy, const DataLayout &DL) {
  if (RetTy->isVoidTy())
    return 0;
  unsigned Bits = RetTy->getPrimitiveSizeInBits();
  if (Bits == 0 && (RetTy->isStructTy() || RetTy->isArrayTy()))
    Bits = DL.getTypeAllocSizeInBits(RetTy);
  return Bits;
}

/// The calling convention moves values as integers; a vector crosses the
/// boundary through a bitcast to the integer of the same size.
static Register vectorToInt(MachineIRBuilder &MIRBuilder,
                            MachineRegisterInfo &MRI, Register Reg) {
  LLT Ty = MRI.getType(Reg);
  if (!Ty.isVector())
    return Reg;
  return MIRBuilder.buildBitcast(LLT::scalar(Ty.getSizeInBits()), Reg)
      .getReg(0);
}

/// Determine if the callee cleans up the stack arguments.
/// __z88dk_callee: always, for any base, on every non-variadic call.
/// __sdcccall(0) / __smallc: never; the caller cleans up.
/// __sdcccall(1):
///   Z80: callee cleanup when non-variadic AND (return ≤16 bits OR
///        (return float AND first arg float)).
///   SM83: callee cleanup when non-variadic (always).
static bool isCalleeCleanup(bool IsVarArg, Type *RetTy, Type *FirstArgTy,
                            bool IsSM83, Z80CC CC, const DataLayout &DL) {
  Z80CCAxes Axes = decodeZ80CC(CC);
  if (IsVarArg)
    return false;
  // __z88dk_callee forces callee cleanup on top of any base.
  if (Axes.ForcedCalleeCleanup)
    return true;
  // The stack bases hand cleanup to the caller; __z88dk_fastcall puts nothing
  // on the stack, so there is nothing to clean either way.
  if (Axes.Base != Z80CCBase::SDCCCall1)
    return false;
  if (IsSM83)
    return true;
  // Z80: return ≤16 bits → callee cleanup
  unsigned RetBits = getReturnTypeSizeInBits(RetTy, DL);
  if (RetBits <= 16)
    return true;
  // Z80 float exception: return float AND first arg float → callee cleanup
  if (RetTy->isFloatTy() && FirstArgTy && FirstArgTy->isFloatTy())
    return true;
  return false;
}
/// Bytes an argument of \p BitWidth occupies in the stack frame.
/// __sdcccall(0) packs an i8 into a single byte, for which SDCC emits
/// `push af; inc sp`; __smallc gives such a byte a full 2-byte slot.  Get this
/// wrong and every argument past the first narrow one shifts.
/// Anything wider takes its own bytes, so an i24 takes 3 and an i40 takes 5.
static unsigned stackSlotBytes(unsigned BitWidth, const Z80CCAxes &Axes) {
  unsigned Bytes = (BitWidth + 7) / 8;
  return Axes.isLeftToRight() ? std::max(Bytes, 2u) : Bytes;
}

enum FirstArgKind { FIRST_NONE, FIRST_I8, FIRST_I16, FIRST_I32 };

struct ArgAssignment {
  bool InReg = false;
  Register PhysReg;  // Primary register
  Register PhysReg2; // Secondary register for i32
  FirstArgKind NewFirstKind = FIRST_NONE;
};

/// Backend-internal rtlib helpers.  Arguments come out of one pool in
/// declaration order: HL, DE, BC on Z80 and DE, BC, HL on SM83.  A narrower
/// value takes A while it is free, afterwards the low half of the next free
/// pair.  Nothing goes on the stack.
///
/// State rides in \p RegParamCount as a bitmask: bits 0-2 are the three pairs
/// in pool order and bit 3 is A.
static ArgAssignment classifyArgBuiltin(const CallingConvRegs &Regs,
                                        unsigned &UsedMask, unsigned BitWidth) {
  const Register Pairs[] = {Regs.First_I16, Regs.Second_AfterI16_I16,
                            Regs.Third_I16};
  const Register Halves[] = {Regs.Half_1, Regs.Half_2, Regs.Half_3};
  constexpr unsigned NumPairs = 3;
  constexpr unsigned AccumBit = 1u << 3;
  ArgAssignment Result;

  auto firstFreePair = [&]() -> int {
    for (unsigned I = 0; I < NumPairs; ++I)
      if (!(UsedMask & (1u << I)))
        return I;
    return -1;
  };

  if (BitWidth <= 8) {
    if (!(UsedMask & AccumBit)) {
      UsedMask |= AccumBit;
      return {true, Z80::A, Register(), FIRST_NONE};
    }
    int I = firstFreePair();
    if (I < 0)
      return Result;
    UsedMask |= 1u << I;
    return {true, Halves[I], Register(), FIRST_NONE};
  }

  if (BitWidth <= 16) {
    int I = firstFreePair();
    if (I < 0)
      return Result;
    UsedMask |= 1u << I;
    return {true, Pairs[I], Register(), FIRST_NONE};
  }

  if (BitWidth <= 32) {
    // A 32-bit value needs two adjacent free pairs, high half first.
    for (unsigned I = 0; I + 1 < NumPairs; ++I)
      if (!(UsedMask & (3u << I))) {
        UsedMask |= 3u << I;
        return {true, Pairs[I], Pairs[I + 1], FIRST_NONE};
      }
  }
  return Result;
}

/// z88dk __z88dk_fastcall: a single argument in a fixed register.
///   i8 -> First_I8 (L), i16 -> First_I16 (HL),
///   i32 -> First_I32_Hi:_Lo (DE:HL).
/// The convention is single-argument by construction and the frontend rejects
/// a second one; should one reach here it is left InReg=false rather than
/// asserted on.
static ArgAssignment classifyArgFastCall(const CallingConvRegs &Regs,
                                         unsigned &RegParamCount,
                                         unsigned BitWidth) {
  ArgAssignment Result;
  if (RegParamCount != 0)
    return Result; // only the first argument is register-passed
  if (BitWidth <= 8)
    Result = {true, Regs.First_I8, Register(), FIRST_I8};
  else if (BitWidth <= 16)
    Result = {true, Regs.First_I16, Register(), FIRST_I16};
  else if (BitWidth > 24 && BitWidth <= 32)
    Result = {true, Regs.First_I32_Hi, Regs.First_I32_Lo, FIRST_I32};
  if (Result.InReg)
    RegParamCount++;
  return Result;
}

/// Classify a single argument based on current register state.
/// Uses CallingConvRegs to look up the correct physical registers.
/// SDCC passes 3 bytes on the stack, although it returns them in registers.
ArgAssignment classifyArg(const CallingConvRegs &Regs, unsigned &RegParamCount,
                          FirstArgKind &FirstKind, unsigned BitWidth,
                          bool IsVarArg, Z80CC CC) {
  ArgAssignment Result;

  Z80CCAxes Axes = decodeZ80CC(CC);

  // __sdcccall(0) and __smallc pass nothing in a register; their order and the
  // cleanup modifier are decided elsewhere.  Variadic calls always pass on the
  // stack too.
  if (Axes.stackArgsOnly() || IsVarArg)
    return Result;

  // z88dk-fastcall: single argument in a fixed register (L/HL/DE:HL).
  if (Axes.isFastCall())
    return classifyArgFastCall(Regs, RegParamCount, BitWidth);

  // Backend-internal rtlib helper: every argument in a register.
  if (Axes.isBuiltin())
    return classifyArgBuiltin(Regs, RegParamCount, BitWidth);

  if (RegParamCount == 0) {
    if (BitWidth <= 8) {
      Result = {true, Z80::A, Register(), FIRST_I8};
    } else if (BitWidth <= 16) {
      Result = {true, Regs.First_I16, Register(), FIRST_I16};
    } else if (BitWidth > 24 && BitWidth <= 32) {
      Result = {true, Regs.First_I32_Hi, Regs.First_I32_Lo, FIRST_I32};
    }
    if (Result.InReg)
      FirstKind = Result.NewFirstKind;
    // Always consume parameter position (SDCC counts arg positions, not
    // register assignments). If this arg fails to get a register, subsequent
    // args must also go to stack.
    RegParamCount++;
  } else if (RegParamCount == 1) {
    if (FirstKind == FIRST_I8) {
      if (BitWidth <= 8)
        Result = {true, Regs.Second_AfterI8_I8, Register(), FIRST_NONE};
      else if (BitWidth <= 16)
        Result = {true, Regs.Second_AfterI8_I16, Register(), FIRST_NONE};
    } else if (FirstKind == FIRST_I16) {
      if (BitWidth <= 8 && Regs.Second_AfterI16_I8.isValid())
        Result = {true, Regs.Second_AfterI16_I8, Register(), FIRST_NONE};
      else if (BitWidth > 8 && BitWidth <= 16)
        Result = {true, Regs.Second_AfterI16_I16, Register(), FIRST_NONE};
    }
    RegParamCount++;
  }

  return Result;
}

/// The call opcode, or the jump opcode for a tail call.
static unsigned getCallOpcode(const CallingConvRegs &Regs, bool IsIndirect,
                              bool IsTailCall) {
  if (!IsIndirect)
    return IsTailCall ? Z80::TCRETURN_nn : Z80::CALL_nn;
  if (Regs.IndirectCallReg == Z80::IY)
    return IsTailCall ? Z80::TCRETURN_IY : Z80::CALL_IY;
  return IsTailCall ? Z80::TCRETURN_HL : Z80::CALL_HL;
}
} // anonymous namespace

/// Add an implicit def to \p Call for each register \p Mask clobbers that is
/// read after \p Call, up to \p End.
static void addResultDefs(MachineInstrBuilder Call, const uint32_t *Mask,
                          MachineBasicBlock::iterator End) {
  const TargetRegisterInfo *TRI =
      Call->getMF()->getSubtarget().getRegisterInfo();
  for (MachineInstr &MI :
       make_range(std::next(MachineBasicBlock::iterator(Call.getInstr())), End))
    for (const MachineOperand &MO : MI.all_uses()) {
      Register Reg = MO.getReg();
      if (Reg.isPhysical() && Reg != Z80::SP &&
          MachineOperand::clobbersPhysReg(Mask, Reg.asMCReg()) &&
          !Call->definesRegister(Reg, TRI))
        Call.addDef(Reg, RegState::Implicit);
    }
}

SmallVector<Register, 2>
Z80CallLoweringCommon::getResultRegs(const MachineFunction &MF, Z80CC CC,
                                     Type *RetTy) const {
  if (RetTy->isVoidTy())
    return {};
  const CallingConvRegs &Regs = getRegsForCC(CC);
  switch (MF.getDataLayout().getTypeAllocSize(RetTy).getFixedValue()) {
  case 1:
    return {Regs.Ret_I8};
  case 2:
    return {Regs.Ret_I16};
  case 3:
  case 4:
    return {Regs.Ret_I32_Hi, Regs.Ret_I32_Lo};
  default:
    // An empty value, or a value wider than 4 bytes.
    return {};
  }
}

/// The registers in \p RegNames, a "z80-preserves-regs" value, that a function
/// keeps, except \p ArgRegs and \p RetRegs.
static SmallVector<MCRegister, 9> getPreservedRegs(const MachineFunction &MF,
                                                   StringRef RegNames,
                                                   ArrayRef<Register> ArgRegs,
                                                   ArrayRef<Register> RetRegs) {
  const auto &STI = MF.getSubtarget<Z80Subtarget>();
  const Z80RegisterInfo *TRI = STI.getRegisterInfo();
  auto Overlaps = [&](MCRegister Reg, ArrayRef<Register> Regs) {
    return any_of(Regs, [&](Register R) { return TRI->regsOverlap(R, Reg); });
  };

  SmallVector<MCRegister, 9> Kept;
  for (StringRef Name : split(RegNames, ',')) {
    MCRegister Reg = TRI->getRegByAsmName(Name.trim());
    if (!Reg)
      continue;
    // SM83 has no IX or IY.
    if (STI.isSM83() && Overlaps(Reg, {Z80::IX, Z80::IY}))
      continue;
    for (MCRegister Sub : TRI->subregs_inclusive(Reg))
      if (!is_contained(Kept, Sub) && !Overlaps(Sub, ArgRegs) &&
          !Overlaps(Sub, RetRegs))
        Kept.push_back(Sub);
  }
  return Kept;
}

//===----------------------------------------------------------------------===//
// Z80CallLowering — Z80-specific register config
//===----------------------------------------------------------------------===//

Z80CallLowering::Z80CallLowering(const TargetLowering *TL)
    : Z80CallLoweringCommon(TL,
                            // sdcccall(1) registers
                            CallingConvRegs{
                                /*First_I16=*/Z80::HL,
                                /*First_I32_Hi=*/Z80::HL,
                                /*First_I32_Lo=*/Z80::DE,
                                /*Second_AfterI8_I8=*/Z80::L,
                                /*Second_AfterI8_I16=*/Z80::DE,
                                /*Second_AfterI16_I8=*/Register(),
                                /*Second_AfterI16_I16=*/Z80::DE,
                                /*Ret_I8=*/Z80::A,
                                /*Ret_I16=*/Z80::DE,
                                /*Ret_I32_Hi=*/Z80::HL,
                                /*Ret_I32_Lo=*/Z80::DE,
                                /*IndirectCallReg=*/Z80::IY,
                                /*First_I8=*/Register(),
                                /*Third_I16=*/Z80::BC,
                                /*Half_1=*/Z80::L,
                                /*Half_2=*/Z80::E,
                                /*Half_3=*/Z80::C,
                            },
                            // z88dk block: the stack conventions read only
                            // the return half, and __z88dk_fastcall passes its
                            // sole argument in those same registers.
                            CallingConvRegs{
                                /*First_I16=*/Z80::HL,
                                /*First_I32_Hi=*/Z80::DE,
                                /*First_I32_Lo=*/Z80::HL,
                                /*Second_AfterI8_I8=*/Register(),
                                /*Second_AfterI8_I16=*/Register(),
                                /*Second_AfterI16_I8=*/Register(),
                                /*Second_AfterI16_I16=*/Register(),
                                /*Ret_I8=*/Z80::L,
                                /*Ret_I16=*/Z80::HL,
                                /*Ret_I32_Hi=*/Z80::DE,
                                /*Ret_I32_Lo=*/Z80::HL,
                                /*IndirectCallReg=*/Z80::IY,
                                /*First_I8=*/Z80::L,
                            }) {}

//===----------------------------------------------------------------------===//
// Z80CallLoweringCommon — shared implementation
//===----------------------------------------------------------------------===//

/// Whether \p F is the external function main.
static bool isMain(const Function *F) {
  return F && F->getName() == "main" && F->hasExternalLinkage();
}

bool Z80CallLoweringCommon::lowerReturn(MachineIRBuilder &MIRBuilder,
                                        const Value *Val,
                                        ArrayRef<Register> VRegs,
                                        FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();

  // Check if this is an interrupt handler (uses RETI or RETN instead of RET).
  bool IsInterrupt = MF.getFunction().hasFnAttribute("interrupt");

  // Determine if this function uses callee-cleanup (RET_CLEANUP vs RET).
  Z80FunctionInfo *FuncInfo = MF.getInfo<Z80FunctionInfo>();
  unsigned CleanupBytes = FuncInfo->StackParamBytes;

  // Helper to emit either RET, RET_CLEANUP, or RETI with optional implicit
  // uses.
  auto emitRet =
      [&](ArrayRef<std::pair<Register, RegState>> ImplicitUses = {}) {
        MachineInstrBuilder RetMI;
        if (IsInterrupt) {
          const auto &STI = MF.getSubtarget<Z80Subtarget>();
          bool IsNMI =
              MF.getFunction().getFnAttribute("interrupt").getValueAsString() ==
              "nmi";
          unsigned RetiOpc = STI.isSM83() ? Z80::SM83_RETI
                             : IsNMI      ? Z80::RETN
                                          : Z80::RETI;
          RetMI = MIRBuilder.buildInstr(RetiOpc);
        } else if (CleanupBytes > 0)
          RetMI = MIRBuilder.buildInstr(Z80::RET_CLEANUP).addImm(CleanupBytes);
        else
          RetMI = MIRBuilder.buildInstr(Z80::RET);
        for (auto [Reg, Flags] : ImplicitUses)
          RetMI.addUse(Reg, Flags);
      };

  // If there's no return value, just emit RET
  if (VRegs.empty() || Val == nullptr) {
    emitRet();
    return true;
  }

  // Handle sret demotion: store return value through sret pointer
  if (!FLI.CanLowerReturn) {
    insertSRetStores(MIRBuilder, Val->getType(), VRegs, FLI.DemoteRegister);
    emitRet();
    return true;
  }

  // Select register config based on calling convention.
  const Function &F = MF.getFunction();
  Z80CC CC = getZ80CC(F.getCallingConv(), MF.getTarget().getTargetTriple(),
                      F.isVarArg(), isMain(&F));
  const CallingConvRegs &Regs = getRegsForCC(CC);

  // Return value conventions: i8->Ret_I8, i16->Ret_I16,
  // i32->Ret_I32_Hi:Ret_I32_Lo
  Type *RetTy = Val->getType();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  // Handle aggregate types (structs, arrays) by packing fields into return
  // registers via a temporary stack slot. Each field is stored at its
  // DataLayout offset, then the slot is reloaded as scalar 16-bit words
  // matching the return register convention.
  if (RetTy->isAggregateType()) {
    const DataLayout &DL = MF.getDataLayout();
    unsigned AllocSize = DL.getTypeAllocSize(RetTy);

    if (AllocSize > 4)
      return false; // Should have been caught by canLowerReturn

    // Decompose struct into field types and byte offsets.
    SmallVector<EVT, 4> SplitVTs;
    SmallVector<uint64_t, 4> Offsets;
    ComputeValueVTs(*getTLI(), DL, RetTy, SplitVTs, nullptr, &Offsets, 0);
    assert(VRegs.size() == SplitVTs.size());

    // Pack aggregate fields directly into return registers using
    // field-per-slot assignment. Each field maps to a 16-bit register
    // slot; i8 fields are anyext'd, adjacent i8 pairs are merged.
    // This avoids unnecessary stack round-trips.
    //
    // Mapping (Rust ABI, symmetric with caller's unpack in lowerCall):
    //   ≤ 1B: Ret_I8
    //   ≤ 2B: fields merged/copied → Ret_I16
    //   3-4B: fields assigned to Ret_I32_Lo / Ret_I32_Hi
    //
    // Helper: pack a sequence of fields into a single i16 register.
    // Returns the packed register, or an invalid Register on failure.
    auto packFieldsIntoWord = [&](ArrayRef<unsigned> FieldIndices) -> Register {
      if (FieldIndices.size() == 1) {
        unsigned Idx = FieldIndices[0];
        unsigned Bits = SplitVTs[Idx].getSizeInBits();
        if (Bits == 16)
          return VRegs[Idx];
        if (Bits == 8) {
          Register Ext = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildAnyExt(Ext, VRegs[Idx]);
          return Ext;
        }
        return Register();
      }
      if (FieldIndices.size() == 2) {
        unsigned Idx0 = FieldIndices[0], Idx1 = FieldIndices[1];
        if (SplitVTs[Idx0].getSizeInBits() == 8 &&
            SplitVTs[Idx1].getSizeInBits() == 8) {
          Register Merged = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildMergeLikeInstr(Merged, {VRegs[Idx0], VRegs[Idx1]});
          return Merged;
        }
        return Register();
      }
      return Register();
    };

    // Validate: all fields must be i8 or i16.
    bool AllFieldsValid = true;
    for (unsigned I = 0; I < SplitVTs.size(); ++I) {
      unsigned Bits = SplitVTs[I].getSizeInBits();
      if (Bits != 8 && Bits != 16) {
        AllFieldsValid = false;
        break;
      }
    }

    if (AllFieldsValid) {
      if (AllocSize <= 1 && SplitVTs.size() == 1 &&
          SplitVTs[0].getSizeInBits() == 8) {
        MIRBuilder.buildCopy(Regs.Ret_I8, VRegs[0]);
        emitRet({{Regs.Ret_I8, RegState::Implicit}});
        return true;
      }

      if (AllocSize <= 2) {
        SmallVector<unsigned, 2> Indices;
        for (unsigned I = 0; I < SplitVTs.size(); ++I)
          Indices.push_back(I);
        Register Word = packFieldsIntoWord(Indices);
        if (Word) {
          MIRBuilder.buildCopy(Regs.Ret_I16, Word);
          emitRet({{Regs.Ret_I16, RegState::Implicit}});
          return true;
        }
      }

      if (AllocSize <= 4) {
        // Split fields into Lo (first ≤2B) and Hi (remaining) groups.
        SmallVector<unsigned, 2> LoFields, HiFields;
        unsigned BytesSoFar = 0;
        for (unsigned I = 0; I < SplitVTs.size(); ++I) {
          unsigned FieldBytes = SplitVTs[I].getSizeInBits() / 8;
          if (BytesSoFar + FieldBytes <= 2)
            LoFields.push_back(I);
          else
            HiFields.push_back(I);
          BytesSoFar += FieldBytes;
        }

        if (!LoFields.empty() && !HiFields.empty()) {
          Register LoWord = packFieldsIntoWord(LoFields);
          Register HiWord = packFieldsIntoWord(HiFields);
          if (LoWord && HiWord) {
            MIRBuilder.buildCopy(Regs.Ret_I32_Lo, LoWord);
            MIRBuilder.buildCopy(Regs.Ret_I32_Hi, HiWord);
            emitRet({{Regs.Ret_I32_Lo, RegState::Implicit},
                     {Regs.Ret_I32_Hi, RegState::Implicit}});
            return true;
          }
        }
      }
    }

    // Fallback: pack via temporary stack slot for sub-byte fields
    // or other layouts that packFieldsIntoWord cannot handle.
    unsigned SlotSize = AllocSize <= 2 ? 2 : 4;
    MachineFrameInfo &MFI = MF.getFrameInfo();
    int FI = MFI.CreateStackObject(SlotSize, Align(1), false);

    // Store each field at its DataLayout offset.
    for (unsigned I = 0; I < VRegs.size(); ++I) {
      auto BaseAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
      Register Addr;
      if (Offsets[I] == 0) {
        Addr = BaseAddr.getReg(0);
      } else {
        Addr = MIRBuilder
                   .buildPtrAdd(
                       LLT::pointer(0, 16), BaseAddr,
                       MIRBuilder.buildConstant(LLT::scalar(16), Offsets[I]))
                   .getReg(0);
      }
      unsigned FieldBits = SplitVTs[I].getSizeInBits();
      Register StoreReg = VRegs[I];
      LLT StoreTy;
      if (FieldBits < 8) {
        // Sub-byte field (e.g., i1): zero-extend to i8 for byte store.
        StoreTy = LLT::scalar(8);
        Register ExtReg = MRI.createGenericVirtualRegister(StoreTy);
        MIRBuilder.buildZExt(ExtReg, StoreReg);
        StoreReg = ExtReg;
      } else {
        StoreTy = LLT::scalar(FieldBits);
      }
      auto *MMO = MF.getMachineMemOperand(MachinePointerInfo::getStack(MF, 0),
                                          MachineMemOperand::MOStore, StoreTy,
                                          Align(1));
      MIRBuilder.buildStore(StoreReg, Addr, *MMO);
    }

    // Reload as scalar value(s) and copy to return registers.
    auto BaseAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
    if (AllocSize <= 1) {
      Register RetReg = MRI.createGenericVirtualRegister(LLT::scalar(8));
      auto *MMO = MF.getMachineMemOperand(MachinePointerInfo::getStack(MF, 0),
                                          MachineMemOperand::MOLoad,
                                          LLT::scalar(8), Align(1));
      MIRBuilder.buildLoad(RetReg, BaseAddr, *MMO);
      MIRBuilder.buildCopy(Regs.Ret_I8, RetReg);
      emitRet({{Regs.Ret_I8, RegState::Implicit}});
    } else if (AllocSize <= 2) {
      Register RetReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      auto *MMO = MF.getMachineMemOperand(MachinePointerInfo::getStack(MF, 0),
                                          MachineMemOperand::MOLoad,
                                          LLT::scalar(16), Align(1));
      MIRBuilder.buildLoad(RetReg, BaseAddr, *MMO);
      MIRBuilder.buildCopy(Regs.Ret_I16, RetReg);
      emitRet({{Regs.Ret_I16, RegState::Implicit}});
    } else {
      // 3-4 bytes: use i32 return registers (two 16-bit words).
      Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      auto *LoMMO = MF.getMachineMemOperand(MachinePointerInfo::getStack(MF, 0),
                                            MachineMemOperand::MOLoad,
                                            LLT::scalar(16), Align(1));
      MIRBuilder.buildLoad(LoReg, BaseAddr, *LoMMO);
      auto HiAddr =
          MIRBuilder.buildPtrAdd(LLT::pointer(0, 16), BaseAddr,
                                 MIRBuilder.buildConstant(LLT::scalar(16), 2));
      auto *HiMMO = MF.getMachineMemOperand(MachinePointerInfo::getStack(MF, 0),
                                            MachineMemOperand::MOLoad,
                                            LLT::scalar(16), Align(1));
      MIRBuilder.buildLoad(HiReg, HiAddr, *HiMMO);
      MIRBuilder.buildCopy(Regs.Ret_I32_Lo, LoReg);
      MIRBuilder.buildCopy(Regs.Ret_I32_Hi, HiReg);
      emitRet({{Regs.Ret_I32_Lo, RegState::Implicit},
               {Regs.Ret_I32_Hi, RegState::Implicit}});
    }
    return true;
  }

  unsigned BitWidth = RetTy->getPrimitiveSizeInBits();

  if (BitWidth == 0)
    BitWidth = 16; // Pointers

  const Function &F = MF.getFunction();
  Register Ret0 =
      widenToLocWidth(MIRBuilder, MRI, vectorToInt(MIRBuilder, MRI, VRegs[0]),
                      getExtOpcode(BitWidth, F.hasRetAttribute(Attribute::SExt),
                                   F.hasRetAttribute(Attribute::ZExt)));

  if (BitWidth <= 8) {
    MIRBuilder.buildCopy(Regs.Ret_I8, Ret0);
    emitRet({{Regs.Ret_I8, RegState::Implicit}});
  } else if (BitWidth <= 16) {
    MIRBuilder.buildCopy(Regs.Ret_I16, Ret0);
    emitRet({{Regs.Ret_I16, RegState::Implicit}});
  } else if (BitWidth <= 32) {
    if (VRegs.size() >= 2) {
      MIRBuilder.buildCopy(Regs.Ret_I32_Lo, VRegs[0]); // Low word
      MIRBuilder.buildCopy(Regs.Ret_I32_Hi, VRegs[1]); // High word
    } else {
      // Single 32-bit vreg - need to unmerge
      Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
      MIRBuilder.buildUnmerge({LoReg, HiReg}, Ret0);
      MIRBuilder.buildCopy(Regs.Ret_I32_Lo, LoReg);
      MIRBuilder.buildCopy(Regs.Ret_I32_Hi, HiReg);
    }
    emitRet({{Regs.Ret_I32_Lo, RegState::Implicit},
             {Regs.Ret_I32_Hi, RegState::Implicit}});
  } else {
    return false;
  }

  return true;
}

/// __z88dk_fastcall's SM83 ABI has not been specified, so the SM83 register
/// table leaves its argument registers invalid.  Reject the convention rather
/// than lower a call through them; the frontend already warns on the attribute,
/// so this only catches hand-written IR.
static bool isUnsupportedCCForSubtarget(const MachineFunction &MF, Z80CC CC) {
  return MF.getSubtarget<Z80Subtarget>().isSM83() &&
         decodeZ80CC(CC).isFastCall();
}

bool Z80CallLoweringCommon::lowerFormalArguments(
    MachineIRBuilder &MIRBuilder, const Function &F,
    ArrayRef<ArrayRef<Register>> VRegs, FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineBasicBlock &MBB = MIRBuilder.getMBB();
  MachineFrameInfo &MFI = MF.getFrameInfo();

  bool IsVarArg = F.isVarArg();
  Z80CC CC = getZ80CC(F.getCallingConv(), MF.getTarget().getTargetTriple(),
                      F.isVarArg(), isMain(&F));

  if (isUnsupportedCCForSubtarget(MF, CC))
    return false;

  // Save the pair of every register the body keeps for its callers.
  Attribute PreservesRegs = F.getFnAttribute("z80-preserves-regs");
  if (PreservesRegs.isValid() && !F.hasFnAttribute(Attribute::Naked) &&
      !F.hasFnAttribute("interrupt")) {
    const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
    SmallVector<MCPhysReg, 8> SaveList;
    for (const MCPhysReg *Reg = TRI->getCalleeSavedRegs(&MF); *Reg; ++Reg)
      SaveList.push_back(*Reg);
    SmallVector<Register, 2> Results = getResultRegs(MF, CC, F.getReturnType());
    for (MCRegister Reg :
         getPreservedRegs(MF, PreservesRegs.getValueAsString(), {}, Results))
      for (MCPhysReg Pair : TRI->superregs(Reg)) {
        if (!Z80::getPushOpcode(Pair))
          continue;
        // Popping the pair would overwrite the result in its other half.
        if (any_of(Results,
                   [&](Register R) { return TRI->regsOverlap(R, Pair); }))
          F.getContext().diagnose(DiagnosticInfoUnsupported(
              F, "cannot keep " + StringRef(TRI->getName(Reg)).lower() +
                     " for callers, since restoring " +
                     StringRef(TRI->getName(Pair)).lower() +
                     " would overwrite the result"));
        else if (!is_contained(SaveList, Pair))
          SaveList.push_back(Pair);
      }
    MF.getRegInfo().setCalleeSavedRegs(SaveList);
  }

  // Even with no arguments, an sret-demoted return still needs its hidden
  // pointer read from the stack below.
  if (F.arg_empty() && !IsVarArg && FLI.CanLowerReturn)
    return true;

  const CallingConvRegs &Regs = getRegsForCC(CC);

  // SDCC argument passing convention.
  // sdcccall(1): up to 2 register params; 3rd+ on stack.
  // sdcccall(0): ALL parameters on stack.
  // For variadic functions: ALL arguments are passed on the stack.
  //
  // Stack layout at function entry (after prologue with frame pointer):
  //   IX+0 = saved IX (2 bytes, pushed by prologue) [Z80 only]
  //   IX+2 = return address (2 bytes, pushed by CALL)
  //   IX+4 = first stack argument
  MachineRegisterInfo &MRI = MF.getRegInfo();

  unsigned StackArgOffset = 0;
  bool HasStackArgs = false;

  unsigned RegParamCount = 0;
  FirstArgKind FirstKind = FIRST_NONE;

  // __smallc pushes the DECLARED arguments left-to-right, so the callee finds
  // the last of them at the lowest stack address.  A hidden struct-return
  // pointer does not join that reversal: SDCC pushes it last under __smallc
  // just as it does under __sdcccall(0), leaving it right above the return
  // address with the mirrored arguments stacked on top.  Pre-compute the
  // declared bytes so each argument's offset can be mirrored within that
  // region alone.
  const bool IsSmallC = decodeZ80CC(CC).isLeftToRight();
  unsigned SRetBytes = 0;
  unsigned DeclaredStackBytes = 0;
  if (IsSmallC) {
    if (!FLI.CanLowerReturn)
      SRetBytes = 2;
    unsigned PreIdx = 0;
    for (const Argument &A : F.args()) {
      if (!VRegs[PreIdx].empty()) {
        if (A.hasAttribute(Attribute::StructRet)) {
          SRetBytes = 2;
        } else if (A.hasAttribute(Attribute::ByVal)) {
          DeclaredStackBytes +=
              MF.getDataLayout().getTypeAllocSize(A.getParamByValType());
        } else {
          unsigned BW = A.getType()->getPrimitiveSizeInBits();
          if (BW == 0)
            BW = 16;
          DeclaredStackBytes += stackSlotBytes(BW, decodeZ80CC(CC));
        }
      }
      ++PreIdx;
    }
  }
  // Frame offset (from incoming SP, +2 for the return address) for the
  // declared argument currently at `StackArgOffset` with slot size `sz`.
  // sdcccall(0)/__z88dk_callee grow forward; __smallc mirrors within the
  // declared region, which starts above the hidden struct-return pointer.
  auto frameOff = [&](unsigned sz) -> int {
    if (!IsSmallC)
      return 2 + (int)StackArgOffset;
    return 2 + (int)SRetBytes + (int)DeclaredStackBytes -
           ((int)StackArgOffset - (int)SRetBytes) - (int)sz;
  };
  // The hidden pointer is not mirrored; it takes the slot right above the
  // return address.
  auto sretFrameOff = [&]() -> int { return 2 + (int)StackArgOffset; };

  // Handle sret demotion: when the return value can't fit in registers,
  // a hidden sret pointer is passed on the stack (SDCC convention).
  // The sret pointer is the first stack argument, before any regular stack
  // args. Regular arguments still use registers normally (sret does NOT consume
  // a register slot).
  if (!FLI.CanLowerReturn) {
    Register SRetReg = MRI.createGenericVirtualRegister(LLT::pointer(0, 16));
    int SRetFI = MFI.CreateFixedObject(2, sretFrameOff(), true);
    auto SRetAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), SRetFI);
    auto *SRetMMO = MF.getMachineMemOperand(
        MachinePointerInfo::getFixedStack(MF, SRetFI),
        MachineMemOperand::MOLoad, LLT::scalar(16), Align(1));
    MIRBuilder.buildLoad(SRetReg, SRetAddr, *SRetMMO);
    FLI.DemoteRegister = SRetReg;
    StackArgOffset += 2; // sret pointer takes 2 bytes on stack
    HasStackArgs = true;
  }

  // Vector arguments arrive as their integer image; the bitcasts back are
  // emitted after the loop, once every fill is in place.
  SmallVector<std::pair<Register, Register>, 2> VecArgCasts;
  // So are the truncations of arguments that arrive in a wider location.
  SmallVector<std::pair<Register, Register>, 2> ArgTruncs;

  unsigned ArgIdx = 0;
  for (const Argument &Arg : F.args()) {
    ArrayRef<Register> ArgVRegs = VRegs[ArgIdx];
    if (ArgVRegs.empty()) {
      ++ArgIdx;
      continue;
    }

    Register VReg = ArgVRegs[0];
    if (LLT VRegTy = MRI.getType(VReg); VRegTy.isVector()) {
      Register IntReg =
          MRI.createGenericVirtualRegister(LLT::scalar(VRegTy.getSizeInBits()));
      VecArgCasts.push_back({VReg, IntReg});
      VReg = IntReg;
    }

    // Frontend-generated sret: when Clang demotes struct return at the
    // frontend level, the sret pointer appears as a regular arg with
    // StructRet attribute (FLI.CanLowerReturn is still true).
    // SDCC convention: sret pointer is always on the stack, never in a
    // register, and does NOT consume a register parameter slot.
    if (Arg.hasAttribute(Attribute::StructRet)) {
      if (decodeZ80CC(CC).isBuiltin())
        return false;
      int SRetFI = MFI.CreateFixedObject(2, sretFrameOff(), true);
      auto SRetAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), SRetFI);
      auto *SRetMMO = MF.getMachineMemOperand(
          MachinePointerInfo::getFixedStack(MF, SRetFI),
          MachineMemOperand::MOLoad, LLT::scalar(16), Align(1));
      MIRBuilder.buildLoad(VReg, SRetAddr, *SRetMMO);
      StackArgOffset += 2;
      HasStackArgs = true;
      ++ArgIdx;
      continue;
    }

    // Byval: struct bytes are on the stack. Provide a pointer (frame index)
    // to those bytes. Consumes a register parameter position (SDCC counts
    // struct args), so subsequent scalar args can't use that register slot.
    if (Arg.hasAttribute(Attribute::ByVal)) {
      if (decodeZ80CC(CC).isBuiltin())
        return false;
      classifyArg(Regs, RegParamCount, FirstKind, 64, IsVarArg, CC);
      Type *ByValTy = Arg.getParamByValType();
      unsigned ByValSize = MF.getDataLayout().getTypeAllocSize(ByValTy);
      // An empty aggregate still needs an address, but occupies no stack;
      // give it a one-byte object overlapping the next slot.
      int FI = MFI.CreateFixedObject(
          std::max(ByValSize, 1u), frameOff(ByValSize), /*IsImmutable=*/false);
      MIRBuilder.buildFrameIndex(VReg, FI);
      StackArgOffset += ByValSize;
      HasStackArgs = true;
      ++ArgIdx;
      continue;
    }

    Type *ArgTy = Arg.getType();
    unsigned BitWidth = ArgTy->getPrimitiveSizeInBits();

    if (BitWidth == 0)
      BitWidth = 16; // Pointers

    Register ArgReg = VReg;
    VReg = getLocReg(MRI, ArgReg);
    if (VReg != ArgReg)
      ArgTruncs.push_back({ArgReg, VReg});

    unsigned ByteWidth = stackSlotBytes(BitWidth, decodeZ80CC(CC));

    ArgAssignment Assign =
        classifyArg(Regs, RegParamCount, FirstKind, BitWidth, IsVarArg, CC);
    if (!Assign.InReg && decodeZ80CC(CC).isBuiltin())
      return false;
    if (Assign.InReg) {
      if (BitWidth <= 32 && Assign.PhysReg2.isValid()) {
        // i32: Hi:Lo pair
        MBB.addLiveIn(Assign.PhysReg);
        MBB.addLiveIn(Assign.PhysReg2);
        Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        MIRBuilder.buildCopy(HiReg, Register(Assign.PhysReg));
        MIRBuilder.buildCopy(LoReg, Register(Assign.PhysReg2));
        MIRBuilder.buildMergeLikeInstr(VReg, {LoReg, HiReg});
      } else {
        MBB.addLiveIn(Assign.PhysReg);
        copyFromPhysReg(MIRBuilder, MRI, VReg, Register(Assign.PhysReg),
                        Arg.hasAttribute(Attribute::ZExt));
      }
    }

    if (!Assign.InReg) {
      // Stack argument: create a fixed stack object and load via frame index.
      // Fixed object offset is from incoming SP: +2 for return address.
      // eliminateFrameIndex will resolve to IX+d (hasFP) or SP-relative.
      HasStackArgs = true;

      // The legalizer takes the bits above an i3 in memory for zeros, so load
      // the whole byte of a sign-extended one.
      if (BitWidth < 8 && Arg.hasAttribute(Attribute::SExt)) {
        VReg = MRI.createGenericVirtualRegister(LLT::scalar(8));
        ArgTruncs.push_back({ArgReg, VReg});
      }

      // Record how the caller filled the bits above the value. A tail call that
      // forwards the slot checks it.
      const unsigned ExtOpc =
          getExtOpcode(BitWidth, Arg.hasAttribute(Attribute::SExt),
                       Arg.hasAttribute(Attribute::ZExt));
      auto createSlot = [&](unsigned Size, int64_t Offset) {
        int FI = MFI.CreateFixedObject(Size, Offset, /*IsImmutable=*/true);
        MFI.setObjectZExt(FI, ExtOpc == TargetOpcode::G_ZEXT);
        MFI.setObjectSExt(FI, ExtOpc == TargetOpcode::G_SEXT);
        return FI;
      };

      if (BitWidth <= 16) {
        int FI = createSlot(ByteWidth, frameOff(ByteWidth));
        auto Addr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
        auto *MMO = MF.getMachineMemOperand(
            MachinePointerInfo::getFixedStack(MF, FI),
            MachineMemOperand::MOLoad,
            LLT::scalar(MRI.getType(VReg).getSizeInBits()), Align(1));
        MIRBuilder.buildLoad(VReg, Addr, *MMO);
        StackArgOffset += ByteWidth;
      } else {
        // Load word by word. An odd number of bytes ends in a word that has
        // only its low byte in memory.
        SmallVector<Register, 8> WordRegs;
        for (unsigned Off = 0; Off < ByteWidth; Off += 2) {
          unsigned Size = std::min(ByteWidth - Off, 2u);
          Register WordReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          int FI = createSlot(Size, frameOff(ByteWidth) + Off);
          auto Addr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
          auto *MMO = MF.getMachineMemOperand(
              MachinePointerInfo::getFixedStack(MF, FI),
              MachineMemOperand::MOLoad, LLT::scalar(Size * 8), Align(1));
          MIRBuilder.buildLoad(WordReg, Addr, *MMO);
          WordRegs.push_back(WordReg);
        }
        MIRBuilder.buildMergeLikeInstr(VReg, WordRegs);
        StackArgOffset += ByteWidth;
      }
    }

    ++ArgIdx;
  }

  for (auto [NarrowReg, LocReg] : ArgTruncs)
    MIRBuilder.buildTrunc(NarrowReg, LocReg);
  for (auto [VecReg, IntReg] : VecArgCasts)
    MIRBuilder.buildBitcast(VecReg, IntReg);

  // HasStackArgs is tracked but no longer forces frame address taken.
  // Fixed stack objects are resolved by eliminateFrameIndex for both
  // IX-based (hasFP) and SP-relative (!hasFP) modes.
  (void)HasStackArgs;

  // Record stack param bytes for callee-cleanup return.
  // If this function should clean up its own stack arguments (per SDCC rules),
  // lowerReturn will emit RET_CLEANUP instead of RET.
  if (StackArgOffset > 0) {
    const auto &STI = MF.getSubtarget<Z80Subtarget>();
    Type *FirstArgTy = F.arg_empty() ? nullptr : F.getArg(0)->getType();
    // Use the original return type for cleanup decision to match SDCC behavior.
    // For backend sret demote: F.getReturnType() returns the original type
    // (e.g. i64), giving RetBits=64 > 16 → caller cleanup.
    // For frontend sret: F.getReturnType() is void, but we recover the
    // original struct type from the sret parameter attribute.
    const DataLayout &DL = F.getDataLayout();
    Type *EffectiveRetTy = F.getReturnType();
    if (EffectiveRetTy->isVoidTy()) {
      for (const auto &Arg : F.args()) {
        if (Arg.hasStructRetAttr()) {
          Type *SRetTy = Arg.getParamStructRetType();
          if (SRetTy)
            EffectiveRetTy = SRetTy;
          break;
        }
      }
    }
    if (isCalleeCleanup(IsVarArg, EffectiveRetTy, FirstArgTy, STI.isSM83(), CC,
                        DL)) {
      Z80FunctionInfo *FuncInfo = MF.getInfo<Z80FunctionInfo>();
      FuncInfo->StackParamBytes = StackArgOffset;
    }
  }

  // For variadic functions, create a fixed stack object pointing to the
  // first vararg. va_start will use this frame index.
  if (IsVarArg) {
    // StackArgOffset = total bytes of all fixed args on stack.
    // Varargs start at SPOffset = 2 (return addr) + StackArgOffset.
    // Z80 with FP: eliminateFrameIndex adds +2 for saved IX
    // (IX+4+StackArgOffset). SM83 / Z80 no-FP: SP-relative path, no saved IX
    // adjustment.
    int VarArgsFI = MFI.CreateFixedObject(2, 2 + StackArgOffset, true);
    Z80FunctionInfo *FuncInfo = MF.getInfo<Z80FunctionInfo>();
    FuncInfo->VarArgsStackIndex = VarArgsFI;
    MFI.setFrameAddressIsTaken(true);
  }

  return true;
}

/// Whether the callee of \p Info pops the stack arguments.
static bool isCallCalleeCleanup(const MachineFunction &MF,
                                const CallLowering::CallLoweringInfo &Info) {
  const auto &STI = MF.getSubtarget<Z80Subtarget>();
  const DataLayout &DL = MF.getFunction().getDataLayout();
  // Use the size of the value the callee originally returns.
  Type *EffectiveRetTy = Info.OrigRet.Ty;
  if (EffectiveRetTy->isVoidTy() && Info.CB) {
    if (Info.CB->hasStructRetAttr()) {
      Type *SRetTy = Info.CB->getParamStructRetType(0);
      if (SRetTy)
        EffectiveRetTy = SRetTy;
    }
  }
  Type *FirstArgTy = Info.OrigArgs.empty() ? nullptr : Info.OrigArgs[0].Ty;
  const Function *Callee = Info.CB ? Info.CB->getCalledFunction() : nullptr;
  Z80CC CC = getZ80CC(Info.CallConv, MF.getTarget().getTargetTriple(),
                      Info.IsVarArg, isMain(Callee));
  return isCalleeCleanup(Info.IsVarArg, EffectiveRetTy, FirstArgTy,
                         STI.isSM83(), CC, DL);
}

/// Whether \p Reg is loaded unchanged from the incoming stack argument in the
/// \p Size byte slot at \p Offset, which the caller filled with \p ExtOpc.
static bool matchingStackOffset(Register Reg, int Offset, unsigned Size,
                                unsigned ExtOpc, const MachineRegisterInfo &MRI,
                                const MachineFrameInfo &MFI) {
  const MachineInstr *Def = MRI.getVRegDef(Reg);
  if (!Def)
    return false;
  // Check the load of each word of an argument wider than 16 bits. The last one
  // may be a single byte.
  if (Def->getOpcode() == TargetOpcode::G_MERGE_VALUES) {
    int End = Offset + Size;
    for (const MachineOperand &Part : llvm::drop_begin(Def->operands())) {
      unsigned PartSize = std::min(End - Offset, 2);
      if (!matchingStackOffset(Part.getReg(), Offset, PartSize, ExtOpc, MRI,
                               MFI))
        return false;
      Offset += PartSize;
    }
    return Offset == End;
  }
  if (Def->getOpcode() != TargetOpcode::G_LOAD)
    return false;
  const MachineInstr *Addr = MRI.getVRegDef(Def->getOperand(1).getReg());
  if (!Addr || Addr->getOpcode() != TargetOpcode::G_FRAME_INDEX)
    return false;
  int FI = Addr->getOperand(1).getIndex();
  return MFI.isFixedObjectIndex(FI) && MFI.isImmutableObjectIndex(FI) &&
         MFI.getObjectOffset(FI) == Offset &&
         MFI.getObjectSize(FI) == (int64_t)Size &&
         (ExtOpc != TargetOpcode::G_ZEXT || MFI.isObjectZExt(FI)) &&
         (ExtOpc != TargetOpcode::G_SEXT || MFI.isObjectSExt(FI));
}

bool Z80CallLoweringCommon::isEligibleForTailCallOptimization(
    MachineFunction &MF, const CallLoweringInfo &Info,
    ArrayRef<unsigned> StackArgIndices, unsigned StackArgBytes) const {
  if (!Info.IsTailCall)
    return false;

  // Interrupt handlers do not tail call.
  const Function &Caller = MF.getFunction();
  if (Caller.hasFnAttribute("interrupt"))
    return false;

  // A tail callee may not restore the registers this function must preserve.
  if (Caller.hasFnAttribute("z80-preserves-regs"))
    return false;

  // Reject a call whose result comes back through this frame.
  if (!Info.CanLowerReturn)
    return false;

  // Check that the callee pops the bytes this function pops.
  // TODO: Move the return address when the pop sizes differ.
  unsigned CalleePopBytes =
      StackArgBytes > 0 && isCallCalleeCleanup(MF, Info) ? StackArgBytes : 0;
  if (CalleePopBytes != MF.getInfo<Z80FunctionInfo>()->StackParamBytes)
    return false;

  // Check that each stack argument is the incoming argument from the same slot.
  // TODO: Store new stack arguments into the incoming slots.
  if (StackArgBytes > 0) {
    const Function *Callee = Info.CB ? Info.CB->getCalledFunction() : nullptr;
    Z80CCAxes Axes =
        decodeZ80CC(getZ80CC(Info.CallConv, MF.getTarget().getTargetTriple(),
                             Info.IsVarArg, isMain(Callee)));
    SmallVector<unsigned, 4> Order(StackArgIndices);
    // Walk __smallc arguments last to first.
    if (Axes.isLeftToRight())
      std::reverse(Order.begin(), Order.end());
    const MachineRegisterInfo &MRI = MF.getRegInfo();
    const MachineFrameInfo &MFI = MF.getFrameInfo();
    // Start right above the 2-byte return address.
    int Offset = 2;
    for (unsigned Idx : Order) {
      const ArgInfo &Arg = Info.OrigArgs[Idx];
      unsigned BitWidth = Arg.Ty->getPrimitiveSizeInBits();
      unsigned SlotBytes = stackSlotBytes(BitWidth ? BitWidth : 16, Axes);
      if (Arg.Flags[0].isSRet() || Arg.Flags[0].isByVal() ||
          Arg.Regs.size() != 1)
        return false;
      // The slot also holds the bits above an odd-width argument, so they have
      // to match what this call promises.
      Register LocReg = getTruncatedLoc(MRI, Arg.Regs[0]);
      unsigned ExtOpc =
          getExtOpcode(BitWidth, Arg.Flags[0].isSExt(), Arg.Flags[0].isZExt());
      if (!matchingStackOffset(LocReg ? LocReg : Arg.Regs[0], Offset, SlotBytes,
                               ExtOpc, MRI, MFI))
        return false;
      Offset += SlotBytes;
    }
  }

  // The callee returns straight to our caller, so the callee must return the
  // same type in the same registers.
  if (!Caller.getReturnType()->isVoidTy()) {
    if (Info.OrigRet.Ty != Caller.getReturnType())
      return false;
    const Triple &TT = MF.getTarget().getTargetTriple();
    const Function *Callee = Info.CB ? Info.CB->getCalledFunction() : nullptr;
    const CallingConvRegs &CallerRegs = getRegsForCC(getZ80CC(
        Caller.getCallingConv(), TT, Caller.isVarArg(), isMain(&Caller)));
    const CallingConvRegs &CalleeRegs = getRegsForCC(
        getZ80CC(Info.CallConv, TT, Info.IsVarArg, isMain(Callee)));
    if (CallerRegs.Ret_I8 != CalleeRegs.Ret_I8 ||
        CallerRegs.Ret_I16 != CalleeRegs.Ret_I16 ||
        CallerRegs.Ret_I32_Hi != CalleeRegs.Ret_I32_Hi ||
        CallerRegs.Ret_I32_Lo != CalleeRegs.Ret_I32_Lo)
      return false;
  }

  return true;
}

bool Z80CallLoweringCommon::lowerCall(MachineIRBuilder &MIRBuilder,
                                      CallLoweringInfo &Info) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const Function *Callee = Info.CB ? Info.CB->getCalledFunction() : nullptr;
  Z80CC CC = getZ80CC(Info.CallConv, MF.getTarget().getTargetTriple(),
                      Info.IsVarArg, isMain(Callee));

  if (isUnsupportedCCForSubtarget(MF, CC))
    return false;

  const CallingConvRegs &Regs = getRegsForCC(CC);

  // Handle sret demotion for libcalls with large return types (e.g., i64).
  // The generic createLibcall() doesn't call canLowerReturn(), so
  // Info.CanLowerReturn defaults to true even for types > 32 bits.
  //
  // SDCC convention: sret pointer is pushed on the stack as a hidden arg
  // (NOT passed in a register). Regular args still use registers normally.
  // We track the sret register separately instead of inserting into OrigArgs.
  Register SRetPtrReg;
  if (Info.CanLowerReturn && !Info.OrigRet.Ty->isVoidTy()) {
    const DataLayout &DL = MIRBuilder.getDataLayout();
    unsigned RetBytes = DL.getTypeAllocSize(Info.OrigRet.Ty);
    if (RetBytes > 4) {
      Info.CanLowerReturn = false;
      Type *RetTy = Info.OrigRet.Ty;
      unsigned AS = DL.getAllocaAddrSpace();
      LLT FramePtrTy = LLT::pointer(AS, DL.getPointerSizeInBits(AS));

      int FI = MF.getFrameInfo().CreateStackObject(
          DL.getTypeAllocSize(RetTy), DL.getPrefTypeAlign(RetTy), false);
      Register DemoteReg = MIRBuilder.buildFrameIndex(FramePtrTy, FI).getReg(0);
      SRetPtrReg = DemoteReg;
      Info.DemoteStackIndex = FI;
      Info.DemoteRegister = DemoteReg;
    }
  }

  // --- Pass 1: Classify arguments into register/stack, compute stack size ---
  FirstArgKind FirstKind = FIRST_NONE;
  unsigned RegParamCount = 0;
  unsigned StackArgBytes = 0;
  SmallVector<unsigned, 4> StackArgIndices;

  unsigned ArgIdx = 0;
  for (const ArgInfo &Arg : Info.OrigArgs) {
    if (Arg.Regs.empty()) {
      ++ArgIdx;
      continue;
    }

    // SDCC convention: sret pointer always goes on stack, never in a register.
    // It's pushed as the first stack arg (lowest address after return addr).
    // Don't let it consume a register slot.
    if (Arg.Flags[0].isSRet()) {
      // A builtin helper takes everything in registers, so there is no slot
      // for a hidden pointer.
      if (decodeZ80CC(CC).isBuiltin())
        return false;
      StackArgIndices.push_back(ArgIdx);
      StackArgBytes += 2; // sret pointer is 16-bit
      ++ArgIdx;
      continue;
    }

    // SDCC convention: struct by-value (byval) always goes on stack as raw
    // bytes, never in registers. Consumes a register parameter slot (so
    // subsequent scalar args can't use that slot). Uses BitWidth>32 to ensure
    // classifyArg increments RegParamCount without assigning a register.
    // NOTE: variadic + byval combination is untested.
    if (Arg.Flags[0].isByVal()) {
      unsigned ByValSize = Arg.Flags[0].getByValSize();
      if (decodeZ80CC(CC).isBuiltin())
        return false; // byval bytes would have to go on the stack.
      classifyArg(Regs, RegParamCount, FirstKind, 64, Info.IsVarArg, CC);
      StackArgIndices.push_back(ArgIdx);
      StackArgBytes += ByValSize;
      ++ArgIdx;
      continue;
    }

    unsigned BitWidth = Arg.Ty->getPrimitiveSizeInBits();
    if (BitWidth == 0)
      BitWidth = 16;

    ArgAssignment Assign = classifyArg(Regs, RegParamCount, FirstKind, BitWidth,
                                       Info.IsVarArg, CC);

    if (!Assign.InReg) {
      // A builtin helper takes everything in registers by construction;
      // spilling here would produce a call no such routine can read.
      if (decodeZ80CC(CC).isBuiltin())
        return false;
      StackArgIndices.push_back(ArgIdx);
      StackArgBytes += stackSlotBytes(BitWidth, decodeZ80CC(CC));
    }

    ++ArgIdx;
  }

  // Add sret pointer bytes to stack arg count (SDCC pushes sret on stack)
  if (SRetPtrReg.isValid())
    StackArgBytes += 2;

  bool IsTailCall = isEligibleForTailCallOptimization(MF, Info, StackArgIndices,
                                                      StackArgBytes);
  if (Info.IsMustTailCall && !IsTailCall) {
    const Function &F = MF.getFunction();
    F.getContext().diagnose(DiagnosticInfoUnsupported(
        F, "musttail call cannot be lowered as a tail call",
        MIRBuilder.getDebugLoc()));
  }
  Info.IsTailCall = IsTailCall;

  // Skip the stack argument pushes of a tail call.
  if (IsTailCall)
    StackArgIndices.clear();

  // --- Pass 2: Emit code ---

  // Emit ADJCALLSTACKDOWN
  if (!IsTailCall)
    MIRBuilder.buildInstr(Z80::ADJCALLSTACKDOWN)
        .addImm(StackArgBytes)
        .addImm(0);

  // Push stack arguments so the callee sees the expected layout.
  // sdcccall(0)/__z88dk_callee: right-to-left (last arg pushed first, so the
  // first stack arg ends up at the lowest address = IX+4).  __smallc: pushes
  // left-to-right (first arg pushed first/deepest, last arg ends at IX+4).
  const bool PushForward = decodeZ80CC(CC).isLeftToRight();

  // The hidden struct-return pointer stays out of the order reversal: SDCC
  // pushes it last under __smallc just as it does under __sdcccall(0), so it
  // ends up right above the return address either way.  Only the declared
  // arguments swap direction, and lowerFormalArguments mirrors them within the
  // region above that slot.
  SmallVector<unsigned, 4> DeclaredIndices;
  std::optional<unsigned> FrontendSRetIndex;
  for (unsigned Idx : StackArgIndices) {
    if (Info.OrigArgs[Idx].Flags[0].isSRet())
      FrontendSRetIndex = Idx;
    else
      DeclaredIndices.push_back(Idx);
  }

  for (unsigned K = 0, N = DeclaredIndices.size(); K < N; ++K) {
    unsigned StackIdx =
        PushForward ? DeclaredIndices[K] : DeclaredIndices[N - 1 - K];
    const ArgInfo &Arg = Info.OrigArgs[StackIdx];
    Register VReg = vectorToInt(MIRBuilder, MRI, Arg.Regs[0]);

    // Byval: copy struct bytes from source pointer to stack.
    // Push from highest offset to lowest so that lowest offset ends up
    // at the lowest stack address (matching SDCC's memory layout).
    if (Arg.Flags[0].isByVal()) {
      unsigned ByValSize = Arg.Flags[0].getByValSize();
      unsigned Off = ByValSize;

      // Handle odd trailing byte
      if (Off & 1) {
        Off--;
        Register AddrReg =
            MRI.createGenericVirtualRegister(LLT::pointer(0, 16));
        MIRBuilder.buildPtrAdd(AddrReg, VReg,
                               MIRBuilder.buildConstant(LLT::scalar(16), Off));
        Register ByteReg = MRI.createGenericVirtualRegister(LLT::scalar(8));
        auto *MMO = MF.getMachineMemOperand(MachinePointerInfo(),
                                            MachineMemOperand::MOLoad,
                                            LLT::scalar(8), Align(1));
        MIRBuilder.buildLoad(ByteReg, AddrReg, *MMO);
        MIRBuilder.buildCopy(Z80::A, ByteReg);
        pushByteInA(MIRBuilder);
      }

      // Push 16-bit words from high to low
      while (Off >= 2) {
        Off -= 2;
        Register AddrReg;
        if (Off == 0) {
          AddrReg = VReg; // No offset needed
        } else {
          AddrReg = MRI.createGenericVirtualRegister(LLT::pointer(0, 16));
          MIRBuilder.buildPtrAdd(
              AddrReg, VReg, MIRBuilder.buildConstant(LLT::scalar(16), Off));
        }
        Register WordReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        auto *MMO = MF.getMachineMemOperand(MachinePointerInfo(),
                                            MachineMemOperand::MOLoad,
                                            LLT::scalar(16), Align(1));
        MIRBuilder.buildLoad(WordReg, AddrReg, *MMO);
        MIRBuilder.buildCopy(Z80::HL, WordReg);
        MIRBuilder.buildInstr(Z80::PUSH_HL);
      }
      continue;
    }

    unsigned BitWidth = Arg.Ty->getPrimitiveSizeInBits();
    if (BitWidth == 0)
      BitWidth = 16;
    VReg = widenToLocWidth(
        MIRBuilder, MRI, VReg,
        getExtOpcode(BitWidth, Arg.Flags[0].isSExt(), Arg.Flags[0].isZExt()));

    if (BitWidth <= 8 && !PushForward) {
      // Push i8 as 1 byte: PUSH AF + INC SP (matches SDCC's push af;inc sp)
      MIRBuilder.buildCopy(Z80::A, VReg);
      pushByteInA(MIRBuilder);
    } else if (BitWidth <= 8) {
      // __smallc gives the byte a whole slot; only its low half is the value,
      // so SDCC is content to push whatever H happens to hold.
      auto Wide = MIRBuilder.buildZExt(LLT::scalar(16), VReg);
      MIRBuilder.buildCopy(Z80::HL, Wide.getReg(0));
      MIRBuilder.buildInstr(Z80::PUSH_HL);
    } else if (BitWidth <= 16) {
      MIRBuilder.buildCopy(Z80::HL, VReg);
      MIRBuilder.buildInstr(Z80::PUSH_HL);
    } else {
      // Push word by word, highest first. An odd number of bytes starts with
      // the low byte of the highest word.
      unsigned ByteWidth = stackSlotBytes(BitWidth, decodeZ80CC(CC));
      SmallVector<Register, 8> WordRegs;
      for (unsigned Off = 0; Off < ByteWidth; Off += 2)
        WordRegs.push_back(MRI.createGenericVirtualRegister(LLT::scalar(16)));
      MIRBuilder.buildUnmerge(WordRegs, VReg);
      if (ByteWidth % 2 != 0) {
        auto LastByte =
            MIRBuilder.buildTrunc(LLT::scalar(8), WordRegs.pop_back_val());
        MIRBuilder.buildCopy(Z80::A, LastByte);
        pushByteInA(MIRBuilder);
      }
      for (Register WordReg : reverse(WordRegs)) {
        MIRBuilder.buildCopy(Z80::HL, WordReg);
        MIRBuilder.buildInstr(Z80::PUSH_HL);
      }
    }
  }

  // Both sret forms go last, so the callee finds the pointer at the bottom of
  // its argument region: the frontend-generated parameter here, and the
  // backend-demoted one below.
  if (FrontendSRetIndex) {
    Register VReg =
        vectorToInt(MIRBuilder, MRI, Info.OrigArgs[*FrontendSRetIndex].Regs[0]);
    MIRBuilder.buildCopy(Z80::HL, VReg);
    MIRBuilder.buildInstr(Z80::PUSH_HL);
  }
  if (SRetPtrReg.isValid()) {
    MIRBuilder.buildCopy(Z80::HL, SRetPtrReg);
    MIRBuilder.buildInstr(Z80::PUSH_HL);
  }

  // Widen the register arguments and track which physical registers are used.
  RegParamCount = 0;
  FirstKind = FIRST_NONE;
  SmallVector<Register, 4> ArgRegs;
  SmallVector<Register, 4> ArgValues;

  if (!Info.IsVarArg) {
    for (const ArgInfo &Arg : Info.OrigArgs) {
      if (Arg.Regs.empty())
        continue;

      // Skip sret args - they go on stack, not in registers
      if (Arg.Flags[0].isSRet())
        continue;

      // Byval args go on stack but consume a register parameter position
      if (Arg.Flags[0].isByVal()) {
        classifyArg(Regs, RegParamCount, FirstKind, 64, Info.IsVarArg, CC);
        continue;
      }

      Register VReg = vectorToInt(MIRBuilder, MRI, Arg.Regs[0]);
      unsigned BitWidth = Arg.Ty->getPrimitiveSizeInBits();
      if (BitWidth == 0)
        BitWidth = 16;

      ArgAssignment Assign = classifyArg(Regs, RegParamCount, FirstKind,
                                         BitWidth, Info.IsVarArg, CC);
      if (Assign.InReg) {
        VReg = widenToLocWidth(MIRBuilder, MRI, VReg,
                               getExtOpcode(BitWidth, Arg.Flags[0].isSExt(),
                                            Arg.Flags[0].isZExt()));
        if (BitWidth <= 32 && Assign.PhysReg2.isValid()) {
          // i32: split into Hi and Lo
          Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildUnmerge({LoReg, HiReg}, VReg);
          ArgRegs.append({Assign.PhysReg, Assign.PhysReg2});
          ArgValues.append({HiReg, LoReg});
        } else {
          ArgRegs.push_back(Assign.PhysReg);
          ArgValues.push_back(VReg);
        }
      }
    }
  }

  // Widening a value can need A, so fill the argument registers only after
  // every value is ready.
  for (auto [ArgReg, Value] : zip_equal(ArgRegs, ArgValues))
    MIRBuilder.buildCopy(ArgReg, Value);

  // Build the call instruction with dynamic implicit uses for argument regs
  unsigned CallOpc = getCallOpcode(Regs, Info.Callee.isReg(), IsTailCall);
  MachineInstrBuilder CallMI;
  if (Info.Callee.isReg()) {
    MIRBuilder.buildCopy(Regs.IndirectCallReg, Info.Callee.getReg());
    CallMI = MIRBuilder.buildInstr(CallOpc);
  } else {
    CallMI = MIRBuilder.buildInstr(CallOpc);
    CallMI.add(Info.Callee);
  }

  // Add implicit uses for each physical register used as an argument
  for (Register Reg : ArgRegs)
    CallMI.addUse(Reg, RegState::Implicit);

  if (IsTailCall) {
    MF.getFrameInfo().setHasTailCall();
    Info.LoweredTailCall = true;
    return true;
  }

  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  const uint32_t *Mask = TRI->getCallPreservedMask(MF, CC.id());
  SmallVector<MCRegister, 9> Kept;
  if (Info.CB)
    Kept = getPreservedRegs(
        MF, Info.CB->getFnAttr("z80-preserves-regs").getValueAsString(),
        ArgRegs, getResultRegs(MF, CC, Info.OrigRet.Ty));
  if (!Kept.empty()) {
    uint32_t *KeptMask = MF.allocateRegMask();
    std::copy_n(Mask, MachineOperand::getRegMaskSize(TRI->getNumRegs()),
                KeptMask);
    for (MCRegister Reg : Kept)
      KeptMask[Reg.id() / 32] |= 1u << (Reg.id() % 32);
    for (MCRegister Reg : Kept)
      for (MCPhysReg Pair : TRI->superregs(Reg))
        if (none_of(TRI->subregs(Pair), [&](MCPhysReg Half) {
              return MachineOperand::clobbersPhysReg(KeptMask, Half);
            }))
          KeptMask[Pair / 32] |= 1u << (Pair % 32);
    Mask = KeptMask;
  }
  CallMI.addRegMask(Mask);

  unsigned CalleeCleanupBytes = 0;
  if (StackArgBytes > 0 && isCallCalleeCleanup(MF, Info))
    CalleeCleanupBytes = StackArgBytes;

  // A callee-cleanup call closes the call sequence right after the CALL.
  bool EmittedAdjUp = false;
  if (CalleeCleanupBytes > 0) {
    addCallFrameDestroyClobbers(MIRBuilder.buildInstr(Z80::ADJCALLSTACKUP)
                                    .addImm(StackArgBytes)
                                    .addImm(CalleeCleanupBytes),
                                StackArgBytes - CalleeCleanupBytes,
                                MF.getSubtarget<Z80Subtarget>());
    EmittedAdjUp = true;
  }

  // Return values: i8->Ret_I8, i16->Ret_I16, i32->Ret_I32_Hi:Ret_I32_Lo
  if (!Info.OrigRet.Ty->isVoidTy() && !Info.OrigRet.Regs.empty()) {
    if (!Info.CanLowerReturn) {
      // sret: load return value from stack object (written by callee)
      insertSRetLoads(MIRBuilder, Info.OrigRet.Ty, Info.OrigRet.Regs,
                      Info.DemoteRegister, Info.DemoteStackIndex);
    } else if (Info.OrigRet.Ty->isAggregateType()) {
      const DataLayout &DL = MF.getDataLayout();
      unsigned AllocSize = DL.getTypeAllocSize(Info.OrigRet.Ty);

      SmallVector<EVT, 4> SplitVTs;
      SmallVector<uint64_t, 4> Offsets;
      ComputeValueVTs(*getTLI(), DL, Info.OrigRet.Ty, SplitVTs, nullptr,
                      &Offsets, 0);

      // Unpack aggregate return registers into fields using field-per-slot
      // assignment (symmetric with pack logic in lowerReturn).
      auto unpackFieldsFromWord = [&](Register Word,
                                      ArrayRef<unsigned> FieldIndices) -> bool {
        if (FieldIndices.size() == 1) {
          unsigned Idx = FieldIndices[0];
          unsigned Bits = SplitVTs[Idx].getSizeInBits();
          if (Bits == 16) {
            MIRBuilder.buildCopy(Info.OrigRet.Regs[Idx], Word);
            return true;
          }
          if (Bits == 8) {
            MIRBuilder.buildTrunc(Info.OrigRet.Regs[Idx], Word);
            return true;
          }
          return false;
        }
        if (FieldIndices.size() == 2) {
          unsigned Idx0 = FieldIndices[0], Idx1 = FieldIndices[1];
          if (SplitVTs[Idx0].getSizeInBits() == 8 &&
              SplitVTs[Idx1].getSizeInBits() == 8) {
            MIRBuilder.buildUnmerge(
                {Info.OrigRet.Regs[Idx0], Info.OrigRet.Regs[Idx1]}, Word);
            return true;
          }
          return false;
        }
        return false;
      };

      bool AllFieldsValid = true;
      for (unsigned I = 0; I < SplitVTs.size(); ++I) {
        unsigned Bits = SplitVTs[I].getSizeInBits();
        if (Bits != 8 && Bits != 16) {
          AllFieldsValid = false;
          break;
        }
      }

      bool Unpacked = false;
      if (AllFieldsValid) {
        if (AllocSize <= 1 && SplitVTs.size() == 1 &&
            SplitVTs[0].getSizeInBits() == 8) {
          MIRBuilder.buildCopy(Info.OrigRet.Regs[0], Register(Regs.Ret_I8));
          Unpacked = true;
        } else if (AllocSize <= 2) {
          if (SplitVTs.size() == 1 && SplitVTs[0].getSizeInBits() == 16) {
            // Single i16 field: direct copy, no intermediate vreg.
            MIRBuilder.buildCopy(Info.OrigRet.Regs[0], Register(Regs.Ret_I16));
            Unpacked = true;
          } else {
            Register RetReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
            MIRBuilder.buildCopy(RetReg, Register(Regs.Ret_I16));
            SmallVector<unsigned, 2> Indices;
            for (unsigned I = 0; I < SplitVTs.size(); ++I)
              Indices.push_back(I);
            Unpacked = unpackFieldsFromWord(RetReg, Indices);
          }
        } else if (AllocSize <= 4) {
          SmallVector<unsigned, 2> LoFields, HiFields;
          unsigned BytesSoFar = 0;
          for (unsigned I = 0; I < SplitVTs.size(); ++I) {
            unsigned FieldBytes = SplitVTs[I].getSizeInBits() / 8;
            if (BytesSoFar + FieldBytes <= 2)
              LoFields.push_back(I);
            else
              HiFields.push_back(I);
            BytesSoFar += FieldBytes;
          }

          if (!LoFields.empty() && !HiFields.empty()) {
            Register LoWord = MRI.createGenericVirtualRegister(LLT::scalar(16));
            Register HiWord = MRI.createGenericVirtualRegister(LLT::scalar(16));
            MIRBuilder.buildCopy(LoWord, Register(Regs.Ret_I32_Lo));
            MIRBuilder.buildCopy(HiWord, Register(Regs.Ret_I32_Hi));
            Unpacked = unpackFieldsFromWord(LoWord, LoFields) &&
                       unpackFieldsFromWord(HiWord, HiFields);
          }
        }
      }

      if (!Unpacked) {
        // Fallback: extract via temporary stack slot for irregular layouts.
        unsigned SlotSize = AllocSize <= 2 ? 2 : 4;
        MachineFrameInfo &MFI = MF.getFrameInfo();
        int FI = MFI.CreateStackObject(SlotSize, Align(1), false);

        auto BaseAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
        if (AllocSize <= 1) {
          Register TmpReg = MRI.createGenericVirtualRegister(LLT::scalar(8));
          MIRBuilder.buildCopy(TmpReg, Register(Regs.Ret_I8));
          auto *MMO = MF.getMachineMemOperand(
              MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOStore,
              LLT::scalar(8), Align(1));
          MIRBuilder.buildStore(TmpReg, BaseAddr, *MMO);
        } else if (AllocSize <= 2) {
          Register TmpReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildCopy(TmpReg, Register(Regs.Ret_I16));
          auto *MMO = MF.getMachineMemOperand(
              MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOStore,
              LLT::scalar(16), Align(1));
          MIRBuilder.buildStore(TmpReg, BaseAddr, *MMO);
        } else {
          Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildCopy(LoReg, Register(Regs.Ret_I32_Lo));
          MIRBuilder.buildCopy(HiReg, Register(Regs.Ret_I32_Hi));
          auto *LoMMO = MF.getMachineMemOperand(
              MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOStore,
              LLT::scalar(16), Align(1));
          MIRBuilder.buildStore(LoReg, BaseAddr, *LoMMO);
          auto HiAddr = MIRBuilder.buildPtrAdd(
              LLT::pointer(0, 16), BaseAddr,
              MIRBuilder.buildConstant(LLT::scalar(16), 2));
          auto *HiMMO = MF.getMachineMemOperand(
              MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOStore,
              LLT::scalar(16), Align(1));
          MIRBuilder.buildStore(HiReg, HiAddr, *HiMMO);
        }

        for (unsigned I = 0; I < Info.OrigRet.Regs.size(); ++I) {
          auto FIAddr = MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI);
          Register Addr;
          if (Offsets[I] == 0) {
            Addr = FIAddr.getReg(0);
          } else {
            Addr = MIRBuilder
                       .buildPtrAdd(LLT::pointer(0, 16), FIAddr,
                                    MIRBuilder.buildConstant(LLT::scalar(16),
                                                             Offsets[I]))
                       .getReg(0);
          }
          unsigned FieldBits = SplitVTs[I].getSizeInBits();
          LLT LoadTy = FieldBits < 8 ? LLT::scalar(8) : LLT::scalar(FieldBits);
          if (FieldBits < 8) {
            Register LoadReg = MRI.createGenericVirtualRegister(LLT::scalar(8));
            auto *MMO = MF.getMachineMemOperand(
                MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOLoad,
                LoadTy, Align(1));
            MIRBuilder.buildLoad(LoadReg, Addr, *MMO);
            MIRBuilder.buildTrunc(Info.OrigRet.Regs[I], LoadReg);
          } else {
            auto *MMO = MF.getMachineMemOperand(
                MachinePointerInfo::getStack(MF, 0), MachineMemOperand::MOLoad,
                LoadTy, Align(1));
            MIRBuilder.buildLoad(Info.OrigRet.Regs[I], Addr, *MMO);
          }
        }
      }
    } else {
      Register VReg = Info.OrigRet.Regs[0];
      unsigned BitWidth = Info.OrigRet.Ty->getPrimitiveSizeInBits();
      if (BitWidth == 0)
        BitWidth = 16;

      // A vector result is received as its integer image, then bitcast.
      Register OrigVReg;
      LLT VRegTy = MRI.getType(VReg);
      if (VRegTy.isVector()) {
        OrigVReg = VReg;
        VReg = MRI.createGenericVirtualRegister(
            LLT::scalar(VRegTy.getSizeInBits()));
      }

      Register NarrowReg = VReg;
      VReg = getLocReg(MRI, NarrowReg);

      if (BitWidth <= 8) {
        copyFromPhysReg(MIRBuilder, MRI, VReg, Register(Regs.Ret_I8),
                        !Info.OrigRet.Flags.empty() &&
                            Info.OrigRet.Flags[0].isZExt());
      } else if (BitWidth <= 16) {
        MIRBuilder.buildCopy(VReg, Register(Regs.Ret_I16));
      } else if (BitWidth <= 32) {
        Register LoReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register HiReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        MIRBuilder.buildCopy(LoReg, Register(Regs.Ret_I32_Lo));
        MIRBuilder.buildCopy(HiReg, Register(Regs.Ret_I32_Hi));
        MIRBuilder.buildMergeLikeInstr(VReg, {LoReg, HiReg});
      } else {
        return false;
      }

      if (VReg != NarrowReg)
        MIRBuilder.buildTrunc(NarrowReg, VReg);
      if (OrigVReg.isValid())
        MIRBuilder.buildBitcast(OrigVReg, NarrowReg);
    }
  }

  // Emit ADJCALLSTACKUP if not already emitted above (callee-cleanup).
  if (!EmittedAdjUp) {
    addCallFrameDestroyClobbers(MIRBuilder.buildInstr(Z80::ADJCALLSTACKUP)
                                    .addImm(StackArgBytes)
                                    .addImm(CalleeCleanupBytes),
                                StackArgBytes - CalleeCleanupBytes,
                                MF.getSubtarget<Z80Subtarget>());
  }

  addResultDefs(CallMI, Mask, MIRBuilder.getInsertPt());
  return true;
}

bool Z80CallLoweringCommon::canLowerReturn(MachineFunction &MF,
                                           CallingConv::ID CC,
                                           SmallVectorImpl<BaseArgInfo> &Outs,
                                           bool IsVarArg) const {
  // Return up to 4 bytes (32 bits) in registers.
  // Use DataLayout alloc sizes so that sub-byte types like i1 correctly
  // count as 1 byte each (getPrimitiveSizeInBits would undercount).
  const DataLayout &DL = MF.getDataLayout();
  unsigned TotalBytes = 0;
  for (const auto &Out : Outs)
    TotalBytes += DL.getTypeAllocSize(Out.Ty);
  return TotalBytes <= 4;
}
