//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
///
/// \file
/// This file provides Z80 specific target descriptions.
///
//===----------------------------------------------------------------------===//

#include "Z80MCTargetDesc.h"
#include "TargetInfo/Z80TargetInfo.h"
#include "Z80InstPrinter.h"
#include "Z80MCAsmInfo.h"
#include "Z80MCELFStreamer.h"
#include "Z80MCInstrAnalysis.h"
#include "Z80TargetStreamer.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/MC/MCInstrAnalysis.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

#define GET_INSTRINFO_MC_DESC
#define ENABLE_INSTR_PREDICATE_VERIFIER
#include "Z80GenInstrInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "Z80GenSubtargetInfo.inc"

#define GET_REGINFO_MC_DESC
#include "Z80GenRegisterInfo.inc"

using namespace llvm;

MCInstrInfo *llvm::createZ80MCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitZ80MCInstrInfo(X);

  return X;
}

static MCRegisterInfo *createZ80MCRegisterInfo(const Triple &TT) {
  MCRegisterInfo *X = new MCRegisterInfo();
  InitZ80MCRegisterInfo(X, Z80::PC);

  return X;
}

/// Select the Z80 CPU for the given triple and cpu name.
StringRef Z80_MC::selectZ80CPU(StringRef CPU, const Triple &TT) {
  if (CPU.empty() || CPU == "generic")
    return TT.getArch() == Triple::sm83 ? "sm83" : "z80";
  return CPU;
}

static MCSubtargetInfo *createZ80MCSubtargetInfo(const Triple &TT,
                                                 StringRef CPU, StringRef FS) {
  CPU = Z80_MC::selectZ80CPU(CPU, TT);
  return createZ80MCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, FS);
}

static MCAsmInfo *createZ80MCAsmInfo(const MCRegisterInfo &MRI,
                                     const Triple &TT,
                                     const MCTargetOptions &Options) {
  Z80AsmFormatTy Format = TT.getEnvironment() == Triple::SDCC
                              ? Z80AsmFormat_SDASZ80
                              : Z80AsmFormat_ELF;
  if (Z80AsmFormat.getNumOccurrences())
    Format = Z80AsmFormat;

  MCAsmInfo *MAI = nullptr;
  switch (Format) {
  case Z80AsmFormat_ELF:
    MAI = new Z80MCAsmInfo(TT, Options);
    break;
  case Z80AsmFormat_SDASZ80:
    MAI = new Z80MCAsmInfoSDCC(TT, Options);
    break;
  case Z80AsmFormat_Z88DK:
    MAI = new Z80MCAsmInfoZ88DK(TT, Options);
    break;
  }

  MAI->addInitialFrameState(MCCFIInstruction::cfiDefCfa(
      nullptr, MRI.getDwarfRegNum(Z80::SP, true), 2));
  MAI->addInitialFrameState(MCCFIInstruction::createOffset(
      nullptr, MRI.getDwarfRegNum(Z80::PC, true), -2));
  return MAI;
}

static MCInstPrinter *createZ80MCInstPrinter(const Triple &TT,
                                             unsigned SyntaxVariant,
                                             const MCAsmInfo &MAI,
                                             const MCInstrInfo &MII,
                                             const MCRegisterInfo &MRI) {
  if (SyntaxVariant == 0)
    return new Z80InstPrinter(MAI, MII, MRI);
  if (SyntaxVariant == 1)
    return new Z80InstPrinterSDCC(MAI, MII, MRI);
  return nullptr;
}

static MCInstrAnalysis *createZ80MCInstrAnalysis(const MCInstrInfo *Info) {
  return new Z80MCInstrAnalysis(Info);
}

static MCTargetStreamer *
createZ80ObjectTargetStreamer(MCStreamer &S, const MCSubtargetInfo &STI) {
  return new Z80TargetELFStreamer(S, STI);
}

static MCTargetStreamer *createZ80AsmTargetStreamer(MCStreamer &S,
                                                    formatted_raw_ostream &OS,
                                                    MCInstPrinter *InstPrint) {
  return new Z80TargetAsmStreamer(S, OS);
}

static MCTargetStreamer *createZ80NullTargetStreamer(MCStreamer &S) {
  return new Z80TargetStreamer(S);
}

// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeZ80TargetMC() {
  for (Target *T : {&getTheZ80Target(), &getTheSM83Target()}) {
    TargetRegistry::RegisterMCInstrInfo(*T, createZ80MCInstrInfo);
    TargetRegistry::RegisterMCRegInfo(*T, createZ80MCRegisterInfo);
    TargetRegistry::RegisterMCSubtargetInfo(*T, createZ80MCSubtargetInfo);
    TargetRegistry::RegisterMCAsmInfo(*T, createZ80MCAsmInfo);
    TargetRegistry::RegisterMCInstPrinter(*T, createZ80MCInstPrinter);
    TargetRegistry::RegisterMCInstrAnalysis(*T, createZ80MCInstrAnalysis);
    TargetRegistry::RegisterMCCodeEmitter(*T, createZ80MCCodeEmitter);
    TargetRegistry::RegisterMCAsmBackend(*T, createZ80AsmBackend);
    TargetRegistry::RegisterELFStreamer(*T, createZ80MCELFStreamer);
    TargetRegistry::RegisterObjectTargetStreamer(*T,
                                                 createZ80ObjectTargetStreamer);
    TargetRegistry::RegisterAsmTargetStreamer(*T, createZ80AsmTargetStreamer);
    TargetRegistry::RegisterNullTargetStreamer(*T, createZ80NullTargetStreamer);
  }
}
