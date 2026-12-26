# Private `libc++.1.dylib` (macOS port, C2b)

Builds an arm64 `libc++.1.dylib` from the pinned LLVM `darling-libcxx` checkout
(`src/startup/mldr/macos/dyld-port/fetch.sh`) at `-O2` with `-nostdinc -nostdinc++`
against our clean-room headers and private `libSystem.B.dylib`, re-exporting
`/usr/lib/libc++abi.dylib` via `LC_REEXPORT_DYLIB`.

## Scope
- **Included (40 sources):** core containers/strings/utilities, `charconv` (Ryu),
  `chrono`, `stdexcept` (built with `_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1`
  so it does not call `dlopen` for `libstdc++.6.dylib`), `system_error`,
  `memory_resource`, `random_device` (`arc4random`), and threading (`barrier`,
  `condition_variable`, `future`, `mutex`, `shared_mutex`, `thread` over
  pthreads; `atomic` uses the timed-backoff polling fallback because
  `-D_LIBCPP_SRC_INCLUDE_APPLE_AVAILABILITY_H` suppresses `_LIBCPP_USE_ULOCK`).
- **Configuration (`__config_site`):** clean-room GPL-3.0-only header selecting
  ABI version 1 (`std::__1`), pthread thread API, serial PSTL, no vendor
  availability annotations, no aligned allocation, and hardening disabled.
- **Excluded / deferred:** localization (`fstream`, `ios`, `ios.instantiations`,
  `iostream`, `locale`, `ostream`, `regex`, `strstream`), wide characters
  (`wchar_t`), `filesystem`, time zone database, standard library modules,
  `new.cpp` (unaligned `operator new`/`delete` come from `libc++abi.dylib`), and
  aligned `operator new`.

## Usage
```sh
EXT=build-macos/dyld/ext OUT=build-macos/cxx/out SKIP_FETCH=1 \
  src/startup/mldr/macos/libcxx/build.sh
```
The script verifies: zero `.sdk/` or disallowed paths in `-MD`, exact `otool -L`
dependencies (`/usr/lib/libc++.1.dylib`, `/usr/lib/libc++abi.dylib`,
`/usr/lib/libSystem.B.dylib`), `LC_REEXPORT_DYLIB` for `libc++abi.dylib`,
`nm -u` subset parity against `libSystem.tbd` plus `libc++abi.dylib`, and core
`std::__1::*` / exception exports.
