; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
	.area _CODE
	.globl ___extendhfsf2
	.globl ___truncsfhf2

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

;===------------------------------------------------------------------------===;
; ___truncsfhf2 - Convert IEEE 754 single (f32) to half-precision (f16)
;
; Input:  HLDE = f32 (H=SEEEEEEE, L=EMMMMMMM, D=MMMMMMMM, E=MMMMMMMM)
; Output: DE = f16
;
; Round to nearest, ties to even. The rounded 10-bit mantissa is added to
; exp << 10, so a carry out of the mantissa moves into the exponent, and
; 0x7C00 (infinity) comes out on overflow.
;===------------------------------------------------------------------------===;
___truncsfhf2:
	ld	a, h
	and	#0x80
	push	af		; sign (A) for the end
	ld	a, l
	rla			; carry = exp[0]
	ld	a, h
	rla			; A = exp[7:0]
	res	7, l		; L = mant[22:16]
	cp	#255
	jr	z, __s2h_inf_nan
	cp	#143
	jr	nc, __s2h_inf	; |x| >= 65536: overflow
	cp	#101
	jr	c, __s2h_zero	; |x| < 2^-26: rounds to 0
	cp	#113
	jr	c, __s2h_small	; f16 subnormal

	; Normal: f16 exponent 1..30, mantissa = mant[22:13] rounded
	sub	#112
	add	a, a
	add	a, a
	ld	b, a		; B = f16 exponent << 2 (high byte of exp << 10)
	; HL = mant[22:13] = L:D >> 5, without a loop
	ld	a, l
	rlca
	rlca
	rlca
	ld	h, a
	and	#0x03
	ld	c, a		; C = mant[9:8] (the sign is on the stack)
	ld	a, h
	and	#0xF8		; L << 3
	ld	h, a
	ld	a, d
	rlca
	rlca
	rlca
	and	#0x07		; D >> 5
	or	h
	ld	l, a
	ld	a, c
	add	a, b		; exponent and mant[9:8]
	ld	h, a
	; guard = D bit 4, sticky = D[3:0] | E
	bit	4, d
	jr	z, __s2h_sgn
	ld	a, d
	and	#0x0F
	or	e
	jr	nz, __s2h_up
	bit	0, l
	jr	z, __s2h_sgn	; tie, already even
__s2h_up:
	inc	hl		; a carry moves into the exponent (and to inf)
	jr	__s2h_sgn

__s2h_small:
	; f16 subnormal: (mant | 0x800000) >> (126 - exp), 14 to 25 places
	set	7, l		; implicit bit
	ld	h, l		; HL = M24 >> 8, E = low byte (sticky)
	ld	l, d
	ld	b, a
	ld	a, #118		; 126 - exp - 8
	sub	b
	call	__s2h_round
	jr	__s2h_done

__s2h_inf_nan:
	ld	a, l
	or	d
	or	e
	jr	z, __s2h_inf
	ld	hl, #0x7E00	; NaN
	jr	__s2h_done
__s2h_inf:
	ld	hl, #0x7C00
	jr	__s2h_done
__s2h_zero:
	ld	hl, #0
__s2h_done:
__s2h_sgn:
	pop	af		; A = sign
	or	h
	ld	d, a
	ld	e, l
	ret

; __s2h_round: HL >> A (A >= 1), rounded to nearest even; E nonzero if
; there are nonzero bits below HL. Uses A, D, E.
__s2h_round:
	ld	d, a
__s2h_rlp:
	dec	d
	jr	z, __s2h_rlast
	srl	h
	rr	l
	jr	nc, __s2h_rlp
	ld	e, #1		; a 1 bit fell off: sticky
	jr	__s2h_rlp
__s2h_rlast:
	srl	h
	rr	l		; carry = guard bit
	ret	nc
	ld	a, e
	or	a
	jr	nz, __s2h_rup	; guard and sticky: round up
	bit	0, l
	ret	z		; tie, already even
__s2h_rup:
	inc	hl
	ret
