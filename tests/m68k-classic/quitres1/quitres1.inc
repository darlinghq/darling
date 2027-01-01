| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants for quitres1. Trap frames follow Inside Macintosh.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewHandle, 0xA122
	.set _CreateResFile, 0xA9B1
	.set _OpenResFile, 0xA997
	.set _AddResource, 0xA9AB
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set BELOW_A5, 256
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
