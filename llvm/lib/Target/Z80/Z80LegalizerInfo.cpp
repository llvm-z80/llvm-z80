//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file implements the Z80 specific subclass of LegalizerInfo.
///
//===----------------------------------------------------------------------===//

#include "Z80LegalizerInfo.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80Subtarget.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/GlobalISel/LegalizerInfo.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGenTypes/LowLevelType.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/RuntimeLibcalls.h"
#include "llvm/Support/Alignment.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/TypeSize.h"
#include "llvm/Target/TargetMachine.h"
#include <cstdint>
#include <optional>
#include <utility>

using namespace llvm;

constexpr LLT S1 = LLT::scalar(1);
constexpr LLT S8 = LLT::scalar(8);
constexpr LLT S16 = LLT::scalar(16);
constexpr LLT S32 = LLT::scalar(32);
constexpr LLT S64 = LLT::scalar(64);
constexpr LLT S128 = LLT::scalar(128);
constexpr LLT P0 = LLT::pointer(0, 16);

/// Rewrite the compare \p MI into a form the selector handles.
/// Return false when \p MI is in such a form already.
static bool canonicalizeICmp(MachineIRBuilder &B, MachineInstr &MI) {
  MachineRegisterInfo &MRI = *B.getMRI();
  auto &Cmp = cast<GICmp>(MI);
  Register Dst = Cmp.getReg(0);
  CmpInst::Predicate Pred = Cmp.getCond();
  Register LHS = Cmp.getLHSReg();
  Register RHS = Cmp.getRHSReg();
  LLT Ty = MRI.getType(LHS);
  std::optional<APInt> C = getIConstantVRegVal(RHS, MRI);

  auto Rebuild = [&](CmpInst::Predicate P, Register L, Register R) {
    B.buildICmp(P, Dst, L, R);
    MI.eraseFromParent();
    return true;
  };

  if (Ty.isPointer()) {
    if (!ICmpInst::isSigned(Pred))
      return false;
    // icmp sP, p, q -> icmp sP, (ptrtoint p), (ptrtoint q)
    Register L = B.buildPtrToInt(S16, LHS).getReg(0);
    Register R = C ? B.buildConstant(S16, *C).getReg(0)
                   : B.buildPtrToInt(S16, RHS).getReg(0);
    return Rebuild(Pred, L, R);
  }

  if (!ICmpInst::isSigned(Pred))
    return false;

  // icmp slt/sle, x, 0/-1 -> icmp uge, (top byte of x), 0x80
  // icmp sge/sgt, x, 0/-1 -> icmp ult, (top byte of x), 0x80
  bool Negative = C && ((C->isZero() && Pred == CmpInst::ICMP_SLT) ||
                        (C->isAllOnes() && Pred == CmpInst::ICMP_SLE));
  bool NonNegative = C && ((C->isZero() && Pred == CmpInst::ICMP_SGE) ||
                           (C->isAllOnes() && Pred == CmpInst::ICMP_SGT));
  if (Negative || NonNegative) {
    Register Top = LHS;
    if (Ty.getSizeInBits() > 8) {
      auto Shift = B.buildConstant(S8, Ty.getSizeInBits() - 8);
      Top = B.buildTrunc(S8, B.buildLShr(Ty, LHS, Shift)).getReg(0);
    }
    return Rebuild(Negative ? CmpInst::ICMP_UGE : CmpInst::ICMP_ULT, Top,
                   B.buildConstant(S8, 0x80).getReg(0));
  }

  // icmp sP, x, y -> icmp uP, (xor x, sign), (xor y, sign)
  // The left side last, so that a byte is still in A to compare.
  APInt SignMask = APInt::getSignMask(Ty.getSizeInBits());
  Register R = C ? B.buildConstant(Ty, *C ^ SignMask).getReg(0)
                 : B.buildXor(Ty, RHS, B.buildConstant(Ty, SignMask)).getReg(0);
  Register L = B.buildXor(Ty, LHS, B.buildConstant(Ty, SignMask)).getReg(0);
  return Rebuild(ICmpInst::getUnsignedPredicate(Pred), L, R);
}

/// Split the i32, i64 or i128 compare \p MI into G_Z80_ICMP32/64.
static bool legalizeWideICmp(MachineIRBuilder &B, MachineInstr &MI) {
  MachineRegisterInfo &MRI = *B.getMRI();
  auto &Cmp = cast<GICmp>(MI);
  Register Dst = Cmp.getReg(0);
  CmpInst::Predicate Pred = Cmp.getCond();
  Register LHS = Cmp.getLHSReg();
  Register RHS = Cmp.getRHSReg();
  unsigned Size = MRI.getType(LHS).getSizeInBits();

  // icmp eq, x, y -> and (icmp eq, xhi, yhi), (icmp eq, xlo, ylo)
  // icmp ne, x, y -> or (icmp ne, xhi, yhi), (icmp ne, xlo, ylo)
  // icmp uP, x, y -> select (icmp eq, xhi, yhi), (icmp uP, xlo, ylo),
  //                         (icmp uP, xhi, yhi)
  if (Size == 128) {
    auto L = B.buildUnmerge(S64, LHS);
    auto R = B.buildUnmerge(S64, RHS);
    auto Hi = B.buildICmp(Pred, S8, L.getReg(1), R.getReg(1));
    auto Lo = B.buildICmp(Pred, S8, L.getReg(0), R.getReg(0));
    if (Pred == CmpInst::ICMP_EQ) {
      B.buildAnd(Dst, Hi, Lo);
    } else if (Pred == CmpInst::ICMP_NE) {
      B.buildOr(Dst, Hi, Lo);
    } else {
      auto HiEq = B.buildICmp(CmpInst::ICMP_EQ, S8, L.getReg(1), R.getReg(1));
      B.buildSelect(Dst, HiEq, Lo, Hi);
    }
    MI.eraseFromParent();
    return true;
  }

  // icmp P, x, y -> G_Z80_ICMP32/64 P, (unmerge s16 x), (unmerge s16 y)
  auto L = B.buildUnmerge(S16, LHS);
  auto R = B.buildUnmerge(S16, RHS);
  auto NewCmp = B.buildInstr(Size == 32 ? Z80::G_Z80_ICMP32 : Z80::G_Z80_ICMP64)
                    .addDef(Dst)
                    .addImm(Pred);
  for (unsigned I = 0, E = Size / 16; I != E; ++I)
    NewCmp.addUse(L.getReg(I));
  for (unsigned I = 0, E = Size / 16; I != E; ++I)
    NewCmp.addUse(R.getReg(I));
  MI.eraseFromParent();
  return true;
}

