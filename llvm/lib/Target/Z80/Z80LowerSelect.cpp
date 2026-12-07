//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Lowers each G_SELECT to a branch and a G_PHI, since Z80 targets have no
/// conditional move.
///
///   HeadMBB:  G_BRCOND %cond, SinkMBB
///   FalseMBB: G_BR SinkMBB
///   SinkMBB:  %r = G_PHI [%t, HeadMBB], [%f, FalseMBB]
///
/// A compare that feeds a G_BRCOND in SinkMBB moves next to that G_BRCOND,
/// so that instruction selection can fuse the compare and the jump.
///
/// Based on MOSLowerSelect from LLVM-MOS.
///
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/Pass.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/Debug.h"
#include <iterator>

using namespace llvm;

#define DEBUG_TYPE "z80-lower-select"

STATISTIC(NumSelectsLowered,
          "Number of G_SELECT instructions lowered to branches");

namespace {

class Z80LowerSelect : public MachineFunctionPass {
public:
  static char ID;

  Z80LowerSelect() : MachineFunctionPass(ID) {}

protected:
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setIsSSA().setLegalized();
  }

  MachineFunctionProperties getClearedProperties() const override {
    return MachineFunctionProperties().setNoPHIs();
  }

  bool runOnMachineFunction(MachineFunction &MF) override;

private:
  void lowerSelect(GSelect &MI);
};
} // end anonymous namespace

bool Z80LowerSelect::runOnMachineFunction(MachineFunction &MF) {
  LLVM_DEBUG(dbgs() << "\n\nHandling G_SELECTs in: " << MF.getName() << "\n\n");

  SmallVector<GSelect *> Selects;
  for (MachineBasicBlock &MBB : reverse(MF))
    for (MachineInstr &MI : reverse(MBB))
      if (auto *S = dyn_cast<GSelect>(&MI))
        Selects.push_back(S);

  for (GSelect *S : Selects) {
    LLVM_DEBUG(dbgs() << "Lowering: " << *S);
    lowerSelect(*S);
  }
  NumSelectsLowered += Selects.size();
  return !Selects.empty();
}

void Z80LowerSelect::lowerSelect(GSelect &MI) {
  MachineIRBuilder Builder(MI);
  MachineBasicBlock &HeadMBB = Builder.getMBB();
  MachineFunction &MF = Builder.getMF();
  MachineFunction::iterator InsertPt = std::next(HeadMBB.getIterator());

  MachineBasicBlock *FalseMBB =
      MF.CreateMachineBasicBlock(HeadMBB.getBasicBlock());
  MachineBasicBlock *SinkMBB =
      MF.CreateMachineBasicBlock(HeadMBB.getBasicBlock());
  MF.insert(InsertPt, FalseMBB);
  MF.insert(InsertPt, SinkMBB);

  // Move everything after the G_SELECT to SinkMBB.
  SinkMBB->splice(SinkMBB->begin(), &HeadMBB, std::next(MI.getIterator()),
                  HeadMBB.end());
  SinkMBB->transferSuccessorsAndUpdatePHIs(&HeadMBB);

  // HeadMBB: branch to SinkMBB if true, fallthrough to FalseMBB.
  HeadMBB.addSuccessor(SinkMBB);
  HeadMBB.addSuccessor(FalseMBB);
  Builder.buildBrCond(MI.getCondReg(), *SinkMBB);
  Builder.buildBr(*FalseMBB);

  // FalseMBB: unconditional branch to SinkMBB.
  FalseMBB->addSuccessor(SinkMBB);
  Builder.setInsertPt(*FalseMBB, FalseMBB->end());
  Builder.buildBr(*SinkMBB);

  // SinkMBB: PHI selects the result.
  Builder.setInsertPt(*SinkMBB, SinkMBB->begin());
  Builder.buildInstr(TargetOpcode::G_PHI)
      .addDef(MI.getReg(0))
      .addUse(MI.getTrueReg())
      .addMBB(&HeadMBB)
      .addUse(MI.getFalseReg())
      .addMBB(FalseMBB);

  MI.eraseFromParent();

  MachineBasicBlock::iterator Br = SinkMBB->getFirstTerminator();
  if (Br == SinkMBB->end() || Br->getOpcode() != TargetOpcode::G_BRCOND)
    return;

  MachineRegisterInfo &MRI = MF.getRegInfo();
  Register CondReg = Br->getOperand(0).getReg();
  MachineInstr *CondDef = MRI.getVRegDef(CondReg);
  if (!CondDef || !MRI.hasOneNonDBGUse(CondReg))
    return;

  // Look through G_FREEZE (semantically a no-op for codegen).
  MachineInstr *CmpDef = CondDef;
  if (CondDef->getOpcode() == TargetOpcode::G_FREEZE) {
    Register SrcReg = CondDef->getOperand(1).getReg();
    CmpDef = MRI.getVRegDef(SrcReg);
    if (!CmpDef || !MRI.hasOneNonDBGUse(SrcReg))
      return;
  }

  unsigned Opc = CmpDef->getOpcode();
  if ((Opc != TargetOpcode::G_ICMP && Opc != Z80::G_Z80_ICMP32 &&
       Opc != Z80::G_Z80_ICMP64) ||
      CmpDef->getParent() == SinkMBB)
    return;

  // Move the comparison (and G_FREEZE if present) directly before G_BRCOND.
  if (CondDef != CmpDef && CondDef->getParent() != SinkMBB)
    CondDef->moveBefore(&*Br);
  CmpDef->moveBefore(CondDef == CmpDef ? &*Br : CondDef);
}

char Z80LowerSelect::ID = 0;

INITIALIZE_PASS(Z80LowerSelect, DEBUG_TYPE, "Z80 Select Lowering", false, false)

FunctionPass *llvm::createZ80LowerSelectPass() { return new Z80LowerSelect(); }
