// SPDX-License-Identifier: GPL-3.0-only
// Resource fork of the CFM-68K application fixture, for Darling's Rez (src/buildtools/Rez). build.sh runs it in the
// directory that holds the raw resources: code0.bin to code2.bin (the CODE segments, assembled and linked) and
// cfrg.bin, rseg0.bin, rseg1.bin (written by gen_container.py).
//
// cfrg 0: "Mac OS Runtime Architectures" (RT) Listing 1-2, 1-3, 1-8. rseg 0: RT Figure 9-5, 9-8 and 9-9; its secondary
// resource ID names rseg 1. rseg 1: a PEF container, RT chapter 8 and 9-10; purgeable because CFM releases it after
// preparation. CODE 0 to 2: RT Figure 9-4 and 9-1, 9-2. SIZE -1: Inside Macintosh: Processes, ch. 4 Process Manager,
// "SIZE resource": flags 0x0080 is is32BitCompatible, then the preferred and the minimum partition size (128 KB, 96 KB).

data 'cfrg' (0) {
    $$read("cfrg.bin")
};

data 'rseg' (0) {
    $$read("rseg0.bin")
};

data 'rseg' (1, purgeable) {
    $$read("rseg1.bin")
};

data 'CODE' (0) {
    $$read("code0.bin")
};

data 'CODE' (1, purgeable) {
    $$read("seg1.bin")
};

data 'CODE' (2, purgeable) {
    $$read("seg2.bin")
};

data 'SIZE' (-1) {
    $"0080"      // flags: is32BitCompatible
    $"00020000"  // preferred size
    $"00018000"  // minimum size
};
