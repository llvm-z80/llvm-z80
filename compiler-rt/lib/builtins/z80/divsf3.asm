; SPDX-License-Identifier: Zlib OR Apache-2.0 WITH LLVM-exception OR MIT
	.area _CODE
	.globl ___divsf3_fast
	.globl ___divsf3

;===------------------------------------------------------------------------===;
; ___divsf3_fast - Fast-math float division (no NaN/Inf/zero checks)
;===------------------------------------------------------------------------===;

___divsf3_fast:
	push	ix
	ld	ix, #0
	add	ix, sp
	push	hl		; -1(ix) h, -2(ix) l: nothing is stored below SP,
	push	de		; an interrupt would overwrite it
	ld	hl, #-10
	add	hl, sp
	ld	sp, hl
	ld	a, -1(ix)
	xor	7(ix)
	and	#0x80
	ld	-5(ix), a
	jp	__div_unpack_a

;===------------------------------------------------------------------------===;
; ___divsf3 - IEEE 754 single-precision floating point division
;
; Input:  HLDE = dividend (a), stack = divisor (b)
; Output: HLDE = a / b
; Frame layout (14 bytes):
;   -1(ix)=H_a  -2(ix)=L_a  -3(ix)=D_a  -4(ix)=E_a
;   -5(ix)=result sign  -6(ix)=result exponent
;   -7(ix)=overflow flag (carry from remainder shift)
;   -8..-10(ix)=dividend/remainder mantissa (3 bytes)
;   -11..-13(ix)=divisor mantissa (3 bytes)
;===------------------------------------------------------------------------===;
___divsf3:
	push	ix
	ld	ix, #0
	add	ix, sp
	push	hl		; -1(ix) h, -2(ix) l: nothing is stored below SP,
	push	de		; an interrupt would overwrite it
	ld	hl, #-10
	add	hl, sp
	ld	sp, hl

	; Result sign = XOR of both signs
	ld	a, -1(ix)
	xor	7(ix)
	and	#0x80
	ld	-5(ix), a

	; --- Special cases ---
	; Check a for NaN/Inf
	ld	a, -1(ix)
	and	#0x7F
	cp	#0x7F
	jr	nz, __div_a_ok
	bit	7, -2(ix)
	jr	z, __div_a_ok
	ld	a, -2(ix)
	and	#0x7F
	or	-3(ix)
	or	-4(ix)
	jp	nz, __div_nan		; a is NaN
	; a is Inf: inf/inf=NaN, inf/x=inf
	ld	a, 7(ix)
	and	#0x7F
	cp	#0x7F
	jp	nz, __div_inf
	bit	7, 6(ix)
	jp	z, __div_inf
	jp	__div_nan		; inf/inf = NaN
__div_a_ok:
	; Check b for NaN/Inf
	ld	a, 7(ix)
	and	#0x7F
	cp	#0x7F
	jr	nz, __div_b_ok
	bit	7, 6(ix)
	jr	z, __div_b_ok
	ld	a, 6(ix)
	and	#0x7F
	or	5(ix)
	or	4(ix)
	jp	nz, __div_nan		; b is NaN
	; b is Inf: x/inf = 0
	jp	__div_zero
__div_b_ok:
	; Check b == 0
	ld	a, 7(ix)
	and	#0x7F
	or	6(ix)
	or	5(ix)
	or	4(ix)
	jr	nz, __div_b_nz
	; b == 0: check if a == 0 too
	ld	a, -1(ix)
	and	#0x7F
	or	-2(ix)
	or	-3(ix)
	or	-4(ix)
	jp	z, __div_nan		; 0/0 = NaN
	jp	__div_inf		; x/0 = inf
__div_b_nz:
	; Check a == 0
	ld	a, -1(ix)
	and	#0x7F
	or	-2(ix)
	or	-3(ix)
	or	-4(ix)
	jp	z, __div_zero		; 0/x = 0
__div_unpack_a:

	; --- Unpack a (dividend) ---
	ld	a, -1(ix)
	add	a, a
	ld	b, a
	ld	a, -2(ix)
	rlca
	and	#1
	or	b
	ld	c, a		; C = exp_a
	or	a
	jr	nz, __div_a_nrm
	; Denormal a
	ld	a, -2(ix)
	and	#0x7F
	ld	-8(ix), a
	ld	c, #1
	jr	__div_a_up
__div_a_nrm:
	ld	a, -2(ix)
	or	#0x80
	ld	-8(ix), a
__div_a_up:
	ld	a, -3(ix)
	ld	-9(ix), a
	ld	a, -4(ix)
	ld	-10(ix), a
	ld	-6(ix), c	; exp_a saved

	; --- Unpack b (divisor) ---
	ld	a, 7(ix)
	add	a, a
	ld	b, a
	ld	a, 6(ix)
	rlca
	and	#1
	or	b
	ld	c, a		; C = exp_b
	or	a
	jr	nz, __div_b_nrm
	; Denormal b
	ld	a, 6(ix)
	and	#0x7F
	ld	-11(ix), a
	ld	c, #1
	jr	__div_b_up
