# darling-uidebug

An opt-in debugging aid for AppKit applications running in Darling. It answers questions such as
"which views exist, where are they, are they drawn, which control would a click reach, what ran
when I pressed it" and "why did the application freeze or crash".

It uses only public AppKit, Foundation, QuartzCore, CoreGraphics and ImageIO APIs and the public
Objective-C runtime. It works for any application. It does nothing unless it is switched on.

## Building

The tool is for developers and is not built by default. Configure Darling with
`-DDARLING_BUILD_UIDEBUG=ON` to build and install it with the `gui` component.

## Parts

| Part | Installed as | Role |
|------|--------------|------|
| `libdarlinguidebug.dylib` | `/usr/lib/libdarlinguidebug.dylib` | Injected into the application. Opens a control socket and runs the commands inside the process. |
| `darling-uidebug` | `/usr/bin/darling-uidebug` | Starts a program with the library injected, and sends commands to a running one. |
| `darling-uidebug-testapp` | not installed | Small program with normal, hidden, transparent and covered controls (`tests/testapp.m`). Built only when asked for. |

## Starting

```sh
darling shell darling-uidebug run /Applications/Some.app/Contents/MacOS/Some
darling shell darling-uidebug run --trace 2 --crashlog --watchdog 10 <program> [args]
```

`run` sets `DARLING_UIDEBUG=1`, appends the library to `DYLD_INSERT_LIBRARIES` and executes the
program. Doing the same by hand works too:
`DARLING_UIDEBUG=1 DYLD_INSERT_LIBRARIES=/usr/lib/libdarlinguidebug.dylib <program>`.
The library removes itself from `DYLD_INSERT_LIBRARIES` so that child processes are not
instrumented (set `DARLING_UIDEBUG_INHERIT=1` to keep it).

On start it prints the control socket (`$TMPDIR/darling-uidebug-<pid>-<name>.sock`, or under
`/tmp`) to stderr. Without `DARLING_UIDEBUG` the library does nothing at all.

## Sending commands

```sh
darling shell darling-uidebug list                      # live instrumented processes
darling shell darling-uidebug tree Xcode                # <command> <pid|name-prefix|-> [arguments]
darling shell darling-uidebug buttons - --hidden        # '-' = the only instrumented process
darling shell darling-uidebug snap 1234 0 /tmp/w0.png
```

The target is a pid or a case-insensitive prefix of the process name. Output is text; most
commands take `--json`. An error is printed to stderr and gives exit status 1 (2 when the process
cannot be reached). `kill -USR2 <pid>` writes the tree and the problem controls to
`darling-uidebug-<pid>.dump` next to the socket.

Coordinates are screen coordinates in AppKit orientation: the origin is the bottom left of the
primary screen. A `window` argument is the `window[N]` index printed by `tree`. A view id is the
hex address printed by `tree` and `buttons`; it is only valid while the view lives.

## Commands

