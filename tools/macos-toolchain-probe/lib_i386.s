# SPDX-License-Identifier: GPL-3.0-only
	.text
	.globl	_callext
_callext:
	call	_ext
	ret
	.data
	.globl	_ptr_local
_ptr_local:	.long	_callext
	.globl	_ptr_ext
_ptr_ext:	.long	_ext
