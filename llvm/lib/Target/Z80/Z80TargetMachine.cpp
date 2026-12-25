//===-- Z80TargetMachine.cpp - Define TargetMachine for Z80 ---------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Z80 specific subclass of TargetMachine.
//
//===----------------------------------------------------------------------===//

#include "Z80TargetMachine.h"

#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/CommandLine.h"

#include "MCTargetDesc/Z80MCTargetDesc.h"
#include "TargetInfo/Z80TargetInfo.h"
#include "Z80MachineFunctionInfo.h"
#include "Z80TargetObjectFile.h"
#include "Z80TargetTransformInfo.h"

using namespace llvm;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeZ80Target() {
  // Register both Z80 and SM83 targets.
  RegisterTargetMachine<Z80TargetMachine> X(getTheZ80Target());
  RegisterTargetMachine<Z80TargetMachine> Y(getTheSM83Target());
}

static cl::opt<cl::boolOrDefault> EnableStaticFramesOpt(
    "z80-static-frames",
    cl::desc("Allocate the frames of provably non-reentrant functions in "
             "static memory (default: on)"),
    cl::init(cl::boolOrDefault::BOU_UNSET), cl::Hidden);

bool Z80TargetMachine::useStaticFrames() const {
  if (getOptLevel() == CodeGenOptLevel::None)
    return false;
  switch (EnableStaticFramesOpt) {
  case cl::boolOrDefault::BOU_TRUE:
    return true;
  case cl::boolOrDefault::BOU_FALSE:
    return false;
  case cl::boolOrDefault::BOU_UNSET:
    return true;
  }
  llvm_unreachable("unhandled boolOrDefault");
}

Z80TargetMachine::Z80TargetMachine(const Target &T, const Triple &TT,
                                   StringRef CPU, StringRef FS,
                                   const TargetOptions &Options,
                                   std::optional<Reloc::Model> RM,
                                   std::optional<CodeModel::Model> CM,
                                   CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT, Z80_MC::selectZ80CPU(CPU, TT), FS,
                               Options, Reloc::Static,
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      SubTarget(TT, Z80_MC::selectZ80CPU(CPU, TT), FS, *this) {
  this->TLOF = std::make_unique<Z80TargetObjectFile>();

  initAsmInfo();

  setGlobalISel(true);
  // Prevents fallback to SelectionDAG by allowing direct aborts.
  setGlobalISelAbort(GlobalISelAbortMode::Enable);

  // Code size is the scarce resource here, and a repeated run of
  // instructions is worth a call. The target hook decides which functions
  // take the trade; -enable-machine-outliner still overrides both.
  this->Options.EnableMachineOutliner = true;
  setSupportsDefaultOutlining(true);

  // z88dk-z80asm has no address-significance table.
  if (getMCAsmInfo().isZ88DK())
    this->Options.EmitAddrsig = false;
}

const Z80Subtarget *
Z80TargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");

  auto CPU = Z80_MC::selectZ80CPU(CPUAttr.isValid() ? CPUAttr.getValueAsString()
                                                    : StringRef(TargetCPU),
                                  TargetTriple)
                 .str();
  auto FS = FSAttr.isValid() ? FSAttr.getValueAsString().str() : TargetFS;

  auto &I = SubtargetMap[CPU + FS];
  if (!I) {
    I = std::make_unique<Z80Subtarget>(TargetTriple, CPU, FS, *this);
  }
  return I.get();
}

TargetTransformInfo
Z80TargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<Z80TTIImpl>(this, F));
}

MachineFunctionInfo *Z80TargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {

  return Z80FunctionInfo::create<Z80FunctionInfo>(
      Allocator, F, static_cast<const Z80Subtarget *>(STI));
}
