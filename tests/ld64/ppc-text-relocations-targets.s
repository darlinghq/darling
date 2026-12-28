# Copyright (C) 2026 Lubos Dolezel

	.data
	.globl _data_target
	.p2align 2
_data_target:
	.long 0

	.comm _common_target,4,2

	.globl _absolute_target
	.set _absolute_target,0x12344000

	.text
	.globl _absolute_branch_target
_absolute_branch_target:
	blr
