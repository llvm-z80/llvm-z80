//===-- Z80PushPopSpills.cpp - Spill to the stack with PUSH and POP -------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Replaces 16-bit spill slots used in stack order with SPILL_PUSH and
// SPILL_POP.
//
// This replacement makes spills smaller and faster. A 16-bit spill and reload
// through SP or IX take 12 to 14 bytes. PUSH and POP take 2 bytes.
//
//===----------------------------------------------------------------------===//

#include "Z80PushPopSpills.h"
#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/LiveStacks.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/SlotIndexes.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "z80-push-pop-spills"

STATISTIC(NumSlots, "Number of spill slots replaced with PUSH and POP");
STATISTIC(NumKeptReloads, "Number of reloads that pop and push again");

static cl::opt<bool>
    EnablePushPopSpills("z80-enable-push-pop-spills", cl::init(true),
                        cl::Hidden,
                        cl::desc("Spill to the stack with PUSH and POP"));

namespace {

class Z80PushPopSpills : public MachineFunctionPass {
public:
  static char ID;

  Z80PushPopSpills() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override { return "Z80 PUSH/POP Spills"; }

  bool runOnMachineFunction(MachineFunction &MF) override;

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    AU.addPreserved<LiveStacksWrapperLegacy>();
    AU.addPreserved<SlotIndexesWrapperPass>();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

private:
  using SlotSet = DenseSet<int>;

  const TargetInstrInfo *TII = nullptr;
  const TargetRegisterInfo *TRI = nullptr;
  MachineFrameInfo *MFI = nullptr;
  SlotIndexes *SI = nullptr;
  SmallVector<BitVector, 8> LiveOuts;

  void moveBefore(MachineBasicBlock &MBB, MachineBasicBlock::iterator Pt,
                  MachineInstr &MI);

  void collectCandidates(MachineFunction &MF, SlotSet &Cands);
  void orderSpills(MachineBasicBlock &MBB, const SlotSet &Cands);
  bool matchStackOrder(MachineFunction &MF, const SlotSet &Cands,
                       SlotSet &Failed);
  bool matchStackOrder(MachineBasicBlock &MBB, const SlotSet &Cands,
                       ArrayRef<int> EntrySlots,
                       SmallVectorImpl<int> &ExitSlots, SlotSet &Failed);
  void rewrite(MachineBasicBlock &MBB, const SlotSet &Cands);
};

} // end anonymous namespace

char Z80PushPopSpills::ID = 0;

INITIALIZE_PASS(Z80PushPopSpills, DEBUG_TYPE, "Z80 PUSH/POP Spills", false,
                false)

MachineFunctionPass *llvm::createZ80PushPopSpillsPass() {
  return new Z80PushPopSpills();
}

static bool isSpill(const MachineInstr &MI) {
  unsigned Opc = MI.getOpcode();
  return (Opc == Z80::SPILL_GR16 || Opc == Z80::SPILL_ANY16) &&
         MI.getOperand(1).isFI();
}

static bool isReload(const MachineInstr &MI) {
  unsigned Opc = MI.getOpcode();
  return (Opc == Z80::RELOAD_GR16 || Opc == Z80::RELOAD_ANY16) &&
         MI.getOperand(1).isFI();
}

static Register accessReg(const MachineInstr &MI) {
  return MI.getOperand(0).getReg();
}

static int accessSlot(const MachineInstr &MI) {
  return MI.getOperand(1).getIndex();
}

/// Number of reloads of each slot in \p Cands within \p MBB.
static DenseMap<int, unsigned> countReloads(const MachineBasicBlock &MBB,
                                            const DenseSet<int> &Cands) {
  DenseMap<int, unsigned> Count;
  for (const MachineInstr &MI : MBB)
    if (isReload(MI) && Cands.count(accessSlot(MI)))
      ++Count[accessSlot(MI)];
  return Count;
}

/// Whether \p MI spills or reloads a whole slot.
static bool isPlainAccess(const MachineInstr &MI) {
  return (isSpill(MI) || isReload(MI)) && MI.getOperand(2).getImm() == 0;
}

