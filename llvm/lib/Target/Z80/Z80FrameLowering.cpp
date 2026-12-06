//===-- Z80FrameLowering.cpp - Z80 Frame Information ----------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Z80 implementation of TargetFrameLowering class.
//
// The Z80 stack grows downward. The stack pointer (SP) points to the last
// used stack location. PUSH decrements SP first, then stores. POP loads
// first, then increments SP.
//
//===----------------------------------------------------------------------===//

#include "Z80FrameLowering.h"

#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/SmallSet.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "Z80.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80OpcodeUtils.h"
#include "Z80RegisterInfo.h"
#include "Z80Subtarget.h"
#include "Z80TargetMachine.h"

#include "llvm/CodeGen/LiveRegUnits.h"
#include "llvm/CodeGen/MachineBasicBlock.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/Support/ErrorHandling.h"

#define DEBUG_TYPE "z80-framelowering"

using namespace llvm;

Z80FrameLowering::Z80FrameLowering()
    : TargetFrameLowering(StackGrowsDown, /*StackAlignment=*/Align(1),
                          /*LocalAreaOffset=*/-2) {}

/// PUSH AF moves SP by two. The bytes it writes become frame space that the
/// locals overwrite, so what it reads out of AF never reaches anything.
static void emitStackAllocPush(MachineBasicBlock &MBB,
                               MachineBasicBlock::iterator I,
                               const DebugLoc &DL, const TargetInstrInfo &TII) {
  MachineInstrBuilder MIB = BuildMI(MBB, I, DL, TII.get(Z80::PUSH_AF));
  for (MachineOperand &MO : MIB->operands())
    if (MO.isReg() && MO.isUse())
      MO.setIsUndef();
}

bool Z80FrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const auto &STI = MF.getSubtarget<Z80Subtarget>();

  // SM83 has no IX register — always use SP-relative addressing.
  if (STI.isSM83())
    return false;

  // A static frame leaves nothing for a frame pointer to point at; this
  // outranks the frame-pointer-elimination default, which exists for the
  // sake of the stack frames this function does not have.
  if (usesStaticFrame(MF))
    return false;

  const MachineFrameInfo &MFI = MF.getFrameInfo();
  // Use IX as frame pointer when:
  // - Frame pointer elimination is disabled (-O0 or -fno-omit-frame-pointer)
  // - Variable-sized allocas require a stable base register
  // - Frame address is explicitly taken (e.g., varargs)
  // Otherwise, IX is freed for register allocation and stack access
  // uses SP-relative addressing (LD HL,offset; ADD HL,SP).
  return MF.getTarget().Options.DisableFramePointerElim(MF) ||
         MFI.hasVarSizedObjects() || MFI.isFrameAddressTaken();
}

bool Z80FrameLowering::usesStaticFrame(const MachineFunction &MF) const {
  // The attribute records that the whole-module analysis proved at most one
  // live activation, but the machinery that resolves the placeholder operands
  // only runs behind the target machine's gate, so an attribute arriving in
  // the input IR while the gate is off must lower as an ordinary stack frame.
  // A variable-sized object needs SP movement regardless, and a taken frame
  // address is defined in terms of the stack.
  return static_cast<const Z80TargetMachine &>(MF.getTarget())
             .useStaticFrames() &&
         MF.getSubtarget<Z80Subtarget>().staticFrame() &&
         MF.getFunction().hasFnAttribute("nonreentrant") &&
         !MF.getFunction().hasOptNone() &&
         !MF.getFrameInfo().hasVarSizedObjects() &&
         !MF.getFrameInfo().isFrameAddressTaken();
}

uint64_t Z80FrameLowering::staticFrameSize(const MachineFrameInfo &MFI) const {
  uint64_t Size = 0;
  for (int I = 0, E = MFI.getObjectIndexEnd(); I != E; ++I)
    if (MFI.getStackID(I) == TargetStackID::NoAlloc &&
        !MFI.isDeadObjectIndex(I))
      Size += MFI.getObjectSize(I);
  return Size;
}

