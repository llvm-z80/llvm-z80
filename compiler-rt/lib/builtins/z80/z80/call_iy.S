; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
    .area   _CODE
    .globl  __call_iy
; call __call_iy calls the function at IY.
__call_iy:
    jp      (iy)
