# Vendored BybyLang compiler

This source snapshot is from <https://github.com/bobbyshop-vui/bybylang>,
commit `4d4984dab27ccbb83a253d88a2d6f9a8d5a89107` (version 3.33.0), under the
MIT licence in `LICENSE`. It contains the compiler modules and the backend
sources/assets those modules import; test programs and precompiled SPIR-V
files are not included.

The local changes add `--no-bybylang-runtime`, Darwin object-link templates for
i386, x86_64 and arm64, build-supplied SDK/deployment/linker flags, and
32-bit-safe probe offsets. The generated endpoint module uses only standard Nim
modules, so omitting the compiler's GPU runtime avoids adding unrelated
Metal/Vulkan dependencies to `libnetwork`.

The `libnetwork` endpoint program built with this compiler lives separately at
`../libnetwork/src/nw/endpoint_port.bybylang`; it is not part of the vendored compiler.