// Count the frame accesses that pay an extra byte when their slot moves to a
// static address: those that materialize the whole slot address in HL, which
// on SM83 is `ld hl,nn` (three bytes) against the stack's `ldhl sp,e` (two).
// A wide slot always takes that path; an eight-bit slot reached through the
// accumulator's direct load/store does not, so only wide slots are counted.
// A debug value naming a slot accesses nothing.
static unsigned countWideFrameAccesses(const MachineFunction &MF) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  unsigned N = 0;
  for (const MachineBasicBlock &MBB : MF)
    for (const MachineInstr &MI :
         instructionsWithoutDebug(MBB.begin(), MBB.end()))
      for (const MachineOperand &MO : MI.operands()) {
        if (!MO.isFI())
          continue;
        int Idx = MO.getIndex();
        if (Idx >= 0 && !MFI.isFixedObjectIndex(Idx) &&
            MFI.getObjectSize(Idx) > 1)
          ++N;
      }
  return N;
}

/// Whether an instruction other than debug info accesses a fixed stack object.
static bool accessesFixedObject(const MachineFunction &MF) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return llvm::any_of(MF, [&](const MachineBasicBlock &MBB) {
    return llvm::any_of(MBB, [&](const MachineInstr &MI) {
      return !MI.isDebugInstr() &&
             llvm::any_of(MI.operands(), [&](const MachineOperand &MO) {
               return MO.isFI() && MFI.isFixedObjectIndex(MO.getIndex());
             });
    });
  });
}

void Z80FrameLowering::processFunctionBeforeFrameFinalized(
    MachineFunction &MF, RegScavenger *RS) const {
  // Move the locals of a provably non-reentrant function out of the stack: the
  // objects get function-local offsets here, and the module-wide layout pass
  // later turns them into absolute addresses. Fixed objects (incoming stack
  // arguments) stay where the caller pushed them.
  if (usesStaticFrame(MF)) {
    MachineFrameInfo &StaticMFI = MF.getFrameInfo();

    // On SM83 the slots move to the static frame by two rules:
    // 1. An eight-bit slot always moves. A static access is never worse.
    // 2. The wide slots move only while the extra byte of each wide access
    //    adds up to no more than the stack pointer adjustment.
    bool KeepWideOnStack = false;
    if (MF.getSubtarget<Z80Subtarget>().isSM83()) {
      const unsigned PrologueBytes = 4;
      KeepWideOnStack = countWideFrameAccesses(MF) > PrologueBytes;
    }

    // Callee-saved registers are saved by pushes; their slots have to stay
    // where the pushes put them.
    SmallSet<int, 8> CSRSlots;
    for (const CalleeSavedInfo &CS : StaticMFI.getCalleeSavedInfo())
      if (!CS.isSpilledToReg())
        CSRSlots.insert(CS.getFrameIdx());
    int64_t Offset = 0;
    for (int I = 0, E = StaticMFI.getObjectIndexEnd(); I != E; ++I) {
      if (StaticMFI.isDeadObjectIndex(I) ||
          StaticMFI.isVariableSizedObjectIndex(I) ||
          StaticMFI.getStackID(I) != TargetStackID::Default ||
          CSRSlots.count(I))
        continue;
      if (KeepWideOnStack && StaticMFI.getObjectSize(I) > 1)
        continue;
      StaticMFI.setStackID(I, TargetStackID::NoAlloc);
      StaticMFI.setObjectOffset(I, Offset);
      Offset += StaticMFI.getObjectSize(I);
    }
  }

  // SP is at an arbitrary address when a function is entered and SM83's
  // SP-relative addressing rules out realigning it, so an alignment above
  // the byte-aligned stack cannot be honored. Anything that genuinely needs
  // one (an OAM DMA source buffer, say) silently receives an arbitrary
  // address today, so refuse loudly instead: the linker can place a static
  // object at any alignment.
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  Align Requested = getStackAlign();
  for (int I = MFI.getObjectIndexBegin(), E = MFI.getObjectIndexEnd(); I != E;
       ++I) {
    if (MFI.isDeadObjectIndex(I))
      continue;
    Requested = std::max(Requested, MFI.getObjectAlign(I));
  }
  if (Requested > getStackAlign()) {
    const Function &F = MF.getFunction();
    F.getContext().diagnose(DiagnosticInfoUnsupported(
        F,
        "an over-aligned stack object (alignment " + Twine(Requested.value()) +
            ", but the stack is byte-aligned); use a static object for "
            "aligned data",
        F.getSubprogram()));
  }

  MF.getInfo<Z80FunctionInfo>()->AccessesFixedObject = accessesFixedObject(MF);
}