// Lower G_FCMP to a comparison libcall tested against zero.
static bool legalizeFCmpSDCC(LegalizerHelper &Helper, MachineInstr &MI,
                             LostDebugLocObserver &LocObserver) {
  MachineIRBuilder &B = Helper.MIRBuilder;
  auto &Cmp = cast<GFCmp>(MI);
  Register Dst = Cmp.getReg(0);
  Register LHS = Cmp.getLHSReg();
  Register RHS = Cmp.getRHSReg();
  CmpInst::Predicate Pred = Cmp.getCond();

  if (Pred == CmpInst::FCMP_ORD || Pred == CmpInst::FCMP_UNO) {
    B.buildConstant(Dst, Pred == CmpInst::FCMP_ORD ? 1 : 0);
    MI.eraseFromParent();
    return true;
  }
  Pred = CmpInst::getOrderedPredicate(Pred);
  if (Pred == CmpInst::FCMP_ONE)
    Pred = CmpInst::FCMP_UNE;

  auto BuildLibcall = [&](RTLIB::Libcall LC, Register X, Register Y,
                          CmpInst::Predicate ICmpPred) {
    LLVMContext &Ctx = B.getContext();
    Type *F32Ty = Type::getFloatTy(Ctx);
    Register Result = B.getMRI()->createGenericVirtualRegister(S8);
    if (Helper.createLibcall(LC, {Result, Type::getInt8Ty(Ctx), 0},
                             {{X, F32Ty, 0}, {Y, F32Ty, 1}}, LocObserver,
                             &MI) != LegalizerHelper::Legalized)
      return false;
    B.buildICmp(ICmpPred, Dst, Result, B.buildConstant(S8, 0));
    MI.eraseFromParent();
    return true;
  };

  switch (Pred) {
  case CmpInst::FCMP_OEQ:
    return BuildLibcall(RTLIB::OEQ_F32, LHS, RHS, CmpInst::ICMP_NE);
  case CmpInst::FCMP_UNE:
    return BuildLibcall(RTLIB::UNE_F32, LHS, RHS, CmpInst::ICMP_NE);
  case CmpInst::FCMP_OLT:
    return BuildLibcall(RTLIB::OLT_F32, LHS, RHS, CmpInst::ICMP_NE);
  case CmpInst::FCMP_OGT:
    return BuildLibcall(RTLIB::OLT_F32, RHS, LHS, CmpInst::ICMP_NE);
  case CmpInst::FCMP_OGE:
    return BuildLibcall(RTLIB::OLT_F32, LHS, RHS, CmpInst::ICMP_EQ);
  case CmpInst::FCMP_OLE:
    return BuildLibcall(RTLIB::OLT_F32, RHS, LHS, CmpInst::ICMP_EQ);
  default:
    return false;
  }
}

