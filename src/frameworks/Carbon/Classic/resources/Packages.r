// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// 'PACK', the System's packages (Inside Macintosh volume I, Package Manager; the List Manager is package 0, volume IV): a program may get
// the resource of a package, to have it in memory before it needs it, and takes NULL as "no room" or "no such file". The routines of a
// package are reached through its trap (_Pack0 ... _Pack7), which Darling serves itself, so the resource holds no code that runs: one RTS.
// See PROVENANCE.md (PACK-1).

data 'PACK' (0, "List Manager") {
    $"4E75"                 // rts
};

data 'PACK' (2, "Disk Initialization") {
    $"4E75"                 // rts
};

data 'PACK' (3, "Standard File") {
    $"4E75"                 // rts
};

data 'PACK' (4, "Floating-Point Arithmetic") {
    $"4E75"                 // rts
};

data 'PACK' (5, "Transcendental Functions") {
    $"4E75"                 // rts
};

data 'PACK' (6, "International Utilities") {
    $"4E75"                 // rts
};

data 'PACK' (7, "Binary-Decimal Conversion") {
    $"4E75"                 // rts
};
