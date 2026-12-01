//===-- Z80InstrGISel.td - Z80 Generic Instructions --------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Z80 generic instructions and selection patterns for GlobalISel.
//
//===----------------------------------------------------------------------===//

class Z80GenericInstruction : GenericInstruction {
  let Namespace = "Z80";
  let hasSideEffects = false;
}

// 32-bit integer comparison via 8-bit SUB/SBC chain.
// Avoids the expensive narrowScalar cascade (2x G_ICMP + G_SELECT).
// The legalizer splits the i32 into two i16 halves and emits this.
// The instruction selector chains CMP16_FLAGS + CMP16_SBC_FLAGS.
def G_Z80_ICMP32 : Z80GenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins i32imm:$pred,
                           type1:$lhs_lo, type1:$lhs_hi,
                           type1:$rhs_lo, type1:$rhs_hi);
}

// 64-bit integer comparison via chained 16-bit SUB/SBC.
// The legalizer splits the i64 into four i16 words and emits this.
// Keeps register pressure low by processing one word pair at a time.
def G_Z80_ICMP64 : Z80GenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins i32imm:$pred,
                           type1:$lhs_w0, type1:$lhs_w1,
                           type1:$lhs_w2, type1:$lhs_w3,
                           type1:$rhs_w0, type1:$rhs_w1,
                           type1:$rhs_w2, type1:$rhs_w3);
}

// 8-bit signed division for narrowing a 16-bit division, with -128 / -1
// giving -128, the low byte of the 16-bit quotient. G_SDIV leaves that case
// undefined.
def G_Z80_SDIV8 : Z80GenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins type0:$lhs, type0:$rhs);
}

// 8-bit signed remainder for narrowing a 16-bit remainder, with -128 % -1
// giving 0. G_SREM leaves that case undefined.
def G_Z80_SREM8 : Z80GenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins type0:$lhs, type0:$rhs);
}

//===----------------------------------------------------------------------===//
// Selection patterns
//===----------------------------------------------------------------------===//

// The pattern generator reaches a GlobalISel renderer only through an
// SDNodeXForm. So an SDNodeXForm needs a body even without SelectionDAG code.
// Therefore we fill the SDNodeXForm bodies with placeholders.

// Return an immediate as an unsigned value of its width.
def ZExtImm : SDNodeXForm<imm, [{ return SDValue(); }]>;
def GIZExtImm : GICustomOperandRenderer<"renderZExtImm">,
  GISDNodeXFormEquiv<ZExtImm>;

// Return the index of the lowest 1 bit.
def TrailingZeros : SDNodeXForm<imm, [{ return SDValue(); }]>;
def GITrailingZeros : GICustomOperandRenderer<"renderTrailingZeros">,
  GISDNodeXFormEquiv<TrailingZeros>;

// Return the index of the lowest 0 bit.
def TrailingOnes : SDNodeXForm<imm, [{ return SDValue(); }]>;
def GITrailingOnes : GICustomOperandRenderer<"renderTrailingOnes">,
  GISDNodeXFormEquiv<TrailingOnes>;

// Checks if this byte has a single 1 bit.
def SingleBitSetMask : ImmLeaf<i8, [{ return isPowerOf2_32(Imm & 0xFF); }]>;
// Checks if this byte has a single 0 bit.
def SingleBitClearMask : ImmLeaf<i8, [{ return isPowerOf2_32(~Imm & 0xFF); }]>;

// A byte that selection builds as exactly 0 or 1.
// TableGen drops a PatLeaf with no SelectionDAG predicate code, even when it
// has GlobalISel code. Therefore we fill the SelectionDAG predicate with a
// placeholder.
def SelectedBool : PatLeaf<(i8 GR8:$src), [{ return false; }]> {
  let GISelLeafPredicateCode = [{
    return isSelectedBool(Reg, MO.getParent()->getMF()->getRegInfo());
  }];
}

def : Pat<(i8 imm:$v), (LD_r_n (ZExtImm imm:$v))>;
def : Pat<(i16 imm:$v), (LD_rr_nn (ZExtImm imm:$v))>;

def : Pat<(i16 (zext GR8:$src)), (ZEXT_GR8_GR16 GR8:$src)>;
def : Pat<(i16 (sext GR8:$src)), (SEXT_GR8_GR16 GR8:$src)>;
def : Pat<(i16 (anyext GR8:$src)),
          (REG_SEQUENCE GR16, GR8:$src, sub_lo, (i8 (IMPLICIT_DEF)), sub_hi)>;

