# T1a exec-mapping spikes (decision record)

Two research spikes from before the unified Mach-O mapper. They are kept as a record of why the
mapper is built the way it is, and they are safe to drop: nothing in the build or in
`tests/mldr/macos/run.sh` references them.

- `t1a/` (x86_64, runs under Rosetta). A launcher with no libSystem, linked at 0x7ff000000000,
  file-maps two static Mach-O images, validates headers, segments and entry, and calls across them.
  `run.sh` checks six malformed inputs are rejected and that an lldb region count separates it
  from a libSystem control (54 against 419 regions on the last run). Proved: a Mach-O can be
  mapped and run from a process dyld never touched, on the host kernel, with no host libSystem code.
- `t1a-arm64/` (arm64, no Rosetta). The kernel rejects static arm64 Mach-O, so the launcher is a
  dynamic executable with its own entry and raw `svc` syscalls. It maps in a 64 GB guest window at 0x10000000000
  at 16K pages, refuses W+X, and rejects 11 bad inputs, 5 of them crafted by `mutate.py`.
  Findings: a direct `PROT_EXEC` file mmap returns EPERM while map-then-mprotect works
  (`quirk_exec_mmap.c` pins it), and by hand the launcher was seen not to enforce code signatures
  (tampered signed data still mapped and ran; run.sh does not pin this), so signing is not a guard.

Superseded by the mapper in `src/startup/mldr/macos/macho_map.c` (and its tests in `tests/mldr/macos/`),
which maps and validates images the same way; whether it covers every check of these spikes was
not diffed. The raw syscall shims are `sys.h` and `sys_arm64.h` next to it.
Run: `bash tests/mldr/macos/spikes/t1a/run.sh`, `bash tests/mldr/macos/spikes/t1a-arm64/run.sh`
(`OUT=<dir>` overrides `build-macos/t1a*`). Needs clang, codesign, lldb; the first needs Rosetta.

Provenance: original Darling code, GPL-3.0-only. The host dyld and kernel were used only as black
boxes (run and observe); no Apple source, binary, header text or disassembly.
