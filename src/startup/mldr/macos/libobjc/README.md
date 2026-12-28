# Private `libobjc.A.dylib` (macOS port)

Builds an arm64 `libobjc.A.dylib` from Darling's objc4 (`fetch.sh`, pinned, never vendored) against our private libSystem, libdispatch (the Block runtime) and libc++/libc++abi, with `-nostdinc`: no Apple SDK header. See `PROVENANCE.md` for every wrapped header, the written ones, and the two patches.

```sh
OBJC4=<dir, fetched if absent> CXX_EXT=<dyld-port/fetch.sh tree> LS_OUT=<libSystem dir with tbd/> \
  LD_OUT=<libdispatch dir> CXX_OUT=<libc++ dir> OUT=<out> src/startup/mldr/macos/libobjc/build.sh
```

There is no `.tbd` for libobjc: a dependent (CoreFoundation, Foundation) links against `libobjc.A.dylib` itself, built here (`-L<out> -lobjc.A`, install name `/usr/lib/libobjc.A.dylib`), the way libdispatch and libc++ are linked.

Flags follow Darling: `-DDARLING -DPLATFORM_MacOSX` (x86_64-style ISA layout, mask `0x7ffffffffff8`; a binary built by Apple's toolchain must read `objc_debug_isa_*` rather than inline the mask), `-DNDEBUG`, `-fno-objc-msgsend-selector-stubs`, `-fobjc-legacy-dispatch`.

Tested by `tests/mldr/macos/libobjc_run.sh`: one source, run on ours and on the host's libobjc, outputs equal, plus mutations.

## Known limits
- No shared cache, so classes and selectors are never preoptimised.
- A pool popped on another thread is only refused by objc4's own check, not compared with the host (the host's libobjc is newer).
- libSystem calls `_objc_init` at the end of its initialiser, before dyld runs libobjc's own image initialisers. That registers libobjc with dyld in time for its own image to be sent its init, so libobjc's own `+load` (`NSObject`'s, empty) runs. Without the call libobjc's self-start constructor still starts the runtime, but only after dyld began initialising that image, so that image never gets its init; the same holds for a libobjc that arrives only by `dlopen`. The empty `+load` is the only loss. Tested by `libobjc_noload.m` (no `+load` of its own: `+[NSObject load]` exactly once with the call, never without).
- Foundation's forwarding handler is absent: an unhandled message ends in objc4's "unrecognized selector" fatal error.
