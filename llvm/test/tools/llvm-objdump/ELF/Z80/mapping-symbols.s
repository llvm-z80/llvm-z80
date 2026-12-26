; RUN: llvm-mc -triple=z80 -filetype=obj %s -o %t.o
; RUN: llvm-objdump -d %t.o | FileCheck %s \
; RUN:   --implicit-check-not='<$d>' --implicit-check-not='<$x>'
; RUN: llvm-objdump -dr %t.o | FileCheck %s --check-prefix=RELOC
; RUN: llvm-objdump -d --show-all-symbols %t.o | FileCheck %s --check-prefix=ALL
; RUN: llvm-nm %t.o | FileCheck %s --check-prefix=NM \
; RUN:   --implicit-check-not='{{ \$[dx]$}}'
; RUN: llvm-nm --special-syms %t.o | FileCheck %s --check-prefix=SPECIAL
; RUN: llvm-mc -triple=sm83 -filetype=obj %s -o %t.sm83.o
; RUN: llvm-objdump -d %t.sm83.o | FileCheck %s \
; RUN:   --implicit-check-not='<$d>' --implicit-check-not='<$x>'
; RUN: llvm-nm %t.sm83.o | FileCheck %s --check-prefix=NM \
; RUN:   --implicit-check-not='{{ \$[dx]$}}'

; Data in a code section is marked with $d and code after it with $x.
; llvm-objdump prints a $d region as hex and ASCII instead of decoding it, and
; llvm-objdump and llvm-nm hide the mapping symbols unless asked for them.

	.text
	.globl	print_hello
print_hello:
	ld	hl,msg
	ret
msg:
	.asciz	"Hello!"

	.globl	bit_mask
bit_mask:
	ld	hl,masks
	ld	e,a
	ld	d,0
	add	hl,de
	ld	a,(hl)
	ret
masks:
	.byte	0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0xff

; 0x01 starts a 3-byte instruction, so without $x it would take the nop and
; the ret as its operand.
odd:
	.byte	1
	nop
	ret

ptrs:
	.2byte	print_hello
	xor	a
; A label that only starts like a mapping symbol is an ordinary symbol.
$data:
	ret

; CHECK:      <print_hello>:
; CHECK-NEXT:    0: 21 00 00 ld hl,$0
; CHECK-NEXT:    3: c9       ret
; CHECK-EMPTY:
; CHECK-NEXT: <msg>:
; CHECK-NEXT:    4: 48 65 6c 6c 6f 21 00 Hello!.
; CHECK-EMPTY:
; CHECK-NEXT: <bit_mask>:
; CHECK-NEXT:    b: 21 00 00 ld hl,$0
; CHECK:      <masks>:
; CHECK-NEXT:   14: 01 02 04 08 10 20 40 80 ..... @.
; CHECK-NEXT:   1c: ff .
; CHECK-EMPTY:
; CHECK-NEXT: <odd>:
; CHECK-NEXT:   1d: 01 .
; CHECK-NEXT:   1e: 00 nop
; CHECK-NEXT:   1f: c9 ret
; CHECK-EMPTY:
; CHECK-NEXT: <ptrs>:
; CHECK-NEXT:   20: 00 00 ..
; CHECK-NEXT:   22: af xor a
; CHECK-EMPTY:
; CHECK-NEXT: <$data>:
; CHECK-NEXT:   23: c9 ret

; RELOC:      20: 00 00 ..
; RELOC-NEXT: 00000020: R_Z80_16 print_hello
; RELOC-NEXT: 22: af xor a

; ALL:      00000004 <$d>:
; ALL-NEXT: 00000004 <msg>:
; ALL:      0000000b <$x>:
; ALL-NEXT: 0000000b <bit_mask>:
; ALL:      0000001e <$x>:
; ALL-NEXT:   1e: 00 nop

; NM:      00000023 t $data
; NM-NEXT: 0000000b T bit_mask

; SPECIAL:      00000004 t $d
; SPECIAL-NEXT: 00000014 t $d
; SPECIAL-NEXT: 00000020 t $d
; SPECIAL-NEXT: 00000023 t $data
; SPECIAL-NEXT: 00000000 t $x
; SPECIAL-NEXT: 0000000b t $x
; SPECIAL-NEXT: 0000001e t $x
; SPECIAL-NEXT: 00000022 t $x