Z80LegalizerInfo::Z80LegalizerInfo(const Z80Subtarget &STI) {
  using namespace TargetOpcode;

  // G_CONSTANT
  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({S8, S16, P0})
      .widenScalarToNextPow2(0, 8)
      .clampScalar(0, S8, S16);

  // G_FRAME_INDEX
  getActionDefinitionsBuilder(G_FRAME_INDEX).legalFor({P0});

  // G_GLOBAL_VALUE, G_BLOCK_ADDR, G_JUMP_TABLE
  getActionDefinitionsBuilder({G_GLOBAL_VALUE, G_BLOCK_ADDR, G_JUMP_TABLE})
      .legalFor({P0});

  // G_IMPLICIT_DEF, G_PHI, G_FREEZE, G_CONSTANT_FOLD_BARRIER
  getActionDefinitionsBuilder(
      {G_IMPLICIT_DEF, G_PHI, G_FREEZE, G_CONSTANT_FOLD_BARRIER})
      .legalFor({S8, S16, P0})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S16);

  // G_ANYEXT, G_SEXT, G_ZEXT
  getActionDefinitionsBuilder({G_ANYEXT, G_SEXT, G_ZEXT})
      .legalFor({{S16, S8}})
      .scalarize(0)
      .maxScalar(0, S16);

  // G_TRUNC
  getActionDefinitionsBuilder(G_TRUNC)
      .legalFor({{S8, S16}})
      .scalarize(0)
      .maxScalar(1, S16);

  // G_TRUNC_SSAT_S, G_TRUNC_SSAT_U, G_TRUNC_USAT_U
  getActionDefinitionsBuilder({G_TRUNC_SSAT_S, G_TRUNC_SSAT_U, G_TRUNC_USAT_U})
      .lower();

  // G_SEXT_INREG
  // i16 from i8: legal (SEXT_GR8_GR16)
  // i32+:        narrow (i16 parts)
  // other:       lower (shl and ashr)
  getActionDefinitionsBuilder(G_SEXT_INREG)
      .legalIf(LegalityPredicates::all(LegalityPredicates::typeIs(0, S16),
                                       LegalityPredicates::immIs(0, 8)))
      .maxScalar(0, S16)
      .lower();

  // G_MERGE_VALUES, G_UNMERGE_VALUES
  // i16 from i8:    legal
  // parts below i8: lower (shifts)
  // The artifact combiner folds away G_MERGE_VALUES and G_UNMERGE_VALUES wider
  // than s16.
  getActionDefinitionsBuilder(G_MERGE_VALUES)
      .legalFor({{S16, S8}})
      .lowerIf(LegalityPredicates::scalarNarrowerThan(1, 8));
  getActionDefinitionsBuilder(G_UNMERGE_VALUES)
      .legalFor({{S8, S16}})
      .lowerIf(LegalityPredicates::scalarNarrowerThan(0, 8));

  // G_BITCAST
  getActionDefinitionsBuilder(G_BITCAST).lower();

  // G_PTR_ADD
  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{P0, S16}});

  // G_PTRMASK
  // TODO: Replace with the generic `lower` once it is available upstream.
  getActionDefinitionsBuilder(G_PTRMASK).customFor({{P0, S16}});

  // G_INTTOPTR
  getActionDefinitionsBuilder(G_INTTOPTR)
      .legalFor({{P0, S16}})
      .clampScalar(1, S16, S16);

  // G_PTRTOINT
  getActionDefinitionsBuilder(G_PTRTOINT)
      .legalFor({{S16, P0}})
      .clampScalar(0, S16, S16);

  // G_ADD, G_SUB
  // Widen an odd width so that it splits into whole pairs.
  getActionDefinitionsBuilder({G_ADD, G_SUB})
      .legalFor({S8, S16})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S16);

  // G_UADDO, G_SADDO, G_USUBO, G_SSUBO, G_UADDE, G_USUBE
  // Widen an odd width so that it splits into whole pairs.
  getActionDefinitionsBuilder(
      {G_UADDO, G_SADDO, G_USUBO, G_SSUBO, G_UADDE, G_USUBE})
      .legalFor({{S16, S8}})
      .widenScalarToNextPow2(0)
      .clampScalar(0, S16, S16)
      .minScalar(1, S8);

  // G_SADDE, G_SSUBE
  getActionDefinitionsBuilder({G_SADDE, G_SSUBE}).minScalar(1, S8).lower();

  // G_UADDSAT, G_USUBSAT, G_SADDSAT, G_SSUBSAT
  // i8:   legal (flag-based pseudo), except signed on SM83 (no P/V flag)
  // i16+: lower (overflow add/sub and a select)
  getActionDefinitionsBuilder({G_UADDSAT, G_USUBSAT}).legalFor({S8}).lower();
  getActionDefinitionsBuilder({G_SADDSAT, G_SSUBSAT})
      .legalFor(!STI.isSM83(), {S8})
      .lower();

  // G_MUL
  // i8:   legal (inline loop in the instruction selector)
  // i16:  libcall (__mulhi3)
  // i32:  custom (__umulhisi3 or __mulhisi3 for 16-bit operands, else __mulsi3)
  // i64:  libcall (__muldi3)
  // i128: narrow (split into i64 parts)
  getActionDefinitionsBuilder(G_MUL)
      .legalFor({S8})
      .customFor({S32})
      .scalarize(0)
      .libcallFor({S16, S64})
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S64);

  // G_UMULH
  // i8:   lower (i16 multiply and shift)
  // i16:  custom (__umulhi3)
  // i32+: narrow (split into i16 parts)
  getActionDefinitionsBuilder(G_UMULH)
      .customFor({S16})
      .maxScalar(0, S16)
      .lower();

  // G_SMULH
  getActionDefinitionsBuilder(G_SMULH).lower();

  // G_UMULO, G_SMULO
  // i8:  widen (i16 multiply)
  // i16: widen (i32 multiply from i16 operands)
  // i32: widen (i64 multiply)
  // i64: lower (G_MUL and G_UMULH/G_SMULH)
  getActionDefinitionsBuilder({G_UMULO, G_SMULO})
      .widenScalarToNextPow2(0)
      .minScalar(0, S16)
      .widenScalarIf(LegalityPredicates::typeIs(0, S16),
                     LegalizeMutations::changeTo(0, S32))
      .widenScalarIf(LegalityPredicates::typeIs(0, S32),
                     LegalizeMutations::changeTo(0, S64))
      .lower();

  // G_UDIV, G_UREM, G_SDIV, G_SREM
  // i8:   custom (inline DJNZ loop in the instruction selector, or a call)
  // i16:  libcall (__divhi3, __udivhi3, __modhi3, __umodhi3)
  // i32:  libcall (__divsi3, __udivsi3, __modsi3, __umodsi3)
  // i64:  libcall (__divdi3, __udivdi3, __moddi3, __umoddi3)
  // i128: libcall (__divti3, __udivti3, __modti3, __umodti3)
  getActionDefinitionsBuilder({G_UDIV, G_UREM, G_SDIV, G_SREM})
      .customFor({S8})
      .scalarize(0)
      .libcallFor({S16, S32, S64, S128})
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S128);

  // G_UDIVREM, G_SDIVREM
  // i16:   custom (__(u)divmodhi4, both results in registers)
  // i32:   custom (__(u)divmodsi4, remainder through a pointer)
  // other: lower (separate division and remainder)
  getActionDefinitionsBuilder({G_UDIVREM, G_SDIVREM})
      .customFor({S16, S32})
      .lower();

  // G_SMULFIX, G_UMULFIX, G_SMULFIXSAT, G_UMULFIXSAT
  getActionDefinitionsBuilder(
      {G_SMULFIX, G_UMULFIX, G_SMULFIXSAT, G_UMULFIXSAT})
      .lower();

  // G_SDIVFIX, G_UDIVFIX, G_SDIVFIXSAT, G_UDIVFIXSAT
  // TODO: Simplify to lower() once GlobalISel has a generic lowering.
  getActionDefinitionsBuilder(
      {G_SDIVFIX, G_UDIVFIX, G_SDIVFIXSAT, G_UDIVFIXSAT})
      .custom();

  // G_AND, G_OR, G_XOR
  getActionDefinitionsBuilder({G_AND, G_OR, G_XOR})
      .legalFor({S8})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S8);

  // G_SHL, G_LSHR, G_ASHR
  // clampScalar(1) must come before clampScalar(0).
  // Splitting a wide shift adds comparisons of the shift amount.
  // An s8 amount keeps these comparisons to a single byte.
  // i8, i16: legal
  // i32:     custom (__reg_ashlsi3 for a variable amount, else narrow)
  // i64+:    narrow (split into halves)
  getActionDefinitionsBuilder({G_SHL, G_LSHR, G_ASHR})
      .legalFor({{S8, S8}, {S16, S8}})
      .scalarize(0)
      .widenScalarToNextPow2(0)
      .clampScalar(1, S8, S8)
      .customFor({{S32, S8}})
      .clampScalar(0, S8, S16);

  // G_USHLSAT, G_SSHLSAT
  getActionDefinitionsBuilder({G_USHLSAT, G_SSHLSAT}).lower();

  // G_ROTL, G_ROTR
  // i8:   legal (rlca/rrca, swap on SM83)
  // i16+: lower (shifts and an or)
  getActionDefinitionsBuilder({G_ROTL, G_ROTR}).legalFor({S8}).lower();

  // G_FSHL, G_FSHR
  getActionDefinitionsBuilder({G_FSHL, G_FSHR}).lower();

  // G_BSWAP
  // i8:   lower
  // i16:  custom (swap the two bytes)
  // i32+: narrow (i16 parts in reverse order)
  getActionDefinitionsBuilder(G_BSWAP)
      .customFor({S16})
      .maxScalar(0, S16)
      .lower();

  // G_BITREVERSE
  getActionDefinitionsBuilder(G_BITREVERSE)
      .widenScalarToNextMultipleOf(0, 8)
      .maxScalar(0, S8)
      .lower();

  // G_CTPOP, G_CTLZ, G_CTTZ
  // i8:       lower
  // i16-i128: narrow (i8 count, source in halves)
  // i256+:    narrow (i16 count, source in halves)
  getActionDefinitionsBuilder(
      {G_CTPOP, G_CTLZ, G_CTLZ_ZERO_POISON, G_CTTZ, G_CTTZ_ZERO_POISON})
      .minScalar(1, S8)
      .widenScalarToNextPow2(1)
      .maxScalarIf(LegalityPredicates::scalarNarrowerThan(1, 256), 0, S8)
      .maxScalar(0, S16)
      .narrowScalarIf(LegalityPredicates::scalarWiderThan(1, 8),
                      [](const LegalityQuery &Q) {
                        return std::pair(
                            1u, LLT::scalar(Q.Types[1].getSizeInBits() / 2));
                      })
      .lower();

  // G_ICMP
  // i8, i16, p0:    custom (signed orders become unsigned)
  // i32, i64, i128: custom (likewise, then G_Z80_ICMP32/64)
  // The result is at least s8, since s1 elements cannot reach memory ops.
  getActionDefinitionsBuilder(G_ICMP)
      .customForCartesianProduct({S8}, {S8, S16, S32, S64, S128, P0})
      .minScalarOrElt(0, S8)
      .scalarize(0)
      .widenScalarToNextPow2(1)
      .clampScalar(1, S8, S128);

  // G_SCMP, G_UCMP
  // i8:   lower
  // i16+: custom (one subtraction)
  getActionDefinitionsBuilder({G_SCMP, G_UCMP})
      .customIf(LegalityPredicates::scalarWiderThan(1, 8))
      .lower();

  // G_SELECT
  // Z80LowerSelect turns a legal G_SELECT into G_BRCOND and G_PHI.
  // G_PHI takes s8, s16 and p0, and G_BRCOND takes an s8 condition.
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{S8, S8}, {S16, S8}, {P0, S8}})
      .scalarize(0)
      .minScalar(1, S8)
      .widenScalarToNextPow2(0)
      .clampScalar(0, S8, S16);

  // G_UMAX, G_UMIN, G_SMAX, G_SMIN
  getActionDefinitionsBuilder({G_UMAX, G_UMIN, G_SMAX, G_SMIN}).lower();

  // G_ABS
  getActionDefinitionsBuilder(G_ABS).lower();

  auto ToMemoryType = [](const LegalityQuery &Q) {
    return std::pair(0u, Q.MMODescrs[0].MemoryTy);
  };

  // G_LOAD, G_STORE
  // i8, i16, p0:    legal
  // i24, i48:       lower (split into power-of-2 parts)
  // i32, i64, i128: narrow (split into i16 parts)
  // extending G_LOAD, truncating G_STORE: narrow (to the memory type)
  // <N x i1>:       bitcast (to iN, since the elements are packed bits)
  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      .legalForTypesWithMemDesc(
          {{S8, P0, S8, 1}, {S16, P0, S16, 1}, {P0, P0, P0, 1}})
      .bitcastIf(LegalityPredicates::elementTypeIs(0, S1),
                 [](const LegalityQuery &Q) {
                   return std::pair(0u,
                                    LLT::scalar(Q.Types[0].getSizeInBits()));
                 })
      .scalarize(0)
      .lowerIfMemSizeNotByteSizePow2()
      .narrowScalarIf(
          [](const LegalityQuery &Q) {
            return Q.Types[0].isScalar() &&
                   Q.Types[0].getSizeInBits() >
                       Q.MMODescrs[0].MemoryTy.getSizeInBits();
          },
          ToMemoryType)
      .clampScalar(0, S8, S16);

  // G_SEXTLOAD, G_ZEXTLOAD
  // narrow (G_LOAD of the memory type, then G_SEXT or G_ZEXT)
  getActionDefinitionsBuilder({G_SEXTLOAD, G_ZEXTLOAD})
      .narrowScalarIf(LegalityPredicates::isScalar(0), ToMemoryType);

  // G_MEMCPY, G_MEMMOVE
  // Z80:  custom (ldir/lddr)
  // SM83: libcall
  if (STI.isSM83())
    getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE}).libcall();
  else
    getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE}).custom();

  // G_MEMSET
  // TODO: Simplify to libcall() once the libcall passes the value as a C int.
  getActionDefinitionsBuilder(G_MEMSET).custom();

  // G_MEMCPY_INLINE, G_MEMSET_INLINE
  getActionDefinitionsBuilder({G_MEMCPY_INLINE, G_MEMSET_INLINE}).lower();

  // G_FENCE, G_PREFETCH
  getActionDefinitionsBuilder({G_FENCE, G_PREFETCH}).custom();

  // G_DYN_STACKALLOC, G_STACKSAVE, G_STACKRESTORE
  // SM83: custom G_DYN_STACKALLOC (an error)
  getActionDefinitionsBuilder(G_DYN_STACKALLOC)
      .customFor(STI.isSM83(), {{P0, S16}})
      .lower();
  getActionDefinitionsBuilder({G_STACKSAVE, G_STACKRESTORE}).lower();

  // G_VASTART
  getActionDefinitionsBuilder(G_VASTART).customFor({P0});

  // G_VAARG
  getActionDefinitionsBuilder(G_VAARG).lower();

  // G_BR
  getActionDefinitionsBuilder(G_BR).alwaysLegal();

  // G_BRCOND
  getActionDefinitionsBuilder(G_BRCOND).legalFor({S8}).minScalar(0, S8);

  // G_BRJT
  getActionDefinitionsBuilder(G_BRJT).customFor({{P0, S16}});

  // G_BRINDIRECT
  getActionDefinitionsBuilder(G_BRINDIRECT).legalFor({P0});

  // G_TRAP
  getActionDefinitionsBuilder(G_TRAP).alwaysLegal();

  // G_EXTRACT_VECTOR_ELT, G_INSERT_VECTOR_ELT
  // TODO: Simplify to lower() once stack temporaries follow the DataLayout.
  getActionDefinitionsBuilder({G_EXTRACT_VECTOR_ELT, G_INSERT_VECTOR_ELT})
      .minScalarOrElt(0, S8)
      .custom();

  // G_SHUFFLE_VECTOR
  getActionDefinitionsBuilder(G_SHUFFLE_VECTOR).lower();

  // G_FADD, G_FSUB, G_FMUL, G_FDIV
  // f32: libcall (__addsf3)
  // f64: libcall (__adddf3)
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV})
      .libcallFor({S32, S64})
      .scalarize(0)
      .minScalar(0, S32);

  // G_FCMP
  // f32: libcall (__ltsf2), custom for libsdcc (__fslt)
  // f64: libcall (__ltdf2)
  getActionDefinitionsBuilder(G_FCMP)
      .customFor(STI.getTargetTriple().getEnvironment() == Triple::SDCC,
                 {{S8, S32}})
      .libcallForCartesianProduct({S8}, {S32, S64})
      .scalarize(0)
      .minScalar(0, S8)
      .minScalar(1, S32);

  // G_FMODF
  // TODO: Simplify to libcall() once stack temporaries follow the DataLayout.
  getActionDefinitionsBuilder(G_FMODF).customFor({S32, S64});

  // G_FCONSTANT
  getActionDefinitionsBuilder(G_FCONSTANT).lowerFor({S16, S32, S64});

  // G_FNEG, G_FABS
  getActionDefinitionsBuilder({G_FNEG, G_FABS}).lower();

  // G_FPEXT
  // f16 -> f32: libcall (__extendhfsf2)
  // to f64: libcall (__extendsfdf2)
  getActionDefinitionsBuilder(G_FPEXT)
      .libcallFor({{S32, S16}, {S64, S16}, {S64, S32}})
      .scalarize(0);

  // G_FPTRUNC
  // f32 -> f16: libcall (__truncsfhf2)
  // from f64: libcall (__truncdfsf2)
  getActionDefinitionsBuilder(G_FPTRUNC)
      .libcallFor({{S16, S32}, {S16, S64}, {S32, S64}})
      .scalarize(0);

  // G_FPTOSI, G_FPTOUI
  // f32: libcall (__fixsfsi)
  // f64: libcall (__fixdfsi)
  getActionDefinitionsBuilder({G_FPTOSI, G_FPTOUI})
      .scalarize(0)
      .libcallForCartesianProduct({S32, S64, S128}, {S32, S64})
      .minScalar(0, S32)
      .minScalar(1, S32);

  // G_SITOFP, G_UITOFP
  // f32: libcall (__floatsisf)
  // f64: libcall (__floatsidf)
  getActionDefinitionsBuilder({G_SITOFP, G_UITOFP})
      .scalarize(0)
      .libcallForCartesianProduct({S32, S64}, {S32, S64, S128})
      .minScalar(0, S32)
      .minScalar(1, S32);

  // G_FPTOSI_SAT, G_FPTOUI_SAT
  getActionDefinitionsBuilder({G_FPTOSI_SAT, G_FPTOUI_SAT}).lower();

  // G_IS_FPCLASS
  getActionDefinitionsBuilder(G_IS_FPCLASS).lower();

  // G_FSQRT, G_FSIN, ...
  // f32: libcall (sinf)
  // f64: libcall (sin)
  // clang-format off
  getActionDefinitionsBuilder(
      {G_FSQRT, G_FPOW, G_FREM, G_FMA,
       G_FSIN, G_FCOS, G_FTAN,
       G_FLOG, G_FLOG2, G_FLOG10, G_FEXP, G_FEXP2,
       G_FFLOOR, G_FCEIL, G_FRINT, G_FNEARBYINT,
       G_INTRINSIC_TRUNC, G_INTRINSIC_ROUND, G_INTRINSIC_ROUNDEVEN,
       G_FMINNUM, G_FMAXNUM, G_FMINIMUMNUM, G_FMAXIMUMNUM})
      .libcallFor({S32, S64})
      .scalarize(0)
      .minScalar(0, S32);
  // clang-format on

  // G_FSINCOS
  getActionDefinitionsBuilder(G_FSINCOS).custom();

  // G_FMINIMUM, G_FMAXIMUM
  getActionDefinitionsBuilder({G_FMINIMUM, G_FMAXIMUM}).lower();

  // G_GET_ROUNDING
  getActionDefinitionsBuilder(G_GET_ROUNDING).customFor({S32});

  // G_LROUND, G_LLROUND
  // f32: libcall (lroundf)
  // f64: libcall (lround)
  getActionDefinitionsBuilder({G_LROUND, G_LLROUND})
      .libcallForCartesianProduct({S32}, {S32, S64});

  // G_FMAD
  getActionDefinitionsBuilder(G_FMAD).lower();

  // G_FCOPYSIGN
  getActionDefinitionsBuilder(G_FCOPYSIGN).lower();

  // G_INTRINSIC, G_INTRINSIC_W_SIDE_EFFECTS
  getActionDefinitionsBuilder({G_INTRINSIC, G_INTRINSIC_W_SIDE_EFFECTS})
      .alwaysLegal();

  verify(*STI.getInstrInfo());
}

