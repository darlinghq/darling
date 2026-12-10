// SPDX-License-Identifier: GPL-3.0-only
// 'DLOG' -3999 and -4000, the dialog templates of the Standard File Package (SFPutFile: putDlgID, SFGetFile:
// getDlgID).
//
// IDs: IM: Files, "Standard File Package": putDlgID = -3999, getDlgID = -4000. A program reads the template with
//   GetResource to centre or place the dialog before it calls the package.
// Format: IM: Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources" (the 'DLOG' resource): boundsRect
//   (top, left, bottom, right), procID, visible, a filler byte, goAway, a filler byte, refCon, the ID of the 'DITL'
//   resource, then the title as a Pascal string (here empty, with a pad byte to an even length).
// Values: GUESS. IM prints no rectangle for these two templates. The sizes are those of the dialogs Darling's
//   Standard File puts up (176 by 348 for the put dialog, 162 by 348 for the get dialog), the top left corner is 0, 0,
//   the window is a modal dialog box (procID dBoxProc, 1) that is visible and has no close box, and the refCon is 0.
//   The 'DITL' ID is the ID of the template (the convention for the dialogs of the package). There is no 'DITL'
//   resource: Darling's Standard File builds its own items, so a program that calls GetNewDialog on these templates
//   does not get a dialog. See PROVENANCE.md (DLOG-1).

data 'DLOG' (-3999, "putDlgID") {
    $"0000 0000 00B0 015C"  // boundsRect: top 0, left 0, bottom 176, right 348
    $"0001"                 // procID: dBoxProc
    $"01 00"                // visible, filler
    $"00 00"                // goAway (no), filler
    $"00000000"             // refCon
    $"F061"                 // DITL ID -3999
    $"00 00"                // title: empty Pascal string, pad byte
};

data 'DLOG' (-4000, "getDlgID") {
    $"0000 0000 00A2 015C"  // boundsRect: top 0, left 0, bottom 162, right 348
    $"0001"                 // procID: dBoxProc
    $"01 00"                // visible, filler
    $"00 00"                // goAway (no), filler
    $"00000000"             // refCon
    $"F060"                 // DITL ID -4000
    $"00 00"                // title: empty Pascal string, pad byte
};
