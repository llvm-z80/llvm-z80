; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
	.area _CODE
	.globl ___truncsfhf2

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