bool Z80LegalizerInfo::legalizeIntrinsic(LegalizerHelper &Helper,
                                         MachineInstr &MI) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  Intrinsic::ID IntrinsicID = cast<GIntrinsic>(MI).getIntrinsicID();

  switch (IntrinsicID) {
  case Intrinsic::frameaddress:
  case Intrinsic::returnaddress: {
    // frameaddress 0  -> frame index of the return address slot
    // returnaddress 0 -> load (frame index of the return address slot)
    // Deeper levels give null.
    Register Dst = MI.getOperand(0).getReg();
    if (MI.getOperand(2).getImm() != 0) {
      MIRBuilder.buildConstant(Dst, 0);
      MI.eraseFromParent();
      return true;
    }
    MachineFunction &MF = MIRBuilder.getMF();
    MachineFrameInfo &MFI = MF.getFrameInfo();
    bool IsFrame = IntrinsicID == Intrinsic::frameaddress;
    int FI = MFI.CreateFixedObject(2, 0, /*IsImmutable=*/!IsFrame);
    if (IsFrame) {
      MFI.setFrameAddressIsTaken(true);
      MIRBuilder.buildFrameIndex(Dst, FI);
    } else {
      MFI.setReturnAddressIsTaken(true);
      MIRBuilder.buildLoad(Dst, MIRBuilder.buildFrameIndex(P0, FI),
                           MachinePointerInfo::getFixedStack(MF, FI), Align(1));
    }
    MI.eraseFromParent();
    return true;
  }

  case Intrinsic::clear_cache:
    MI.eraseFromParent();
    return true;

  case Intrinsic::vacopy: {
    // vacopy %dst, %src -> store (load %src), %dst
    // A va_list is a single pointer to the next argument.
    auto Val = MIRBuilder.buildLoad(P0, MI.getOperand(2), MachinePointerInfo(),
                                    Align(1));
    MIRBuilder.buildStore(Val, MI.getOperand(1), MachinePointerInfo(),
                          Align(1));
    MI.eraseFromParent();
    return true;
  }

  default:
    return true;
  }
}

