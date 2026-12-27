# Private `libobjc.A.dylib` (macOS port)

Builds an arm64 `libobjc.A.dylib` from Darling's objc4 (`fetch.sh`, pinned, never vendored) against our private libSystem, libdispatch (the Block runtime) and libc++/libc++abi, with `-nostdinc`: no Apple SDK header. See `PROVENANCE.md` for every wrapped header, the written ones, and the two patches.

```sh
OBJC4=<dir, fetched if absent> CXX_EXT=<dyld-port/fetch.sh tree> LS_OUT=<libSystem dir with tbd/> \
  LD_OUT=<libdispatch dir> CXX_OUT=<libc++ dir> OUT=<out> src/startup/mldr/macos/libobjc/build.sh
```

Flags follow Darling: `-DDARLING -DPLATFORM_MacOSX` (x86_64-style ISA layout, mask `0x7ffffffffff8`; a binary built by Apple's toolchain must read `objc_debug_isa_*` rather than inline the mask), `-DNDEBUG`, `-fno-objc-msgsend-selector-stubs`, `-fobjc-legacy-dispatch`.

Tested by `tests/mldr/macos/libobjc_run.sh`: one source, run on ours and on the host's libobjc, outputs equal, plus mutations.

## Known limits
- No shared cache, so classes and selectors are never preoptimised.
- A pool popped on another thread is only refused by objc4's own check, not compared with the host (the host's libobjc is newer).
- A libobjc that arrives only by `dlopen` registers with dyld from inside its own initialiser; the notifier then also reports libobjc's own image, so its own `+load` (`NSObject`'s empty one) may or may not run in that case; it is empty, so nothing is lost. The linked case runs it once (tested).
- Foundation's forwarding handler is absent: an unhandled message ends in objc4's "unrecognized selector" fatal error.
