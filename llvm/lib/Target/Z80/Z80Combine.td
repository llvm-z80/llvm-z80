//===-- Z80Combine.td - Describe Z80 combiner -------------*- tablegen -*-===//
//
// Part of LLVM-Z80, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===---------------------------------------------------------------------===//

include "llvm/Target/GlobalISel/Combine.td"

// Pre-legalization: use all standard combines.
def Z80PreLegalizerCombiner : GICombiner<
  "Z80PreLegalizerCombinerImpl", [all_combines]>;

// ptr_add (global_value @g + o), c -> global_value @g + (o + c)
// TODO: Do not fold when nearby addresses are used in a row.
def fold_global_offset : GICombineRule<
  (defs root:$dst),
  (match (G_GLOBAL_VALUE $base, $gv),
         (G_CONSTANT $c, $imm),
         (G_PTR_ADD $dst, $base, $c):$mi),
  (apply [{ applyFoldGlobalOffset(*${mi}, ${gv}, ${imm}, B); }])>;

// Post-legalization: selective combines that preserve legality.
def Z80PostLegalizerCombiner : GICombiner<
  "Z80PostLegalizerCombinerImpl",
  [copy_prop, identity_combines, merge_combines, shifts_too_big,
   width_reduction_combines, constant_fold_binops, constant_fold_cast_op,
   commute_constant_to_rhs, redundant_and, fold_global_offset]>;
