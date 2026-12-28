# Copyright (C) 2026 Lubos Dolezel

	.text
	.globl _pic_entry
_pic_entry:
	bcl 20,31,Lpic_base
Lpic_base:
	mflr r3
	addis r3,r3,ha16(_pic_target - Lpic_base)
	addi r3,r3,lo16(_pic_target - Lpic_base)
	blr
	.p2align 2
_pic_target:
	.long 0
