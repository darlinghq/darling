; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Lubos Dolezel

.p816

left	= $00
right	= $04
product	= $08
quot	= $10
rem	= $14
factor	= $18
dividend = $20
crc	= $24
data	= $2000

.segment "CODE"
	clc
	xce
	rep	#$30
	.a16
	.i16

	; Shift the multiplicand left as the multiplier shifts right.
	stz	product
	stz	product+2
	stz	product+4
	stz	product+6
	lda	left
	sta	factor
	lda	left+2
	sta	factor+2
	stz	factor+4
	stz	factor+6
	lda	right
	sta	dividend
	lda	right+2
	sta	dividend+2
	ldx	#32
multiply:
	lsr	dividend+2
	ror	dividend
	bcc	next_product_bit
	clc
	lda	product
	adc	factor
	sta	product
	lda	product+2
	adc	factor+2
	sta	product+2
	lda	product+4
	adc	factor+4
	sta	product+4
	lda	product+6
	adc	factor+6
	sta	product+6
next_product_bit:
	asl	factor
	rol	factor+2
	rol	factor+4
	rol	factor+6
	dex
	bne	multiply

	; Bring down one dividend bit and subtract when the remainder is large enough.
	lda	left
	sta	dividend
	lda	left+2
	sta	dividend+2
	stz	quot
	stz	quot+2
	stz	rem
	stz	rem+2
	ldx	#32
divide:
	asl	quot
	rol	quot+2
	asl	dividend
	rol	dividend+2
	rol	rem
	rol	rem+2
	bcs	subtract
	lda	rem+2
	cmp	right+2
	bcc	next_quotient_bit
	bne	subtract
	lda	rem
	cmp	right
	bcc	next_quotient_bit
subtract:
	sec
	lda	rem
	sbc	right
	sta	rem
	lda	rem+2
	sbc	right+2
	sta	rem+2
	inc	quot
next_quotient_bit:
	dex
	bne	divide

	; Reflected CRC-32 with the low bit supplying the feedback.
	lda	#$ffff
	sta	crc
	sta	crc+2
	ldx	#0
next_byte:
	sep	#$20
	.a8
	lda	a:data,x
	eor	crc
	sta	crc
	rep	#$20
	.a16
	ldy	#8
crc_bit:
	lsr	crc+2
	ror	crc
	bcc	next_crc_bit
	lda	crc
	eor	#$8320
	sta	crc
	lda	crc+2
	eor	#$edb8
	sta	crc+2
next_crc_bit:
	dey
	bne	crc_bit
	inx
	cpx	#$1000
	bne	next_byte
	lda	crc
	eor	#$ffff
	sta	crc
	lda	crc+2
	eor	#$ffff
	sta	crc+2
	stp
