# HIToolbox (event part), arm64

The Carbon event manager of Darling's HIToolbox, built for arm64 with Darling's own headers, and a thin Carbon umbrella on top of it. AppKit takes 21 functions from it (`CreateEventWithCGEvent`, `CopyEventCGEvent`, `PostEventToQueue`, `SendEventToEventTarget`, `GetEventDispatcherTarget`, `_HIReceiveNextEventMatchingWithOptions` and the rest of the event queue, target and stream calls).

## What is real

The six sources of the event part: `CarbonEventsCore`, `CarbonEventQueue`, `CarbonEventLoop`, `CarbonEventStream`, `CarbonEvents` and `CarbonEventTargets`. The only change to the sources is a guard in `HIToolboxInternal.h`: QuickDraw ports exist for 32 bit only.

## What is a stub (`stubs.c`)

The other 36 HIToolbox sources (menus, windows, process events) are not built. What the event part calls in them is here, in two kinds.

- Answers on the path of a window, true for a build without menus and windows: `_HIHandleKeyEquivalent`, `_HIHandleMenuBarMouseDown` and `_HIStandardWindowEventHandler` return `eventNotHandledErr`, `_HIWindowsFlushPorts` returns false, `_HIObserveFrontProcess` does nothing (there is no process manager, so front-process events never come). `_HIStandardWindowEventTypes` holds the 21 real (class, kind) pairs.
- Everything else ends the program with its own name: `_HIWindowCommand`, `_HIWindowCommandEnabled`, `DisableMenuItem`, `EnableMenuItem`, `GetMenuItemProperty`, `IsValidWindowPtr` and the three foreign window calls. The Apple event and process calls that the event files use come from other libraries, not from here.

`carbon.sh` makes `Carbon.framework` as one dylib that re-exports HIToolbox. The other parts of Carbon are not built.

## How to run

Build: `[LIBSYSTEM_TBD=file] build.sh HEADERTREE OUTDIR`. `HEADERTREE` is a Darling-only header tree (`basic-headers`, `framework-include`, `framework-private-include`, `Developer/.../MacOSX.sdk`). Libraries that do not exist at link time (CoreFoundation, CoreGraphics, CoreServices, HIServices) are linked against name lists in `tbd-symbols.sh`; undefined symbols are errors.

Test: `FW_BASE=... ENGINES=... ./run_guest_events.sh [WORKDIR]`. `FW_BASE` holds `lib/` (frameworks), `root/usr/lib` (base libraries), `sdk/` and `launch/` (`make_root.sh`, `first_window.sh`); `ENGINES` holds the launcher and dyld builds. It makes a fresh root of copies, compiles `guest_events.c`, runs the guest without a window under a time limit, and prints the hash of every library. Ten checks, all must say `ok`.

`python3 check-loadpaths.py FOLDER` (FOLDER has `lib/` and `root/`) lists load paths and undefined symbols that nothing answers.

The guest needs CoreFoundation, CoreGraphics and ICU builds that are not part of this change.
