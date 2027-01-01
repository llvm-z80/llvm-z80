//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file describes the calling conventions for SM83.
//
//===----------------------------------------------------------------------===//

// The SDCC __sdcccall(1) convention.
//   (i8, i8)   -> A, E
//   (i8, i16)  -> A, DE
//   (i16, i8)  -> DE, A
//   (i16, i16) -> DE, BC
//   (i32)      -> DE:BC
def CC_SM83_SDCCCall1 : CallingConv<[
  CCIfByVal<CCCustom<"CC_Z80_BlockRegs">>,
  CCIfByVal<CCPassByVal<0, 1>>,

  CCIfType<[i8], CCAssignToRegWithShadow<[A, E], [BC, BC]>>,
  CCIfType<[i16], CCAssignToRegWithShadow<[DE, BC], [D, A]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_DEBC">>,

  CCIfType<[i8], CCAssignToStackWithShadow<1, 1, [A, DE, BC]>>,
  CCIfType<[i16], CCAssignToStackWithShadow<2, 1, [A, DE, BC]>>,
  CCIfType<[i32], CCAssignToStackWithShadow<4, 1, [A, DE, BC]>>
]>;

// The internal convention for runtime helpers that only the backend calls.
def CC_SM83_Builtin : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[A, E, C, L]>>,
  CCIfType<[i16], CCAssignToReg<[DE, BC, HL]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_DEBC">>
]>;

// The return convention for __sdcccall(1) and the runtime helpers.
def RetCC_SM83_SDCCCall1 : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[A]>>,
  CCIfType<[i16], CCAssignToReg<[BC]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_DEBC">>
]>;

// The return convention for __sdcccall(0) and __smallc.
def RetCC_SM83_SDCCCall0 : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[E]>>,
  CCIfType<[i16], CCAssignToReg<[DE]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_HLDE">>
]>;

// The callee-saved registers of every convention.
def SM83_CSR : CalleeSavedRegs<(add)>;

// The registers that an interrupt handler should save.
def SM83_Interrupt_CSR : CalleeSavedRegs<(add AF, BC, DE, HL)>;
