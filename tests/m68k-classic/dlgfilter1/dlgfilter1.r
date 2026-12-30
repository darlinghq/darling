// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The dialog of the modal filter fixture: 'DLOG' 128 (a 200 by 100 dialog box, invisible, as programs make one that they show when it is set
// up) with 'DITL' 128, a button "OK". Format: IM Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources" and "Item List Resource".

data 'DLOG' (128, "modal filter") {
    $"003C0028 00A000F0 0001 00 00 00 00 00000000 0080 00"
};

data 'DITL' (128, "modal filter items") {
    $"0000 00000000 0040 0010 0054 0064 04 02 4F4B"
};
