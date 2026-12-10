# Dynarmic backend checks

Use an x86-64 Linux host with Clang, Boost headers, the host fmt CMake package,
and the pinned [x86sim/dynarmic checkout](https://github.com/x86sim/dynarmic/tree/e3ab5d90af011e68dbe6bcca78b95a80d6e8b35c).
Initialize its mcl, robin-map, Xbyak, Zycore, and Zydis submodules if using
bundled dependencies. The configure step uses the supplied source and installed
packages and does not download dependencies.

```sh
cmake -S . -B build -DWITH_DYNARMIC=ON \
  -DDYNARMIC_SOURCE_DIR=/absolute/path/to/dynarmic \
  -DDYNARMIC_USE_BUNDLED_EXTERNALS=ON
cmake --build build --target mldr mldr_dynarmic_test mldr_rpc_arch_test
ctest --test-dir build -R 'mldr_(dynarmic|rpc_arch)$' --output-on-failure
```

With this build installed, cross-assemble and statically link the smoke fixture
using Clang and Darling's cctools `ld64`. Sign it using the build's
`adhoc-sign`, then launch it from an isolated Darling prefix.

```sh
clang -target arm64-apple-macos11 -c tests/mldr/dynarmic-guest.S -o dynarmic-guest.o
"$ld64" -arch arm64 -static -e _start -platform_version macos 11.0 11.0 \
  -o dynarmic-guest dynarmic-guest.o
"$adhoc_sign" ./dynarmic-guest
darling shell "/Volumes/SystemRoot$PWD/dynarmic-guest"
```

Expect exit status 42. The fixture checks the static ARM64 argument stack,
executes a guest exclusive load and store, and exits through Darwin's ARM64
BSD trap ABI. A build with Dynarmic disabled rejects the ARM64 executable.

Use the same assembly, link and launch commands with `dynarmic-vm-guest.S`
to exercise Linux AArch64 `mmap`, `mprotect` and `munmap`. Expect exit status
43. This program executes two versions of generated code at the same address.
The `mldr_arm64_vm` CTest checks partial changes and verifies that guest VM
operations preserve host mappings.

## Dynamic startup

Build Darling's `system_loader` and `libSystem.B.dylib` with
`-DDARLING_ARCHS=arm64 -DDARLING_SKIP_EMPTY_SLICES=ON`. The test prefix must
provide the ARM64 dyld at `/usr/lib/dyld` and the ARM64 slices of libSystem and
its dependencies at their install names. Keep the native slices in a prefix
that also runs the x86-64 launcher and services.

Assemble `dynarmic-dyld-guest.S` with the same Clang target. Use the normal
dynamic link with `ld64 -arch arm64 -e _main -platform_version macos 11.0
11.0` and the ARM64 `libSystem.B.dylib` and re-exports. Sign the executable
with `adhoc-sign`, then launch it through `darling shell` as above. Expect
exit status 44. The program calls libSystem's `getpid` after Apple dyld
resolves the import.

## Guest pthreads

Assemble and link `dynarmic-pthread-guest.S` using the dynamic smoke commands
above, sign it, and launch it through `darling shell`. Expect exit status 46.
The program creates and joins a pthread. The worker checks its own
`pthread_self` against its ARM64 read-only thread pointer and returns a value
to the parent.

The ordinary pthread path requires Linux `futex_waitv`. The current backend
supports caller-allocated pthread objects. Workqueues, signal delivery,
general ELF symbol calls, and arm64e require further support.
