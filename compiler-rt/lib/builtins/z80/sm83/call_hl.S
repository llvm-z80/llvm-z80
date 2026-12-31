; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  __call_hl
; call __call_hl calls the function at HL.
__call_hl:
    jp      (hl)