void Z80FrameLowering::processFunctionBeforeFrameIndicesReplaced(
    MachineFunction &MF, RegScavenger *RS) const {
  auto *FuncInfo = MF.getInfo<Z80FunctionInfo>();
  FuncInfo->HasSpillPush = llvm::any_of(MF, [](const MachineBasicBlock &MBB) {
    return llvm::any_of(MBB, [](const MachineInstr &MI) {
      return MI.getOpcode() == Z80::SPILL_PUSH;
    });
  });

  // Record the SPILL_PUSH bytes on the stack at each block entry.
  if (FuncInfo->HasSpillPush) {
    unsigned NumBlocks = MF.getNumBlockIDs();
    DenseMap<const MachineBasicBlock *, int> &Incoming =
        FuncInfo->SpillPushDepthOnEntry;
    Incoming.clear();
    SmallVector<int, 8> Outgoing(NumBlocks, 0);
    BitVector Processed(NumBlocks);
    SmallVector<MachineBasicBlock *, 4> Stack;
    Stack.push_back(&MF.front());
    do {
      MachineBasicBlock *Current = Stack.pop_back_val();
      unsigned N = Current->getNumber();
      Outgoing[N] = Incoming.lookup(Current);
      for (const MachineInstr &MI : *Current) {
        if (MI.getOpcode() == Z80::SPILL_PUSH)
          Outgoing[N] += 2;
        else if (MI.getOpcode() == Z80::SPILL_POP)
          Outgoing[N] -= 2;
      }
      Processed.set(N);
      for (MachineBasicBlock *Succ : Current->successors()) {
        if (!Processed.test(Succ->getNumber())) {
          Incoming[Succ] = Outgoing[N];
          Stack.push_back(Succ);
        }
      }
    } while (!Stack.empty());

#ifndef NDEBUG
    for (MachineBasicBlock &MBB : MF) {
      unsigned N = MBB.getNumber();
      if (!Processed.test(N))
        continue;
      assert((!MBB.isReturnBlock() || Outgoing[N] == 0) &&
             "A return block ends with SPILL_PUSH bytes on the stack");
      for (MachineBasicBlock *Succ : MBB.successors())
        assert(Incoming.lookup(Succ) == Outgoing[N] &&
               "SPILL_PUSH depth on entry differs between predecessors");
    }
#endif
  }

  // IX does not move with SPILL_PUSH.
  if (!FuncInfo->HasSpillPush || hasFP(MF))
    return;

  const Z80InstrInfo &TII = *MF.getSubtarget<Z80Subtarget>().getInstrInfo();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB) {
      if (!MI.isDebugValue())
        continue;
      for (MachineOperand &MO : MI.debug_operands()) {
        if (!MO.isFI() ||
            MFI.getStackID(MO.getIndex()) != TargetStackID::Default)
          continue;
        int Depth = TII.getSpillPushDepth(MI);
        if (Depth == 0)
          continue;
        // PEI only prepends SP and the frame offset to the indirect form.
        // PEI rewrites the other forms further. Those forms lose the location
        // instead.
        if (MI.isNonListDebugValue() && MI.getDebugOffset().isImm() &&
            !MI.getDebugExpression()->isImplicit()) {
          MI.getDebugExpressionOp().setMetadata(DIExpression::prepend(
              MI.getDebugExpression(), DIExpression::ApplyOffset, Depth));
          continue;
        }
        MO.ChangeToRegister(Register(), /*isDef=*/false);
        if (MI.isNonListDebugValue())
          MI.getDebugOffset().ChangeToRegister(Register(), /*isDef=*/false);
      }
    }
}

