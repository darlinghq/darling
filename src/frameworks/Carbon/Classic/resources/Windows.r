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