__div_b_nrm:
	ld	a, 6(ix)
	or	#0x80
	ld	-11(ix), a
__div_b_up:
	ld	a, 5(ix)
	ld	-12(ix), a
	ld	a, 4(ix)
	ld	-13(ix), a

	; --- Calculate exponent ---
	; result_exp = exp_a - exp_b + 127
	ld	l, -6(ix)
	ld	h, #0
	ld	e, c		; C still has exp_b
	ld	d, h
	or	a
	sbc	hl, de		; HL = exp_a - exp_b
	ld	de, #127
	add	hl, de		; HL = exp_a - exp_b + 127
	bit	7, h
	jr	nz, __div_exp_neg
	; Non-negative: check overflow
	ld	a, h
	or	a
	jp	nz, __div_inf	; overflow (> 255)
	ld	a, l
	cp	#255
	jp	nc, __div_inf
	or	a
	jr	z, __div_exp_denorm
	ld	-6(ix), a	; store exp (1..254)
	jr	__div_pre_norm
__div_exp_denorm:
	; exp = 0: set denorm flag in sign byte, store exp=1
	ld	a, -5(ix)
	or	#0x41		; bit 6 (denorm flag) + base_shift=1
	ld	-5(ix), a
	ld	a, #1
	ld	-6(ix), a
	jr	__div_pre_norm
__div_exp_neg:
	; Negative exponent: check if salvageable for subnormal
	ld	a, h
	inc	a
	jp	nz, __div_zero	; H != 0xFF → exp < -256 → zero
	ld	a, l
	cp	#0xE9
	jp	c, __div_zero	; exp < -23 → zero
	; base_shift = 1 - L (2..24)
	ld	a, #1
	sub	l
	ld	c, a		; C = base_shift
	ld	a, -5(ix)
	or	#0x40		; set denorm flag
	or	c		; OR in base_shift
	ld	-5(ix), a
	ld	a, #1
	ld	-6(ix), a	; store exp=1
__div_pre_norm:

	; --- Pre-normalize ---
	; If dividend < divisor, shift dividend left by 1 and decrement exponent.
	; This ensures the first quotient bit is always 1.
	ld	a, -10(ix)
	sub	-13(ix)
	ld	a, -9(ix)
	sbc	a, -12(ix)
	ld	a, -8(ix)
	sbc	a, -11(ix)
	jr	nc, __div_no_pre	; dividend >= divisor
	; dividend < divisor: shift left (carry from shift saved as overflow flag)
	sla	-10(ix)
	rl	-9(ix)
	rl	-8(ix)
	ld	a, #0		; don't use xor a — it clears carry!
	adc	a, #0
	ld	-7(ix), a	; save carry as initial overflow flag
	dec	-6(ix)		; exp >= 0 always (min: 1→0)
	jr	__div_loop_start
__div_no_pre:
	xor	a
	ld	-7(ix), a	; clear overflow flag

	; --- 24-bit restoring division ---
	; Dividend/remainder: -8..-10(ix) (24 bits)
	; Divisor: -11..-13(ix) (24 bits, fixed)
	; Quotient: L:D:E (24 bits, shifted left, new bit into E[0])
	; -7(ix) = overflow flag from remainder shift
__div_loop_start:
	; Remainder A:H:L, divisor C:D:E, overflow of the last remainder
	; shift in the carry. __div_byte makes 8 quotient bits in B; 3 calls
	; give the 24 bits.
	ld	h, -9(ix)
	ld	l, -10(ix)
	ld	c, -11(ix)
	ld	d, -12(ix)
	ld	e, -13(ix)
	ld	a, -7(ix)
	rra			; overflow flag -> carry
	ld	a, -8(ix)
	call	__div_byte
	push	bc		; quotient[23:16]
	call	__div_byte
	push	bc		; quotient[15:8]
	call	__div_byte	; quotient[7:0] in B
	ld	-8(ix), a	; remainder and overflow back to the frame
	ld	-9(ix), h
	ld	-10(ix), l
	ld	a, #0		; keeps the carry
	adc	a, #0
	ld	-7(ix), a
	ld	e, b
	pop	bc
	ld	d, b
	pop	bc
	ld	l, b

	; --- After 24 iterations ---
	; L:D:E = 24-bit quotient with MSB at L[7] (guaranteed by pre-normalization)
	; Remainder in -8..-10(ix), overflow flag in -7(ix)
	; Get guard bit for rounding: one more compare
	ld	a, -7(ix)
	or	a
	jr	nz, __div_guard1
	ld	a, -10(ix)
	sub	-13(ix)
	ld	a, -9(ix)
	sbc	a, -12(ix)
	ld	a, -8(ix)
	sbc	a, -11(ix)
	jr	c, __div_no_rnd		; guard=0, no rounding
