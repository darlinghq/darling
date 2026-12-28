// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// 'CDEF' 0, the System's standard definition of buttons, checkboxes and radio buttons (Inside Macintosh: Macintosh Toolbox Essentials,
// Control Manager, "Control Definition IDs"; a program's own control definition may get it with GetResource, HLock and a JSR for the
// messages it passes on).
//
// The code is a stub of five instructions that hands the call to Darling's standard controls (HIToolbox Controls.c) through the List
// Manager package trap with a selector that is not one of the package's (classic_run.c, serve_standard_cdef). The parameters are those of
// a control definition function, Pascal order, popped by the callee:
//     FUNCTION MyControlDef (varCode: INTEGER; theControl: ControlRef; message: INTEGER; param: LongInt): LongInt;
// The stub, in the assembly of the m68k-elf binutils:
//     move.w #0x7FFE,-(sp)        3F3C 7FFE   the selector of the standard definition
//     .word  0xA9E7               A9E7        _Pack0
//     move.l (sp)+,a0             205F        the return address of the caller
//     lea    12(sp),sp            4FEF 000C   the 12 bytes of parameters
//     jmp    (a0)                 4ED0
// See PROVENANCE.md (CDEF-1).

data 'CDEF' (0, "standard button definition") {
    $"3F3C 7FFE"            // move.w #$7FFE,-(sp)
    $"A9E7"                 // _Pack0
    $"205F"                 // move.l (sp)+,a0
    $"4FEF 000C"            // lea 12(sp),sp
    $"4ED0"                 // jmp (a0)
};