void Z80PushPopSpills::collectCandidates(MachineFunction &MF, SlotSet &Cands) {
  unsigned NumObjects = MFI->getObjectIndexEnd();
  unsigned NumBlocks = MF.getNumBlockIDs();
  BitVector SeenSpills(NumObjects);
  BitVector LiveAfterSpill(NumObjects);
  BitVector Rejected(NumObjects);
  SmallVector<BitVector, 8> Spilled(NumBlocks, BitVector(NumObjects));
  SmallVector<BitVector, 8> LiveIns(NumBlocks, BitVector(NumObjects));
  LiveOuts.assign(NumBlocks, BitVector(NumObjects));

  for (MachineBasicBlock &MBB : MF) {
    unsigned N = MBB.getNumber();
    for (MachineInstr &MI : MBB) {
      // A debug value in a replaced slot is dropped after the rewrite.
      if (MI.isDebugInstr())
        continue;
      for (const MachineOperand &MO : MI.operands()) {
        if (!MO.isFI())
          continue;
        int FI = MO.getIndex();
        if (FI < 0 || !MFI->isSpillSlotObjectIndex(FI))
          continue;
        if (!isPlainAccess(MI)) {
          Rejected.set(FI);
        } else if (isSpill(MI)) {
          if (SeenSpills.test(FI))
            Rejected.set(FI);
          SeenSpills.set(FI);
          Spilled[N].set(FI);
        } else if (Spilled[N].test(FI)) {
          LiveAfterSpill.set(FI);
        } else {
          LiveIns[N].set(FI);
        }
      }
    }
  }

  for (bool Changed = true; Changed;) {
    Changed = false;
    for (MachineBasicBlock *MBB : post_order(&MF)) {
      unsigned N = MBB->getNumber();
      for (MachineBasicBlock *Succ : MBB->successors())
        LiveOuts[N] |= LiveIns[Succ->getNumber()];
      BitVector LiveIn = LiveOuts[N];
      LiveIn.reset(Spilled[N]);
      if (!LiveIn.subsetOf(LiveIns[N])) {
        LiveIns[N] |= LiveIn;
        Changed = true;
      }
    }
  }

  // The spill must precede every reload on every path.
  Rejected |= LiveIns[MF.front().getNumber()];
  for (MachineBasicBlock *MBB : post_order(&MF)) {
    unsigned N = MBB->getNumber();
    BitVector SpilledLiveOut = Spilled[N];
    SpilledLiveOut &= LiveOuts[N];
    LiveAfterSpill |= SpilledLiveOut;
    // A slot dead on entry to one successor would need a pop on that edge.
    for (MachineBasicBlock *Succ : MBB->successors()) {
      BitVector Dead = LiveOuts[N];
      Dead.reset(LiveIns[Succ->getNumber()]);
      Rejected |= Dead;
    }
  }

  LiveAfterSpill.reset(Rejected);
  for (unsigned FI : LiveAfterSpill.set_bits())
    Cands.insert(FI);
}

void Z80PushPopSpills::orderSpills(MachineBasicBlock &MBB,
                                   const SlotSet &Cands) {
  DenseMap<int, unsigned> LastReload;
  unsigned Pos = 0;
  for (MachineInstr &MI : MBB) {
    ++Pos;
    if (isReload(MI))
      LastReload[accessSlot(MI)] = Pos;
  }

  SmallVector<MachineInstr *, 8> Run;
  auto Flush = [&](MachineBasicBlock::iterator InsertPt) {
    if (Run.size() > 1) {
      SmallVector<MachineInstr *, 8> Sorted(Run);
      llvm::stable_sort(Sorted, [&](MachineInstr *A, MachineInstr *B) {
        return LastReload.lookup(accessSlot(*A)) >
               LastReload.lookup(accessSlot(*B));
      });
      // Two spills of one register: the kill moves to the later spill.
      SmallVector<Register, 4> Killed;
      for (MachineInstr *MI : Run) {
        MachineOperand &Src = MI->getOperand(0);
        if (Src.isKill()) {
          Killed.push_back(Src.getReg());
          Src.setIsKill(false);
        }
      }
      // A debug value in the run may name the slot of a later spill. The debug
      // values go after the spills.
      SmallVector<MachineInstr *, 4> Debug;
      for (MachineInstr &MI :
           make_range(MachineBasicBlock::iterator(Run.front()), InsertPt))
        if (MI.isDebugInstr())
          Debug.push_back(&MI);
      for (MachineInstr *MI : Sorted)
        moveBefore(MBB, InsertPt, *MI);
      for (MachineInstr *MI : Debug)
        moveBefore(MBB, InsertPt, *MI);
      for (Register Reg : Killed)
        for (MachineInstr *MI : llvm::reverse(Sorted))
          if (accessReg(*MI) == Reg) {
            MI->getOperand(0).setIsKill(true);
            break;
          }
    }
    Run.clear();
  };

  for (auto I = MBB.begin(), E = MBB.end(); I != E;) {
    MachineInstr &MI = *I++;
    if (MI.isDebugInstr())
      continue;
    if (isSpill(MI) && Cands.count(accessSlot(MI))) {
      Run.push_back(&MI);
      continue;
    }
    Flush(MI.getIterator());
  }
  Flush(MBB.end());
}

