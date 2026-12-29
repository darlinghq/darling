// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The dialog of the standard filter fixture: 'DLOG' 128 (a 300 by 120 dialog box, visible) with 'DITL' 128, a button "OK" (item 1) and a static
// text. Format: IM Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources" and "Item List Resource".

data 'DLOG' (128, "standard filter") {
    $"003C002800B4015400010100000000000000008000"
};

data 'DITL' (128, "standard filter items") {
    $"000100000000005600E2006A01280402"
    $"4F4B00000000000E0014004A01180824"
    $"546865206469736B2069732066756C6C"
    $"2E204E6F7468696E6720776173207361"
    $"7665642E"
};
