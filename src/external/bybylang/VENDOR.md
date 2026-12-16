# Vendored BybyLang compiler

This source snapshot is from <https://github.com/bobbyshop-vui/bybylang>,
commit `4d4984dab27ccbb83a253d88a2d6f9a8d5a89107` (version 3.33.0), under the
MIT licence in `LICENSE`. Only the compiler source is retained here. GPU
backends, micro-kernels, and their shader sources are removed because Darling's
Network endpoint module does not use them.

The local changes remove the GPU-specific compiler paths, retain
`--no-bybylang-runtime`, add Darwin object-link templates for i386, x86_64 and
arm64, and accept build-supplied SDK/deployment/linker flags. The endpoint
module uses the system Objective-C runtime and libc networking functions via
BybyLang FFI; it does not import or link a GPU backend.

The `libnetwork` endpoint program built with this compiler lives separately at
`../../frameworks/Network/endpoint_port.bybylang`; it is not part of the vendored compiler.