/// Simulates the stack through every block in reverse post order. Each block
/// starts from the stack of a predecessor. The slots on a stack that differs
/// between predecessors go into \p Failed. Returns true if every candidate is
/// in stack order.
bool Z80PushPopSpills::matchStackOrder(MachineFunction &MF,
                                       const SlotSet &Cands, SlotSet &Failed) {
  DenseMap<const MachineBasicBlock *, SmallVector<int, 4>> EntrySlots;
  DenseMap<const MachineBasicBlock *, SmallVector<int, 4>> ExitSlots;
  ReversePostOrderTraversal<MachineFunction *> RPOT(&MF);
  for (MachineBasicBlock *MBB : RPOT) {
    SmallVector<int, 4> &EntryStack = EntrySlots[MBB];
    auto Pred = find_if(MBB->predecessors(), [&](MachineBasicBlock *P) {
      return ExitSlots.count(P);
    });
    if (Pred != MBB->pred_end())
      EntryStack = ExitSlots[*Pred];
    if (!matchStackOrder(*MBB, Cands, EntryStack, ExitSlots[MBB], Failed))
      return false;
  }

  for (MachineBasicBlock *MBB : RPOT) {
    const SmallVector<int, 4> &EntryStack = EntrySlots.find(MBB)->second;
    for (MachineBasicBlock *Pred : MBB->predecessors()) {
      auto It = ExitSlots.find(Pred);
      if (It != ExitSlots.end() && It->second != EntryStack)
        Failed.insert(EntryStack.begin(), EntryStack.end());
    }
  }
  return Failed.empty();
}