| Command | What it does |
|---------|--------------|
| `help`, `ping` | Command list; check that the main thread answers. |
| `tree [window]` | Every window (title, level, visible/key/main, order, backing scale, screen, delegate) and its view tree: class, id, frame in the parent, in the window and on the screen, hidden/alpha/opaque, layer (wantsLayer, contents present, bounds), NSControl state (enabled, title, state, target, action), text, image, pop-up and segment details, accessibility label and role.  An NSBox shows its `boxTitle` and `contentView`; sliders, steppers, progress indicators and tables show value, range row counts, tab labels, split panes and stack spacing. |
| `buttons [window] [--hidden] [--buttons-only]` | Every NSControl with its screen frame and the reasons it cannot be seen: hidden, ancestor hidden, alpha 0, empty frame, window not visible, clipped away, covered by another view or window. `--hidden` lists only those. |
| `hit <x> <y>` | The visible windows at the point, front to back, and the chain of views from the hit view up. |
| `layers [window]` | The CALayer tree: frame, bounds, hidden, opacity, contents (CGImage size or class), scale, delegate. |
| `snap <window> <file.png> [--content] [--no-compositor]` | Renders the window two ways and compares them (below). |
| `click <x> <y>` or `click <viewid>` | Sends a left mouse down and up through `-[NSApplication sendEvent:]` at the point (or the view's centre). Warns when the view under the point is not the requested one. The effect happens after the command returns; use `trace`. |
| `perform <viewid>` | `-performClick:` on an enabled NSButton. |
| `sendaction <viewid>` | `-[NSApplication sendAction:to:from:]` with the control's own action and target; reports the result. |
| `highlight on [kind...] [--outline] [--no-labels] [--window=N]` | Puts a transparent overlay on top of each visible window that tints and outlines views by kind (`button` blue, `text` green, `label` grey, `image` orange, `scroll` purple, `box` teal for NSBox, `popup`, `segmented`, `slider`, `stepper`, `progress`, `table` and `container` (NSTabView, NSSplitView, NSStackView) for the matching NSControl kinds, `custom` yellow) and marks views that are hidden, alpha 0 or empty in red with a dashed border (`hidden`), each with a small label of class and screen frame. `--outline` draws frames only. The overlay ignores the mouse, is refreshed twice a second and is not part of `tree`. A snapshot taken while it is on includes it. |
| `highlight view <viewid>` | Highlights one view. |
| `highlight class <ClassName> [--subclasses]` | Highlights every view of that class (for example `NSBox`); `--subclasses` includes subclasses. |
| `highlight at <x> <y>` | Picks the view under a screen point, like the element picker in a browser's devtools: the view is tinted and labelled, its enclosing views get a faint outline. |
| `highlight off [--window=N]`, `highlight status` | Removes the overlays; shows how many exist. |
| `trace ...` | See below. |
| `crashlog ...` | See below. |

### snap: reading the result

`snap` writes `<file.png>` from `-cacheDisplayInRect:toBitmapImageRep:` on the window's frame view
(`--content`: the content view only). That runs the drawing code of the views and does not involve
the window system. It then asks `CGWindowListCreateImage` for the same window and writes
`<file>.compositor.png`. If that function does not exist or returns nothing, the compositor side
is reported as unavailable with the reason and no comparison is made.

For each image it prints the size, number of distinct colours, the dominant colour and its share,
and whether the image is blank (one colour, or at least 99.95% one colour). The verdict:

* "views draw content but the compositor image is blank": the views draw, but the content is lost
  between drawing and the screen (backing store, flush, layer compositing, window system).
* "the compositor image has content but the view render is blank": the screen shows something
  that these views' drawing does not produce.
* "both images are blank": nothing visible is drawn; look at `tree` and `buttons` (hidden or
  transparent views, empty frames), `layers` and `trace counts`.
* "both images have content": the share of pixels that differ by more than 8/255 is printed when
  the sizes match; differing sizes (scale factor, frame included or not) skip the comparison.

### trace

Switched on at start with `DARLING_UIDEBUG_TRACE=<1-3>` (and `run --trace N`) or with the command.
Lines are timestamped (seconds since start) and carry the thread (`main` or `t<id>`). They go to
a ring buffer of 5000 lines (read with `trace dump`), to `DARLING_UIDEBUG_TRACE_FILE` or
`trace file <path>`, to stderr with `DARLING_UIDEBUG_TRACE_STDERR=1`, and to any connection that
runs `trace follow`.

Levels: 1 = `sendAction:to:from:`, exceptions reported by the application loop, window ordering,
window and application notifications, `trace objc` and `watchdraw` calls; 2 = also NSEvents
dispatched by `sendEvent:` except the frequent ones; 3 = also mouse moves, drags, scrolls, flag
changes, window update notifications and every display call.

| Command | |
|---------|--|
| `trace on [1-3]`, `trace off`, `trace level N`, `trace status` | Switch on (default 2) and off. |
| `trace dump [N] [--clear]`, `trace clear` | Print the last N lines (default 500); clear. |
| `trace counts` | Counts of `-[NSView displayIfNeeded]`, `-[NSView display]`, `-[NSWindow displayIfNeeded]`, `display` and `flushWindow`, per window. A window that never gets display calls is never drawn. |
| `trace file <path>`, `trace file off` | Append the trace to a file. |
| `trace follow` | Keep the connection open and print new lines as they are logged (stop with Ctrl-C). |
| `trace watchdraw <Class>` | Log each `-drawRect:` of an NSView subclass, and count them. |
| `trace objc <Class> [selector...] [--class-methods]` | Log every call of the selectors (all methods the class itself declares when none are given) with the receiver and the arguments, using a method replacement. Only methods with up to four integer, pointer or object arguments and a void, integer or object result are traced; others are listed as skipped, since a generic replacement could not pass them on correctly. Objects are shown by class (strings by value); no `-description` is called. |
| `trace objc list`, `trace objc clear` | Show or restore the replaced methods. |

The hooks replace the method implementations of the application class, NSView and NSWindow
through the Objective-C runtime and are installed when the trace is first switched on.

### crashlog and watchdog

Both are off by default. Switch on with `DARLING_UIDEBUG_CRASHLOG=1`, `DARLING_UIDEBUG_WATCHDOG=<seconds>`
(`run --crashlog --watchdog N`) or the `crashlog` command. Logs go to
`$DARLING_UIDEBUG_LOG_DIR`, or `$TMPDIR/darling-uidebug-logs` (`/tmp/darling-uidebug-logs`); the
path is printed to stderr when the log is written.

* `crashlog on [--watchdog=S]`, `crashlog off`, `crashlog watchdog <seconds>|off`, `crashlog list`, `crashlog status`.
* Fatal signals (SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE) write `crash-<name>-<pid>.log`. The
  signal handler only uses `write()`, `open()`, `backtrace()` and `nanosleep()`: it writes the
  signal, fault address and raw frames of the faulting thread, wakes a helper thread through a
  pipe and waits for it (up to 8 s). The helper adds the symbolised frames, the backtrace of every
  other thread, the last 200 trace lines, and the window and view state, then the process ends
  with the default action (core dump, exit status). The state is read from the helper thread
  while the process is dying; it is best effort and times out after 4 s.
  `DARLING_UIDEBUG_CRASH_SNAP=1` also writes `<log>.window<N>.png` for each visible window.
* Uncaught NSExceptions (those nothing catches, for example on a secondary thread) write
  `crash-<name>-<pid>-exception.log` with the exception, its call stack and the same sections,
  then call the previous handler. Exceptions raised on the main thread inside the application run
  loop are caught and reported by the application itself; they show in `trace` as
  `reportException:`.
* The watchdog posts a block to the main queue every threshold/5 seconds. When one is not run
  within the threshold it writes `watchdog-<name>-<pid>-<time>.log`: the backtrace of every thread
  (the main thread is marked), the last trace lines, and a window summary, and prints the path. The
  application is not stopped. When the main thread answers again a note with the freeze time is
  appended (measured from the unanswered heartbeat, so it is a lower bound). The window state is not
  read (that needs the main thread); take `snap` or `tree` after it recovers.
* Backtraces of other threads are taken by sending `SIGURG` to each thread for a moment; the
  handler calls `backtrace()`. A thread that blocks that signal is reported as not answering.
  Code that uses `SIGURG` itself should not be combined with the crash log or the watchdog.

## Environment variables

| Variable | Meaning |
|----------|---------|
| `DARLING_UIDEBUG` | `1` switches the library on; unset, empty or `0` does nothing. |
| `DARLING_UIDEBUG_DIR` | Directory of control sockets and dumps (default `$TMPDIR` or `/tmp`). Keep the path short (socket path limit). |
| `DARLING_UIDEBUG_LIB` | Library path used by `darling-uidebug run` (default `/usr/lib/libdarlinguidebug.dylib`). |
| `DARLING_UIDEBUG_INHERIT` | `1` keeps the library in `DYLD_INSERT_LIBRARIES` for child processes. |
| `DARLING_UIDEBUG_TRACE` | Trace level 1-3 from the start. |
| `DARLING_UIDEBUG_TRACE_FILE`, `DARLING_UIDEBUG_TRACE_STDERR` | Also write the trace to a file or stderr. |
| `DARLING_UIDEBUG_CRASHLOG` | `1` installs the fatal-signal and uncaught-exception logging. |
| `DARLING_UIDEBUG_WATCHDOG` | Freeze threshold in seconds; a value below 0.5 (including a non-number) means 5. |
| `DARLING_UIDEBUG_LOG_DIR` | Directory of crash and watchdog logs. |
| `DARLING_UIDEBUG_CRASH_SNAP` | `1` writes window PNGs next to a crash log. |

## Notes and limits

* The commands run on the main thread, through the main run loop in all common modes; a command
  that cannot run within 60 seconds fails with a message (`ping` waits 5). A blocked main thread is
  what the watchdog is for.
* View and layer properties are read through public accessors; a view that implements them
  oddly shows that.
* Only x86_64 (and arm64 when Darling builds it) is built; there is no i386 or PowerPC slice.
* Nothing is sent anywhere: the control socket is a Unix socket with mode 0600 owned by the
  process's user.

## Building

It is built with the `gui` component (`src/tools/CMakeLists.txt`): `ninja darlinguidebug darling-uidebug`.
`ninja darling-uidebug-testapp` builds the test program. Try it:

```sh
darling shell darling-uidebug run /path/to/darling-uidebug-testapp &
darling shell darling-uidebug tree testapp
darling shell darling-uidebug buttons testapp --hidden
darling shell darling-uidebug highlight testapp on
darling shell darling-uidebug snap testapp 0 /tmp/window0.png
```