bool Z80FrameLowering::hasReservedCallFrame(const MachineFunction &MF) const {
  // Z80 uses PUSH to pass stack arguments, so the call frame is not
  // preallocated. Return false so ADJCALLSTACKDOWN/UP are preserved
  // for expansion in eliminateCallFramePseudoInstr.
  return false;
}

MachineBasicBlock::iterator Z80FrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator MI) const {
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  DebugLoc DL = MI->getDebugLoc();
  unsigned Opc = MI->getOpcode();

  if (Opc == Z80::ADJCALLSTACKDOWN) {
    // PUSHes in the call sequence will adjust SP downward.
    // Nothing to emit here.
    return MBB.erase(MI);
  }

  assert(Opc == Z80::ADJCALLSTACKUP && "Expected ADJCALLSTACKUP");

  // Operand 0 = total stack bytes (used by PEI for SPAdj tracking).
  // Operand 1 = bytes already cleaned up by callee (callee-cleanup convention).
  // Actual caller SP adjustment = op0 - op1.
  int64_t Amount = MI->getOperand(0).getImm();
  int64_t CalleeAmount = MI->getOperand(1).getImm();
  Amount -= CalleeAmount;
  if (Amount == 0)
    return MBB.erase(MI);

  // Clean up stack after call: restore SP by adding Amount. Every branch
  // must agree with callFrameDestroyScratch below, which is how call
  // lowering and liveness queries predict what this expansion touches.
  const auto &STI = MF.getSubtarget<Z80Subtarget>();
  if (STI.isSM83() && Amount <= 127) {
    // SM83: ADD SP,e (2 bytes, doesn't clobber HL)
    assert(callFrameDestroyScratch(STI, Amount) == Register());
    BuildMI(MBB, MI, DL, TII.get(Z80::ADD_SP_e)).addImm(Amount);
  } else if (Amount <= 16) {
    // Small amounts: use POP AF (each pops 2 bytes, clobbers A but not HL).
    // More compact than INC SP (1 byte per 2 bytes vs 1 byte per 1 byte).
    assert(callFrameDestroyScratch(STI, Amount) == Register(Z80::A));
    unsigned PopCount = Amount / 2;
    for (unsigned i = 0; i < PopCount; ++i)
      BuildMI(MBB, MI, DL, TII.get(Z80::POP_AF));
    if (Amount % 2)
      BuildMI(MBB, MI, DL, TII.get(Z80::INC_SP));
  } else {
    // Larger amounts: LD HL, Amount; ADD HL, SP; LD SP, HL
    assert(callFrameDestroyScratch(STI, Amount) == Register(Z80::HL));
    Z80::buildLD16n(MBB, MI, DL, TII, Z80::HL).addImm(Amount);
    BuildMI(MBB, MI, DL, TII.get(Z80::ADD_HL_SP));
    BuildMI(MBB, MI, DL, TII.get(Z80::LD_SP_HL));
  }

  return MBB.erase(MI);
}

Register Z80FrameLowering::callFrameDestroyScratch(const Z80Subtarget &STI,
                                                   int64_t CallerPopBytes) {
  if (CallerPopBytes == 0)
    return Register(); // erased entirely
  if (STI.isSM83() && CallerPopBytes <= 127)
    return Register(); // ADD SP,e
  if (CallerPopBytes <= 16)
    return Z80::A; // POP AF per two bytes
  return Z80::HL;  // LD HL,N; ADD HL,SP; LD SP,HL
}

static StringRef getInterruptKind(const MachineFunction &MF) {
  return MF.getFunction().getFnAttribute("interrupt").getValueAsString();
}

