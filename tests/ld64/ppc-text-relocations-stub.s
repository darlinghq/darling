# Copyright (C) 2026 Lubos Dolezel

	.text
	.globl _stub_reference
_stub_reference:
	lis r3,ha16(_imported_function)
	addi r3,r3,lo16(_imported_function)
	ba _imported_function

	.globl dyld_stub_binding_helper
dyld_stub_binding_helper:
	blr
