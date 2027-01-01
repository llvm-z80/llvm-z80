//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file describes the calling conventions for Z80.
//
//===----------------------------------------------------------------------===//

// The convention for __sdcccall(0) and variadic calls.
// Every argument goes on the stack, and an i8 takes a single byte.
def CC_Z80_Stack : CallingConv<[
  CCIfByVal<CCPassByVal<0, 1>>,
  CCIfType<[i8], CCAssignToStack<1, 1>>,
  CCIfType<[i16], CCAssignToStack<2, 1>>,
  CCIfType<[i32], CCAssignToStack<4, 1>>
]>;

// The sccz80 __smallc convention.
// Every argument goes on the stack, and an i8 takes 2 bytes.
def CC_Z80_SmallC : CallingConv<[
  CCIfType<[i8], CCPromoteToType<i16>>,
  CCDelegateTo<CC_Z80_Stack>
]>;

// The SDCC __sdcccall(1) convention.
//   (i8, i8)   -> A, L
//   (i8, i16)  -> A, DE
//   (i16, i16) -> HL, DE
//   (i32)      -> HL:DE
def CC_Z80_SDCCCall1 : CallingConv<[
  CCIfByVal<CCCustom<"CC_Z80_BlockRegs">>,
  CCIfByVal<CCPassByVal<0, 1>>,

  // Registers for the first two arguments.
  CCIfType<[i8], CCAssignToRegWithShadow<[A, L], [H, DE]>>,
  CCIfType<[i16], CCAssignToRegWithShadow<[HL, DE], [A, L]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_HLDE">>,

  // Stack for the rest. Blocks the remaining registers.
  CCIfType<[i8], CCAssignToStackWithShadow<1, 1, [A, HL, DE]>>,
  CCIfType<[i16], CCAssignToStackWithShadow<2, 1, [A, HL, DE]>>,
  CCIfType<[i32], CCAssignToStackWithShadow<4, 1, [A, HL, DE]>>
]>;

// The z88dk __z88dk_fastcall convention.
// A single argument goes in L, HL or DE:HL.
def CC_Z80_Z88dkFastCall : CallingConv<[
  CCIfVarArg<CCDelegateTo<CC_Z80_Stack>>,
  CCIfByVal<CCPassByVal<0, 1>>,
  CCIfType<[i8], CCAssignToReg<[L]>>,
  CCIfType<[i16], CCAssignToReg<[HL]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_DEHL">>,
  CCDelegateTo<CC_Z80_Stack>
]>;

// The internal convention for runtime helpers that only the backend calls.
// Every argument goes in a register.
def CC_Z80_Builtin : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[A, L, E, C]>>,
  CCIfType<[i16], CCAssignToReg<[HL, DE, BC]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_HLDE">>
]>;

// The return convention for __sdcccall(1) and the runtime helpers.
// A value returns in A, DE or HL:DE.
def RetCC_Z80_SDCCCall1 : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[A]>>,
  CCIfType<[i16], CCAssignToReg<[DE]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_HLDE">>
]>;

// The return convention for __sdcccall(0), __smallc and __z88dk_fastcall.
// A value returns in L, HL or DE:HL.
def RetCC_Z80_SDCCCall0 : CallingConv<[
  CCIfType<[i8], CCAssignToReg<[L]>>,
  CCIfType<[i16], CCAssignToReg<[HL]>>,
  CCIfType<[i32], CCCustom<"CC_Z80_Assign_DEHL">>
]>;

class CCIfSubtarget<string F, CCAction A>
    : CCIf<"State.getMachineFunction().getSubtarget<Z80Subtarget>()." # F, A>;

def CC_SDCCCall1 : CallingConv<[
  CCIfVarArg<CCDelegateTo<CC_Z80_Stack>>,
  CCIfSubtarget<"isSM83()", CCDelegateTo<CC_SM83_SDCCCall1>>,
  CCDelegateTo<CC_Z80_SDCCCall1>
]>;

def CC_Builtin : CallingConv<[
  CCIfSubtarget<"isSM83()", CCDelegateTo<CC_SM83_Builtin>>,
  CCDelegateTo<CC_Z80_Builtin>
]>;

def RetCC_SDCCCall1 : CallingConv<[
  CCIfSubtarget<"isSM83()", CCDelegateTo<RetCC_SM83_SDCCCall1>>,
  CCDelegateTo<RetCC_Z80_SDCCCall1>
]>;

def RetCC_SDCCCall0 : CallingConv<[
  CCIfSubtarget<"isSM83()", CCDelegateTo<RetCC_SM83_SDCCCall0>>,
  CCDelegateTo<RetCC_Z80_SDCCCall0>
]>;

// The callee-saved registers of every convention.
def Z80_CSR : CalleeSavedRegs<(add IX)>;

// The registers that an interrupt handler should save.
def Z80_Interrupt_CSR : CalleeSavedRegs<(add AF, BC, DE, HL, IX, IY)>;
