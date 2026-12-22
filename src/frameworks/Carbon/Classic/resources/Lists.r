// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// 'LDEF' 0, the System's standard list definition (Inside Macintosh: Macintosh Toolbox Essentials, List Manager, "Defining Your Own List":
// the standard definition is the 'LDEF' resource 0 of the System, and a list definition of a program may call it with GetResource, HLock and a
// JSR for the messages it does not handle itself).
//
// The code is a stub of five instructions that hands the call to Darling's standard list definition (HIToolbox ListManager.c) through the
// List Manager package trap with a selector that is not one of the package's (the classic run loop serves it, classic_run.c,
// serve_standard_ldef). The parameters are those of a list definition procedure, Pascal order, popped by the callee:
//     PROCEDURE ListDef (lMessage: INTEGER; lSelect: BOOLEAN; VAR lRect: Rect; lCell: Cell; lDataOffset, lDataLen: INTEGER; lHandle: ListHandle);
// The stub, in the assembly of the m68k-elf binutils:
//     move.w #0x7FFF,-(sp)        3F3C 7FFF   the selector of the standard definition
//     .word  0xA9E7               A9E7        _Pack0
//     move.l (sp)+,a0             205F        the return address of the caller
//     lea    20(sp),sp            4FEF 0014   the 20 bytes of parameters
//     jmp    (a0)                 4ED0
// See PROVENANCE.md (LDEF-1).

data 'LDEF' (0, "standard list definition") {
    $"3F3C 7FFF"            // move.w #$7FFF,-(sp)
    $"A9E7"                 // _Pack0
    $"205F"                 // move.l (sp)+,a0
    $"4FEF 0014"            // lea 20(sp),sp
    $"4ED0"                 // jmp (a0)
};