// trunc(ptrtoint @sym)          -> LD r,(sym)&0xff
// trunc(lshr(ptrtoint @sym, 8)) -> LD r,(sym)>>8
def global_byte : ComplexPattern<i16, 1, "selectGlobalByte">;
def s16 : LLT;
def gi_global_byte : GIComplexOperandMatcher<s16, "selectGlobalByte">,
                     GIComplexPatternEquiv<global_byte>;
def : Pat<(i8 (trunc (global_byte imm8:$sym))), (LD_r_n imm8:$sym)>;

def : Pat<(i8 (trunc GR16:$src)), (EXTRACT_SUBREG GR16:$src, sub_lo)>;
def : Pat<(sext_inreg GR16:$src, i8),
          (SEXT_GR8_GR16 (EXTRACT_SUBREG GR16:$src, sub_lo))>;

// Pattern for an Ac pseudo.
class AccPat<dag From, Instruction Op, dag Ops = (ops)>
    : Pat<From, (COPY_TO_REGCLASS
                     !con((Op (COPY_TO_REGCLASS GR8:$lhs, Ac)),
                          !setdagop(Ops, Op)),
                     GR8)>;

class AccPatGR8<SDPatternOperator OpNode, Instruction Inst>
    : AccPat<(OpNode GR8:$lhs, GR8:$rhs), Inst, (ops GR8:$rhs)>;
class AccPatImm<SDPatternOperator OpNode, Instruction Inst>
    : AccPat<(OpNode GR8:$lhs, imm:$n), Inst, (ops (ZExtImm imm:$n))>;

def : AccPatGR8<add, ADD_Ac_r>;
def : AccPatGR8<sub, SUB_Ac_r>;
def : AccPatGR8<and, AND_Ac_r>;
def : AccPatGR8<or, OR_Ac_r>;
def : AccPatGR8<xor, XOR_Ac_r>;
def : AccPatImm<add, ADD_Ac_n>;
def : AccPatImm<sub, SUB_Ac_n>;
def : AccPatImm<and, AND_Ac_n>;
def : AccPatImm<or, OR_Ac_n>;
def : AccPatImm<xor, XOR_Ac_n>;

def : AccPat<(xor GR8:$lhs, -1), CPL_Ac>;
def : AccPatGR8<uaddsat, UADDSAT8>;
def : AccPatGR8<usubsat, USUBSAT8>;
def : AccPatGR8<saddsat, SADDSAT8>;
def : AccPatGR8<ssubsat, SSUBSAT8>;

def : Pat<(add GR8:$src, 1), (INC_r GR8:$src)>;
def : Pat<(add GR8:$src, -1), (DEC_r GR8:$src)>;
def : Pat<(sub GR8:$src, 1), (DEC_r GR8:$src)>;
def : Pat<(sub GR8:$src, -1), (INC_r GR8:$src)>;

def : Pat<(and SelectedBool:$src, 1), (COPY_TO_REGCLASS GR8:$src, GR8)>;

def : Pat<(and GR8:$src, SingleBitClearMask:$m),
          (RES_b_r (TrailingOnes imm:$m), GR8:$src)>;
def : Pat<(or GR8:$src, SingleBitSetMask:$m),
          (SET_b_r (TrailingZeros imm:$m), GR8:$src)>;

// Add or subtract 1 to 3 with INC rr or DEC rr.
foreach N = [1, 2, 3] in {
  defvar Inc = !foldl((INC_rr GR16:$src), !range(1, N), D, I, (INC_rr D));
  defvar Dec = !foldl((DEC_rr GR16:$src), !range(1, N), D, I, (DEC_rr D));
  def : Pat<(add GR16:$src, N), Inc>;
  def : Pat<(sub GR16:$src, !sub(0, N)), Inc>;
  def : Pat<(sub GR16:$src, N), Dec>;
  def : Pat<(add GR16:$src, !sub(0, N)), Dec>;
}

def : Pat<(br bb:$dst), (JP_nn bb:$dst)>;
def : Pat<(brind HL), (JP_HLind)>;

def : Pat<(i8 (int_z80_in C)), (IN_r_C)>;
def : Pat<(int_z80_out C, GR8:$src), (OUT_C_r GR8:$src)>;
def : Pat<(int_z80_halt), (HALT)>;
def : Pat<(int_z80_di), (DI)>;
def : Pat<(int_z80_ei), (EI)>;
def : Pat<(int_z80_nop), (NOP)>;
