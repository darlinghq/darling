// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// 'WDEF' 0 and 1, the System's window definition functions (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, "Window Definition
// IDs" and "Defining Your Own Windows": the definition ID of a window is 16 times the resource ID of its definition plus a variation code; 0 has
// the document windows and dialog boxes, 1 the rounded-corner windows). A program may get the handle from windowDefProc or GetResource and call
// it for the messages that its own definition leaves to the standard one.
//
// Darling draws its standard windows itself and never calls these, so each is a stub that does nothing and answers 0 (wNoHit for wHit). The
// parameters are those of a window definition function, Pascal order, popped by the callee:
//     FUNCTION MyWindow (varCode: INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT): LONGINT;
//     move.l (sp)+,a0             205F        the return address of the caller
//     lea    12(sp),sp            4FEF 000C   the 12 bytes of parameters
//     clr.l  (sp)                 4297        the function result
//     jmp    (a0)                 4ED0
// See PROVENANCE.md (WDEF-1).

data 'WDEF' (0, "standard window definition") {
    $"205F"                 // move.l (sp)+,a0
    $"4FEF 000C"            // lea 12(sp),sp
    $"4297"                 // clr.l (sp)
    $"4ED0"                 // jmp (a0)
};

data 'WDEF' (1, "rounded-corner window definition") {
    $"205F"                 // move.l (sp)+,a0
    $"4FEF 000C"            // lea 12(sp),sp
    $"4297"                 // clr.l (sp)
    $"4ED0"                 // jmp (a0)
};

// 'MDEF' 0, the System's standard menu definition procedure (Inside Macintosh volume I, Menu Manager, "Menus in Memory"): its handle is the
// menuProc of every standard menu, and a program may call it, for a menu it draws itself or from a definition of its own. Darling draws its own
// standard menus without it, so the code is a stub that hands the call to Darling (the classic run loop serves it, classic_run.c,
// serve_standard_mdef) through the List Manager package trap with a selector that is not one of the package's, like 'LDEF' 0. The parameters
// are those of a menu definition procedure, Pascal order, popped by the callee:
//     PROCEDURE MyMenu (message: INTEGER; theMenu: MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem: INTEGER);
//     move.w #0x7FFD,-(sp)        3F3C 7FFD   the selector of the standard definition
//     .word  0xA9E7               A9E7        _Pack0
//     move.l (sp)+,a0             205F        the return address of the caller
//     lea    18(sp),sp            4FEF 0012   the 18 bytes of parameters
//     jmp    (a0)                 4ED0
// See PROVENANCE.md (MDEF-1).

data 'MDEF' (0, "standard menu definition") {
    $"3F3C 7FFD"            // move.w #$7FFD,-(sp)
    $"A9E7"                 // _Pack0
    $"205F"                 // move.l (sp)+,a0
    $"4FEF 0012"            // lea 18(sp),sp
    $"4ED0"                 // jmp (a0)
};