/// Simulates the stack through \p MBB from \p EntrySlots and reorders adjacent
/// reloads to match the stack. Slots that are not in stack order go into
/// \p Failed. \p ExitSlots gets the slots left on the stack. Returns true if
/// every candidate is in stack order.
bool Z80PushPopSpills::matchStackOrder(MachineBasicBlock &MBB,
                                       const SlotSet &Cands,
                                       ArrayRef<int> EntrySlots,
                                       SmallVectorImpl<int> &ExitSlots,
                                       SlotSet &Failed) {
  DenseMap<int, unsigned> Remaining = countReloads(MBB, Cands);
  const BitVector &LiveOut = LiveOuts[MBB.getNumber()];

  // An entry with Slot >= 0 is a candidate slot. An entry with Slot == -1 is a
  // number of bytes pushed by other instructions.
  struct Entry {
    int Slot;
    int Bytes;
  };
  SmallVector<Entry, 8> Stack;
  for (int FI : EntrySlots)
    Stack.push_back({FI, 0});

  auto FailAll = [&] {
    for (const Entry &En : Stack)
      if (En.Slot >= 0)
        Failed.insert(En.Slot);
  };
  // Fails the slots above the next Bytes bytes of other instructions. A failed
  // slot stays in the frame. Slots below these bytes stay candidates.
  auto FailAbove = [&](int Bytes) {
    for (auto It = Stack.rbegin(); It != Stack.rend() && Bytes > 0; ++It)
      if (It->Slot >= 0)
        Failed.insert(It->Slot);
      else
        Bytes -= It->Bytes;
  };
  auto AdjustOther = [&](int Delta) {
    if (Delta > 0) {
      if (!Stack.empty() && Stack.back().Slot < 0)
        Stack.back().Bytes += Delta;
      else
        Stack.push_back({-1, Delta});
      return;
    }
    for (int Need = -Delta; Need > 0;) {
      if (Stack.empty())
        return;
      Entry &Top = Stack.back();
      if (Top.Slot >= 0) {
        FailAbove(Need);
        return;
      }
      int Take = std::min(Need, Top.Bytes);
      Top.Bytes -= Take;
      Need -= Take;
      if (Top.Bytes == 0)
        Stack.pop_back();
    }
  };
  auto IsCandidateReload = [&](const MachineInstr &MI) {
    return isReload(MI) && Cands.count(accessSlot(MI));
  };
  // Bytes of stack arguments in the current call sequence.
  int ArgBytes = 0;

  for (auto I = MBB.begin(), E = MBB.end(); I != E && Failed.empty(); ++I) {
    if (I->isDebugInstr())
      continue;

    if (isSpill(*I) && Cands.count(accessSlot(*I))) {
      Stack.push_back({accessSlot(*I), 0});
      continue;
    }

    if (IsCandidateReload(*I)) {
      // Move the reload of the top slot to the front of the run of adjacent
      // reloads starting here.
      if (!Stack.empty() && Stack.back().Slot >= 0 &&
          Stack.back().Slot != accessSlot(*I)) {
        SmallVector<MachineInstr *, 4> Run;
        for (auto J = I; J != E; ++J) {
          if (J->isDebugInstr())
            continue;
          if (!IsCandidateReload(*J))
            break;
          Run.push_back(&*J);
        }
        MachineInstr *Top = nullptr;
        for (MachineInstr *MI : Run)
          if (accessSlot(*MI) == Stack.back().Slot) {
            Top = MI;
            break;
          }
        bool Disjoint = true;
        for (unsigned A = 0; A < Run.size() && Disjoint; ++A)
          for (unsigned B = A + 1; B < Run.size() && Disjoint; ++B)
            Disjoint =
                !TRI->regsOverlap(accessReg(*Run[A]), accessReg(*Run[B]));
        if (Top && Disjoint) {
          // A debug value that Top moves past would describe the reloaded
          // register. This debug value becomes undef.
          Register Def = accessReg(*Top);
          for (MachineInstr &DV :
               make_range(I, MachineBasicBlock::iterator(Top)))
            if (DV.isDebugValue() &&
                any_of(DV.debug_operands(), [&](const MachineOperand &MO) {
                  return MO.isReg() && MO.getReg().isValid() &&
                         TRI->regsOverlap(MO.getReg(), Def);
                }))
              DV.setDebugValueUndef();
          moveBefore(MBB, I, *Top);
          I = Top->getIterator();
        }
      }

      int FI = accessSlot(*I);
      if (Stack.empty() || Stack.back().Slot != FI) {
        // If the reloaded slot is not on top, a live out top slot stays on the
        // stack until the block end. So we fail the top slot.
        int TopSlot = Stack.empty() ? -1 : Stack.back().Slot;
        if (TopSlot >= 0 && LiveOut.test(TopSlot))
          Failed.insert(TopSlot);
        else
          Failed.insert(FI);
        break;
      }
      if (--Remaining[FI] == 0 && !LiveOut.test(FI))
        Stack.pop_back();
      continue;
    }

    if (TII->isFrameInstr(*I))
      ArgBytes = TII->isFrameSetup(*I) ? TII->getFrameSize(*I) : 0;
    // The callee reads the stack arguments right above the return address.
    if (I->isCall()) {
      AdjustOther(-ArgBytes);
      AdjustOther(ArgBytes);
    }

    if (int Adj = TII->getSPAdjust(*I)) {
      AdjustOther(Adj);
      continue;
    }
    // getSPAdjust counts calls and frame pseudos.
    if (!TII->isFrameInstr(*I) && !I->isCall() &&
        (I->readsRegister(Z80::SP, TRI) || I->modifiesRegister(Z80::SP, TRI)))
      FailAll();
  }

  if (!Failed.empty())
    return false;
  if (any_of(Stack, [](const Entry &En) { return En.Slot < 0; })) {
    FailAll();
    return Failed.empty();
  }
  for (const Entry &En : Stack)
    ExitSlots.push_back(En.Slot);
  return true;
}

