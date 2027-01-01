| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'WDEF' 128 of the menu strip fixture wdefstrip1: a window definition function that answers every message with 0 (Inside Macintosh:
| Macintosh Toolbox Essentials, Window Manager, "Writing Your Own Window Definition Function": FUNCTION MyWindow(varCode: Integer;
| theWindow: WindowPtr; message: Integer; param: LongInt): LongInt).
	.text
	move.l (sp)+,a0
	lea 12(sp),sp
	clr.l (sp)
	jmp (a0)
