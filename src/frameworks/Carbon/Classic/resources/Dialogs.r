// SPDX-License-Identifier: GPL-3.0-only
// 'DLOG' -3999 and -4000, the dialog templates of the Standard File Package (SFPutFile: putDlgID, SFGetFile:
// getDlgID).
//
// IDs: IM: Files, "Standard File Package": putDlgID = -3999, getDlgID = -4000. A program reads the template with
//   GetResource to centre or place the dialog before it calls the package.
// Format: IM: Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources" (the 'DLOG' resource): boundsRect
//   (top, left, bottom, right), procID, visible, a filler byte, goAway, a filler byte, refCon, the ID of the 'DITL'
//   resource, then the title as a Pascal string (here empty, with a pad byte to an even length).
// Values: GUESS. IM prints no rectangle for these templates. The sizes and item rectangles are those of the dialogs
//   Darling's Standard File puts up (176 by 348 for the put dialog, 162 by 348 for the get dialog), the top left corner
//   is 0, 0, the window is a modal dialog box (procID dBoxProc, 1) that is visible and has no close box, the refCon is 0
//   and the 'DITL' ID is the ID of the template (the convention for the dialogs of the package). See PROVENANCE.md (DLOG-1).
// Item lists: the numbers and kinds of items are those of IM volume I, "The Standard File Package" (Save or Open 1,
//   Cancel 2 or 3, prompt 3 and name 7 of the put dialog, Eject 5, Drive 6, user items for the disk name and the list).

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

data 'DITL' (-3999, "putDlgID") {
    $"0008"  // number of items minus 1
    $"00000000007200F800860154040453617665"  // item 1: Save
    $"00000000009000F800A40154040643616E63656C"  // item 2: Cancel
    $"00000000007E0008008E00E80800"  // item 3
    $"0000000000060008001A00E80000"  // item 4
    $"00000000002200F8003601548405456A65637400"  // item 5: Eject
    $"00000000003E00F8005201540405447269766500"  // item 6: Drive
    $"000000000092000A00A400E61000"  // item 7
    $"0000000000220008007800D80000"  // item 8
    $"00000000002200D8007800E80000"  // item 9
};

data 'DITL' (-4000, "getDlgID") {
    $"0007"  // number of items minus 1
    $"00000000006400F80078015404044F70656E"  // item 1: Open
    $"0000000000000000000000008000"  // item 2
    $"00000000008200F800960154040643616E63656C"  // item 3: Cancel
    $"0000000000060008001A00E80000"  // item 4
    $"00000000002200F8003601548405456A65637400"  // item 5: Eject
    $"00000000003E00F8005201540405447269766500"  // item 6: Drive
    $"0000000000220008009400D80000"  // item 7
    $"00000000002200D8009400E80000"  // item 8
};
