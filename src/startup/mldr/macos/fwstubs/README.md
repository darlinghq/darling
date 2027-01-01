# fwstubs: loud stub libraries, and a real ImageIO

A macOS guest program (arm64, run by Darling's guest dyld) links against system frameworks that Darling has not been built
for on this platform yet. Without the library the program does not start at all. `stubgen.py` makes a stand-in library from a
short spec, so that the program loads and runs as far as it really needs the library.

## The rule

A stub ends the program with its name and never fakes success: the first call of a stubbed function prints
`STUB <library>: <name>` on stderr and exits. The same holds for objects (a stubbed class or constant ends the program when it is
used). Where a function has a true answer on a machine that lacks the service behind it, the spec says `real` and a small C
file in `real/` gives that answer: a lookup that finds nothing says "not found", a registration that cannot happen says so with
the system's own error code. Nothing here answers as if a service existed.

## Files

- `stubgen.py`, `fwstub_rt.h`, `fwstub_rt.c`: the generator and the runtime the stubs call.
- `lib/*.spec`: one spec per library: install name, version, functions, classes, constants, which are `real`, and `claim`
  lines (regular expressions) that select names from a list. `lib/<Name>.names` is that list for one library (symbol, first
  caller); stubgen reads it on every build, and stops when a spec claims names and no list gives one. `loadonly` in a spec
  says that nothing imports the library yet, so that it only has to load.
- `real/*.c`: the hand-written true answers.
- `build_imageio.sh`, `tests/imageio/`: ImageIO built for real from Darling's source over Onyx2D, and the tools that compare it with the Mac's (see `tests/imageio/README.txt`).
- `build_all.sh`, `check_exports.py`: build every spec into one folder and check that each library exports what its spec and
  names list say.
- `tests/answers/true_answers.c`: prints what the real parts answer (IOKit with no match, the Apple Event handler table); run on the Mac and in a guest and compare.
- `linkroot.sh`, `undef_report.py`: helpers for linking against the libraries in a folder and for listing symbols that no library
  in it exports.

## How to run

```
FW_BASE=DIR build_all.sh OUT
```

`DIR` holds `lib/libSystem.tbd`, `root/usr/lib/libobjc.A.dylib` and, for the specs that link it, `lib/CoreFoundation.framework`; the libraries come out in `OUT/lib`. For one spec:

```
stubgen.py --libsystem DIR --libobjc DYLIB --out OUT --lib-out LIBDIR lib/AE.spec
```

A library that re-exports another (`reexport`) needs that one built first in the same call, or in `LIBDIR`; a replaced library
moves to `OUT/prev`. To add names from a list of undefined symbols (`nm -u` form, optional caller after the name):
`--names LIST --record` writes them into the `<Name>.names` files. `stubgen.py --help` lists the rest.

## Provenance

All files are original work for this directory, written against Darling's public headers and source.

- `real/ae_table.c`, `real/ae_misc.c`: the handler tables and two small answers of the Apple Event Manager, as Darling's
  `AEEvents.c` and `AEPrivate.h` state them. One rule (removing a handler that is not the installed one says noErr and keeps it)
  is an observation that a comment in `AEEvents.c` attributes to macOS Mojave 10.14.4; it was checked again on macOS 26 with a
  small program, which also showed a difference: macOS 26 accepts a NULL handler to install, the table (like Darling's) says paramErr.
- `real/ls_answer.c`: `LSRegisterURL` says `kLSServerCommunicationErr`, the error of a missing Launch Services daemon.
- `real/procmgr.c`: Process Manager calls for the one process there is.
- `real/iokit.c`: the answers of a machine without IOKit services; the no-match case was checked on macOS 26 with a small program
  (0 and an iterator 0).
- `real/elfcalls_none.c`: an empty host call table, so that Darling's HEIF code says "not supported". ImageIO itself is Darling's source, built unchanged. Darling's ImageIO source says that some constants were read from Apple's library with dlsym; that is Darling's, not part of this directory.
- `tests/imageio/`: original. The tools run the Mac's own ImageIO as a black box to compare pixels.
- Nothing in this change comes from disassembly of an Apple binary; the basis is public headers, documentation and the behaviour of the Mac seen from outside.

## Known limits

- The code builds arm64 libraries only (`stubgen.py`, `real/ae_table.c`).
- The names lists were taken from what AppKit and the libraries below it import at one point in time; another program may import
  other names, and stops at the first one with `STUB <library>: <name>`.
- Libraries that the stubs re-export or link (CoreFoundation and others), and Onyx2D, libpng, libtiff, libgif and libjpeg below ImageIO, come from other work and are needed at run time.
- JPEG decoding differs slightly from the Mac's: the guest's pixels equal libjpeg-turbo's (`djpeg`) exactly, the Mac's differ from both (at most 3 steps for 4:4:4, up to 43 for 4:2:0).
- The guest tests need a launcher for a sandboxed guest: `make_root.sh` (a private root) and `first_window.sh` (start a guest, `--no-window` for one without a window) are in draft 7369.