// Move MI before Pt. The slot indexes follow the move.
void Z80PushPopSpills::moveBefore(MachineBasicBlock &MBB,
                                  MachineBasicBlock::iterator Pt,
                                  MachineInstr &MI) {
  if (SI && !MI.isDebugInstr())
    SI->removeMachineInstrFromMaps(MI);
  MBB.splice(Pt, &MBB, MI.getIterator());
  if (SI && !MI.isDebugInstr())
    SI->insertMachineInstrInMaps(MI);
}

void Z80PushPopSpills::rewrite(MachineBasicBlock &MBB, const SlotSet &Cands) {
  DenseMap<int, unsigned> Remaining = countReloads(MBB, Cands);
  const BitVector &LiveOut = LiveOuts[MBB.getNumber()];

  for (MachineInstr &MI : llvm::make_early_inc_range(MBB)) {
    if (!(isSpill(MI) || isReload(MI)) || !Cands.count(accessSlot(MI)))
      continue;
    const MachineOperand &RegOp = MI.getOperand(0);
    Register Reg = RegOp.getReg();
    const DebugLoc &DL = MI.getDebugLoc();
    SmallVector<MachineInstr *, 2> Added;
    if (isSpill(MI)) {
      Added.push_back(BuildMI(MBB, MI, DL, TII->get(Z80::SPILL_PUSH))
                          .addReg(Reg, getKillRegState(RegOp.isKill()) |
                                           getUndefRegState(RegOp.isUndef())));
    } else {
      bool Last =
          --Remaining[accessSlot(MI)] == 0 && !LiveOut.test(accessSlot(MI));
      // A reload pushes the register again unless the slot dies after the
      // reload.
      Added.push_back(
          BuildMI(MBB, MI, DL, TII->get(Z80::SPILL_POP))
              .addReg(Reg, RegState::Define |
                               getDeadRegState(Last && RegOp.isDead())));
      if (!Last) {
        Added.push_back(
            BuildMI(MBB, MI, DL, TII->get(Z80::SPILL_PUSH)).addReg(Reg));
        ++NumKeptReloads;
      }
    }
    // The new instructions take indexes while MI still has one after them.
    if (SI) {
      for (MachineInstr *New : Added)
        SI->insertMachineInstrInMaps(*New);
      SI->removeMachineInstrFromMaps(MI);
    }
    MI.eraseFromParent();
  }
}

bool Z80PushPopSpills::runOnMachineFunction(MachineFunction &MF) {
  if (!EnablePushPopSpills || skipFunction(MF.getFunction()))
    return false;

  // longjmp restores SP but not the bytes popped since setjmp.
  // TODO: Check MF.exposesReturnsTwice() once GlobalISel sets this flag.
  if (MF.getFunction().callsFunctionThatReturnsTwice())
    return false;

  TII = MF.getSubtarget().getInstrInfo();
  TRI = MF.getSubtarget().getRegisterInfo();
  MFI = &MF.getFrameInfo();
  auto *SIWrapper = getAnalysisIfAvailable<SlotIndexesWrapperPass>();
  SI = SIWrapper ? &SIWrapper->getSI() : nullptr;

  SlotSet Cands;
  collectCandidates(MF, Cands);
  if (Cands.empty())
    return false;

  for (MachineBasicBlock &MBB : MF)
    orderSpills(MBB, Cands);
  // Each failed round drops at least one slot.
  for (SlotSet Failed; !Cands.empty() && !matchStackOrder(MF, Cands, Failed);
       Failed.clear())
    for (int FI : Failed)
      Cands.erase(FI);
  if (Cands.empty())
    return false;

  for (MachineBasicBlock &MBB : MF)
    rewrite(MBB, Cands);
  for (int FI : Cands)
    MFI->RemoveStackObject(FI);
  NumSlots += Cands.size();

  // Debug values in replaced slots lose the location.
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB) {
      if (!MI.isDebugValue())
        continue;
      for (MachineOperand &MO : MI.debug_operands()) {
        if (!MO.isFI() || !MFI->isDeadObjectIndex(MO.getIndex()))
          continue;
        MO.ChangeToRegister(Register(), /*isDef=*/false);
        if (MI.isNonListDebugValue() && MI.getDebugOffset().isImm())
          MI.getDebugOffset().ChangeToRegister(Register(), /*isDef=*/false);
      }
    }
  return true;
}
