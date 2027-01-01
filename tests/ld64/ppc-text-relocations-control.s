# Copyright (C) 2026 Lubos Dolezel

	.text
	.globl _control_entry
_control_entry:
	.long _data_target
	blr