bool Z80LegalizerInfo::legalizeCustom(LegalizerHelper &Helper, MachineInstr &MI,
                                      LostDebugLocObserver &LocObserver) const {
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineRegisterInfo &MRI = *MIRBuilder.getMRI();

  switch (MI.getOpcode()) {
  case TargetOpcode::G_PTRMASK: {
    // ptrmask p, m -> inttoptr (and (ptrtoint p), m)
    auto [Dst, Src, Mask] = MI.getFirst3Regs();
    auto Int = MIRBuilder.buildPtrToInt(S16, Src);
    MIRBuilder.buildIntToPtr(Dst, MIRBuilder.buildAnd(S16, Int, Mask));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_MUL: {
    // mul (zext a), (zext b) -> __umulhisi3 a, b
    // mul (sext a), (sext b) -> __mulhisi3 a, b
    // other i32 multiplies   -> __mulsi3
    GISelValueTracking &VT = *Helper.getValueTracking();
    Register LHS = MI.getOperand(1).getReg();
    Register RHS = MI.getOperand(2).getReg();
    RTLIB::Libcall LC;
    if (VT.getKnownBits(LHS).countMinLeadingZeros() >= 16 &&
        VT.getKnownBits(RHS).countMinLeadingZeros() >= 16)
      LC = RTLIB::Z80_UMUL_LOHI_I16;
    else if (VT.computeNumSignBits(LHS) > 16 && VT.computeNumSignBits(RHS) > 16)
      LC = RTLIB::Z80_SMUL_LOHI_I16;
    else
      return Helper.libcall(MI, LocObserver) == LegalizerHelper::Legalized;

    LLVMContext &Ctx = MIRBuilder.getMF().getFunction().getContext();
    Type *I16Ty = Type::getInt16Ty(Ctx);
    auto L = MIRBuilder.buildTrunc(S16, LHS);
    auto R = MIRBuilder.buildTrunc(S16, RHS);
    if (Helper.createLibcall(
            LC, {MI.getOperand(0).getReg(), Type::getInt32Ty(Ctx), 0},
            {{L.getReg(0), I16Ty, 0}, {R.getReg(0), I16Ty, 1}}, LocObserver,
            &MI) != LegalizerHelper::Legalized)
      return false;
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_SHL:
  case TargetOpcode::G_LSHR:
  case TargetOpcode::G_ASHR: {
    // shl a, n  -> __reg_ashlsi3 a, n
    // lshr a, n -> __reg_lshrsi3 a, n
    // ashr a, n -> __reg_ashrsi3 a, n
    // Constant amounts are split into i16 shifts.
    auto [Dst, Src, Amt] = MI.getFirst3Regs();
    if (getIConstantVRegValWithLookThrough(Amt, MRI))
      return Helper.narrowScalar(MI, 0, S16) == LegalizerHelper::Legalized;

    unsigned Opc = MI.getOpcode();
    RTLIB::Libcall LC = Opc == TargetOpcode::G_SHL    ? RTLIB::SHL_I32
                        : Opc == TargetOpcode::G_LSHR ? RTLIB::SRL_I32
                                                      : RTLIB::SRA_I32;
    LLVMContext &Ctx = MIRBuilder.getMF().getFunction().getContext();
    Type *I32Ty = Type::getInt32Ty(Ctx);
    if (Helper.createLibcall(LC, {Dst, I32Ty, 0},
                             {{Src, I32Ty, 0}, {Amt, Type::getInt8Ty(Ctx), 1}},
                             LocObserver, &MI) != LegalizerHelper::Legalized)
      return false;
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UMULH: {
    // umulh a, b -> __umulhi3 a, b
    auto [Dst, LHS, RHS] = MI.getFirst3Regs();
    Type *I16Ty =
        Type::getInt16Ty(MIRBuilder.getMF().getFunction().getContext());
    if (Helper.createLibcall(RTLIB::Z80_UMULH_I16, {Dst, I16Ty, 0},
                             {{LHS, I16Ty, 0}, {RHS, I16Ty, 1}}, LocObserver,
                             &MI) != LegalizerHelper::Legalized)
      return false;
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UDIV:
  case TargetOpcode::G_UREM:
  case TargetOpcode::G_SDIV:
  case TargetOpcode::G_SREM: {
    // At minsize, or for unsigned operations on SM83:
    // udiv a, b -> __udivqi3 a, b
    // sdiv a, b -> trunc (__divhi3 (sext a), (sext b))
    // Otherwise keep the inline loop.
    unsigned Opc = MI.getOpcode();
    bool IsSigned = Opc == TargetOpcode::G_SDIV || Opc == TargetOpcode::G_SREM;
    MachineFunction &MF = MIRBuilder.getMF();
    bool IsSM83 = MF.getSubtarget<Z80Subtarget>().isSM83();
    if (!MF.getFunction().hasMinSize() && (IsSigned || !IsSM83))
      return true;
    if (!IsSigned)
      return Helper.libcall(MI, LocObserver) == LegalizerHelper::Legalized;

    auto [Dst, LHS, RHS] = MI.getFirst3Regs();
    Type *I16Ty = Type::getInt16Ty(MF.getFunction().getContext());
    auto WideLHS = MIRBuilder.buildSExt(S16, LHS);
    auto WideRHS = MIRBuilder.buildSExt(S16, RHS);
    Register Wide = MRI.createGenericVirtualRegister(S16);
    if (Helper.createLibcall(
            Opc == TargetOpcode::G_SDIV ? RTLIB::SDIV_I16 : RTLIB::SREM_I16,
            {Wide, I16Ty, 0},
            {{WideLHS.getReg(0), I16Ty, 0}, {WideRHS.getReg(0), I16Ty, 1}},
            LocObserver, &MI) != LegalizerHelper::Legalized)
      return false;
    MIRBuilder.buildTrunc(Dst, Wide);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_UDIVREM:
  case TargetOpcode::G_SDIVREM: {
    // sdivrem a, b -> q, r = __divmodhi4 a, b (__udivmodhi4 for udivrem)
    // sdivrem a, b -> q = __divmodsi4 a, b, &r (__udivmodsi4 for udivrem)
    auto [Quot, Rem, LHS, RHS] = MI.getFirst4Regs();
    bool IsSigned = MI.getOpcode() == TargetOpcode::G_SDIVREM;
    LLVMContext &Ctx = MIRBuilder.getMF().getFunction().getContext();
    if (MRI.getType(Quot) == S16) {
      Type *I16Ty = Type::getInt16Ty(Ctx);
      if (Helper.createLibcall(IsSigned ? RTLIB::SDIVREM_I16
                                        : RTLIB::UDIVREM_I16,
                               {{Quot, Rem}, StructType::get(I16Ty, I16Ty), 0},
                               {{LHS, I16Ty, 0}, {RHS, I16Ty, 1}}, LocObserver,
                               &MI) != LegalizerHelper::Legalized)
        return false;
      MI.eraseFromParent();
      return true;
    }
    Type *I32Ty = Type::getInt32Ty(Ctx);
    MachinePointerInfo PtrInfo;
    auto Slot =
        Helper.createStackTemporary(TypeSize::getFixed(4), Align(1), PtrInfo);
    if (Helper.createLibcall(IsSigned ? RTLIB::SDIVREM_I32 : RTLIB::UDIVREM_I32,
                             {Quot, I32Ty, 0},
                             {{LHS, I32Ty, 0},
                              {RHS, I32Ty, 1},
                              {Slot.getReg(0), PointerType::get(Ctx, 0), 2}},
                             LocObserver, &MI) != LegalizerHelper::Legalized)
      return false;
    MIRBuilder.buildLoad(Rem, Slot, PtrInfo, Align(1));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_SDIVFIX:
  case TargetOpcode::G_UDIVFIX:
  case TargetOpcode::G_SDIVFIXSAT:
  case TargetOpcode::G_UDIVFIXSAT: {
    // sdiv.fix a, b, s -> trunc ((sext a << s) / sext b)
    auto [Dst, LHS, RHS] = MI.getFirst3Regs();
    unsigned Opc = MI.getOpcode();
    bool IsSigned =
        Opc == TargetOpcode::G_SDIVFIX || Opc == TargetOpcode::G_SDIVFIXSAT;
    bool Saturating =
        Opc == TargetOpcode::G_SDIVFIXSAT || Opc == TargetOpcode::G_UDIVFIXSAT;

    LLT WideTy = LLT::scalar(MRI.getType(Dst).getSizeInBits() * 2);
    unsigned ExtOpc = IsSigned ? TargetOpcode::G_SEXT : TargetOpcode::G_ZEXT;
    auto WideLHS = MIRBuilder.buildInstr(ExtOpc, {WideTy}, {LHS});
    auto WideRHS = MIRBuilder.buildInstr(ExtOpc, {WideTy}, {RHS});
    auto Scale = MIRBuilder.buildConstant(WideTy, MI.getOperand(3).getImm());
    auto Shifted = MIRBuilder.buildShl(WideTy, WideLHS, Scale);
    unsigned DivOpc = IsSigned ? TargetOpcode::G_SDIV : TargetOpcode::G_UDIV;
    auto Quotient = MIRBuilder.buildInstr(DivOpc, {WideTy}, {Shifted, WideRHS});

    if (!Saturating)
      MIRBuilder.buildTrunc(Dst, Quotient);
    else if (IsSigned)
      MIRBuilder.buildTruncSSatS(Dst, Quotient);
    else
      MIRBuilder.buildTruncUSatU(Dst, Quotient);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BSWAP: {
    // bswap x -> merge (unmerge x)[1], (unmerge x)[0]
    auto [Dst, Src] = MI.getFirst2Regs();
    auto Unmerge = MIRBuilder.buildUnmerge(S8, Src);
    MIRBuilder.buildMergeValues(Dst, {Unmerge.getReg(1), Unmerge.getReg(0)});
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_ICMP: {
    if (canonicalizeICmp(MIRBuilder, MI))
      return true;
    // The selector compares 8-bit, 16-bit and pointer values directly.
    if (MRI.getType(MI.getOperand(2).getReg()).getSizeInBits() <= 16)
      return true;
    return legalizeWideICmp(MIRBuilder, MI);
  }

  case TargetOpcode::G_SCMP:
  case TargetOpcode::G_UCMP: {
    // ucmp x, y -> (x != y) - 2 * (x <u y), both from a single subtraction
    // scmp x, y -> ucmp (x ^ signmask), (y ^ signmask)
    auto [Dst, X, Y] = MI.getFirst3Regs();
    LLT Ty = MRI.getType(X);
    if (!isPowerOf2_32(Ty.getSizeInBits()))
      return Helper.lowerThreewayCompare(MI) == LegalizerHelper::Legalized;
    if (MI.getOpcode() == TargetOpcode::G_SCMP) {
      auto SignMask =
          MIRBuilder.buildConstant(Ty, APInt::getSignMask(Ty.getSizeInBits()));
      X = MIRBuilder.buildXor(Ty, X, SignMask).getReg(0);
      Y = MIRBuilder.buildXor(Ty, Y, SignMask).getReg(0);
    }
    auto Diff = MIRBuilder.buildUSubo(Ty, S1, X, Y);
    auto Ne = MIRBuilder.buildICmp(CmpInst::ICMP_NE, S1, Diff.getReg(0),
                                   MIRBuilder.buildConstant(Ty, 0));
    auto Lt = MIRBuilder.buildZExt(S8, Diff.getReg(1));
    auto NeMinusLt = MIRBuilder.buildSub(S8, MIRBuilder.buildZExt(S8, Ne), Lt);
    MIRBuilder.buildSExtOrTrunc(Dst, MIRBuilder.buildSub(S8, NeMinusLt, Lt));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_MEMCPY:
  case TargetOpcode::G_MEMMOVE: {
    // memcpy dst, src, n -> ldir (hl = src, de = dst, bc = n)
    // memmove dst, src, n -> ldir or lddr when the overlap direction is known
    auto [DstPtr, SrcPtr, Size] = MI.getFirst3Regs();

    auto EmitLibcall = [&] {
      if (Helper.createMemLibcall(MRI, MI, LocObserver) !=
          LegalizerHelper::Legalized)
        return false;
      MI.eraseFromParent();
      return true;
    };

    auto SizeC = getIConstantVRegSExtVal(Size, MRI);
    if (SizeC && *SizeC == 0) {
      MI.eraseFromParent();
      return true;
    }

    bool IsVolatile =
        any_of(MI.memoperands(),
               [](const MachineMemOperand *MMO) { return MMO->isVolatile(); });

    enum class Direction { LDIR, LDDR, NoOp, Unknown };
    auto DirectionOf = [IsVolatile](int64_t Delta) {
      int16_t D = static_cast<int16_t>(Delta);
      if (D == 0 && !IsVolatile)
        return Direction::NoOp;
      return D <= 0 ? Direction::LDIR : Direction::LDDR;
    };

    Direction Dir;
    if (MI.getOpcode() == TargetOpcode::G_MEMCPY) {
      Dir = Direction::LDIR;
    } else if (DstPtr == SrcPtr) {
      Dir = DirectionOf(0);
    } else {
      // The direction is the sign of dst - src.
      auto GetPtrAddOff = [&](Register Ptr,
                              Register &Base) -> std::optional<int64_t> {
        MachineInstr *Def = MRI.getVRegDef(Ptr);
        if (!Def || Def->getOpcode() != TargetOpcode::G_PTR_ADD)
          return std::nullopt;
        Base = Def->getOperand(1).getReg();
        return getIConstantVRegSExtVal(Def->getOperand(2).getReg(), MRI);
      };
      Register DstBase, SrcBase;
      auto DstOff = GetPtrAddOff(DstPtr, DstBase);
      auto SrcOff = GetPtrAddOff(SrcPtr, SrcBase);

      Dir = Direction::Unknown;
      if (DstOff && SrcBase == Register() && SrcPtr == DstBase)
        Dir = DirectionOf(*DstOff);
      else if (SrcOff && DstBase == Register() && DstPtr == SrcBase)
        Dir = DirectionOf(-*SrcOff);
      else if (DstOff && SrcOff && DstBase == SrcBase)
        Dir = DirectionOf(*DstOff - *SrcOff);
    }

    if (Dir == Direction::NoOp) {
      MI.eraseFromParent();
      return true;
    }
    if (Dir == Direction::Unknown)
      return EmitLibcall();

    if (Dir == Direction::LDIR) {
      MIRBuilder.buildCopy(Register(Z80::HL), SrcPtr);
      MIRBuilder.buildCopy(Register(Z80::DE), DstPtr);
      MIRBuilder.buildCopy(Register(Z80::BC), Size);
      MIRBuilder.buildInstr(SizeC ? Z80::LDIR : Z80::LDIR_GUARDED)
          .cloneMemRefs(MI);
      MI.eraseFromParent();
      return true;
    }

    // Fold n - 1 and any chain of constant G_PTR_ADDs into a single offset.
    auto BuildEndPtr = [&](Register Ptr, int64_t ExtraOff) -> Register {
      Register Base = Ptr;
      int64_t Total = ExtraOff;
      while (true) {
        MachineInstr *Def = MRI.getVRegDef(Base);
        if (!Def || Def->getOpcode() != TargetOpcode::G_PTR_ADD)
          break;
        auto OffC = getIConstantVRegSExtVal(Def->getOperand(2).getReg(), MRI);
        if (!OffC)
          break;
        Total += *OffC;
        Base = Def->getOperand(1).getReg();
      }
      if (Total == 0)
        return Base;
      auto Off = MIRBuilder.buildConstant(S16, Total);
      return MIRBuilder.buildPtrAdd(P0, Base, Off).getReg(0);
    };

    // Build both end pointers before either copy into hl, since computing an
    // end pointer goes through hl.
    Register SrcEnd, DstEnd;
    if (SizeC) {
      SrcEnd = BuildEndPtr(SrcPtr, *SizeC - 1);
      DstEnd = BuildEndPtr(DstPtr, *SizeC - 1);
    } else {
      auto Last =
          MIRBuilder.buildSub(S16, Size, MIRBuilder.buildConstant(S16, 1));
      SrcEnd = MIRBuilder.buildPtrAdd(P0, SrcPtr, Last).getReg(0);
      DstEnd = MIRBuilder.buildPtrAdd(P0, DstPtr, Last).getReg(0);
    }
    MIRBuilder.buildCopy(Register(Z80::HL), SrcEnd);
    MIRBuilder.buildCopy(Register(Z80::DE), DstEnd);
    MIRBuilder.buildCopy(Register(Z80::BC), Size);
    MIRBuilder.buildInstr(SizeC ? Z80::LDDR : Z80::LDDR_GUARDED)
        .cloneMemRefs(MI);

    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_MEMSET: {
    // The C memset takes the fill value as an int (i16).
    // So widen the i8 fill value before building the call.
    Register ValReg = MI.getOperand(1).getReg();
    MI.getOperand(1).setReg(MIRBuilder.buildZExt(S16, ValReg).getReg(0));
    if (Helper.createMemLibcall(MRI, MI, LocObserver) !=
        LegalizerHelper::Legalized)
      return false;
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_FENCE:
  case TargetOpcode::G_PREFETCH:
    MI.eraseFromParent();
    return true;

  case TargetOpcode::G_DYN_STACKALLOC: {
    const Function &F = MIRBuilder.getMF().getFunction();
    F.getContext().diagnose(DiagnosticInfoUnsupported(
        F, "dynamic stack allocation (alloca/VLA) is not supported on SM83",
        MI.getDebugLoc()));
    MIRBuilder.buildConstant(MI.getOperand(0).getReg(), 0);
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_VASTART: {
    // vastart %ap -> store (frame index of the first vararg), %ap
    int FI = MIRBuilder.getMF().getInfo<Z80FunctionInfo>()->VarArgsStackIndex;
    MIRBuilder.buildStore(MIRBuilder.buildFrameIndex(P0, FI), MI.getOperand(0),
                          **MI.memoperands_begin());
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_BRJT: {
    // brjt %tbl, %idx -> brindirect (load (ptr_add %tbl, %idx * entry size))
    MachineFunction &MF = MIRBuilder.getMF();
    const MachineJumpTableInfo *MJTI = MF.getJumpTableInfo();
    unsigned EntrySize = MJTI->getEntrySize(MF.getDataLayout());
    Register Tbl = MI.getOperand(0).getReg();
    Register Idx = MI.getOperand(2).getReg();

    auto Shift = MIRBuilder.buildConstant(S8, Log2_32(EntrySize));
    auto Offset = MIRBuilder.buildShl(MRI.getType(Idx), Idx, Shift);
    auto Addr = MIRBuilder.buildPtrAdd(P0, Tbl, Offset);
    MachineMemOperand *MMO = MF.getMachineMemOperand(
        MachinePointerInfo::getJumpTable(MF), MachineMemOperand::MOLoad,
        EntrySize, Align(MJTI->getEntryAlignment(MF.getDataLayout())));
    auto Target = MIRBuilder.buildLoad(P0, Addr, *MMO);
    MIRBuilder.buildBrIndirect(Target.getReg(0));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_EXTRACT_VECTOR_ELT:
  case TargetOpcode::G_INSERT_VECTOR_ELT: {
    bool IsInsert = MI.getOpcode() == TargetOpcode::G_INSERT_VECTOR_ELT;
    auto [Dst, SrcVec] = MI.getFirst2Regs();
    Register Idx = MI.getOperand(IsInsert ? 3 : 2).getReg();
    LLT VecTy = MRI.getType(SrcVec);

    // A constant index needs no stack slot.
    std::optional<APInt> CstIdx = getIConstantVRegVal(Idx, MRI);
    if (CstIdx && CstIdx->ult(VecTy.getNumElements()))
      return Helper.lowerExtractInsertVectorElt(MI) ==
             LegalizerHelper::Legalized;

    // Store the vector to a byte-aligned stack slot.
    MachinePointerInfo PtrInfo;
    auto Slot = Helper.createStackTemporary(
        TypeSize::getFixed(VecTy.getSizeInBytes()), Align(1), PtrInfo);
    MIRBuilder.buildStore(SrcVec, Slot, PtrInfo, Align(1));

    // Keep an index past the end inside the slot.
    auto Last = MIRBuilder.buildConstant(S16, VecTy.getNumElements() - 1);
    auto Idx16 =
        MIRBuilder.buildUMin(S16, MIRBuilder.buildZExtOrTrunc(S16, Idx), Last);

    // Element %i is at slot + %i * element size.
    unsigned EltBytes = VecTy.getElementType().getSizeInBytes();
    auto Off =
        isPowerOf2_32(EltBytes)
            ? MIRBuilder.buildShl(
                  S16, Idx16, MIRBuilder.buildConstant(S8, Log2_32(EltBytes)))
            : MIRBuilder.buildMul(S16, Idx16,
                                  MIRBuilder.buildConstant(S16, EltBytes));
    auto Addr = MIRBuilder.buildPtrAdd(P0, Slot, Off);

    if (IsInsert) {
      // Store the element, then reload the whole vector.
      MIRBuilder.buildStore(MI.getOperand(2), Addr, MachinePointerInfo(),
                            Align(1));
      MIRBuilder.buildLoad(Dst, Slot, PtrInfo, Align(1));
    } else {
      MIRBuilder.buildLoad(Dst, Addr, MachinePointerInfo(), Align(1));
    }
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_FCMP:
    if (MIRBuilder.getMF().getTarget().getTargetTriple().getEnvironment() !=
        Triple::SDCC)
      return false;
    return legalizeFCmpSDCC(Helper, MI, LocObserver);

  case TargetOpcode::G_FMODF: {
    // modf x -> frac = modff x, &int (modf for f64)
    auto [Frac, Int, Src] = MI.getFirst3Regs();
    LLT Ty = MRI.getType(Frac);
    LLVMContext &Ctx = MIRBuilder.getMF().getFunction().getContext();
    Type *FltTy = Ty == S64 ? Type::getDoubleTy(Ctx) : Type::getFloatTy(Ctx);
    MachinePointerInfo PtrInfo;
    auto Slot = Helper.createStackTemporary(
        TypeSize::getFixed(Ty.getSizeInBytes()), Align(1), PtrInfo);
    if (Helper.createLibcall(
            Ty == S64 ? RTLIB::MODF_F64 : RTLIB::MODF_F32, {Frac, FltTy, 0},
            {{Src, FltTy, 0}, {Slot.getReg(0), PointerType::get(Ctx, 0), 1}},
            LocObserver, &MI) != LegalizerHelper::Legalized)
      return false;
    MIRBuilder.buildLoad(Int, Slot, PtrInfo, Align(1));
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_FSINCOS: {
    // sincos x -> sin x, cos x
    auto [Sin, Cos, Src] = MI.getFirst3Regs();
    MIRBuilder.buildInstr(TargetOpcode::G_FSIN, {Sin}, {Src}, MI.getFlags());
    MIRBuilder.buildInstr(TargetOpcode::G_FCOS, {Cos}, {Src}, MI.getFlags());
    MI.eraseFromParent();
    return true;
  }

  case TargetOpcode::G_GET_ROUNDING:
    // Z80 soft-float runtimes always round to nearest.
    MIRBuilder.buildConstant(MI.getOperand(0).getReg(), 1);
    MI.eraseFromParent();
    return true;

  default:
    return false;
  }
}
