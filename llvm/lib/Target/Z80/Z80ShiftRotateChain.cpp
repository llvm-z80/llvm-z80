//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// Chains shifts and rotates of the same value by constant amounts.
///
/// Z80 shifts a single bit per instruction, so a shift by n takes n steps. When
/// a value is shifted by several amounts, each shift continues from the next
/// smaller shift:
///
///   %a = G_SHL %x, 3          %a = G_SHL %x, 3
///   %b = G_SHL %x, 5    ->    %b = G_SHL %a, 2
///
/// shift_immed_chain in the combiner folds such chains back into a single
/// shift, so this pass should run after the combiner.
///
/// Based on MOSShiftRotateChain from LLVM-MOS.
///
//===----------------------------------------------------------------------===//

#include "Z80.h"
#include "llvm/ADT/IndexedMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineDominators.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/Register.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/Pass.h"
#include "llvm/Support/Debug.h"
#include <optional>
#include <utility>

#define DEBUG_TYPE "z80-shift-rotate-chain"

STATISTIC(NumShiftsChained,
          "Number of shifts rewritten to chain off a shorter shift");

using namespace llvm;

namespace {

class Z80ShiftRotateChain : public MachineFunctionPass {
public:
  static char ID;

  Z80ShiftRotateChain() : MachineFunctionPass(ID) {}

protected:
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    AU.addRequired<MachineDominatorTreeWrapperPass>();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setIsSSA();
  }

  bool runOnMachineFunction(MachineFunction &MF) override;
};
} // end anonymous namespace

// Move PrevMI and the values it depends on up the dominance tree until it
// dominates MI, all the way up to base.
static void ensureDominates(MachineDominatorTree &MDT, Register Base,
                            MachineInstr &PrevMI, MachineInstr &MI) {
  if (MDT.dominates(&PrevMI, &MI))
    return;

  MachineBasicBlock *MBB =
      MDT.findNearestCommonDominator(PrevMI.getParent(), MI.getParent());
  MachineBasicBlock::iterator InsertPt =
      MBB == MI.getParent() ? MI.getIterator() : MBB->getFirstTerminator();
  if (MBB != PrevMI.getParent())
    PrevMI.setDebugLoc(DebugLoc::getDropped());
  MBB->splice(InsertPt, PrevMI.getParent(), PrevMI.getIterator());

  const MachineRegisterInfo &MRI = PrevMI.getMF()->getRegInfo();
  MachineInstr &AmountMI = *MRI.getUniqueVRegDef(PrevMI.getOperand(2).getReg());
  if (!MDT.dominates(&AmountMI, &PrevMI))
    MBB->splice(PrevMI.getIterator(), AmountMI.getParent(),
                AmountMI.getIterator());

  Register ImmBase = PrevMI.getOperand(1).getReg();
  if (ImmBase != Base)
    ensureDominates(MDT, Base, *MRI.getUniqueVRegDef(ImmBase), PrevMI);
}

bool Z80ShiftRotateChain::runOnMachineFunction(MachineFunction &MF) {
  struct ChainEntry {
    MachineInstr *MI;
    unsigned Amount;
  };
  using Chain = SmallVector<ChainEntry>;
  IndexedMap<Chain, VirtReg2IndexFunctor> Chains;

  LLVM_DEBUG(dbgs() << "\n\nChaining shifts and rotates in: " << MF.getName()
                    << "\n\n");

  const MachineRegisterInfo &MRI = MF.getRegInfo();
  MachineDominatorTree &MDT =
      getAnalysis<MachineDominatorTreeWrapperPass>().getDomTree();

  Chains.resize(MRI.getNumVirtRegs());
  for (unsigned I = 0, E = MRI.getNumVirtRegs(); I != E; ++I) {
    MachineInstr *MI = MRI.getUniqueVRegDef(Register::index2VirtReg(I));
    if (!MI || !MDT.isReachableFromEntry(MI->getParent()))
      continue;

    switch (MI->getOpcode()) {
    case TargetOpcode::G_SHL:
    case TargetOpcode::G_ASHR:
    case TargetOpcode::G_LSHR:
    case TargetOpcode::G_ROTL:
    case TargetOpcode::G_ROTR:
      break;
    default:
      continue;
    }

    std::optional<APInt> Amount =
        getIConstantVRegVal(MI->getOperand(2).getReg(), MRI);
    if (!Amount)
      continue;
    Chains[MI->getOperand(1).getReg()].push_back(
        {MI, unsigned(Amount->getZExtValue())});
  }

  bool Changed = false;
  for (unsigned I = 0, E = MRI.getNumVirtRegs(); I != E; ++I) {
    Register Base = Register::index2VirtReg(I);
    Chain &C = Chains[Base];
    if (C.empty())
      continue;

    llvm::sort(C, [](const ChainEntry &A, const ChainEntry &B) {
      return std::pair(A.MI->getOpcode(), A.Amount) <
             std::pair(B.MI->getOpcode(), B.Amount);
    });

    LLVM_DEBUG({
      const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
      dbgs() << "Creating chain for " << printReg(Base) << ":\n";
      for (const ChainEntry &Entry : C)
        dbgs() << printReg(Entry.MI->getOperand(0).getReg())
               << " := " << TII.getName(Entry.MI->getOpcode()) << ' '
               << Entry.Amount << '\n';
      dbgs() << '\n';
    });

    for (unsigned J = 1, JE = C.size(); J != JE; ++J) {
      MachineInstr &PrevMI = *C[J - 1].MI;
      MachineInstr &MI = *C[J].MI;
      unsigned PrevAmount = C[J - 1].Amount;
      unsigned Amount = C[J].Amount;
      if (MI.getOpcode() != PrevMI.getOpcode() ||
          (Amount / 8 != PrevAmount / 8 &&
           (Amount % 8 == 0 || Amount % 8 != PrevAmount % 8)))
        continue;

      ensureDominates(MDT, Base, PrevMI, MI);

      ++NumShiftsChained;
      Changed = true;
      MI.getOperand(1).setReg(PrevMI.getOperand(0).getReg());
      MachineIRBuilder B(MI);
      MI.getOperand(2).setReg(
          B.buildConstant(MRI.getType(MI.getOperand(0).getReg()),
                          Amount - PrevAmount)
              .getReg(0));
    }
  }
  return Changed;
}

char Z80ShiftRotateChain::ID = 0;

INITIALIZE_PASS(Z80ShiftRotateChain, DEBUG_TYPE, "Z80 Shift/Rotate Chaining",
                false, false)

FunctionPass *llvm::createZ80ShiftRotateChainPass() {
  return new Z80ShiftRotateChain();
}
