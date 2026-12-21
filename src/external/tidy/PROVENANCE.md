# tidy provenance

- Upstream: https://github.com/htacg/tidy-html5 (HTML Tidy), pinned at tag 5.8.0 (commit 1ca37471b48a3498f985509828cb3cf85ea129f8) through the fork https://github.com/cristim/darling-tidy-html5, submodule `src/external/tidy/tidy`. The pin is provisional until a Mac probe reports `tidyLibraryVersion()` and `tidyReleaseDate()` of the library being replaced.
- Licence: W3C-style (copyright World Wide Web Consortium, 1998-2016, and contributors). The full text is upstream's `README/LICENSE.md` inside the submodule; every upstream source file keeps its own header. Nothing from upstream is copied into this repository.
- Use: build of the library only (no console app) as `/usr/lib/libtidy.A.dylib` with a `libtidy.dylib` symlink; install name, compatibility and current version (1.0.0) are the public metadata of the library being replaced.
- `CMakeLists.txt`, `tests/` and `tests/libtidy.A.exports` are original. The export list holds exported symbol names only.
- Sources read: public Tidy upstream code and docs, and export names of the library being replaced. No Apple binary was disassembled and no Apple header, source or strings were read.
