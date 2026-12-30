; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
	.area _CODE
	.globl ___extendhfsf2

;===------------------------------------------------------------------------===;
; ___extendhfsf2 - Convert IEEE 754 half-precision (f16) to single (f32)
;
; Input:  HL = f16 (H=SEEEEE MM, L=MMMM MMMM)
; Output: HLDE = f32
;
; f16: 1 sign + 5 exp (bias 15) + 10 mantissa
; f32: 1 sign + 8 exp (bias 127) + 23 mantissa
; Normal: f32_exp = f16_exp + 112, f32_mant = f16_mant << 13
;===------------------------------------------------------------------------===;

___extendhfsf2:
	; Extract sign
	ld	a, h
	and	#0x80
	ld	c, a		; C = sign (bit 7)

	; Extract 5-bit exponent: (H & 0x7C) >> 2
	ld	a, h
	and	#0x7C
	rrca
	rrca			; A = 000eeeee
	ld	b, a		; B = f16 exponent

	; Extract 10-bit mantissa into DE: D=00mm, E=mmmmmmmm
	ld	a, h
	and	#0x03
	ld	d, a
	ld	e, l

	; Check exponent
	ld	a, b
	or	a
	jr	z, __h2f_exp_zero	; exp=0: zero or denormal
	cp	#31
	jr	z, __h2f_exp_max	; exp=31: inf/NaN

	; Normal: f32_exp = f16_exp + 112
	add	a, #112
	jr	__h2f_pack

__h2f_exp_zero:
	; exp=0: check mantissa
	ld	a, d
	or	e
	jr	z, __h2f_zero		; exp=0, mant=0 → ±0.0f

	; Denormal: normalize (shift mantissa left until bit 10 is set)
	ld	b, #0		; will become new exponent
__h2f_denorm_loop:
	dec	b
	sla	e
	rl	d		; DE <<= 1
	bit	2, d		; bit 10 of mantissa = bit 2 of D
	jr	z, __h2f_denorm_loop
	; Clear the implicit bit
	res	2, d
	; f32_exp = 1 + 112 + b (b is negative adjustment)
	ld	a, #113
	add	a, b
	jr	__h2f_pack

__h2f_exp_max:
	; exp=31 → inf/NaN: f32_exp = 255
	ld	a, #255

__h2f_pack:
	; Pack f32: A=f32_exp (8 bits), C=sign, DE=10-bit mantissa
	; f32 layout: H=S|exp[7:1], L=exp[0]|mant[9:3], D=mant[2:0]<<5, E=0
	srl	a		; A = exp>>1, carry = exp[0]
	ld	h, a
	ld	a, #0
	rra			; carry (exp[0]) → bit 7
	ld	l, a		; L = exp[0]<<7
	ld	a, h
	or	c		; A = sign | exp[7:1] (OR clears the carry,
	ld	h, a		; so exp[0] is taken first)

	; mantissa[9:3] = D[1:0]<<5 | E[7:3]
	ld	a, d
	rlca
	rlca
	rlca
	rlca
	rlca
	and	#0x60		; D[1:0] in bits [6:5]
	ld	b, a
	ld	a, e
	rrca
	rrca
	rrca
	and	#0x1F		; E[7:3] in bits [4:0]
	or	b
	or	l
	ld	l, a		; L = exp[0] | mant[9:3]

	; D = mant[2:0] << 5
	ld	a, e
	and	#0x07
	rlca
	rlca
	rlca
	rlca
	rlca
	ld	d, a

	; E = 0
	ld	e, #0
	ret

__h2f_zero:
	; ±0: sign in C, rest all zeros
	ld	h, c
	ld	l, #0
	ld	d, l
	ld	e, l
	ret
