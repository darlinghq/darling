# m68k cross assembler for the classic 68k fixtures

The 68k test fixtures (planned: `tests/m68k-classic/`, plan task M1t, and the CFM-68K fixtures) are written in
68020 assembly. The development machine runs Arch, which has no m68k assembler package. Debian and Ubuntu ship
`binutils-m68k-linux-gnu`, but that targets Linux, and its version differs per distribution release. This
directory builds the GNU assembler, linker and `objcopy` for `m68k-elf` from one pinned GNU binutils release, so
every host assembles the same bytes and the output is bare ELF whose `.text` is the raw code, as a `CODE` resource
needs. CI does not use it yet.

Provenance: own scripts; GNU binutils is the only input. No Apple code or binaries.

## Use

```
flock -w 3600 /tmp/agent-locks/darling-build.lock bash -c 'ulimit -v 4000000; tools/m68k-toolchain/build.sh [PREFIX]'
tools/m68k-toolchain/smoke.sh [PREFIX]
```

The prefix defaults to `$HOME/opt/m68k-toolchain`. The `flock` and `ulimit -v` wrapper is the rule for builds on
the shared development machine; outside it, run `build.sh` directly. `smoke.sh` is cheap and needs no lock.

`build.sh` downloads `binutils-$BINUTILS_VERSION.tar.xz`, checks its sha256 and sha512 against `versions.env`,
configures `--target=m68k-elf` without gprof, gprofng, linker plugin support, NLS and zstd, builds
`all-gas all-ld all-binutils`, and installs `m68k-elf-as`, `m68k-elf-ld` and `m68k-elf-objcopy`. On success it
deletes the source and build trees it made (the tarball stays; `M68K_TC_KEEP_BUILD=1` keeps the trees).

The prefix is created only at install, so a build that fails earlier leaves nothing behind. A failure during
`make install` can leave a partial install in the prefix; run `build.sh` again, which overwrites it. The build
directory is named after a digest of the configure arguments, so a different prefix configures a fresh tree.

`smoke.sh` assembles a four-instruction 68020 file (`moveq`, `extb.l`, `move.l #imm`, `rts`), links it with
`-Ttext=0`, extracts `.text` with `objcopy -O binary` from both the object and the executable, and compares the
bytes with the encoding written out in the script. It also checks that `-m68000` rejects `extb.l` with gas's
"needs 68020" error, so the CPU selection is not silently ignored.

## Configuration

`M68K_TC_PREFIX` (the argument wins), `M68K_TC_WORK` (default `$HOME/.cache/m68k-toolchain`), `M68K_TC_JOBS`
(default `nproc`), `M68K_TC_KEEP_BUILD`. The build refuses to start with less than 2000 MB free on the work
directory and on the prefix's disk, or less than 2048 MB of available memory. Host packages:
`build-essential curl xz-utils`.

The fetch, checksum and host-check helpers are in `tools/lib/fetch-verify.sh`, shared with `tools/ppc-toolchain`.

## Pin

`versions.env` holds the version, both checksums and the mirrors. The sha256 and sha512 were computed from the
tarball fetched from ftp.gnu.org. `gpg --verify` of its detached `.sig`, with the `gnu-keyring.gpg` published next
to it imported into a throwaway keyring, reported a good signature by Nick Clifton (RSA key
`3A24BC1E8FB409FA9F14371813FCEF89DD9E3C4F`, made on 2026-07-26), trust "unknown". The keyring comes from the same
origin as the tarball, so the check catches a corrupted or swapped mirror, not a compromised origin. The build
checks the pinned hashes only and does not verify the signature.

To bump binutils, download the new tarball and its `.sig`, verify the signature against a keyring you trust, and
put the new version and hashes in `versions.env`.
