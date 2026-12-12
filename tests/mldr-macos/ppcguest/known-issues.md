# Known issues: ppcguest

- Duplication: `guest_ptr`, `guest_ok`, `host_fd`, `guest_path`, the fd table, `guest_mmap` and the alarm handler in `ppcg_host.c` are
  adapted from `src/startup/mldr-macos/emu/fex/fex_host.cpp` and `src/startup/mldr-macos/emu/ppc/ppc_host.c`; `regions.py` is a near copy of `tests/mldr-macos/x86guest/regions.py`. A shared guest-syscall module is the fix.
- `build_start` copies at most 256 environment entries; the rest are dropped without a message.
- A `guest_path` read that runs past the top of the window exits 70 (the window check) instead of returning EFAULT.
- Engine loads and stores are not checked against the gmem table: a 4K page unmapped inside a populated 16K host page can be read and written by guest code.
- Stock classic ppc binaries (stubs, lazy binding, `-macosx_version_min` below 10.6) need a classic relocation binder, which does not exist.
