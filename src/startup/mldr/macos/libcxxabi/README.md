# Private `libc++abi.dylib` (arm64 macOS port)

Builds a threads-enabled arm64 `/usr/lib/libc++abi.dylib` combining LLVM `libc++abi`, `libunwind`, and the upstream LLVM `cxa_demangle.cpp`, linked solely against our private `libSystem.tbd`.

## Build and checks

```bash
src/startup/mldr/macos/libcxxabi/hdr_check.sh   # header-only check + mutation probe
src/startup/mldr/macos/libcxxabi/build.sh       # outputs build-macos/cxx/out/libc++abi.dylib
```

`build.sh` reuses `dyld-port/cxxrt-sources.sh` and `dyld-port/fetch.sh` (set `SKIP_FETCH=1` when `build-macos/dyld/ext` is already fetched, `OUT=` to redirect outputs). It compiles at `-O2` with `-DNDEBUG` and `-D__OSX_AVAILABLE_STARTING(a,b)=` against `libsystem/libc/include`, the compiler resource headers, and the fetched LLVM headers only (no Xcode SDK or APSL sysroot headers), and fails loudly on:

- any `.sdk/` or disallowed header path in `-MD` dependencies,
- any `otool -L` entry other than `/usr/lib/libc++abi.dylib` and `/usr/lib/libSystem.B.dylib`,
- any `nm -u` import missing from `libsystem/libSystem.tbd`,
- any `nm -u` import of the demangler object outside its allowlist,
- any missing core ABI/unwind/typeinfo export.

## Scope and limits

- arm64 only, `-no_fixup_chains`, `-not_for_dyld_shared_cache`.
- No `libc++.dylib` (`stdexcept.cpp`, `string`, `iostream`, `locale`/`xlocale` are excluded; `std::exception`, `bad_alloc`, `bad_cast`, and `bad_typeid` are provided).
- `_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION` stays enabled (aligned `operator new` unsupported).
- `__cxa_demangle` is the upstream LLVM demangler, built with `_LIBCPP_HAS_NO_WIDE_CHARACTERS` and `_LIBCPP_HAS_NO_LOCALIZATION` (our private libc has no `wchar.h`/`xlocale.h`); `build.sh` also pins its libc imports to a short allowlist. `tests/mldr/macos/cxa_demangle.sh` diffs it against the host libc++abi.
- Thread-local destructors use Darwin clang's `__tlv_atexit` path; `__cxa_thread_atexit_impl` is not referenced.
- Dyld's own statically linked C++ runtime copy remains single-threaded.
