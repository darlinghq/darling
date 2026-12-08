// SPDX-License-Identifier: GPL-3.0-only
// Resource fork of the M1 fixture, for Darling's Rez (src/buildtools/Rez). build.sh runs it in the directory that holds
// the raw segments code0.bin to code3.bin (the assembled and linked CODE resources), so $$read finds them.
//
// CODE 0 and CODE 1..3: Inside Macintosh: Processes, ch. 7 Segment Manager. A CODE resource's data is the segment
// as is. The attributes are Darling's choice: segments are purgeable, CODE 0 is not.
// STR 128: a Pascal string (length byte, then the characters): "Darling M1 ok".
// SIZE -1: Inside Macintosh: Processes, ch. 4 Process Manager, "SIZE resource": a flags word (0x0080 is
//   is32BitCompatible, as Darling's classic image builder reads it), the preferred and the minimum partition size in
//   bytes (128 KB and 96 KB).

data 'CODE' (0) {
    $$read("code0.bin")
};

data 'CODE' (1, purgeable) {
    $$read("code1.bin")
};

data 'CODE' (2, purgeable) {
    $$read("code2.bin")
};

data 'CODE' (3, purgeable) {
    $$read("code3.bin")
};

data 'STR ' (128) {
    $"0D" "Darling M1 ok"
};

data 'SIZE' (-1) {
    $"0080"      // flags: is32BitCompatible
    $"00020000"  // preferred size
    $"00018000"  // minimum size
};
