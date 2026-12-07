//===----------------------------------------------------------------------===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the GlobalISel combiners for Z80.
//
//===----------------------------------------------------------------------===//

include "llvm/Target/GlobalISel/Combine.td"

// srem a, b -> sext (G_Z80_SREM8 a, b)
def narrow_srem : GICombineRule<
  (defs root:$dst),
  (match (G_SREM i16:$dst, $a, $b):$rem,
         [{ return matchNarrowByteDivision(*${rem}, Helper); }]),
  (apply (G_TRUNC i8:$na, $a), (G_TRUNC i8:$nb, $b),
         (G_Z80_SREM8 i8:$r, $na, $nb),
         (G_SEXT $dst, $r))>;

// trunc (sdiv a, b) -> G_Z80_SDIV8 a, b
def narrow_sdiv_trunc : GICombineRule<
  (defs root:$dst),
  (match (G_SDIV i16:$q, $a, $b):$div,
         (GIHasOneUse $q),
         (G_TRUNC i8:$dst, $q),
         [{ return matchNarrowByteDivision(*${div}, Helper); }]),
  (apply (G_TRUNC i8:$na, $a), (G_TRUNC i8:$nb, $b),
         (G_Z80_SDIV8 $dst, $na, $nb))>;

// and (sdiv a, b), 0xFF -> zext (G_Z80_SDIV8 a, b)
def narrow_sdiv_mask : GICombineRule<
  (defs root:$dst),
  (match (G_SDIV i16:$q, $a, $b):$div,
         (GIHasOneUse $q),
         (G_AND $dst, $q, 255),
         [{ return matchNarrowByteDivision(*${div}, Helper); }]),
  (apply (G_TRUNC i8:$na, $a), (G_TRUNC i8:$nb, $b),
         (G_Z80_SDIV8 i8:$r, $na, $nb),
         (G_ZEXT $dst, $r))>;

def narrow_byte_division : GICombineGroup<
  [narrow_srem, narrow_sdiv_trunc, narrow_sdiv_mask]>;

// trunc (op x, y) -> op (trunc x), (trunc y), for any x and y.
class narrow_binop_of_regs<Instruction op> : GICombineRule<
  (defs root:$dst, build_fn_matchinfo:$matchinfo),
  (match (op $wide, $x, $y):$bin,
         (G_TRUNC $dst, $wide):$trunc,
         [{ return Helper.matchNarrowBinop(*${trunc}, *${bin}, ${matchinfo}); }]),
  (apply [{ Helper.applyBuildFn(*${trunc}, ${matchinfo}); }])>;

// We must not apply the narrow rule to logic operations, because
// hoist_logic_op_with_same_opcode_hands reverts it and the combiner would loop.
def narrow_add_of_regs : narrow_binop_of_regs<G_ADD>;
def narrow_sub_of_regs : narrow_binop_of_regs<G_SUB>;
def narrow_mul_of_regs : narrow_binop_of_regs<G_MUL>;

// mul x, y -> zext (mul (trunc x), (trunc y)),
// for a product that fits in a register pair
def narrow_small_mul : GICombineRule<
  (defs root:$dst),
  (match (G_MUL $dst, $x, $y):$mul,
         [{ return matchNarrowSmallMul(*${mul}, Helper); }]),
  (apply (G_TRUNC i16:$nx, $x), (G_TRUNC i16:$ny, $y),
         (G_MUL i16:$p, $nx, $ny),
         (G_ZEXT $dst, $p))>;

def narrow_wide_arith : GICombineGroup<
  [narrow_add_of_regs, narrow_sub_of_regs, narrow_mul_of_regs,
   narrow_small_mul]>;

// mul x, c -> shifts and adds, when the expansion is short
def mul_by_constant : GICombineRule<
  (defs root:$dst, build_fn_matchinfo:$matchinfo),
  (match (G_MUL i16:$dst, $x, $c):$mul,
         [{ return matchMulByConstant(*${mul}, MRI, ${matchinfo}); }]),
  (apply [{ Helper.applyBuildFn(*${mul}, ${matchinfo}); }])>;

// Pre-legalization: the narrowing rules and all standard combines.
def Z80PreLegalizerCombiner : GICombiner<
  "Z80PreLegalizerCombinerImpl",
  [narrow_byte_division, narrow_wide_arith, mul_by_constant, all_combines]>;

// ptr_add (global_value @g + o), c -> global_value @g + (o + c)
// TODO: Do not fold when nearby addresses are used in a row.
def fold_global_offset : GICombineRule<
  (defs root:$dst),
  (match (G_GLOBAL_VALUE $base, $gv),
         (G_CONSTANT $c, $imm),
         (G_PTR_ADD $dst, $base, $c):$mi),
  (apply [{ applyFoldGlobalOffset(*${mi}, ${gv}, ${imm}, B); }])>;

// icmp ugt, x, c -> icmp uge, x, c + 1
// icmp ule, x, c -> icmp ult, x, c + 1
def adjust_icmp_imm : GICombineRule<
  (defs root:$root, build_fn_matchinfo:$matchinfo),
  (match (wip_match_opcode G_ICMP, G_Z80_ICMP32, G_Z80_ICMP64):$root,
         [{ return matchAdjustICmpImm(*${root}, MRI, ${matchinfo}); }]),
  (apply [{ Helper.applyBuildFn(*${root}, ${matchinfo}); }])>;

// Post-legalization: selective combines that preserve legality.
def Z80PostLegalizerCombiner : GICombiner<
  "Z80PostLegalizerCombinerImpl",
  [copy_prop, identity_combines, merge_combines, shifts_too_big,
   width_reduction_combines, constant_fold_binops, constant_fold_cast_op,
   commute_constant_to_rhs, redundant_and, fold_global_offset,
   adjust_icmp_imm]>;
