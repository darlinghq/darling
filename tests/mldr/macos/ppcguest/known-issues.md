# Known issues: ppcguest

- `build_start` copies at most 256 environment entries; the rest are dropped without a message.
- A `guest_path` read that runs past the top of the window exits 70 (the window check) instead of returning EFAULT.
- Engine loads and stores are not checked against the gmem table: a 4K page unmapped inside a populated 16K host page can be read and written by guest code.
- Stock classic ppc binaries (stubs, lazy binding, `-macosx_version_min` below 10.6) need a classic relocation binder, which does not exist.
- `ppcg_host.c` has no MAP_SHARED and no MAP_FIXED; `libsystem_bsd.c` is built with `-DNO_MMAP_SHARED` for ppc.
- ppc `stat` is the legacy 96-byte layout (BSD 188 to 190, 32-bit inode, EOVERFLOW above it); the 64-bit-inode ppc layout (BSD 338 to 340) is not offered: its 8-byte member alignment could not be established without a ppc kernel.