void Z80FrameLowering::determineCalleeSaves(MachineFunction &MF,
                                            BitVector &SavedRegs,
                                            RegScavenger *RS) const {
  TargetFrameLowering::determineCalleeSaves(MF, SavedRegs, RS);

  // Frame code changes F.
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  if (MFI.hasStackObjects() || MFI.isFrameAddressTaken())
    SavedRegs.set(Z80::AF);
}

void Z80FrameLowering::emitPrologue(MachineFunction &MF,
                                    MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  uint64_t StackSize = MFI.getStackSize();
  uint64_t CSSize = MF.getInfo<Z80FunctionInfo>()->getCalleeSavedFrameSize();
  uint64_t LocalSize = StackSize - CSSize;

  // Nested interrupt handlers re-enable interrupts in function entry.
  if (getInterruptKind(MF) == "nested")
    BuildMI(MBB, MBBI, DL, TII.get(Z80::EI))
        .setMIFlag(MachineInstr::FrameSetup);

  // Skip the callee-saved push instructions.
  while (MBBI != MBB.end() && MBBI->getFlag(MachineInstr::FrameSetup) &&
         MBBI->getOpcode() != Z80::ADJCALLSTACKDOWN)
    ++MBBI;

  if (hasFP(MF)) {
    // --- Frame pointer mode (IX = frame pointer) ---
    bool NeedsFP = MF.getInfo<Z80FunctionInfo>()->AccessesFixedObject ||
                   MFI.isFrameAddressTaken() || MFI.hasVarSizedObjects();

    if (!LocalSize && !NeedsFP)
      return;

    // Z80 prologue:
    // 1. PUSH IX            - Save old frame pointer
    // 2. LD IX,0; ADD IX,SP - IX = SP (frame pointer)
    // 3. Adjust SP for locals (only if LocalSize > 0)
    BuildMI(MBB, MBBI, DL, TII.get(Z80::PUSH_IX));
    BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_IX_nn)).addImm(0);
    BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_IX_SP));

    if (LocalSize > 0) {
      unsigned PushCount = LocalSize / 2;
      if (PushCount <= 4) {
        for (unsigned i = 0; i < PushCount; ++i)
          emitStackAllocPush(MBB, MBBI, DL, TII);
        if (LocalSize % 2)
          BuildMI(MBB, MBBI, DL, TII.get(Z80::DEC_SP));
      } else {
        // Large frame: PUSH HL; LD HL,-(size-2); ADD HL,SP; LD SP,HL;
        // restore HL from IX-based save location.
        Z80::emitHLSavePush(MBB, MBBI, DL, TII);
        Z80::buildLD16n(MBB, MBBI, DL, TII, Z80::HL)
            .addImm(-(int64_t)(LocalSize - 2) & 0xFFFF);
        BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_HL_SP));
        BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_HL));
        Z80::buildLoadIdx(MBB, MBBI, DL, TII, Z80::LD_r_IXd, Z80::L, -2);
        Z80::buildLoadIdx(MBB, MBBI, DL, TII, Z80::LD_r_IXd, Z80::H, -1);
      }
    }
  } else {
    // --- No frame pointer (IX is allocatable) ---
    if (LocalSize == 0)
      return;

    const auto &STI = MF.getSubtarget<Z80Subtarget>();
    if (STI.isSM83() && LocalSize <= 128) {
      // SM83: ADD SP,e (2 bytes, doesn't clobber HL)
      BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_SP_e))
          .addImm(-(int64_t)LocalSize);
    } else {
      unsigned PushCount = LocalSize / 2;
      // Keep HL intact when HL is live-in or an unsaved callee-saved register.
      LiveRegUnits Live(*MF.getSubtarget().getRegisterInfo());
      Live.addLiveIns(MBB);
      bool HLLive = !Live.available(Z80::HL);
      if (HLLive || PushCount <= 12) {
        // Use PUSH AF (1 byte per 2 bytes, doesn't clobber any registers).
        for (unsigned i = 0; i < PushCount; ++i)
          emitStackAllocPush(MBB, MBBI, DL, TII);
        if (LocalSize % 2)
          BuildMI(MBB, MBBI, DL, TII.get(Z80::DEC_SP));
      } else {
        // Large frame, HL not live: LD HL, -LocalSize; ADD HL, SP; LD SP, HL
        Z80::buildLD16n(MBB, MBBI, DL, TII, Z80::HL)
            .addImm(-(int64_t)LocalSize & 0xFFFF);
        BuildMI(MBB, MBBI, DL, TII.get(Z80::ADD_HL_SP));
        BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_HL));
      }
    }
  }
}

