# protobuf provenance

- Upstream: https://github.com/protocolbuffers/protobuf, tag v2.5.0 (BSD-3-Clause, copyright Google Inc.; keep the headers in every upstream file and the upstream COPYING.txt).
- Use: build of libprotobuf-lite and libprotobuf, with the top-level `google` namespace renamed to `wireless_diagnostics::google` by a compile definition.
- Version choice: export-name comparison (names only, demangled and normalised) of the library being replaced against v2.4.1, v2.5.0 and v2.6.1 builds; v2.5.0 matches fully apart from LP64 `int64` typedef spelling differences. No Apple binary was disassembled and no Apple header, source or strings were read.
- `protobuf-config.h` is original and replaces the autoconf output.
- Pin: submodule `src/external/protobuf/protobuf` from https://github.com/cristim/darling-protobuf, branch `darling` (annotated tag `darling-v2.5.0-1`, commit 80e58afcbb19814c54fd577f7d85a0bf06b3718c). It is upstream tag v2.5.0 (commit 774d630bde574f5fcbb6dae6eaa0f91f7bc12967) plus one commit that adds an aarch64 branch to `stubs/platform_macros.h` (original change, 3 lines).
- `tests/libprotobuf.exports` and `tests/libprotobuf-lite.exports` are original and hold exported symbol names only; the link applies them with `-exported_symbols_list`.
