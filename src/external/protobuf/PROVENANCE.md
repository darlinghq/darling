# protobuf provenance

- Upstream: https://github.com/protocolbuffers/protobuf, tag v2.5.0 (BSD-3-Clause, copyright Google Inc.; keep the headers in every upstream file and the upstream COPYING.txt).
- Use: build of libprotobuf-lite and libprotobuf, with the top-level `google` namespace renamed to `wireless_diagnostics::google` by a compile definition.
- Version choice: export-name comparison (names only, demangled and normalised) of the library being replaced against v2.4.1, v2.5.0 and v2.6.1 builds; v2.5.0 matches fully apart from LP64 `int64` typedef spelling differences. No Apple binary was disassembled and no Apple header, source or strings were read.
- `protobuf-config.h` is original and replaces the autoconf output.
- Pin: tag v2.5.0 (annotated tag object 3a27ae14eb81e6f3a4e261c11af91202d1f85ad4), commit 774d630bde574f5fcbb6dae6eaa0f91f7bc12967, submodule `src/external/protobuf/protobuf` from https://github.com/cristim/darling-protobuf. The fork stays unpatched.
- `patches/0001-platform-macros-aarch64.patch` is original (adds an aarch64 branch to `stubs/platform_macros.h`) and is applied at configure time by `CMakeLists.txt`.