void Z80FrameLowering::emitEpilogue(MachineFunction &MF,
                                    MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  DebugLoc DL;
  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();

  const auto &STI = MF.getSubtarget<Z80Subtarget>();
  const TargetInstrInfo &TII = *STI.getInstrInfo();
  uint64_t StackSize = MFI.getStackSize();
  uint64_t CSSize = MF.getInfo<Z80FunctionInfo>()->getCalleeSavedFrameSize();
  uint64_t LocalSize = StackSize - CSSize;

  // Non-nested maskable interrupt handlers re-enable interrupts before RETI.
  if (MF.getFunction().hasFnAttribute("interrupt") && !STI.isSM83() &&
      getInterruptKind(MF) != "nested" && getInterruptKind(MF) != "nmi")
    MBBI = BuildMI(MBB, MBBI, DL, TII.get(Z80::EI))
               .setMIFlag(MachineInstr::FrameDestroy)
               ->getIterator();

  // Skip back over the callee-saved pop instructions.
  while (MBBI != MBB.begin() &&
         std::prev(MBBI)->getFlag(MachineInstr::FrameDestroy))
    --MBBI;

  if (hasFP(MF)) {
    bool NeedsFP = MF.getInfo<Z80FunctionInfo>()->AccessesFixedObject ||
                   MFI.isFrameAddressTaken() || MFI.hasVarSizedObjects();

    if (!LocalSize && !NeedsFP)
      return;

    // Z80 epilogue:
    // 1. LD SP,IX   - Restore stack pointer from frame pointer
    // 2. POP IX     - Restore old frame pointer
    BuildMI(MBB, MBBI, DL, TII.get(Z80::LD_SP_IX));
    BuildMI(MBB, MBBI, DL, TII.get(Z80::POP_IX));
  } else {
    if (LocalSize == 0)
      return;

    STI.getInstrInfo()->releaseStack(MBB, MBBI, DL, LocalSize);
  }
}

bool Z80FrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Track callee-saved frame size for prologue/epilogue local-only allocation.
  Z80FunctionInfo *FI = MF.getInfo<Z80FunctionInfo>();
  FI->setCalleeSavedFrameSize(CSI.size() * 2);

  // Spill registers using PUSH
  for (const CalleeSavedInfo &CS : CSI) {
    Register Reg = CS.getReg();
    unsigned Opcode = Z80::getPushOpcode(Reg);

    if (Opcode) {
      BuildMI(MBB, MI, DL, TII.get(Opcode)).setMIFlag(MachineInstr::FrameSetup);
    } else {
      llvm_unreachable("Unexpected CSR without push opcode");
    }
  }

  return true;
}

bool Z80FrameLowering::restoreCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    MutableArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  DebugLoc DL;
  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Restore registers using POP in reverse order
  for (auto I = CSI.rbegin(), E = CSI.rend(); I != E; ++I) {
    Register Reg = I->getReg();
    unsigned Opcode = Z80::getPopOpcode(Reg);

    if (Opcode) {
      BuildMI(MBB, MI, DL, TII.get(Opcode))
          .setMIFlag(MachineInstr::FrameDestroy);
    } else {
      llvm_unreachable("Unexpected CSR without pop opcode");
    }
  }

  return true;
}
