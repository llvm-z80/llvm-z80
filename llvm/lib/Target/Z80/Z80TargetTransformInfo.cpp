//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "Z80TargetTransformInfo.h"
#include "llvm/IR/PatternMatch.h"

using namespace llvm;
using namespace llvm::PatternMatch;

bool Z80TTIImpl::isLSRCostLess(const TTI::LSRCost &C1,
                               const TTI::LSRCost &C2) const {
  // More than three 16-bit IVs can cost LSR a lot in spills and reloads,
  // so add a large penalty to more than three IVs.
  unsigned C1Insns = C1.Insns + 8 * (std::max(C1.AddRecCost, 3u) - 3);
  unsigned C2Insns = C2.Insns + 8 * (std::max(C2.AddRecCost, 3u) - 3);
  // If we need to emit adds inside the loop to add up base registers, then
  // we need at least one extra temporary register.
  unsigned C1NumRegs = C1.NumRegs + (C1.NumBaseAdds != 0);
  unsigned C2NumRegs = C2.NumRegs + (C2.NumBaseAdds != 0);

  return std::tie(C1Insns, C1NumRegs, C1.AddRecCost, C1.NumIVMuls,
                  C1.NumBaseAdds, C1.ScaleCost, C1.ImmCost, C1.SetupCost) <
         std::tie(C2Insns, C2NumRegs, C2.AddRecCost, C2.NumIVMuls,
                  C2.NumBaseAdds, C2.ScaleCost, C2.ImmCost, C2.SetupCost);
}

// Return the value that provides the byte of \p V at bit \p Lo. Look through
// operations with a constant that leave the byte unchanged.
static const Value *getByteProvider(const Value *V, unsigned Lo) {
  const APInt *C;
  while (auto *Op = dyn_cast<BinaryOperator>(V)) {
    if (!match(Op->getOperand(1), m_APInt(C)))
      break;
    unsigned Width = std::min(8u, C->getBitWidth() - Lo);
    APInt Byte = C->extractBits(Width, Lo);
    bool Unchanged = false;
    switch (Op->getOpcode()) {
    case Instruction::Xor:
    case Instruction::Or:
      Unchanged = Byte.isZero();
      break;
    case Instruction::And:
      Unchanged = Byte.isAllOnes();
      break;
    case Instruction::Add:
    case Instruction::Sub:
      // A carry or borrow from a lower bit also changes the byte. So the
      // constant must be zero up to the end of the byte.
      Unchanged = C->countr_zero() >= Lo + Width;
      break;
    default:
      break;
    }
    if (!Unchanged)
      break;
    V = Op->getOperand(0);
  }
  return V;
}

// Whether \p I shares a byte with the other arm of the select using \p I.
static bool sharesByteWithOtherArm(const Instruction *I) {
  auto *Sel = I->hasOneUse() ? dyn_cast<SelectInst>(I->user_back()) : nullptr;
  if (!Sel)
    return false;
  const Value *Other =
      Sel->getTrueValue() == I ? Sel->getFalseValue() : Sel->getTrueValue();
  for (unsigned Lo = 0; Lo < I->getType()->getIntegerBitWidth(); Lo += 8)
    if (getByteProvider(I, Lo) == getByteProvider(Other, Lo))
      return true;
  return false;
}

// Whether memory may change between \p I and the select that uses it.
// CodeGenPrepare moves an operand it finds expensive to after the branch
// that replaces the select, past every instruction in between, and checks
// only that the operand is safe to speculate. A load must not move past a
// store, so it is only moved when no instruction in between writes memory.
static bool mayBeClobberedBeforeSelect(const Instruction *I) {
  auto *Sel = I->hasOneUse() ? dyn_cast<SelectInst>(I->user_back()) : nullptr;
  if (!Sel || Sel->getParent() != I->getParent())
    return true;
  for (const Instruction *J = I->getNextNode(); J != Sel; J = J->getNextNode())
    if (J->mayWriteToMemory())
      return true;
  return false;
}

bool Z80TTIImpl::isExpensiveToSpeculativelyExecute(const Instruction *I) const {
  // Keep a load before the branch if moving it could read a newer value.
  if (I->mayReadFromMemory() && mayBeClobberedBeforeSelect(I))
    return false;
  // Move integer arithmetic after the branch unless both arms share a byte.
  if (isa<BinaryOperator>(I) && I->getType()->isIntegerTy())
    return !sharesByteWithOtherArm(I);
  // Before the branch, keep compares, casts of compare results and free
  // instructions. Move the rest after the branch.
  auto IsBool = [](const Value *V) {
    return V->getType()->isIntOrIntVectorTy(1);
  };
  SmallVector<const Value *, 4> Ops(I->operand_values());
  bool Keep =
      IsBool(I) || (isa<CastInst>(I) && IsBool(I->getOperand(0))) ||
      getInstructionCost(I, Ops, TTI::TCK_SizeAndLatency) == TTI::TCC_Free;
  return !Keep;
}

bool Z80TTIImpl::areInlineCompatible(const Function *Caller,
                                     const Function *Callee) const {
  if (!BaseT::areInlineCompatible(Caller, Callee))
    return false;
  if (Callee->hasFnAttribute(Attribute::AlwaysInline) ||
      Callee->hasFnAttribute(Attribute::InlineHint))
    return true;
  // TODO: Move this limit to the inline cost model when upstream allows it.
  unsigned Limit = 10;
  if (OptLevel == CodeGenOptLevel::Aggressive && !Caller->hasOptSize())
    Limit = 100;
  return Callee->getInstructionCount() <= Limit;
}
