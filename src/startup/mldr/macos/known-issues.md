# Known issues: FEX x86 harness (`emu/fex/macos/fex_host.cpp`)

- The 4K-over-16K software layer (`gmem`) is not wired into the FEX harness yet, so a guest `mprotect` of a single 4K page
  inside a 16K host page is a no-op: the host cannot protect at 4K, and only 16K-aligned `PROT_NONE` ranges fault. Seen with a
  review guest that protects one 4K page and then stores, loads or runs a locked add on it (the access succeeds instead of
  exiting 70). The misaligned-access fix does not change this.
- Misaligned locked operations that split a cache line use FEX's dual CAS (`StrictInProcessSplitLocks` is not set), which is not
  atomic across threads. See PROVENANCE.md. The harness runs a single guest thread, so nothing observes it.

# Known issues: dmac front end (`dmac/`)

- A guest can exit 64 to 69 like dmac does; only the `dmac:` stderr prefix tells them apart.
- dmac and the engine each parse the fat header. A file dmac accepts and an engine rejects fails loud with the
  engine's own status (66 or 70 from the engine, not from dmac).
- `fex/macos/mkguest.py` builds an x86_64 Mach-O for hello only, so `run.sh` checks engine status passthrough with
  the i386 exit 3 guest and the arm64 exit 7 and 3 guests.
- `libsys.sh` reuses the guests the arch harnesses build and does not build them itself; run those first.
  Its `hello` rows have no host build (x86_64 `hello_ref` needs Rosetta), so their stdout is checked against the
  harnesses' literal text.
- `corpora.sh` needs the CLI corpus builds and engines from the `*_cli_corpus.sh` scripts, which are on another
  stack; until the stacks meet it SKIPs without `CORPUS_*`, and it carries a copy of their fixture recipe.
- `diff.sh` does not compare stderr beyond the engine banner (engines print run-specific lines), directory sizes or
  times, hardlinks, extended attributes or file flags; a guest that differs only there passes.
- `libsys.sh` runs `libc_misc`, `wcsort` and `printf_conf` of `dyld-port/libc.sh`'s six arm64 programs. It leaves out
  `tty_probe` (needs a pty), `strerr_probe` (checks our own table, not a host diff) and `malloc_stress`, whose host
  build prints FAIL lines on this host: libc.sh's "malloc stress" row compares ours with that output and passes
  because both agree, so it does not show that our allocator passes its own checks.
- Bundles: only UTF-8 XML `Info.plist` files are read (a byte order mark is allowed); binary plists, UTF-16 files,
  CDATA sections and DOCTYPE internal subsets are refused (71). The reader checks the structure it uses (root,
  top-level dict, matched tags in skipped values) and is lax elsewhere: character references to non-characters,
  attributes and stray declarations inside the document are accepted. Only `CFBundleExecutable` is used: no `LSArchitecturePriority`, `LSMinimumSystemVersion`,
  `NSPrincipalClass`, or LaunchServices behaviour, and nothing GUI-specific.
- `ci.sh` is a local runner, not a GitHub workflow: no hosted macOS runner has the engines, the ld64 toolchain and
  the guest builds it needs. `diff_test.sh` takes about 2 minutes natively (about 9 under Rosetta).
- Some black rows are tied to today's engines and an arm64 host: `run.sh` and `bundle.sh` compare the `fex_host` /
  `ppcg_host` banner between the direct and the dmac run, `run.sh` checks `rosetta_translated=0`, and the direct runs
  name `fex_host` for x86_64 and i386. On an Intel host (x86_64 native, arm64 under an emulator) those rows need the
  host-seam engine table; they are listed for the host-portability work, not changed here.
- Not run: 68k (refused by design) and hardened or quarantined downloaded binaries.
- The guest alarm default of 10 s (status 70) belongs to `fex_host` and `ppcg_host`; dmac forwards `--alarm` only.
