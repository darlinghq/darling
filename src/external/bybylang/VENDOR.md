# BybyLang compiler, `bybylang.c`

`bybylang.c` is the BybyLang front end written in C for this tree: it reads a `.bybylang`
source and emits C, which Darling's own toolchain compiles into the `libnetwork` endpoint
object. `cmake/darling_bybylang.cmake` builds it with the host C compiler at build time; the
build needs no Nim and downloads nothing.

The language, its syntax and its semantics come from the BybyLang project:
<https://github.com/bobbyshop-vui/bybylang>, version 3.33.0, commit
`4d4984dab27ccbb83a253d88a2d6f9a8d5a89107`, under the MIT licence in `LICENSE`.

This file is a C implementation of that front end written for Darling from the language's
syntax and the `.bybylang` sources here; it is not a transliteration of the upstream
compiler. It keeps only the language the Network endpoint uses: no GPU backend, no session
API, no micro-kernels, and no runtime of its own.

The endpoint program it compiles lives in the `libnetwork` source tree at
`../libnetwork/src/frameworks/Network/endpoint_port.bybylang`.
