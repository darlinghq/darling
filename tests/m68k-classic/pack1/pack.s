| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'PACK' resource 1 of the pack1 fixture, a package of the application's own: FUNCTION Times6 (n: INTEGER): INTEGER, reached through _Pack1 with
| n on top of the stack as a package's selector is (Inside Macintosh volume I, "Package Manager": the trap reads the 'PACK' resource and jumps to it,
| with the stack as the caller of the trap left it).
	.text
pack:
	move.l (sp)+,a0			| the return address
	move.w (sp)+,d0
	muls #6,d0
	move.w d0,(sp)			| the result
	jmp (a0)
