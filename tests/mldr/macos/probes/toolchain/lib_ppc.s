; SPDX-License-Identifier: GPL-3.0-only
; Dylib test: a local data pointer (rebase), an imported data pointer (bind) and a call through a lazy stub.
	.text
	.globl	_callext
_callext:
	mflr	r0
	stw	r0, 8(r1)
	stwu	r1, -64(r1)
	bl	_ext
	addi	r1, r1, 64
	lwz	r0, 8(r1)
	mtlr	r0
	blr
	.data
	.globl	_ptr_local
_ptr_local:	.long	_callext
	.globl	_ptr_ext
_ptr_ext:	.long	_ext
