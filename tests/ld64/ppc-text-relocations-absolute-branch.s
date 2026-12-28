# Copyright (C) 2026 Lubos Dolezel

	.text
	.globl _absolute_branch_entry
_absolute_branch_entry:
	ba _absolute_branch_target
	blr