__div_guard1:
	; Guard bit = 1. Subtract to get sticky remainder.
	ld	a, -10(ix)
	sub	-13(ix)
	ld	-10(ix), a
	ld	a, -9(ix)
	sbc	a, -12(ix)
	ld	-9(ix), a
	ld	a, -8(ix)
	sbc	a, -11(ix)
	ld	-8(ix), a
	; Sticky = (remaining remainder != 0)
	ld	a, -8(ix)
	or	-9(ix)
	or	-10(ix)
	jr	nz, __div_rnd_up	; guard=1, sticky=1 → round up
	; guard=1, sticky=0 → ties-to-even: check E[0]
	bit	0, e
	jr	z, __div_no_rnd		; even → don't round
__div_rnd_up:
	inc	e
	jr	nz, __div_no_rnd
	inc	d
	jr	nz, __div_no_rnd
	inc	l
	jr	nz, __div_no_rnd
	; Mantissa overflowed to 0: set implicit bit, bump exponent
	ld	l, #0x80
	inc	-6(ix)
	ld	a, -6(ix)
	cp	#255
	jp	z, __div_inf
__div_no_rnd:
	; --- Pack result ---
	; L:D:E = significand with L[7] = implicit 1
	; -6(ix) = exponent, -5(ix) = sign
	bit	6, -5(ix)	; check denorm flag
	jr	nz, __div_denorm_check
	; No denorm flag: check if exp became 0
	ld	a, -6(ix)
	or	a
	jr	z, __div_denorm_s1
__div_normal_pack:
	; A = exponent (1-254)
	ld	b, a
	ld	a, l
	and	#0x7F
	bit	0, b
	jr	z, __div_pk0
	or	#0x80		; exp bit 0 into L[7]
__div_pk0:
	ld	l, a
	ld	a, b
	srl	a		; exp >> 1
	ld	b, a		; save exp>>1
	ld	a, -5(ix)
	and	#0x80		; mask sign only
	or	b
	ld	h, a
	jr	__div_done
__div_denorm_s1:
	; Simple denorm: shift=1 (exp was 1, pre-norm decremented to 0)
	srl	l
	rr	d
	rr	e
	ld	a, -5(ix)
	and	#0x80
	ld	h, a
	jr	__div_done
__div_denorm_check:
	; Denorm flag set: compute actual_exp = exp - base_shift
	ld	a, -5(ix)
	and	#0x3F		; base_shift
	ld	c, a		; C = base_shift
	ld	a, -6(ix)	; exp
	sub	c		; A = actual_exp
	bit	7, a
	jr	nz, __div_denorm_neg
	or	a
	jr	z, __div_denorm_zero
	; actual_exp > 0: normal after all
	jr	__div_normal_pack
__div_denorm_neg:
	; actual_exp < 0: shift = 1 - actual_exp
	ld	b, a
	ld	a, #1
	sub	b
	jr	__div_denorm_shift
__div_denorm_zero:
	ld	a, #1
__div_denorm_shift:
	ld	b, a		; B = shift count
__div_denorm_lp:
	srl	l
	rr	d
	rr	e
	dec	b
	jr	nz, __div_denorm_lp
	; Pack as subnormal (exp=0)
	ld	a, -5(ix)
	and	#0x80		; sign only
	ld	h, a
__div_done:
	ld	sp, ix
	pop	ix
	pop	bc		; return address (BC safe: not in HLDE return)
	inc	sp
	inc	sp
	inc	sp
	inc	sp		; callee-cleanup: skip 4 bytes of stack args
	push	bc
	ret
__div_nan:
	ld	hl, #0x7FC0
	ld	de, #0
	jr	__div_done
__div_inf:
	ld	a, -5(ix)
	or	#0x7F
	ld	h, a
	ld	l, #0x80
	ld	d, #0
	ld	e, #0
	jr	__div_done
__div_zero:
	ld	a, -5(ix)
	ld	h, a
	ld	l, #0
	ld	d, l
	ld	e, l
	jr	__div_done

; __div_byte: 8 steps of the division (see above)
__div_byte:
	jr	c, __db_s0	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r0
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q0
__db_s0:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q0
__db_r0:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q0:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s1	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r1
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q1
__db_s1:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q1
__db_r1:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q1:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s2	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r2
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q2
__db_s2:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q2
__db_r2:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q2:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s3	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r3
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q3
__db_s3:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q3
__db_r3:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q3:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s4	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r4
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q4
__db_s4:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q4
__db_r4:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q4:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s5	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r5
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q5
__db_s5:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q5
__db_r5:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q5:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s6	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r6
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q6
__db_s6:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q6
__db_r6:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q6:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	jr	c, __db_s7	; overflow: remainder > divisor
	sbc	hl, de		; (carry is 0 here)
	sbc	a, c
	jr	c, __db_r7
	scf			; remainder >= divisor: quotient bit 1
	jr	__db_q7
__db_s7:
	or	a
	sbc	hl, de
	sbc	a, c
	scf
	jr	__db_q7
__db_r7:
	add	hl, de		; restore, quotient bit 0
	adc	a, c
	or	a
__db_q7:
	rl	b
	add	hl, hl		; remainder << 1, overflow -> carry
	rla
	ret
