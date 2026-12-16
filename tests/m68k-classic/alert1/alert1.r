// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// The alert of the alert fixtures: 'ALRT' 128 (a 300 by 120 alert, its items 'DITL' 128, stages 4444: every stage draws the box) with a default
// button "OK" (70 by 20, at 226,86 of the content) and a static text. Format: IM Macintosh Toolbox Essentials, Dialog Manager, "Alert Resources" and
// "Item List Resource" (the item list: the count minus one, then for each item a placeholder long, the rectangle, the type byte and the length
// byte, and the text padded to an even length).

data 'ALRT' (128, "alert") {
    $"003C002800B4015400804444"
};

data 'DITL' (128, "alert items") {
    $"000100000000005600E2006A01280402"
    $"4F4B00000000000E0014004A01180824"
    $"546865206469736B2069732066756C6C"
    $"2E204E6F7468696E6720776173207361"
    $"7665642E"
};
